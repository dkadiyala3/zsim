#!/usr/bin/perl
use strict;
use vars;
use warnings;
use diagnostics;
use Data::Dumper;
use Getopt::Long;
use POSIX;
use v5.10;

##
# Author        : Divya Kiran Kadiyala
# Date          : June 1, 2020
# Last Modified : June 12, 2020.
#  
# Description:
# ~~~~~~~~~~~~
# A perl script to launch multiple parallel runs to simulate the benchmarks with different configuration

##

# Option to enable the INFO messages.
my $verbose=1;

my ($help,$scriptsdir,$binary,$astrahome,$workloadDir,
    $nwConfig,$sysConfig,@memBWs,@configs,$maxProcs,$model,
	$configstr,$memBWstr) = 0;


# Extract the scripts dir for this run.
chomp($scriptsdir= `readlink -f $0 \| xargs dirname`);

my %argHash = ( "help"=>sub{&printUsage;exit;},
                "astrahome"=>\$astrahome,
				"master-workload-dir"=>\$workloadDir,
				"master-network-config"=>\$nwConfig,
				"master-system-config"=>\$sysConfig,
                "model-name"=>\$model,
				"configs"=>\$configstr,
                "mem-bws"=>\$memBWstr,	
				"max-procs"=>\$maxProcs
              );

GetOptions(\%argHash,'help',
                     'astrahome=s{1}',
                     'master-workload-dir=s{1}',
                     'master-network-config=s{1}',
                     'master-system-config=s{1}',
                     'model-name=s{1}',
                     'configs=s{1}',
                     'mem-bws=s{1}',
					 'max-procs=s{1}'
          );






my $parentPid = getppid();
&info("Parent Process PID: $parentPid");

my $curr_pid = $$;
&info("\.\/$0\, PID: $curr_pid");

# Get the path for the current working directory.
chomp(my $cwd = `pwd`);

# Global array to store the tasks to be launched.
our @taskPool;

# Hash to track the issued and running procs.
my %running_procs;

# Hash to track all the procs.
my %all_procs;
my %tracker;


######################### START OF MAIN ######################################

# Validate all the command line inputs / parse the configfile. 
# Make sure all the required values are defined.
&inputValidation;

# Pool the tasks based on either commandline arguments or the config file.
&poolTasks;
	
#foreach(@taskPool){
#	print "$_ \n";
#}

&info("TOTAL TASKS: ".scalar(@taskPool));
&info("================ LAUNCHING THE RUNS IN PARALLEL UPTO MAX $maxProcs processes ================\n\n");
# Start Launching the tasks as parallel runs.
&startMultiprocessing;


#print "\nThe tasks populated are :\n";
#foreach(@tasks){
#	print "$_\n\n";
#}
&info("All the tasks are completed!\n\n");

exit;


################## END OF THE MAIN #####################################
# Sub-Routine to prepare and fill the tasks bucket.
sub poolTasks{

	# Pool all tasks for thread 8. If thread 8 is not defined, then dont pool it.
	foreach my $config (@configs){
		# check if this config has input file in workloads folder
		my $workloadFile = "$workloadDir\/${model}\/${config}\/${model}\.txt";
		if(! -e -f -r $workloadFile){
			&info("Unable to find the workload input file $workloadFile");
			&info("Skipping all tasks for config ${config} in ${model} !!\n\n");
			next;
		}

		foreach my $bw (sort {$a<=>$b} @memBWs){
			my $cmd = "perl $scriptsdir/sample.pl";
	 		   $cmd = $cmd." \-\-binary\=$binary";
	 		   $cmd = $cmd." \-\-master-workload-input\=$workloadFile";
	 		   $cmd = $cmd." \-\-master-network-config\=$nwConfig";
	 		   $cmd = $cmd." \-\-master-system-config\=$sysConfig";
	 		   $cmd = $cmd." \-\-model\-name\=${model}";
	 		   $cmd = $cmd." \-\-config\=${config}";
	 		   $cmd = $cmd." \-\-mem\-bw\=$bw";
			
			push(@taskPool, $cmd);
		}
	}
}

# Validate all the inputs.
# sub-routine to vaidate the input arguments.
sub inputValidation {
	
	#check if the required input are defined:

	## check if the astrasim home directory exists.
	(&error("Please provide the path to ASTRASIM home directory.")) if(!defined($astrahome));
	chomp($astrahome = `readlink -f $astrahome`);
	if(-d $astrahome) {	
		my $binPath = "${astrahome}\/build\/astra_analytical\/build\/AnalyticalAstra\/bin";
		$binary  = "$binPath\/AnalyticalAstra";
		(&error("Cannot access binary \"AnalyticalAstra\" in path $binPath")) if(!(-e -r -B -x $binary));

	} else{
		&error("Cannot access ASTRASIM home directory! Please provide a valid path.");
	}


	## Check if the master workload inputs directory exists 
	(&error("Please provide the path to master workload inputs directory"))  if(!defined($workloadDir));
	chomp($workloadDir = `readlink -f $workloadDir`);
	if(! -d $workloadDir){
		&error("Cannot access master workload inputs directory $!");
	}

	## Check if the master network config file exists 
	(&error("Please provide the path to master network configuration file"))  if(!defined($nwConfig));
	chomp($nwConfig = `readlink -f $nwConfig`);
	if(! -e -r -f $nwConfig){
		&error("Cannot read master network configuration file! ");	
	}

	## Check if the master system config file exists 
	(&error("Please provide the path to master system configuration file"))  if(!defined($sysConfig));
	chomp($sysConfig = `readlink -f $sysConfig`);
	if(! -e -r -f $sysConfig){
		&error("Cannot read master system configuration file!");	
	}

	## check the model-name;
	(&error("Please provide a model-name.")) if(!defined($model));


	# Check if the configs are defined correctly.
	(&error("Please provide one(or more) MP\#\-DP\# configs to run")) if(!defined($configstr));
	#print "ConfigStr=$configstr\n";
	if($configstr=~m/(.*)/){
		my @tokens = split(/[\,|\s+]/,$1);
		foreach(@tokens){
			#print "token: >$_<\n";
			$_=~s/^\s+//; $_=~s/\s+$//;
			push(@configs,$_) if($_ ne "");
		}
	}
	&info("Configs:[@configs]\; TOTAL_COUNT=".scalar(@configs)."\n");
	if(scalar(@configs)){
		foreach(@configs){
			(&error("Found invalid configuration $_")) if($_!~m/MP\d+\_DP\d+/);
		}
	}

	## Check for max procs here and set the defaut values.
	if(!defined($maxProcs) || $maxProcs<=0){
		&info("Setting the max number of processes to run in parallel to 4");
		$maxProcs = 4;
	}
	

	# Check if the bandwidths are defined correctly.
	(&error("Please provide one(or more) memory bandwidth( in Bytes/ns) ")) if(!defined($memBWstr));
	#print("memBWstr=$memBWstr\n");
	if($memBWstr=~m/(.*)/){
		my @tokens = split(/[\,|\s+]/,$1);
		foreach(@tokens){
			#print "token: >$_<\n";
			$_=~s/^\s+//; $_=~s/\s+$//;
			push(@memBWs,$_) if($_ ne "");
		}
	}
	&info("Mem-BWs:[@memBWs]\; TOTAL_COUNT=".scalar(@memBWs)."\n");
	(&error("Please provide one(or more) memory bandwidth(in Bytes/ns): ")) if(scalar(@memBWs)==0);
	if(scalar(@memBWs)){
		foreach(@memBWs){
			(&error("Found invalid bandwidth BW $_. Cannot accept zero or negative bandwidths")) if(($_)+0 <= 0);
		}
	}
}



# Sub routine to start launching parallel runs.
sub startMultiprocessing{

	do{
		sleep(10); 	# This is needed to avoid race conditions between two runs
       
		my $pid;

		# Fork a process if the current running processes 
		# in queue are less than the less than maximum number 
        # of allowed process at a time.
		if( scalar(keys %running_procs)<$maxProcs){
			
			# fork a new process only if there are 
            # pending tasks in task queue.
			# returns non-zero pid to parent.
			$pid = fork() if(scalar(@taskPool)!=0);
		}
	
		# do this if a child process is forked successfully!
		if(defined($pid)){	
			if($pid!=0){
				# this is in the parent process.
				&info("Forked a child process $pid \n");
				
				# insert the pid of forked process into running process queue.
				$running_procs{$pid}='running';
		
				# Drop a task from the queue since newly forked process
				# is going to take it. 
				# (This needs to be synchronized between parent and child processes)
				sleep(1);	
				my $cmd = shift(@taskPool);
				my $tag = &getrunTag($cmd, $pid);
				$tracker{$pid}=$tag;
				$all_procs{$tag}='running';
				&info("Remainig tasks to be dispatched: ".scalar(@taskPool));# if($abort_flag);
	
			}elsif($pid==0){ 
				# this is a child process.
				&info("Hello from forked process\: $$\n");
	
				# Get a task from the queue and launch it.
				&dispatchTask;
				
				# create a dummy file to indicate the completion of task.
				`touch $$\.done`;
	
				# exit the child process
				exit;
			}
		
		}else{
			# If a process is not forked, then we are in main process.
			# So give some time and check if any of the forked processes
			# have completed thier execution. 
			
			&info("Current running processes: ");
			#print Dumper \%all_procs;
			foreach (sort keys %all_procs){
				print "\t$_ \=\> \'$all_procs{$_}\'\n" if($all_procs{$_} eq 'running');
			}
			print "\n";
			&info("All tasks dispatched for execution!") if(scalar(@taskPool)==0);
			&info("Running processes reached max allowed processes\( $maxProcs \) to run");
			&info("Waiting for 5 sec ...\n");
			sleep(5);
			&removeCompletedTasks;
		}
	
	  # Run this loop until all the running procs have finished 
      # and also all tasks in queue have been dispatched.
	} while(scalar(@taskPool)!=0 || (scalar(keys %running_procs)!=0));

	
	&info("All tasks dispatched for execution!");

}


# sub-routine to launch a task inside the forked process..
sub dispatchTask{
	# take the task from the task queue.
	my $cmd = shift(@taskPool);

	if(defined($cmd)){
		&info("Launching $cmd\n");
		my $tag = &getrunTag($cmd,$$);
	
		# Launch using the system command.
		#system("$cmd > $tag\.log");
		`$cmd > $tag\.log`;

		# rename the log with the tag. 
		# (** Remember not to directly attach the tag in the system command.
		#     It creates another process which causes multiple PIDs to be
		#     grepped during the abort termination sequence inside run script)
		#`mv $$\.log $tag\.log`;
		`bzip2 -f $tag\.log`;
	}
}


# sub-routine to generate a tag corresponding to the run for the log.
sub getrunTag{
	my $string = shift(@_);
	my $childPid = shift(@_);
	my ($model,$config,$bw);

	($bw=$1) if($string=~m/\-\-mem\-bw\=(\d+)/);
	($model=$1) if($string=~m/\-\-model\-name\=(\S+)/);
	($config=$1) if($string=~m/\-\-config\=(\S+)/);
	return("${model}\_\_${config}\_\_BW${bw}\.PID\_\_$childPid");
}


# Sub routine to remove the completed processes and also
# to set the abort flag.
sub removeCompletedTasks{

	# Once a process is completed a pid.done flag is dumped
	# in the run area. Based on that we can terminate the 
	# corresponding process and remove it from the running
	# processes queue.

	# an abort flag indication can also be done in a similar way
	# by looking for an *.abort file in the run area.

	# grab all the files ending with .done extension;
	my @done = glob("*\.done");

	# grab all the files ending with .abort extension;
	#my @aborts = glob("*\.abort");

	# if there is an abort file, set the flag to abort!
	#($abort_flag=1)if(scalar(@aborts)>0);
	#&info("[ATTENTION]: Abort flag is set!\n") if(scalar(@aborts)>0);

	# Now for each completed process, terminate the process and
	# remove it from the running processes list.
	foreach(@done){
		# Extract the pid from the filename.
		$_=~m/(\d+)\.done/;
		my $pid=$1;	

		# Check if the done pid exists in the running processes list.
		if(exists($running_procs{$pid})){
			
			# Send the signal to terminate the process;
			my $finished = wait();
			warn("[***WARN***] Terminated a different process than the required\n") if($finished!=$pid);
			
			&info("Completed the child process $finished");
			if($tracker{$finished}){
				my $tag = $tracker{$finished};
				$all_procs{$tag}='done'; # Mark the completed processes as 'done' in all_procs.
			}else{
				&info("Unable to identify the completed process tag for PID $finished to update in the tracker!");
			}
	
			# Remove the completed entry in the running procs;
			delete($running_procs{$pid});

			# Remove the $pid.done file from run area;
			`rm -rf $_`;
	
			&info("Removed completed process $pid from the running processes list.\n");

		}else{
		 # This is an unwanted process that is clobbering the current run area.
		 &info("[ATTENTION]: A zombie process $_ came in..  Killing it.\n");
		 kill(9,$pid);
		 `rm -rf $_`;
		}
	}
}



sub printUsage{

	print"\n\t

 Usage:
  perl $0 \\
  -sescdir\=<string> \\
  -benchdir\=<string> \\
  -retries\=<integer> \\
  -maxprocs\=<integer> \\
  -compiler\=<string> \\
  -compilerOpt\=<integer> \\
  -threads\=<integer> \\
  -benchmark\=<string> \\
  -sescconfig\=<string> \\ 
  -tmCAMBuffer\=<integer> \\
  -inputconfigs\=<string> \\
  -configfile\=<string>
               

  [-help        ]              Display help and usage of this script   
  [-sescdir     ] MANDATORY    full path to the hinted_rtm SESC directory.
  [-benchdir    ] MANDATORY    full path to the STAMP benchmarks directory.
  [-maxprocs    ] MANDATORY    Maximum number of parallel processes to run at a time.
  [-retries     ]              Re-try threshold set for Transactions before fallback.
  [-threads     ]              Array of threads for sesc. (default = 1 2 4 8 16).
  [-benchmark   ]              Name of STAMP benchmark to run with optional arguments.
  [-sescconfig  ]              Name of SESC Configuration to use with optional arguments.
  [-inputconfigs]              Input configurations for the provided benchmark.    
  [-configfile  ]              Input configuration file. (Higher precedence over command line arguments.)    
  [-tmCAMBuffer ]              TM-CAM Buffer size. (For IBM Power8 style implementation)
  [-compiler    ]              Compiler used to compile STAMP binaries.
  [-compilerOpt ]              Optimization level used by compiler to generate binaries.
	\n";
	exit;
}



# subroutine to display the INFO messages from the script.
sub info{
	(print("[INFO]: ".shift(@_)."\n") ) if($verbose == 1);
}

sub error{
	print("\n[***ERROR***]: ".shift(@_)."\n\n");
	&printUsage;
}
