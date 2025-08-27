#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use Data::Dumper;
use Getopt::Long;
use POSIX;
use IO::Handle;

##
# Author        : Divya Kiran Kadiyala
# Date          : June 1, 2020
# Last Modified : July 7, 2020.
#  
# Description:
# ~~~~~~~~~~~~
# Perl script to launch a single benchmark and run it with 
# a specific number of threads, retries, input config and sescconfig.
#
# Also parses the results after the run and generats the report file. 
# NOTE:  This version does not abort if there are any aborts in the actual run.
#
#  
# This script accepts the following inputs:
#               -help         =  To display all the input options.
#   [MANDATORY] -sescdir      =  path to the hinted_rtm / sesc.
#   [MANDATORY] -benchdir     =  path to the STAMP benchmarks directory.
#   [MANDATORY] -benchname    =  name of the STAMP benchmark to be simulated. (eg: labyrinth)
#   [MANDATORY] -threads      =  number of threads to be used for simulation. default (1)
#   [MANDATORY] -retries      =  number of retries to be used for STAMP benchmark. default(0)
#   [MANDATORY] -sescconfig   =  hardware configuration for SESC. (eg: l1_32K_64B_16)
#   [MANDATORY] -inputconfig =  Input configurationsto simulate for the benchmark (eg: x10-y10-z3-n50)
#
##

print "\n\n";

my $verbose=1;
my $parent = getppid();
#&info("Parent process PID: $parent");
&info("Process PID: $$");


my $mainDir;
chomp($mainDir = `pwd`);

my $scriptName;
chomp($scriptName = `readlink -f $0`);

my $full_cmd = "$scriptName " . join(' ', @ARGV);
&info("Launching: $full_cmd");

## Variables needed from the top level script for a single run
my ($help, $configsDir, $scriptsDir, $binary, $benchmark, $llcWarmup,
	$enableCXL, $percCxlUtil, $cxlBw, $cxlLatency, $enableBaselineNoIo,
	$enableBaselineWithIo, $enableStatelessAlloc, $enablePageAlloc, $fracToCxl,
	$enableIo, $recvBufSize, $injRate, $conRate, $fixedLatency
);

## Paths to copy the contents for the spec related benchmarks
my %spec_paths = (
	"bwaves"     => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/503.bwaves_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"lbm"        => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/519.lbm_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"fotonik3d"  => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/549.fotonik3d_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"mcf"        => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/505.mcf_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"parest"     => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/510.parest_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"cactusbssn" => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/507.cactuBSSN_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"omnetpp"    => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/520.omnetpp_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"xalancbmk"  => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/523.xalancbmk_r/run/run_base_refrate_spec_ref_single_thread-m64.0000',
	"xz"		 => '/home/mount/spec-benchmarks/spec2017/benchspec/CPU/557.xz_r/run/run_base_refrate_spec_ref_single_thread-m64.0000'
);



# Parse and get the options from commandline
my %argHash = ( "help"=>sub{&printUsage;exit;},
				"binary"=>\$binary,
				"master-configs"=>\$configsDir,
				"scripts"=>\$scriptsDir,
				"benchmark"=>\$benchmark,
				"llc-warmup"=>\$llcWarmup,
				"enable-cxl"=>\$enableCXL,
				"perc-utility"=>\$percCxlUtil,
				"cxl-bw"=>\$cxlBw,
				"cxl-latency"=>\$cxlLatency,
				"stateless-alloc"=>\$enableStatelessAlloc,
				"weighted-page-alloc"=>\$enablePageAlloc,
			    "enable-baseline-no-io"=>\$enableBaselineNoIo,
				"enable-baseline-with-io"=>\$enableBaselineWithIo,
				"frac-alloc-cxl"=>\$fracToCxl,
				"enable-io"=>\$enableIo,
				"recv-buf-size-MB"=>\$recvBufSize,
				"injection-rate"=>\$injRate,
				"consumption-rate"=>\$conRate,
				"enable-fixed-latency"=>\$fixedLatency
              );

GetOptions(\%argHash,'help',
					 'binary=s{1}',
					 'scripts=s{1}',
					 'master-configs=s{1}',
					 'benchmark=s{1}',
					 'llc-warmup=f{1}',
					 'enable-cxl=s{1}',
					 'perc-utility=f',
					 'cxl-bw=i{1}',
					 'cxl-latency=i{1}',
					 'stateless-alloc=s{1}',
					 'weighted-page-alloc=s{1}',
	                 'enable-baseline-no-io=s{1}',
					 'enable-baseline-with-io=s{1}',
					 'frac-alloc-cxl=f',
					 'enable-io=s{1}',
	                 'recv-buf-size-MB=i',
	                 'injection-rate=i',
					 'consumption-rate=i',
					 'enable-fixed-latency=s{1}'
);

#####################  START OF MAIN SCRIPT ######################

# validate user inputs
&inputValidation;
#print Dumper \%argHash;

# create the directory structure and setup the run
&initialize();

# run the benchmark
&runBenchmark();


exit;


#sub runBenchmark {
#	# try to dump a run.sh file just to make sure it helps to re-run individual run later.
#	my $temp_path;
#	my $pass = 0;
#
#	&info("Launching ./run.sh");
#	`bash run.sh`;
#
#	### Code for testing purpose!
#	#for(my $i=0; $i<10; $i++){
#	#	sleep(1);
#	#}
#	#`touch zsim.h5 zsim.out`;
#}

sub runBenchmark {
	# try to dump a run.sh file just to make sure it helps to re-run individual run later.
	my $temp_path;
	my $fail = "false";

	my $test = "false";
	if ($test eq "true") {
		### Code for testing purpose!
		for (my $i = 0; $i < 10; $i++) {
			sleep(1);
		}
		`touch zsim.h5 zsim.out`;
	}
	else {

		# `bash run.sh`;
		my $cmd = "/bin/bash run.sh";

		&info("Launching $cmd");
		$| = 1;

		my $child_pid = open(my $PIPE, "-|", "$cmd 2>&1") ||
			die(&error("Cannot fork a process to run: $!\n"));

		&info("Current PID: $$ Child PID: $child_pid");
		while (my $line = <$PIPE>) {
			chomp $line;

			if ($line =~ m/Pin app terminated abnormally/) {
				$fail = "true";
				&warn("Found: $line\n");
				last;
			}
		}
		sleep(5);
		&info("Killing PID $child_pid\n") if($fail eq "true");
		kill(-9, -$child_pid) if($fail eq "true");
		close($PIPE);
	}
}

#sub runBenchmark {
#	my $fail = "false";
#	my $test = "false";
#
#	$| = 1; # Autoflush for real-time logs
#
#	if ($test eq "true") {
#		# Test mode
#		for (my $i = 0; $i < 10; $i++) { sleep(1); }
#		`touch zsim.h5 zsim.out`;
#		return;
#	}
#
#	&info("Launching /bin/bash run.sh");
#
#	my $child_pid;
#	my $pipe;
#
#	# Create a pipe for capturing output
#	pipe(my $reader, my $writer) or die "Cannot create pipe: $!";
#
#	$child_pid = fork();
#	die "Cannot fork: $!" unless defined $child_pid;
#
#	if ($child_pid == 0) {
#		# CHILD process
#		# Make the child the leader of a new process group
#		POSIX::setsid() or die "Cannot setsid: $!";
#
#		# Redirect STDOUT and STDERR to the pipe
#		close($reader);  ## Child process does not use reader. only parent does!
#		                 ## instead child process writes to the writer which goes
#		                 ## into the pipe
#		open(STDOUT, ">&", $writer) or die "Cannot redirect STDOUT: $!";
#		open(STDERR, ">&", $writer) or die "Cannot redirect STDERR: $!";
#
#		exec("/bin/bash", "run.sh") or die "Cannot exec run.sh: $!";
#	}
#
#	# PARENT process
#	close($writer); # We only read from the pipe. We don't need writer in parent process.
#	$pipe = $reader;
#
#	while (my $line = <$pipe>) {
#		chomp $line;
#		if ($line =~m/Pin app terminated abnormally/) {
#			$fail = "true";
#			&warn("Found: $line");
#			last;
#		}
#		# Uncomment to see all output
#		# print "[run.sh] $line\n";
#	}
#
#	# Close pipe
#	close($pipe);
#
#	if ($fail eq "true") {
#		&info("Killing entire process group for PID $child_pid");
#		# Kill the child process group (child is group leader)
#		kill(-9, -${child_pid});
#		&info("Killed process group $child_pid");
#		sleep(5);
#	}
#	else {
#		# Wait for child to finish normally
#		waitpid($child_pid, 0);
#	}
#}


sub initialize{
	# step-1 create the directory structure and move into it.
	my $path = "$mainDir/$benchmark";
	($path = "$path/stateless-alloc") if($enableStatelessAlloc eq "true");
	($path = "$path/weighted-page-alloc") if($enablePageAlloc eq "true");
	($path = "$path/fixed-latency") if($fixedLatency eq "true");
	($path = "$path/baseline-no-io") if($enableBaselineNoIo eq "true" && $fixedLatency eq "false");
	($path = "$path/baseline-with-io") if($enableBaselineWithIo eq "true" && $fixedLatency eq "false");

	if($enableBaselineNoIo eq "false" && $enableBaselineWithIo eq "false" && $fixedLatency eq "false") {
		$path = "$path/CXL-RT-" . ($cxlLatency * 2) . "ns";
		$path = "$path/cxl_utility_${percCxlUtil}"; # append the CXL perc utility

		if ($enableIo eq "false") { # no-io
			$path = "$path/frac-cxl-$fracToCxl";
		}
		else {
			#with-io
			my $recvBufInMB = sprintf("%d", ($recvBufSize / (1024 * 1024)));
			$path = "$path/recv_buf_${recvBufInMB}MB/frac_cxl_${fracToCxl}_inj_${injRate}_con_${conRate}";
		}
	}

	# Create the directory and move inside it.
	`mkdir -p $path` if(!(-d $path));
	chdir "$path";

	# copy the necessary config files from master config.
	if($fixedLatency eq "true") {
		(&error("Unable to find zsim fixed-latency master configuration file")) if (!(-e -f -r "$configsDir/zsim/master-zsim_FIXED_LATENCY.cfg"));
		`cp $configsDir/zsim/master-zsim_FIXED_LATENCY.cfg zsim.cfg`;

		# copy the benchmark related generate_config.pl
		(&error("Unable to find the benchmark related procs file")) if(!(-e -f -r "$configsDir/benchmarks/$benchmark/no-io.procs.ext"));
		`cp $configsDir/benchmarks/$benchmark/no-io.procs.ext procs.ext`;
		`cat procs.ext >> zsim.cfg`

	}
	elsif($enableBaselineNoIo eq "true"){
		(&error("Unable to find zsim master baseline configuration file")) if (!(-e -f -r "$configsDir/zsim/master-zsim_baseline_no-io.cfg"));
		`cp $configsDir/zsim/master-zsim_baseline_no-io.cfg zsim.cfg`;

		# copy the benchmark related generate_config.pl
		(&error("Unable to find the benchmark related procs file")) if(!(-e -f -r "$configsDir/benchmarks/$benchmark/no-io.procs.ext"));
		`cp $configsDir/benchmarks/$benchmark/no-io.procs.ext procs.ext`;
		`cat procs.ext >> zsim.cfg`

	}
	elsif($enableBaselineWithIo eq "true"){
		(&error("Unable to find zsim master baseline configuration file")) if (!(-e -f -r "$configsDir/zsim/master-zsim_baseline_with-io.cfg"));
		`cp $configsDir/zsim/master-zsim_baseline_with-io.cfg zsim.cfg`;

		# copy the benchmark related generate_config.pl
		(&error("Unable to find the benchmark related procs file")) if(!(-e -f -r "$configsDir/benchmarks/$benchmark/with-io.procs.ext"));
		`cp $configsDir/benchmarks/$benchmark/with-io.procs.ext procs.ext`;
		`cat procs.ext >> zsim.cfg`

	}
	elsif(($enableBaselineWithIo eq "false") && ($enableIo eq "true")){
		(&error("Unable to find zsim master io configuration file")) if (!(-e -f -r "$configsDir/zsim/master-zsim_with-io.cfg"));
		`cp $configsDir/zsim/master-zsim_with-io.cfg zsim.cfg`;

		# copy the benchmark related generate_config.pl
		(&error("Unable to find the benchmark related procs file")) if(!(-e -f -r "$configsDir/benchmarks/$benchmark/with-io.procs.ext"));
		`cp $configsDir/benchmarks/$benchmark/with-io.procs.ext procs.ext`;
		`cat procs.ext >> zsim.cfg`

	}
	else{
		(&error("Unable to find zsim master regular configuration file")) if (!(-e -f -r "$configsDir/zsim/master-zsim_no-io.cfg"));
		`cp $configsDir/zsim/master-zsim_no-io.cfg zsim.cfg`;

		# copy the benchmark related generate_config.pl
		(&error("Unable to find the benchmark related procs file")) if(!(-e -f -r "$configsDir/benchmarks/$benchmark/no-io.procs.ext"));
		`cp $configsDir/benchmarks/$benchmark/no-io.procs.ext procs.ext`;
		`cat procs.ext >> zsim.cfg`
	}

	# copy the cleanup.sh file as well
	`cp $configsDir/zsim/cleanup.sh .`;

	# copy the run.sh file as well
	`cp $configsDir/zsim/run.sh .`;


	# Set the parameters in the zsim config file.
	my @cmds;
	push(@cmds, "sed -i \'s\/ENABLE_FIXED_LATENCY\/$fixedLatency\/g\' zsim.cfg"); # perc-utility
	push(@cmds, "sed -i \'s\/PERC_CXL_UTILITY\/$percCxlUtil\/g\' zsim.cfg"); # perc-utility
	push(@cmds, "sed -i \'s\/ENABLE_CXL\/$enableCXL\/g\' zsim.cfg"); # enable-cxl
	push(@cmds, "sed -i \'s\/CXL_BW_IN_GBPS\/$cxlBw\/g\' zsim.cfg"); #cxl-bw
	push(@cmds, "sed -i \'s\/CXL_LATENCY_PER_DIRECTION\/$cxlLatency\/g\' zsim.cfg"); #cxl-latency
	push(@cmds, "sed -i \'s\/ENABLE_STATELESS_ALLOC\/$enableStatelessAlloc\/g\' zsim.cfg"); #stateless-alloc
	push(@cmds, "sed -i \'s\/ENABLE_WEIGHTED_PAGE_ALLOC\/$enablePageAlloc\/g\' zsim.cfg"); #weighted-page-alloc
	push(@cmds, "sed -i \'s\/FRAC_CXL_ALLOC\/$fracToCxl\/g\' zsim.cfg"); #perc-alloc-cxl
	push(@cmds, "sed -i \'s\/LLC_WARMUP_THRESHOLD\/$llcWarmup\/g\' zsim.cfg"); #llc-warmup
	push(@cmds, "sed -i \'s\/ENABLE_IO\/$enableIo\/g\' zsim.cfg"); #enable-io
	push(@cmds, "sed -i \'s\/RECV_BUF_POOL_SIZE\/$recvBufSize\/g\' zsim.cfg"); #recv-buf-size
	push(@cmds, "sed -i \'s\/INJECTION_RATE\/$injRate\/g\' zsim.cfg"); #injection-rate
	push(@cmds, "sed -i \'s\/CONSUMPTION_RATE\/$conRate\/g\' zsim.cfg"); #consumption-rate

	# update the run script as well.
	push(@cmds, "sed -i \'s\|ZSIM_BINARY_PATH\|$binary\|g\' run.sh");
	push(@cmds, "sed -i \'s\|SCRIPTS_DIR_PATH\|$scriptsDir\|g\' run.sh");

	# run the sed commands to update the files
	foreach (@cmds){
		`$_`;
	}

	## Special setup for the spec 2017 workloads.
	if(exists($spec_paths{$benchmark})){
		my $path = $spec_paths{$benchmark};
		system("ln -sf $path/* .");
		&info("Created softlinks for $benchmark from $path ..");
	}


	## Change the file permissions.
	`chmod -R 777 $path`;
}

sub inputValidation{

	&info("Validating the input arguments provided...");

	# 1. check if a benchmark name and llcwarmup is provided;
	&error("Provide a valid benchmark name") if(!defined($benchmark));
	$benchmark=~tr/A-Z/a-z/;
	&error("Provide a valid llc warmup threshold value for the benchmark $benchmark") if(!defined($llcWarmup));

	# 2. check zsim binary, master-configs, scripts-dir

	&error("ZSim binary not provided") if(!defined($binary));
	chomp($binary = `readlink -f $binary`);
	if( !(-e -B -x $binary)){
		&error("Please provide a valid path to zsim binary. $!");
	}

	&error("Path to scripts directory not provided") if(!defined($scriptsDir));
	chomp($scriptsDir = `readlink -f $scriptsDir`);
	if( !(-e -d $scriptsDir)){
		&error("Please provide a valid path to scripts directory. $!");
	}

	&error("Path to master configurations directory not provided") if(!defined($configsDir));
	chomp($configsDir = `readlink -f $configsDir`);
	&error("Please provide a valid path to master configurations directory. $!") if( !(-e -d $configsDir));


	# check if the zsim configs folder exists
	&error("Please provide a valid path to master zsim configurations directory. $!") if( !(-e -d "$configsDir/zsim"));

	# check if the benchmark configs folder exists
	&error("Please provide a valid path to master $benchmark configurations directory. $!") if( !(-e -d "$configsDir/benchmarks/$benchmark"));


	# 3. validate CXL related options
	($enableCXL="false") if(!defined($enableCXL));
	$enableCXL=~tr/A-Z/a-z/;

	($cxlBw=64) if(!defined($cxlBw));
	($cxlLatency=50) if(!defined($cxlLatency));
	($percCxlUtil=0) if(!defined($percCxlUtil));
	$percCxlUtil = sprintf("%0.1f",$percCxlUtil);

	# ==================== #
	($enableStatelessAlloc="false") if(!defined($enableStatelessAlloc));
	$enableStatelessAlloc=~tr/A-Z/a-z/;

	($enablePageAlloc="false") if(!defined($enablePageAlloc));
	$enablePageAlloc=~tr/A-Z/a-z/;

	($fracToCxl=0.00) if(!defined($fracToCxl));
	$fracToCxl = sprintf("%0.2f",$fracToCxl);

	# ==================== #
	($enableIo="false") if(!defined($enableIo));
	$enableIo=~tr/A-Z/a-z/;

	($recvBufSize=2) if(!defined($recvBufSize));
	$recvBufSize = sprintf("%d",($recvBufSize*1024*1024));
	($injRate=2) if(!defined($injRate));
	($conRate=2) if(!defined($conRate));

	# 4. Miscellaneous
	($fixedLatency="false") if(!(defined($fixedLatency)));
	$fixedLatency=~tr/A-Z/a-z/;

	# Can't have both stateless allocation and randompage togther.
	if(($enableStatelessAlloc eq "true") && ($enablePageAlloc eq "true")) {
		&error("Cannot have both stateless allocation and weighted page allocation enabled at same time!");
	}

	# if baseline-no-io is enabled,
	($enableBaselineNoIo="false") if(!defined($enableBaselineNoIo));
	$enableBaselineNoIo=~tr/A-Z/a-z/;

	# if baseline-with-io is enabled.
	($enableBaselineNoIo="false") if(!defined($enableBaselineNoIo));
	$enableBaselineNoIo=~tr/A-Z/a-z/;

	if($enableBaselineNoIo eq "true"){
		&warn("Baseline NO IO configuration is turned on. Disabling CXL, io, and traffic allocations");
		$enableBaselineWithIo = "false";
		$enableCXL = "false";
		$enableStatelessAlloc = "false";
		$enablePageAlloc = "false";
		$fracToCxl = "0.00";
		$enableIo = "false";
	}
	if($enableBaselineWithIo eq "true"){
		&warn("Baseline WITH IO configuration is turned on. Disabling CXL and traffic allocations. Enabling IO");
		$enableCXL = "false";
		$enableStatelessAlloc = "false";
		$enablePageAlloc = "false";
		$fracToCxl = "0.00";

		$enableIo = "true";
	}

	if($fixedLatency eq "true"){
		&warn("FIXED LATENCY configuration is turned on. Disabling CXL, io, and traffic allocations");
		$enableCXL = "false";
		$enableStatelessAlloc = "false";
		$enablePageAlloc = "false";
		$fracToCxl = "0.00";
		$enableIo = "false";
	}

}
sub monitor{
	(print("[MONITORING]: ".shift(@_)."\n") ) if($verbose == 1);
}

sub info{
	(print("[INFO]: ".shift(@_)."\n") ) if($verbose == 1);
}
sub warn{
	(print("[WARN]: ".shift(@_)."\n") ) if($verbose == 1);
}

sub error{
	print("\n[***ERROR***]: ".shift(@_)."\n\n");
	&printUsage;
	exit;
}

sub printUsage{

	print"\n\t
    Usage:
            $0 -sescdir\=<path> \\
               -benchdir\=<path> \\
               -benchname\=<string> \\
               -retries\=<num> \\
               -threads\=<num> \\
               -inputconfig\=<string> \\
               -sescconfig\=<string> \\
               -clangOpt\=<num>

            [-help        ]    Display help and usage of this script
            [-sescdir     ]    full path to the hinted_rtm SESC directory.
            [-benchdir    ]    full path to the STAMP benchmarks directory.
            [-benchname   ]    STAMP bechmark name in lowercase letters.
            [-retries     ]    retries threshold for htm-pthspin-lin. default(0)
            [-threads     ]    threads for sesc simulation. [1|2|4|8|16] (default=1)
            [-inputconfig ]    Input configuration tag for the benchmark provided.
            [-sescconfig  ]    hardware configuration for sesc simulator.
            [-tmCAMBuffer ]    TM-CAM Buffer size. (For IBM Power8 style implementation)
            [-compiler    ]    Compiler used to compile STAMP binaries.
            [-compilerOpt ]    Optimization level used by compiler to generate binaries.
	\n";

}
=cut

my $compile = 0;
my $verbose =1;
my $parent     = getppid();
&info("Parent process PID: $parent");
chomp(my $main_dir = `pwd`);


my $abort=0;
my $resultsdir=0;
my $local_benchdir;


my %benchmarks=( 'bayes'=>'00',
                 'genome'=>'01',
                 'intruder'=>'02',
                 'kmeans'=>'03',
                 'kmeans+'=>'04',
                 'labyrinth'=>'05',
                 'ssca2'=>'06',
                 'vacation'=>'07',
                 'vacation+'=>'08',
                 'yada'=>'09',
				 'tpcc-no'=>'10',
				 'tpcc-p'=>'11',
				 'leetm'=>'12' 
				);



#####################  START OF MAIN SCRIPT ######################

# validate user inputs
&inputValidation; 

# initialize the run.
&initialize($benchname,$threads,$inputconfig,$hwconfig);

# *** we are now in the level sescconfig/benchname/threads/inputconfig/ ****
# Run the benchmark with monitoring.
&runBenchmark;
# parse the results and generate the plots.
&genReport;

# create a done flag.
#chdir("..");
`touch $parent\.done`;

exit;
#######################  END OF THE MAIN ############################




######################  SUB ROUTINES ###############################


sub genReport{
	&info("Generating the results ...");
	
	if( (!$abort) && defined($resultsdir) ){
	#if(defined($resultsdir) && $resultsdir!=0){
		#&info("Executing command: $scriptsdir\/parse.pl $resultsdir\/output.txt\*");	
		#system("$scriptsdir\/parse.pl $resultsdir\/output.txt\*");
		&info("Executing command: $scriptsdir\/parse.pl $resultsdir\/sesc_output\*");	
		system("$scriptsdir\/parse.pl $resultsdir\/sesc_output\*");
	}else{
		chomp(my $outputLog= `find \.\/\* \-iname output\.txt \-exec readlink \-f \{\} \\\;`);
		system("$scriptsdir\/parse.pl $outputLog");
	}	
}

sub runBenchmark{
	my $thread_id  = log($threads)/log(2);
	my $bench_id   = $benchmarks{$benchname};
	my $tag = "1"."$bench_id"."$thread_id";
	my $cmd = "/bin/bash local-smp-stamp-sim.sh $tag";
	my $temp_path;

	my $pass = 0;

	&info("Executing $cmd");
	$|=1;
	
	my $child_pid = open(my $PIPE, "-|", "$cmd 2>&1") || 
			die "\n[***ERROR***]Cannot fork a process to run: $!\n\n";

	&info("Current PID: $$ Child PID: $child_pid");

	while(my $line = <$PIPE>){
		chomp $line;
		#print "FROM PERL: $line\n";
		&monitor("$line");

		if($line=~m/(\/tmp\/tmp\..*)\s.*/){
			$temp_path = $1;
			&info("Temp area run path is $temp_path");
		}
		if($line=~m/Copied to (\S+)/){
			$resultsdir=$1;
			&info("Generated the results in $resultsdir");
		}

		# Monitor for the verification success.
		if($line=~m/Functional Verification \- PASSED\./){
			$pass=1;
			`touch $inputconfig\.pass`;
			 sleep(2);				
		}

		# Monitor for the verification failed.
		if($line=~m/Functional Verification \- FAILED\./){
			$pass=0;
			`touch $inputconfig\.fail`;
			 sleep(2);			
		}

		# Monitor for the ERRORS.
		if($line=~m/ERROR\:/){
			$pass=0;
			`touch $inputconfig\.error`;
			 sleep(2);			
		}

	}
	(`touch $inputconfig\.fail`) if(!$pass);
	sleep(5);
	kill(9,$child_pid);	
	close($PIPE);
}	


# Sub-routine to initalize the requried directories and files for simulation.
sub initialize {
	my $benchname = shift(@_);
	my $threads  = shift(@_);
	my $inputconfig = shift(@_);
	my $hwconfig	 = shift(@_); 	


	# create a directory with benchmark and threads.
	(&info("Creating directory \"$hwconfig\/retries_$retries\"")) if(! -d "$hwconfig\/retries\_$retries");
	(`mkdir -p $hwconfig\/retries\_$retries`) if(! -d "$hwconfig\/retries\_$retries");

	# Move inside the retries directory.
	chdir "$hwconfig\/retries\_$retries";
	&info("Moved inside the directory \"$hwconfig\/retries\_$retries\/\""); 
	
	# Compile the STAMP binary.
	if($compile){
		&compile_stamp_binary
	}else{
		&copy_stamp_binary
	}

	(&info("Creating directory \"$benchname\/threads\_$threads\"")) if(! -d "$benchname\/threads\_$threads");
	(`mkdir -p $benchname\/threads\_$threads`) if(! -d "$benchname\/threads\_$threads"); 

	# Go inside the directory.
	chdir "$benchname\/threads\_$threads";
	&info("Moved inside the directory \"$benchname\/threads\_$threads\/\"");

	# Modify the setup_sesc, stamp_sesc local_simualation_file
	&modify_setup_files($benchname,$inputconfig);
	
	# we are now in the level hwconfig/retries/benchname/threads/
	
}


# sub-routine to vaidate the input arguments.
sub inputValidation{

	&info("Validating the input arguments provided...");
	# 1. check if the sescdir and benchdir exists.
	if(!(-d $sescdir)){
		die("\n[***ERROR***] Cannot access the sescdir: $sescdir .Please provide a valid sescdir path\n\n");
	}else{
		chomp($sescdir = `readlink -f $sescdir`);
		&info("path for SESC directory: $sescdir");
	}
	
	if(!(-d $benchdir)){
		die("\n[***ERROR***] Cannot access the benchdir: $benchdir .Please provide a valid benchdir path\n\n");
	}else{
		chomp($benchdir = `readlink -f $benchdir`);
		&info("path for STAMP directory: $benchdir");
	}

	if(!(-d $scriptsdir)){	
		die("\n[***ERROR***] Cannot access the scriptsdir: $scriptsdir .Please provide a valid scriptsdir path\n\n");
	}else{
		chomp($scriptsdir = `readlink -f $scriptsdir`);
		&info("path for scripts directory: $scriptsdir");
	}


	# 2. convert the bench name into lowercase letters;
	$benchname=~tr/A-Z/a-z/;
	&info("Launching the run for benchmark: $benchname");
	
	# 3. check the number of threads.
	if(defined($threads) && ($threads<=16)){
		my $th = log($threads)/log(2);
		die("\n[***ERROR***] Incorrect number of threads supplied.")if($th!~m/^\d+$/);
	}else{
	   &info("using default number of threads 1");
	   $threads=1;
	}

	# Check the number of retries for the stamp benchmarks.
	if(!defined($retries) || ($retries<0)){
	   &info("using default number of retries 0");
	   $retries=0;
	}
	# 4. verify if the hwconfig is defined and exists in the confs/ directory
	if(!defined($hwconfig)){
		die(&printUsage);
	}elsif( !defined($hwconfig) || ($hwconfig=~m/\s+/) ||
	        ($hwconfig!~m/l1\_(\d+)K\_(\d+)B\_(\d+)/)  || !(-e -f -r "$sescdir/confs/smp16\-$hwconfig\.conf")
	      ){
			print("\n[***ERROR***] Couldn't find the hardware configuration file: $sescdir\/confs\/smp16\-$hwconfig\.conf . Please check and re-try! \n");
			&printUsage;
		    exit;	
	}else{
		&info("Provided SESC hardware configuration: $hwconfig");
	}
	
	# 5. verify if all the master configuration files exist
	if( !(-e -f -r "$sescdir/scripts/master\_setup\_sesc\.sh") ||
	    !(-e -f -r "$sescdir/scripts/master\_setup\_stamp\.sh") ||
	    !(-e -f -r "$sescdir/scripts/master\_local\-smp\-stamp\-sim\.sh")
	   ){
		die("\n[***ERROR***] Couldn't find one or more master configuration files in: $sescdir\/scripts\/ Please check and re-try! \n");
	}

	# 6. check if compiler is defined or not.
	if(defined($compiler)){
		#if($compiler=~m/(gcc|clang)/i){
		#if($compiler=~m/(?:clang|gcc)(?:_annotated|_unannotated)?/i){
		if($compiler=~m/(^gcc$|^clang$|^gcc_\w+|^clang_\w+|^gcc_(?:unannotated$|annotated$)|^clang_(?:unannotated$|annotated$)|^clang_(?:unannotated_version\d+$|annotated_version\d+$))/i){
            $compiler=$1;
			$compiler=~tr/A-Z/a-z/;
			# If a valid compiler is defined check for the compiler optimizations
			if(defined($compiler_opt)){
				if($compiler_opt=~m/\d+/){
					&info("Using the binaries compiled by $compiler using Compiler-optimization O$compiler_opt");
					$compile=0;
				}else{
					&error("Please enter a valid compiler optimization for compiler $compiler");
				}
			}else{
				# If there is no valid compiler optimization, use the default GCC binaries
				# with default optimizations.
				$compile=1;
				&info("Cannot find a valid compiler optimization. \n");
				&info("Using the binaries compiled by GCC using default optimization\n");
			}
		}else{
			&error("Please provide a valid compiler name. Options (gcc_\<\>|clang_\<\>|gcc_unannotated|clang_unannotated|clang_annotated|gcc_annotated)\n");
		}
	}else{
		# If user didn't specify any compiler type then use default gcc with default optimization.
		$compile = 1;
		&info("Using the binaries compiled by GCC using default optimization\n");
	}

	# 7. Check the TM CAM Buffer size.
	if(defined($tmCAMBufferSize)){
		(&error("Please provide a valid TM-CAM Buffer size\n")) if($tmCAMBufferSize!~m/\d+/);
	} 

	# 8. Check if TM dynamic classification is enabled or not
	if(!defined($tmDynClassCoarse)){
		$tmDynClassCoarse=0;
	}

	
	# 9. Check if TM dynamic selective Aborts is enabled or not
	if(!defined($tmDynClassFinegrain)){
		$tmDynClassFinegrain=0;
	}else{
		$tmDynClassCoarse=1;
	}

	#10. Check if TM Static classification is enabled or not
	if(!defined($tmStaticClass)){
		$tmStaticClass=0;
	}else{
		$tmStaticClass=1;
	}

	#11. Check if victim TLB cost in cycles is provided or not.
	if(defined($victimTLBCost)){
		(&error("Please provide a valid TLB shoot down cost for victim core in cycles\n")) if($victimTLBCost!~m/\d+/);
	}else{
		$victimTLBCost = 0;
	}

	#12. Check if inititator TLB cost in cycles is provided or not.
	if(defined($initiatorTLBCost)){
		(&error("Please provide a valid TLB shoot down cost for initiator core in cycles\n")) if($initiatorTLBCost!~m/\d+/);
	}else{
		$initiatorTLBCost = 0;
	}

	#13. Check if the bloom-Filter extension is enabled or not.
	if(!defined($bloomEnable)){
		$bloomEnable=0;
	}

	#14. Check if the infinite capacity is enabled or not.
	if(!defined($infCapEnable)){
		$infCapEnable=0;
	}



}


sub modify_setup_files{
	my $benchname = shift(@_);
	my $inputconfig= shift(@_);
	

	if( $benchname eq "labyrinth"   ){&setup_labyrinth($inputconfig);}
	elsif( $benchname eq "genome"   ){&setup_genome($inputconfig);}
	elsif( $benchname eq "intruder" ){&setup_intruder($inputconfig);}
	elsif( $benchname eq "ssca2"    ){&setup_ssca2($inputconfig);}
	elsif( $benchname eq "kmeans"   ){&setup_kmeans($inputconfig);}
	elsif( $benchname eq 'kmeans+'  ){&setup_kmeans($inputconfig);}
	elsif( $benchname eq "vacation" ){&setup_vacation($inputconfig);}
	elsif( $benchname eq 'vacation+'){&setup_vacation($inputconfig);}
	elsif( $benchname eq "bayes"    ){&setup_bayes($inputconfig);}
	elsif( $benchname eq "yada"     ){&setup_yada($inputconfig);}
	elsif( $benchname eq "tpcc-no"  ){&setup_tpcc_no($inputconfig);}
	elsif( $benchname eq "tpcc-p"   ){&setup_tpcc_p($inputconfig);}
	elsif( $benchname eq "leetm"    ){&setup_leetm($inputconfig);}	
	else {print "provide a benchmark name\n";}

}


sub copy_stamp_binary{
	# sub-routine to just copy the appropriate stamp binaries based on the user options. 
	my $pwd;
	if(! (-x "htm\-pthspin\-lin\/$benchname\/$benchname") ){
		&info("Couldn't find the compiled application binary for $benchname in the path \.\/htm\-pthspin\-lin\/$benchname\/");
		
		# Check if the trunk/lib exists. Else link it 
		# from the original stamp directory.
		if(-d "$benchdir\/trunk\/lib"){
			if(!(-d "trunk")){
				&info("Creating the directory \"trunk\"");
				(`mkdir trunk`) if(! -d "trunk");		
				`ln -s $benchdir\/trunk\/lib trunk\/`; 

				chomp($pwd=`pwd`);
				&info("Copied the $benchdir\/trunk\/lib to ${pwd}/trunk/lib");
			}else{
				&info("Found the directory \"\.\/trunk/lib\"");
			}
		}else{
			&error("Cannot find the lib directory in the path $benchdir\/trunk\/lib"); 
			exit;
		}
		# Link the common and benchmark source directories from original stamp.
		if(-d "$benchdir\/trunk\/common"){
			if(!-d "trunk\/common"){
				`ln -s $benchdir\/trunk\/common trunk\/`;

            	chomp($pwd=`pwd`);
				&info("Copied the $benchdir\/trunk\/common to ${pwd}/trunk/common");
			}else{
				&info("Found the directory \"\.\/trunk/common\"");
			}
		}else{ 
			&error("Cannot find the common directory in the path $benchdir\/trunk\/common"); 
			exit;
		}		

		# Here link the source files.
		if(-d "$benchdir\/trunk\/$benchname"){			
			if(!-d "trunk\/$benchname"){
				`ln -s $benchdir\/trunk\/$benchname trunk\/`;

            	chomp($pwd=`pwd`);
				&info("Copied the $benchdir\/trunk\/$benchname to ${pwd}/trunk/$benchname");
			}else{
				&info("Found the directory \"\.\/trunk/$benchname\"");
			}
		}else{ &error("Cannot find the $benchname source directory in the path $benchdir\/trunk\/$benchname"); exit;}

		
		# Copy the appropriate binaries.
		&info("Found user input for $compiler binaries with optimization level O${compiler_opt}");	
	
		if(-x "$benchdir\/htm\-pthspin\-lin\_${compiler}_O${compiler_opt}\/retries_${retries}\/$benchname\/$benchname"){
			&info("Copying the binaries for benchmark $benchname compiled by $compiler with optimization O${compiler_opt}");
			`mkdir -p htm\-pthspin\-lin\/$benchname`;	
			`cp -rf $benchdir\/htm\-pthspin\-lin\_${compiler}_O${compiler_opt}\/retries_${retries}\/$benchname htm-pthspin-lin\/`;
			&info("Copied $benchdir\/htm\-pthspin\-lin\_${compiler}_O${compiler_opt}\/retries_${retries}\/$benchname to htm-pthspin-lin\/");
		}else{
			&error("Cannot find the appropriate compiled binary for $benchname with retries_${retries} and optimization O${compiler_opt} in the path $benchdir\/htm\-pthspin\-lin\_${compiler}_O${compiler_opt}\/retries_${retries}\/$benchname \n\n");
		}

		# Verify if the binary is successfully copied or not.
		# If copied successfully, the binary is found in the htm-pthspin-lin 
		# folder parallel to the trunk.
		if(-x "htm\-pthspin\-lin\/$benchname\/$benchname"){
		    chomp($local_benchdir=`pwd`);
			&info("Found STAMP binary for $benchname with retries $retries");
		}else{
			&error("Unable to locate stamp binary for ${benchname}! Exiting..");
			exit;
		}
	
	}else{
		# Already there is a compiled binary with this retries.
		chomp($local_benchdir=`pwd`);
		&info("Found a compiled binary for $benchname with retries $retries in the path \.\/htm\-pthspin\-lin\/$benchname\/$benchname");
	}
}

sub compile_stamp_binary{
	my $pwd;
	if(! (-x "htm\-pthspin\-lin\/$benchname\/$benchname") ){
		&info("Couldn't find the compiled application binary for $benchname in the path \.\/htm\-pthspin\-lin\/$benchname\/");
		&info("Initiating the benchmark compilation process using default GCC compiler..");
		
		# Check if the trunk/lib exists. Else copy it 
		# from the original stamp directory.
		if(-d "$benchdir\/trunk\/lib"){
			if(!(-d "trunk")){
				&info("Creating the directory \"trunk\"");
				(`mkdir trunk`) if(! -d "trunk");		
				`cp -r $benchdir\/trunk\/lib trunk\/`; 
				
				chomp($pwd=`pwd`);
				&info("Copied the $benchdir\/trunk\/lib to ${pwd}/trunk/lib");
			}else{
				&info("Found the directory \"\.\/trunk/lib\"");
			}
		}else{
			&error("Cannot find the lib directory in the path $benchdir\/trunk\/lib"); 
			exit;
		}
		# Copy the common and benchmark source directories from original stamp.
		if(-d "$benchdir\/trunk\/common"){
			if(!-d "trunk\/common"){
				`cp -r $benchdir\/trunk\/common trunk\/`;

            	chomp($pwd=`pwd`);
				&info("Copied the $benchdir\/trunk\/common to ${pwd}/trunk/common");
			}else{
				&info("Found the directory \"\.\/trunk/common\"");
			}
		}else{ 
			&error("Cannot find the common directory in the path $benchdir\/trunk\/common"); 
			exit;
		}	

		# Enter the local lib directory and change the TMLIB_ABORT_THRESHOLD.
		chdir("trunk\/lib");
		&info("Moved inside the directory \"\.\/trunk\/lib\"");
		
		if(-e -w -f "tmlib\-htm\-pthspin\-lin\.c"){
			# Modify the TMLIB_ABORT_THRESHOLD in the tmlib-htm-pthspin-lin.c file.
			my $cmd = '\'s#(.*\#define TMLIB_ABORT_THRESHOLD)\s+.*#\1 \('.$retries.'\)#gi\'';
			`sed -i -r $cmd tmlib\-htm\-pthspin-lin\.c`;
			&info("Set the TMLIB_ABORT_THRESHOLD to $retries in tmlib-htm-pthspin-lin\.c");
		}else{
			&error("Cannot find the tmlib\-htm\-pthspin\-lin\.c to edit! Exiting...");
			exit;
		}
		chdir('..');	
        chomp($pwd=`pwd`);
		&info("Moved back one level into the path $pwd");			
		
		# *** Currently we are inside level 'sescconfig/retries/trunk/' ***

		# Here you must copy the benchmark source.
		# If you have reached here, then you obviously did not had a compiled binary
		# for this benchmark under the htm-pthspin-lin directory.
		# So you need to copy the benchmark source and compile the binary.
		if(-d "$benchdir\/trunk\/$benchname"){
			`cp -r $benchdir\/trunk\/$benchname \.`;
		}else{ &error("Cannot find the $benchname source directory in the path $benchdir\/trunk\/$benchname"); exit;}
		&info("Copied the $benchdir\/trunk\/$benchname to ${pwd}\/$benchname");
		
		# Move inside the benchmark source directory.
        chdir("$benchname");
        chomp($pwd=`pwd`);
		&info("Moved inside the directory $pwd");			
		
		# Launch the build command to compile the benchmark.
		&info("Found the required source files to compile the benchmark $benchname");			
		
		my $cmd = 'make TMBUILD=htm-pthspin-lin';
		&info("Launching the command \"$cmd\" to compile the benchmark $benchname");			
		
		$|=1;

		my $pid = open(my $PIPE, "-|", "$cmd 2>&1") || die "\n[***ERROR***]Cannot fork a process to run: $!\n\n";
		while(my $line = <$PIPE>){
			chomp $line;
			&monitor("$line");
		}
		sleep(1);
		kill(9,$pid);	
		close($PIPE);
		
		# Move back to levels up to the sescconfig/retries/
		chdir('../..');
        chomp($pwd=`pwd`);
		&info("Moved two levels up!. Currently in the path $pwd");			

		# Verify if the binary is successfully compiled or not.
		# If compiled successfully, the binary is found in the htm-pthspin-lin 
		# folder parallel to the trunk.
		if(-x "htm\-pthspin\-lin\/$benchname\/$benchname"){
		    chomp($local_benchdir=`pwd`);
			&info("Successfully compiled the stamp binary for $benchname with retries $retries");
		}else{
			&error("Failed to compile the stamp binary for ${benchname}! Exiting..");
			exit;
		}
	
	}else{
		# Already there is a compiled binary with this retries.
		chomp($local_benchdir=`pwd`);
		&info("Found a compiled binary for $benchname with retries $retries in the path \.\/htm\-pthspin\-lin\/$benchname\/$benchname");
	}	

}

sub copy_shell_scripts{
	my $pwd;
	# we are now in the level benchname/retries/threads/inputconfig/
	
	# copy the setup_sesc.sh and setup_stamp.sh from its corresponding master copies.
	`cp ${sescdir}/scripts/master_setup_sesc.sh setup_sesc.sh`;
    &info("Copied \"setup_sesc.sh\" file from master copy");
    
	`cp ${sescdir}/scripts/master_setup_stamp.sh setup_stamp.sh`;
    &info("Copied the \"setup_stamp.sh\" file from master copy");

	# copy the smp run file
	`cp ${sescdir}/scripts/master_local-smp-stamp-sim.sh local-smp-stamp-sim.sh`;
    &info("Copied the \"local-smp-stamp-sim.sh\" file from master copy");

	# Modify the setup_sesc file with the supplied hardware configuration.
	&info("Modifying the local copy of \'setup_sesc.sh\' with the sesc hardware configuration \'smp16-${hwconfig}.conf\'");

	my $cmd;
	$cmd = '\'s/(.*L1CONF\=\")(CONF)(".*)/\1'.$hwconfig.'\3/gi\'';
	`sed -i -r $cmd setup_sesc.sh`;

	# Copy the required SESC hardware configuration file.
	die("[**ERROR**] Cannot find the sesc config file \'$sescdir/confs/smp16-${hwconfig}.conf\'") if(! (-e -f -r "$sescdir/confs/smp16-${hwconfig}.conf"));
	`cp $sescdir/confs/smp16-${hwconfig}.conf .`;
	&info("Copied the sesc hardware configuration \'smp16-${hwconfig}.conf\'");

	# Copy the required TM Hardware configuration file.
	die("[**ERROR**] Cannot find the TM config file \'$sescdir/confs/tsx-trans.conf\'") if(! (-e -f -r "$sescdir/confs/tsx-trans.conf"));
	`cp $sescdir/confs/tsx-trans.conf trans.conf`;
	&info("Copied the sesc hardware configuration \'trans.conf\'");

	# Modify the TM Hardware configuration file.
	if(defined($tmCAMBufferSize)){
		&info("updating the TM_CAM Buffer size \= $tmCAMBufferSize in the config file");
        $cmd = '\'s#(tmCAMBufferSize.*\= ).*#\1'.$tmCAMBufferSize.'#gi\'';
		`sed -i -r $cmd trans.conf`;
	
		&info("Enabling the TM_CAM Buffer in the config file");
        $cmd = '\'s#(tmCAMEnable.*\= ).*#\1true#gi\'';
		`sed -i -r $cmd trans.conf`;
	}


	if( defined($tmStaticClass) && $tmStaticClass==1 ){
		&info("setting the option tmStaticSafetyClassification \= true in the config file");
        $cmd = '\'s#(tmStaticSafetyClassification.*\= ).*#\1true#gi\'';
		`sed -i -r $cmd trans.conf`;
	}else{
		&info("setting the option tmStaticSafetyClassification \= false in the config file");
        $cmd = '\'s#(tmStaticSafetyClassification.*\= ).*#\1false#gi\'';
		`sed -i -r $cmd trans.conf`;
	}


	if($tmDynClassCoarse){
		&info("setting the option tmDynamicSafetyClassification \= true in the config file");
        $cmd = '\'s#(tmDynamicSafetyClassification.*\= ).*#\1true#gi\'';
		`sed -i -r $cmd trans.conf`;
	}

	if($tmDynClassFinegrain){
		&info("setting the option selectiveDynSafetyAborts \= true in the config file");
		$cmd = '\'s#(selectiveDynSafetyAborts.*\= ).*#\1true#gi\'';
		`sed -i -r $cmd trans.conf`;

	}

	# set the overflowSize to a large value if enabled.
	if(defined($overflowSize)){
		&info("Overriding the overflowSize to $overflowSize");
        $cmd = '\'s#(overflowSize.*\= ).*#\1'.$overflowSize.'#gi\'';
		`sed -i -r $cmd trans.conf`;
	}

	# set the victimTLBCost.
	if(defined($victimTLBCost)){
		&info("Overriding the victimTLBCost to $victimTLBCost");
        $cmd = '\'s#(victimTLBCost.*\= ).*#\1'.$victimTLBCost.'#gi\'';
		`sed -i -r $cmd trans.conf`;
	}


	# set the initiatorTLBCost.
	if(defined($initiatorTLBCost)){
		&info("Overriding the initiatorTLBCost to $initiatorTLBCost");
        $cmd = '\'s#(initiatorTLBCost.*\= ).*#\1'.$initiatorTLBCost.'#gi\'';
		`sed -i -r $cmd trans.conf`;
	}

	# Enable or disable the bloomFilter.
	if($bloomEnable){
		&info("setting the option bloomFilter \= true in the config file\n");
		$cmd = '\'s#(bloomFilter.*\= ).*#\1true#gi\'';
		`sed -i -r $cmd trans.conf`;
	}

	# Enable or disable the bloomFilter.
	if($infCapEnable){
		&info("setting the option infiniteCapacity \= true in the config file\n");
		$cmd = '\'s#(infiniteCapacity.*\= ).*#\1true#gi\'';
		`sed -i -r $cmd trans.conf`;
	}


	# Modify the local-smp-stamp-sim.sh file.
	&info("updating the local copy of \'local-smp-stamp-sim.sh\' with script file paths");
	
	# Modify the paths of SESCDIR and BENCHDIR in the local-smp-stamp-sim.sh file.
	$cmd = '\'s#SESCDIR\=\"\".*#SESCDIR\=\'\\\''.$sescdir.'\\\'\'#gi\'';
	`sed -i -r $cmd local-smp-stamp-sim.sh`;
	
	#$cmd = '\'s#BENCHDIR\=\"\".*#BENCHDIR\=\'\\\''.$benchdir.'\\\'\'#gi\'';
	$cmd = '\'s#BENCHDIR\=\"\".*#BENCHDIR\=\'\\\''.${local_benchdir}.'\\\'\'#gi\'';
	`sed -i -r $cmd local-smp-stamp-sim.sh`;
	
	# Modify the include paths of the scripts in hte local-smp-stamp-sim.sh file.
	#$cmd = '\'s#. \$\{SESCDIR\}/scripts/master_setup_stamp.sh.*#. '.$pwd.'/setup_stamp.sh#gi\'';
	$cmd = '\'s#. \$\{SESCDIR\}/scripts/master_setup_stamp.sh.*#. setup_stamp.sh#gi\'';
	`sed -i -r $cmd local-smp-stamp-sim.sh`;
	
	#$cmd = '\'s#. \$\{SESCDIR\}/scripts/master_setup_sesc.sh.*#. '.$pwd.'/setup_sesc.sh#gi\'';
	$cmd = '\'s#. \$\{SESCDIR\}/scripts/master_setup_sesc.sh.*#. setup_sesc.sh#gi\'';
	`sed -i -r $cmd local-smp-stamp-sim.sh`;

	
	# Modify the paths to include the SESC smp-config file and TM-Config file in local-smp-stamp-sim.sh file.
	chomp($pwd=`pwd`);
	$cmd = '\'s#cp \$\{SESCDIR\}/confs/\$\{SESCCONF\}.*#cp '."$pwd\/smp16-${hwconfig}.conf".' \.#gi\'';
	`sed -i -r $cmd local-smp-stamp-sim.sh`;

	$cmd = '\'s#cp \$\{SESCDIR\}/confs/\$\{HTMCONF\}.*#cp '."$pwd\/trans.conf".' \.#gi\'';
	`sed -i -r $cmd local-smp-stamp-sim.sh`;

}


sub setup_yada{
	my $inputconfig=(shift(@_));	

	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/a(\d+)_i(\w+\.\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($a,$i) = ($1,$2);
	my $tag = "-a$a -i inputs\/$i";

	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;

	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
    # Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Generate the inputs required for the simulations.
	# Create a directory for inputs folder and generate the appropriate inputs.
	if( (-e -f -r "$benchdir/data/yada/inputs/${i}.poly") &&
        (-e -f -r "$benchdir/data/yada/inputs/${i}.ele") &&
        (-e -f -r "$benchdir/data/yada/inputs/${i}.node")
      ){
		&info("Creating the \"inputs\" folder");
		mkdir "inputs";	
	
		`ln -sf $benchdir/data/yada/inputs/${i}\.\* inputs/`;
		&info("Copied the input file \'inputs/${i}\.ele\'") if (-e "inputs/${i}.ele");
		&info("Copied the input file \'inputs/${i}\.poly\'") if (-e "inputs/${i}.poly");
		&info("Copied the input file \'inputs/${i}\.node\'") if (-e "inputs/${i}.node");
	}else{
		&info("Unable to find the input file $benchdir/data/yada/inputs/${i}.poly") if (!(-e -f -r "$benchdir/data/yada/inputs/${i}.poly"));
		&info("Unable to find the input file $benchdir/data/yada/inputs/${i}.ele") if (!(-e -f -r "$benchdir/data/yada/inputs/${i}.ele"));
		&info("Unable to find the input file $benchdir/data/yada/inputs/${i}.node") if (!(-e -f -r "$benchdir/data/yada/inputs/${i}.node"));
		die("\n[**ERROR**] Please provide the required input files and try again!\n\n");
	}

	# Modify the setup_stamp file with the supplied input tag
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
    my $cmd = '\'s#(.*INPF\=\")YADA\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
	

	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1'.$pwd.'\/\3/gi\'';
	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1\'\\\'\''.$pwd.'\/inputs\'\\\'\' \./gi\'';
	#$cmd = '\'/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/d\'';
	$cmd = '\'s#(.*cp -rf )(\$\{benchdir\}/data/yada/)(inputs.*)#\1\'\\\''.$pwd.'/inputs\\\'\' .#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
	
}

sub setup_ssca2{
	my $inputconfig=(shift(@_));
	
	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/s(\d+)_i(\d+\.?\d+?)\_u(\d+\.?\d+?)\_l(\d+)\_p(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($s,$i,$u,$l,$p) = ($1,$2,$3,$4,$5);
	my $tag = "-s$s -i$i -u$u -l$l -p$p";
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;
	
	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")SSCA2\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}

sub setup_intruder{
	my $inputconfig=(shift(@_));
	
	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/a(\d+)_l(\d+)\_n(\d+)\_s(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($a,$l,$n,$s) = ($1,$2,$3,$4);
	my $tag = "-a$a -l$l -n$n -s$s";
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;
	
	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")INTRUDER\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}



sub setup_genome{
	my $inputconfig=(shift(@_));
	
	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/g(\d+)_s(\d+)\_n(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($g,$s,$n) = ($1,$2,$3);
	my $tag = "-g$g -s$s -n$n";
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;
	
	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")GENOME\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}


sub setup_bayes{
	my $inputconfig=(shift(@_));
	
	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/v(\d+)_r(\d+)\_n(\d+)\_p(\d+)\_i(\d+)\_e(\d+)\_s(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($v,$r,$n,$p,$i,$e,$s) = ($1,$2,$3,$4,$5,$6,$7);
	my $tag = "-v$v -r$r -n$n -p$p -i$i -e$e -s$s";
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;
	
	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")BAYES\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}

sub setup_vacation{
	my $inputconfig=(shift(@_));
	
	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/n(\d+)_q(\d+)\_u(\d+)\_r(\d+)\_T(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($n,$q,$u,$r,$T) = ($1,$2,$3,$4,$5);
	my $tag = "-n$n -q$q -u$u -r$r -T$T";
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;
	
	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")VACATION\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}


sub setup_kmeans{
	my $inputconfig=(shift(@_));
	
	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/m(\d+)_n(\d+)\_T(\d+\.?\d+?)\_random\-n(\d+)\-d(\d+)\-c(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($m,$n,$T,${i_n},${i_d},${i_c}) = ($1,$2,$3,$4,$5,$6);
	my $tag = "-m$m -n$n -T$T -i inputs\/random-n${i_n}-d${i_d}-c${i_c}\.txt";
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;
	
	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Generate the inputs required for the simulations.
	# Create a directory for inputs folder and generate the appropriate inputs.
	if(-x '/usr/bin/python'){
		&info("Creating the \"inputs\" folder");
		mkdir "inputs";	
		`ln -sf $benchdir/data/kmeans/inputs/generate.py inputs/`;

		`/usr/bin/python inputs/generate.py ${i_n} ${i_d} ${i_c} > inputs/random-n${i_n}-d${i_d}-c${i_c}.txt`;
		&info("Generated the input file \'inputs/random-n${i_n}-d${i_d}-c${i_c}.txt\'") if (-e "inputs/random-n${i_n}-d${i_d}-c${i_c}.txt");

	}else{
		&info("Unable to find python to run the script \' generate.py \'");
		die("\n[**ERROR**] Please install python and try again!\n\n");
	}

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")KMEANS\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;


	$cmd = '\'s#(.*cp -rf )(\$\{benchdir\}/data/kmeans/)(inputs.*)#\1\'\\\''.$pwd.'/inputs\\\'\' .#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;

	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1'.$pwd.'\/\3/gi\'';
	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1\'\\\'\''.$pwd.'\/inputs\'\\\'\' \./gi\'';
	#$cmd = '\'/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/d\'';
	#$cmd = '\'s#(.*cp -rf )(\$\{benchdir\}/data/kmeans/)(inputs.*)#\1\'\\\''.$pwd.'/inputs\\\'\' .#gi\'';
	#`sed -i -r $cmd setup_stamp.sh`; 	

}


sub setup_labyrinth{
	my $inputconfig=(shift(@_));	

	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/x(\d+)-y(\d+)-z(\d+)-n(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($x,$y,$z,$n) = ($1,$2,$3,$4);

	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;

	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
    # Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	
	# Generate the inputs required for the simulations.
	# Create a directory for inputs folder and generate the appropriate inputs.
	if(-x '/usr/bin/python'){
		&info("Creating the \"inputs\" folder");
		mkdir "inputs";	
		`ln -sf $benchdir/data/labyrinth/inputs/generate.py inputs/`;

		`/usr/bin/python inputs/generate.py $x $y $z $n > inputs/random-x${x}-y${y}-z${z}-n${n}.txt`;
		&info("Generated the input file \'inputs/random-x${x}-y${y}-z${z}-n${n}.txt\'") if (-e "inputs/random-x${x}-y${y}-z${z}-n${n}.txt");
	
	}else{
		&info("Unable to find python to run the script \' generate.py \'");
		die("\n[**ERROR**] Please install python and try again!\n\n");
	}
	
	# Modify the setup_stamp file with the supplied input tag
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
    my $cmd = '\'s#(.*INPF\=\")LABYRINTH\_CUSTOM\_INPUT\_CONFIG(\".*)#\1 -i inputs/random-'.$inputconfig.'.txt\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
	

	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1'.$pwd.'\/\3/gi\'';
	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1\'\\\'\''.$pwd.'\/inputs\'\\\'\' \./gi\'';
	#$cmd = '\'/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/d\'';
	$cmd = '\'s#(.*cp -rf )(\$\{benchdir\}/data/labyrinth/)(inputs.*)#\1\'\\\''.$pwd.'/inputs\\\'\' .#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
	
}


sub setup_tpcc_no{
	my $inputconfig=(shift(@_));	

	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/n(\d+)\_i(\d+)\_c(\d+)\_o(\d+)\_y(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($n,$i,$c,$o,$y) = ($1,$2,$3,$4,$5);
	my $tag = "\-n${n} \-i${i} \-c${c} \-o${o} \-y${y}";

	#($inputconfig=~m/((?:small)|(?:large))/i) || die("[**ERROR**] incorect input argument\n");
	
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;

	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")TPCC\-NO\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}

sub setup_tpcc_p{
	my $inputconfig=(shift(@_));	

	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/n(\d+)\_i(\d+)\_c(\d+)\_o(\d+)\_y(\d+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($n,$i,$c,$o,$y) = ($1,$2,$3,$4,$5);
	my $tag = "\-n${n} \-i${i} \-c${c} \-o${o} \-y${y}";

	#($inputconfig=~m/((?:small)|(?:large))/i) || die("[**ERROR**] incorect input argument\n");
	
	
	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;

	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
	# Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Modify the setup_stamp file with the supplied input tag.
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
	my $cmd = '\'s#(.*INPF\=\")TPCC\-P\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
}


sub setup_leetm{
	my $inputconfig=(shift(@_));	

	# Verify if the input configuration matches the supplied configuration.
	# Parse the supplied configruation tag.	
	($inputconfig=~m/g(\d+)\_i(\w+)/i) || die("[**ERROR**] incorect input argument\n");
	my ($g,$i) = ($1,$2);
	my $tag = "\-g ${g} \-f inputs\/${i}";

	# Remove the exisiting run folder.
	`rm -rf $inputconfig`;

	# Create a new folder with the input configuration.
	# and move inside it.
	 &info("Creating directory \"$inputconfig\"");
	`mkdir -p $inputconfig`;
	 chdir("$inputconfig");
	 &info("Moved inside the directory \"$inputconfig\"");
	
	# we are now in the level benchname/threads/inputconfig/
    # Copy all the required files from the master copies.
	&copy_shell_scripts;

	chomp(my $pwd = `pwd`);

	# Generate the inputs required for the simulations.
	# Create a directory for inputs folder and generate the appropriate inputs.
	if( (-e -f -r "$benchdir/data/leetm/inputs/${i}") ){
		&info("Creating the \"inputs\" folder");
		mkdir "inputs";	
	
		`ln -sf $benchdir/data/leetm/inputs/${i} inputs/`;
		&info("Copied the input file \'inputs/${i}\'") if (-e "inputs/${i}");
	}else{
		&info("Unable to find the input file $benchdir/data/leetm/inputs/${i}") if (!(-e -f -r "$benchdir/data/leetm/inputs/${i}"));
		die("\n[**ERROR**] Please provide the required input files and try again!\n\n");
	}

	# Modify the setup_stamp file with the supplied input tag
	&info("Modifying the local copy of \'setup_stamp\.sh\' for $benchname inputsize custom");
    my $cmd = '\'s#(.*INPF\=\")LEETM\_CUSTOM\_INPUT\_CONFIG(\".*)#\1'.$tag.'\2#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
	

	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1'.$pwd.'\/\3/gi\'';
	#$cmd = '\'s/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/\1\'\\\'\''.$pwd.'\/inputs\'\\\'\' \./gi\'';
	#$cmd = '\'/(.*cp \-rf )(\$\{benchdir\}\/data\/\$\{benchname\}\/)(inputs.*)/d\'';
	$cmd = '\'s#(.*cp -rf )(\$\{benchdir\}/data/leetm/)(inputs.*)#\1\'\\\''.$pwd.'/inputs\\\'\' .#gi\'';
	`sed -i -r $cmd setup_stamp.sh`;
	
}

=cut

