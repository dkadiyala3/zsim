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

my $date = scalar localtime();
&info("======= Starting the experiments ======");print "\n\n";
&info("$date");print("\n\n");


my (@benchmarks, @llcWarmups, @percUtil, @fracAlloc, @cxlLats,
	@trafficAllocConfigs, @recvBufSizes, @injRates, @conRates, @benchmarksAndLLCWarmups);

my ($help, $maxProcs, $binary, $configsDir, $scriptsDir,
	$enableCxl, $percCxlUtilStr, $fracCxlAllocStr,
	$cxlBw, $cxlLatStr, $trafficAllocConfigsStr,
	$enableIo, $recvBufSizeStr, $injRatesStr, $conRatesStr,
	$enableFixedLatency, $enableBaselineNoIo, $enableBaselineWithIo, $configFile);

my %llcWarmupThreshMap;

my %argHash = (
	"help"=>sub{&printUsage; exit;},
	"max-procs"=>\$maxProcs,
	"binary"=>\$binary,
	"master-configs"=>\$configsDir,
	"scripts-dir"=>\$scriptsDir,
	"benchmarks"=>\@benchmarksAndLLCWarmups,
	"enable-cxl"=>\$enableCxl,
	"perc-cxl-utility"=>\@percUtil,
	"frac-cxl-alloc"=>\@fracAlloc,
	"cxl-bw"=>\$cxlBw,
	"cxl-latencies"=>\@cxlLats,
	"traffic-alloc-configs"=>\@trafficAllocConfigs,
	"enable-baseline-no-io"=>\$enableBaselineNoIo,
	"enable-baseline-with-io"=>\$enableBaselineWithIo,
	"enable-io"=>\$enableIo,
	"recv-buffer-sizes"=>\@recvBufSizes,
	"injection-rates"=>\@injRates,
	"consumption-rates"=>\@conRates,
	"enable-fixed-latency"=>\$enableFixedLatency,
	"config-file"=>\$configFile
);

#GetOptions(\%argHash,
#	'help',
#	'max-procs=i{1}',
#	'binary=s{1}',
#	'master-configs=s{1}',
#	'scripts-dir=s{1}',
#	'benchmarks=s',
#	'enable-cxl=s{1}',
#	'perc-cxl-utility=f',
#	'frac-cxl-alloc=f',
#	'cxl-bw=f{1}',
#	'cxl-latencies=i',
#	'traffic-alloc-configs=s',
#	'enable-io=s{1}',
#	'recv-buffer-sizes=i',
#	'injection-rates=i',
#	'consumption-rates=i',
#	'enable-fixed-latency=s{1}'
#);

# Parse options
GetOptions(
	'help'                      => sub { printUsage(); exit(0); },
	'max-procs=i'               => \$maxProcs,
	'binary=s'                  => \$binary,
	'master-configs=s'          => \$configsDir,
	'scripts-dir=s'             => \$scriptsDir,
	'benchmarks=s{1,}'          => \@benchmarksAndLLCWarmups,
	'enable-cxl=s'              => \$enableCxl,
	'perc-cxl-utility=f{1,}'    => \@percUtil,
	'frac-cxl-alloc=f{1,}'      => \@fracAlloc,
	'cxl-bw=f'                  => \$cxlBw,
	'cxl-latencies=i{1,}'       => \@cxlLats,
	'traffic-alloc-configs=s{1,}' => \@trafficAllocConfigs,
	'enable-baseline-no-io=s{1}' => \$enableBaselineNoIo,
	'enable-baseline-with-io=s{1}' => \$enableBaselineWithIo,
	'enable-io=s'               => \$enableIo,
	'recv-buffer-sizes=i{1,}'   => \@recvBufSizes,
	'injection-rates=i{1,}'     => \@injRates,
	'consumption-rates=i{1,}'   => \@conRates,
	'enable-fixed-latency=s'    => \$enableFixedLatency,
	'config-file=s'				=> \$configFile
) or die("Error in command line arguments\n");


my $parentPid = getppid();
&info("Parent Process PID: $parentPid");

my $curr_pid = $$;
&info("$0\, PID: $curr_pid");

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
if(defined($configFile) && (-e -f -r $configFile)){
	&warn("=== FOUND run config file $configFile\! Overriding the parameters from config file. ===\n");
	my $str;
	$str = sprintf("\t%-15s       %-8s", "BENCHMARK", "LLC_WARMUP_THRESHOLD"); &info($str);
	$str = sprintf("\t%-15s       %-8s", "---------", "--------------------"); &info("$str");
	open(my $rh, "<",$configFile)||die(&error("Cannot open $configFile to read!"));
	while(my $line = <$rh>){
		chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
		next if($line=~m/^\#/); # skip the lines starting with "#";
		next if($line=~m/^$/);

		## Reset all the variables
		@benchmarks=(); %llcWarmupThreshMap=();
		$enableCxl=undef; $cxlBw=undef; @cxlLats = ();
		@trafficAllocConfigs =(); @percUtil=(); @fracAlloc=();
		$enableIo=undef; @recvBufSizes=(); @injRates=(); @conRates=();

		## parse all from each line in the config file
		(@benchmarks=($1)) if($line=~m/\-b\{(\S+)\}\s+?/);
		($llcWarmupThreshMap{$benchmarks[0]} = $1) if($line=~m/\-w\{(\S+)\}\s+?/);
		($cxlBw = ($1)) if($line=~m/\-bw\{(\S+)\}\s+?/);
		(@cxlLats = ($1)) if($line=~m/\-l\{(\S+)\}\s+?/);
		(@trafficAllocConfigs = ($1)) if($line=~m/\-t\{(\S+)\}\s+?/);
		(@percUtil = split(/\,/,$1)) if($line=~m/\-u\{(\S+)\}\s+?/);
		(@fracAlloc = ($1)) if($line=~m/\-f\{(\S+)\}\s+?/);
		(@recvBufSizes = split(/\,/,$1)) if($line=~m/\-rb\{(\S+)\}\s+?/);
		(@injRates = split(/\,/,$1)) if($line=~m/\-ir\{(\S+)\}\s+?/);
		(@conRates = split(/\,/,$1)) if($line=~m/\-cr\{(\S+)\}\s?/);
		$enableCxl = "true";
		$enableIo = "true";

		## some sanity checks
		if(scalar(@benchmarks)==0) {
			&warn("Need atleast one benchmark. Skipping $line\!"); next;
		}
		if(keys(%llcWarmupThreshMap)==0){
		    &warn("Missing the llc_warmup threshold for $benchmarks[0]. Skipping $line\!"); next;
		}
		if(!defined($cxlBw)){
			$cxlBw = 64; &warn("Missing CXL BW. Using default CXL BW of 64 GB\/s");
		}
		if(scalar(@cxlLats)==0){
			&warn("Missing the CXL memory latency for $benchmarks[0]. Skipping $line\!"); next;
		}
		if(scalar(@trafficAllocConfigs) == 0){
			@trafficAllocConfigs = ("weighted-page"); &warn("Missing CXL traffic configuration. Using default weighted-page split");
		}
		if(scalar(@percUtil)==0){
			&warn("Missing the CXL memory percent utility for $benchmarks[0]. Skipping $line\!"); next;
		}
		if(scalar(@fracAlloc)==0){
			&warn("Missing the CXL memory traffic fraction for $benchmarks[0]. Skipping $line\!"); next;
		}
		if(scalar(@recvBufSizes)==0){
			@recvBufSizes=("2"); &warn("Missing recv_buf size. Using default size of 2MB");
		}
		if(scalar(@injRates) == 0){
			&warn("Missing the io injection rates for $benchmarks[0]. Skipping $line\!"); next;
		}
		if(scalar(@conRates) == 0){
			&warn("Missing the io consumption rates for $benchmarks[0]. Skipping $line\!"); next;
		}

		if (-d "$configsDir/benchmarks/$benchmarks[0]") {
			$str = sprintf("\t|-- %-15s \-\t%-4s", $benchmarks[0], $llcWarmupThreshMap{$benchmarks[0]});
			&info("$str");
		}
		else {
			&warn("\tNot Found. \"$benchmarks[0]\" in $configsDir/benchmarks/");
		}

		if( scalar(@percUtil) == scalar(@fracAlloc) &&
			scalar(@benchmarks) == 1                &&
			scalar(@cxlLats) == 1                   &&
			scalar(@trafficAllocConfigs) == 1
		){
			&poolTasksWithIo;
		}else{
			&error("Inconsistent IO configurations! Exiting the run");
		}
	}
	close($rh);
	&info("Done parsing the config file");
	print"\n";
}
elsif( $enableIo eq "true"){
	if( scalar(@percUtil) == scalar(@fracAlloc) &&
		scalar(@benchmarks) == 1                &&
		scalar(@cxlLats) == 1                   &&
		scalar(@trafficAllocConfigs) == 1
	){
		&poolTasksWithIo;
	}else{
		&error("Conditions for running with IO have not met!");
	}
}
else {
	&poolTasksWithoutIo;
}
#foreach(@taskPool){
#	print "$_ \n";
#}

&info("TOTAL TASKS: ".scalar(@taskPool));
#foreach(@taskPool){
#	print"$_\n";
#	my $tag =&getrunTag($_, $$);
#	print "\t$tag\n";
#}
&info("================ LAUNCHING THE RUNS IN PARALLEL UPTO MAX $maxProcs processes ================\n\n");

# Start Launching the tasks as parallel runs.
&startMultiprocessing;


#print "\nThe tasks populated are :\n";
#foreach(@tasks){
#	print "$_\n\n";
#}
&info("All the tasks are completed!\n\n");

#print Dumper \%argHash;

$date = scalar localtime();
&info("======= Finished all the experiments ======");print "\n\n";
&info("$date");print("\n\n");
exit;


################## END OF THE MAIN #####################################
# Sub-Routine to prepare and fill the tasks bucket.
sub poolTasksWithoutIo{
	foreach my $latency (@cxlLats) {
		foreach my $benchmark (@benchmarks) {
			foreach my $allocConfig (@trafficAllocConfigs){
				foreach my $percUtil (@percUtil){
					foreach my $fraction (@fracAlloc) {
						my $cmd = "perl $scriptsDir/run_zsim_benchmark.pl";
						$cmd = $cmd . " \-\-binary $binary";
						$cmd = $cmd . " \-\-master-configs $configsDir";
						$cmd = $cmd . " \-\-scripts $scriptsDir";
						$cmd = $cmd . " \-\-benchmark $benchmark";
						$cmd = $cmd . " \-\-llc-warmup $llcWarmupThreshMap{$benchmark}";
						$cmd = $cmd . " \-\-enable-fixed-latency $enableFixedLatency";
						$cmd = $cmd . " \-\-enable-baseline-no-io $enableBaselineNoIo";
						$cmd = $cmd . " \-\-enable-baseline-with-io $enableBaselineWithIo";
						$cmd = $cmd . " \-\-enable-cxl $enableCxl";
						$cmd = $cmd . " \-\-cxl-bw $cxlBw";
						$cmd = $cmd . " \-\-cxl-latency $latency";
						($cmd = $cmd . " \-\-weighted-page-alloc true") if ($allocConfig eq "weighted-page");
						($cmd = $cmd . " \-\-stateless-alloc true") if ($allocConfig eq "stateless");
						$cmd = $cmd . " \-\-perc-utility $percUtil";
						$cmd = $cmd . " \-\-frac-alloc-cxl $fraction";
						$cmd = $cmd . " \-\-enable-io $enableIo";

						# Finally, push the command into the taskPool.
						push(@taskPool, $cmd);

					}
				}
			}
		}
	}
}

# Sub-Routine to prepare and fill the tasks bucket.
sub poolTasksWithIo{
	foreach my $latency (@cxlLats) {
		foreach my $benchmark (@benchmarks) {
			foreach my $allocConfig (@trafficAllocConfigs){
				for(my $idx=0; $idx<scalar(@percUtil); $idx++) {
					foreach my $bufSize (@recvBufSizes) {
						foreach my $injRate (@injRates) {
							foreach my $conRate (@conRates) {
								my $cmd = "perl $scriptsDir/run_zsim_benchmark.pl";
								$cmd = $cmd . " \-\-binary $binary";
								$cmd = $cmd . " \-\-master-configs $configsDir";
								$cmd = $cmd . " \-\-scripts $scriptsDir";
								$cmd = $cmd . " \-\-benchmark $benchmark";
								$cmd = $cmd . " \-\-llc-warmup $llcWarmupThreshMap{$benchmark}";
								$cmd = $cmd . " \-\-enable-fixed-latency $enableFixedLatency";
								$cmd = $cmd . " \-\-enable-baseline-no-io $enableBaselineNoIo";
								$cmd = $cmd . " \-\-enable-baseline-with-io $enableBaselineWithIo";
								$cmd = $cmd . " \-\-enable-cxl $enableCxl";
								$cmd = $cmd . " \-\-cxl-bw $cxlBw";
								$cmd = $cmd . " \-\-cxl-latency $latency";
								($cmd = $cmd . " \-\-weighted-page-alloc true") if ($allocConfig eq "weighted-page");
								($cmd = $cmd . " \-\-stateless-alloc true") if ($allocConfig eq "stateless");
								$cmd = $cmd . " \-\-perc-utility $percUtil[$idx]";
								$cmd = $cmd . " \-\-frac-alloc-cxl $fracAlloc[$idx]";
								$cmd = $cmd . " \-\-enable-io $enableIo";
								$cmd = $cmd . " \-\-recv-buf-size-MB $bufSize";
								$cmd = $cmd . " \-\-injection-rate $injRate";
								$cmd = $cmd . " \-\-consumption-rate $conRate";

								# Finally, push the command into the taskPool.
								push(@taskPool, $cmd);
							}
						}
					}
				}
			}
		}
	}
}


# Validate all the inputs.
# sub-routine to vaidate the input arguments.
sub inputValidation {
	## Check the config file
	chomp($configFile = `readlink -f $configFile`) if(defined($configFile));

	#validate and parse each input option to the script.

	# check max procs
	(&warn("Max Procs not found. Setting to default value of 4")) if(!defined($maxProcs));
	($maxProcs=4) if(!defined($maxProcs));

	# check master configs
	(&error("Please provide a valid master configurations directory path")) if(!defined($configsDir));
	 chomp($configsDir = `readlink -f $configsDir`);
	(&error("Unable to find zsim configs directory inside $configsDir"))if(!(-d "$configsDir/zsim"));

	# check zsim-binary
	(&error("Please provide a valid zsim binary path")) if(!defined($binary));
	chomp($binary = `readlink -f $binary`);
	(&error("Please provide a valid zsim executable")) if(!(-e -B -x $binary));

	# check scripts directory
	(&error("Please provide a valid scripts directory path")) if(!defined($scriptsDir));
	chomp($scriptsDir = `readlink -f $scriptsDir`);
	(&error("Please provide a valid scripts directory")) if(!(-d $scriptsDir));


	# parse the benchmarks and warmup thresholds;
	if(!defined($configFile)) {
		(&error("Please provide a valid benchmark and llc warmup threshold")) if (scalar(@benchmarksAndLLCWarmups) == 0 || scalar(@benchmarksAndLLCWarmups) % 2 != 0);
		for (my $idx = 0; $idx < scalar(@benchmarksAndLLCWarmups) - 1; $idx = $idx + 2) {
			push(@benchmarks, $benchmarksAndLLCWarmups[$idx]);
			$llcWarmupThreshMap{$benchmarksAndLLCWarmups[$idx]} = $benchmarksAndLLCWarmups[$idx + 1];
		}

		# validate the input benchmarks.
		my @tmp;
		foreach my $benchmark (@benchmarks) {
			if (-d "$configsDir/benchmarks/$benchmark") {
				push(@tmp, $benchmark);
			}
			else {
				&warn("\tNot Found. \"$benchmark\" in $configsDir/benchmarks/");
			}
		}
		&info("Total number of valid benchmarks are " . scalar(@tmp) . "\n");
		my $str;
		$str = sprintf("\t%-15s       %-8s", "BENCHMARK", "LLC_WARMUP_THRESHOLD");
		&info("$str");
		$str = sprintf("\t%-15s       %-8s", "---------", "--------------------");
		&info("$str");
		foreach (@tmp) {
			$str = sprintf("\t|-- %-15s \-\t%-4s", $_, $llcWarmupThreshMap{$_});
			&info("$str");
			#&info("\t|-- $_ \- $llcWarmupThreshMap{$_} \(llc_warmup_threshold\)");
		}
		print("\n");


		# check if cxl is enabled
		($enableCxl = "false") if (!defined($enableCxl));
		$enableCxl =~ tr/A-Z/a-z/;

		# check cxl bw
		(&error("Please provide valid CXL bandwidth \(GB\/s\)")) if (!defined($cxlBw));

		#check cxl latencies
		#(&error("Please provide valid CXL per-direction latencies \(ns\)")) if(!defined($cxlLatStr));
		#$cxlLatStr=~s/^\s+//; $cxlLatStr=~s/\s+$//;
		#@cxlLats = split(/[,\s]+/,$cxlLatStr);
		(&error("Please provide atleast one valid latency value")) if (scalar(@cxlLats) == 0);

		# check cxl perc utilities
		#(&error("Please provide valid CXL percentage utilities")) if(!defined($percCxlUtilStr));
		#$percCxlUtilStr=~s/^\s+//; $percCxlUtilStr=~s/\s+$//;
		#@percUtil = split(/[,\s]+/,$percCxlUtilStr);
		(&error("Please provide atleast one valid cxl perc utility value")) if (scalar(@percUtil) == 0);

		# check cxl frac allocations
		#(&error("Please provide valid CXL fractional allocations")) if(!defined($fracCxlAllocStr));
		#$fracCxlAllocStr=~s/^\s+//; $fracCxlAllocStr=~s/\s+$//;
		#@fracAlloc = split(/[,\s]+/,$fracCxlAllocStr);
		(&error("Please provide atleast one valid cxl frac alloc value \[0\.00 \- 1\.00\]")) if (scalar(@fracAlloc) == 0);

		# check allocation configs
		#(&error("Please provide valid traffic allocation configs")) if(!defined($trafficAllocConfigsStr));
		#$trafficAllocConfigsStr=~s/^\s+//; $trafficAllocConfigsStr=~s/\s+$//;
		#@trafficAllocConfigs = split(/[,\s]+/,$trafficAllocConfigsStr);
		(&error("Please provide atleast one valid cxl traffic allocation config \[stateless \| weighted-pages\]")) if (scalar(@trafficAllocConfigs) == 0);

		# check if io is enabled
		($enableIo = "false") if (!defined($enableIo));
		$enableIo =~ tr/A-Z/a-z/;

		# check recv buffer sizes
		#(&error("Please provide valid recv buffer sizes in MB")) if(!defined($recvBufSizeStr));
		#$recvBufSizeStr=~s/^\s+//; $recvBufSizeStr=~s/\s+$//;
		#@recvBufSizes = split(/[,\s]+/,$recvBufSizeStr);
		(&error("Please provide atleast one valid recv buffer size \[1 \| 2 \]")) if (scalar(@recvBufSizes) == 0);

		# check injection rates
		#(&error("Please provide valid IO injection rates")) if(!defined($injRatesStr));
		#$injRatesStr=~s/^\s+//; $injRatesStr=~s/\s+$//;
		#@injRates = split(/[,\s]+/,$injRatesStr);
		(&error("Please provide atleast one valid IO injection rate \[2 \| 10 \| 16\]")) if (scalar(@injRates) == 0);

		# check consumption rates
		#(&error("Please provide valid IO consumption rates")) if(!defined($conRatesStr));
		#$conRatesStr=~s/^\s+//; $conRatesStr=~s/\s+$//;
		#@conRates = split(/[,\s]+/,$conRatesStr);
		(&error("Please provide atleast one valid IO consumption rate \[2 \| 10 \| 16\]")) if (scalar(@conRates) == 0);
	}

	# check if baseline config is enabled.
	($enableBaselineNoIo="false") if(!defined($enableBaselineNoIo));
	$enableBaselineNoIo=~tr/A-Z/a-z/;

	# check if baseline config is enabled.
	($enableBaselineWithIo="false") if(!defined($enableBaselineWithIo));
	$enableBaselineWithIo=~tr/A-Z/a-z/;

	# check fixed latency is enabled
	($enableFixedLatency = "false")if(!defined($enableFixedLatency));
	$enableFixedLatency=~tr/A-Z/a-z/;


	if($enableFixedLatency eq "true" || $enableBaselineNoIo eq "true" || $enableBaselineWithIo eq "true"){
		&warn("Baseline configuration is turned on!");
		$enableCxl = "false";
		$enableIo = "false";
		@cxlLats = ("50");
		@trafficAllocConfigs = ("NILL");
		@percUtil = ("100.0");
		@fracAlloc = ("0.00");

		if($enableFixedLatency eq "true"){
			$enableBaselineNoIo = "false";
			$enableBaselineWithIo = "false";
			&warn("FIXED LATENCY Configuration is enabled!");

		}elsif($enableBaselineNoIo eq "true"){
			$enableBaselineWithIo = "false";
			$enableFixedLatency = "false";
			&warn("Baseline NO IO Configuration is enabled!");

		}elsif($enableBaselineWithIo eq "true"){
			$enableBaselineNoIo = "false";
			$enableFixedLatency = "false";
			&warn("Baseline WITH IO Configuration is enabled!");
		}
	}

	# Disable adding runs pertaining to network if the IO is not enabled
	if($enableIo eq "false"){
		@recvBufSizes = ("2");
		@injRates=("2");
		@conRates=("2");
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
				&info("Remaining tasks to be dispatched: ".scalar(@taskPool));# if($abort_flag);
	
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
			&info("Waiting for 300 sec ...\n");
			sleep(300);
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
	my ($benchmark,$config,$latency,$utility,$frac,$recvbuf,$injRate,$conRate);
	my $tag;

	($benchmark=$1) if($string=~m/\-\-benchmark\s+(\S+)/);
	($config="wtpage") if($string=~m/\-\-(weighted-page-alloc)\s+(true)/);
	($config="stless") if($string=~m/\-\-(stateless-alloc)\s+(true)/);
	($config="baseline-no-io") if($string=~m/\-\-(enable-baseline-no-io)\s+(true)/);
	($config="baseline-with-io") if($string=~m/\-\-(enable-baseline-with-io)\s+(true)/);
	($config="fixedLat") if($string=~m/\-\-(enable-fixed-latency)\s+(true)/);
	($latency= $1 * 2) if($string=~m/\-\-cxl\-latency\s+(\S+)/);
	($utility=$1) if($string=~m/\-\-perc\-utility\s+(\S+)/);
	($frac=$1) if($string=~m/\-\-frac\-alloc\-cxl\s+(\S+)/);

	if($string=~m/\-\-enable\-io\s+true/){
		($recvbuf=$1) if($string=~m/\-\-recv\-buf\-size\-MB\s+(\d)/);
		($injRate=$1) if($string=~m/\-\-injection\-rate\s+(\d+)/);
		($conRate=$1) if($string=~m/\-\-consumption\-rate\s+(\d+)/);

		$tag = "${benchmark}_${config}_L${latency}_U${utility}_F${frac}_RB${recvbuf}_IR${injRate}_CR${conRate}__PID_$childPid";

	}else{
		$tag = "${benchmark}_${config}_L${latency}_U${utility}_F${frac}__PID_$childPid";
	}

	return($tag);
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

sub warn{
	(print("[WARN]: ".shift(@_)."\n") ) if($verbose == 1);
}
sub error{
	print("\n[***ERROR***]: ".shift(@_)."\n\n");
	&printUsage;
}
