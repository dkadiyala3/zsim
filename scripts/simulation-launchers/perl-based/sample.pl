#!/usr/bin/perl

use strict;
use vars;
use warnings;
use diagnostics;
use Data::Dumper;
use Getopt::Long;
use POSIX;
use IO::Handle;
use v5.10;

my $verbose=1;
my $parent     = getppid();
&info("Parent process PID: $parent");
chomp(my $main_dir = `pwd`);

my ($help,$scriptsdir,$binary,$workload,$nwConfig,$sysConfig,$parallelConfig,$memBW,$model);


# Extract the scripts dir for this run.
chomp($scriptsdir= `readlink -f $0 \| xargs dirname`);

my %argHash = ( "help"=>sub{&printUsage;exit;},
                "binary"=>\$binary,
                "master-workload-input"=>\$workload,
				"master-network-config"=>\$nwConfig,
				"master-system-config"=>\$sysConfig,
				"model-name"=>\$model,
				"config"=>\$parallelConfig,
                "mem-bw"=>\$memBW,	
              );

GetOptions(\%argHash,'help',
                     'binary=s{1}',
                     'master-workload-input=s{1}',
                     'master-network-config=s{1}',
                     'master-system-config=s{1}',
					 'model-name=s{1}',
                     'config=s{1}',
                     'mem-bw=i{1}'
          );



# input validation
&inputValidation;

# create a directory for bandwidths
&initialize($model, $parallelConfig, $memBW);

# run benchmark.
&runBenchmark($model, $parallelConfig, $memBW);

# Indicate the parent process about the completion.
#`touch $main_dir\/$parent\.done`;
my $clean = 'find ./* -iname "*utilization*" -exec rm -rf {} \;';
system("$clean");

exit;



sub inputValidation{

	&error("ASTRA-SIM binary not provided") if(!defined($binary));
	&error("Master workload input file not provided") if(!defined($workload));
	&error("Master network-config file not provided") if(!defined($nwConfig));
	&error("Master system-config file not provided") if(!defined($sysConfig));
	&error("Workload model name not provided") if(!defined($model));
	&error("MP-DP config not provided") if(!defined($parallelConfig));
	&error("Memory bandwidth (in Bytes/ns) not provided") if(!defined($memBW));

	chomp($binary= `readlink -f $binary`);
	chomp($workload= `readlink -f $workload`);
	chomp($nwConfig= `readlink -f $nwConfig`);
	chomp($sysConfig= `readlink -f $sysConfig`);

}


sub initialize {
	my $model  = shift(@_);
	my $config = shift(@_);
	my $bw     = shift(@_);

	# create a directory with given MP-DP config and Bandwidth.
	(&info("Creating directory \"${model}\/${config}\/BW${bw}\"")) if(! -d "${model}\/${config}\/BW${bw}");
	(`mkdir -p ${model}\/${config}\/BW${bw}`) if(! -d "${model}\/${config}\/BW${bw}");
	
	# move inside the directory
	chdir "${model}\/${config}\/BW${bw}";
	&info("Moved inside the directory \" ${model}\/${config}\/BW${bw}\/ \"");

	# -- Copy the required input and config files ---#
	# copy master-workload-input file
	if(-e -f -r "${workload}" ) {
		`cp $workload ${model}\-${config}\.txt`;
		 &info("copied the workload-input file ${workload} to \.\/${model}\-${config}\.txt");
	} else{
		&error("Unable to find the workload\-input file in path ${workload}");
	}

	# copy master-network-config file
	if(-e -f -r "$nwConfig" ) {
		`cp ${nwConfig} network-config\.json`;
		 &info("copied the master-network-config file ${nwConfig} to \.\/network-config\.json");
	} else{
		&error("Unable to find the master-network-config file in path ${nwConfig}");
	}
	
	# copy master-system-config file
	if(-e -f -r "$sysConfig" ) {
		`cp ${sysConfig} system-config\.txt`;
		 &info("copied the master-system-config file ${sysConfig} to \.\/system-config\.txt");
	} else{
		&error("Unable to find the master-system-config file in path ${sysConfig}");
	}

	# modify the bandwidth and other params in system-config-file:
	my $cmd;
	$cmd = '\'s/(roofline-bw-in-bytes-per-ns\: )(.*)/\1'.$bw.'/gi\'';
	`sed -i -r $cmd system\-config\.txt`;

	# create a folder for outputs
	`rm -rf ./astra_allreduce_analytical`;
	(&info("Creating directory \"\.\/astra_allreduce_analytical\/\""));
	(`mkdir astra_allreduce_analytical`);

}

sub runBenchmark {
	my $model  = shift(@_);
	my $config = shift(@_);
	my $bw     = shift(@_);

	my $cmd = "$binary";
       $cmd = "$cmd \-\-network-configuration\=\"\.\/network\-config\.json\"";
       $cmd = "$cmd \-\-system-configuration\=\"\.\/system\-config\.txt\"";
       $cmd = "$cmd \-\-workload-configuration\=\"\.\/${model}\-${config}\.txt\"";
       $cmd = "$cmd \-\-path\=\"\.\/astra_allreduce_analytical\/\"";
       $cmd = "$cmd \-\-run\-name\=\"Transformer_HybridParallel\"";
       $cmd = "$cmd \-\-num\-passes\=10";
       $cmd = "$cmd \-\-total\-stat\-rows\=1";
       $cmd = "$cmd \-\-stat\-row\=0";


	&info("Launched the command --> $cmd");
	$|=1;
	
	#print("$cmd > run.log 2>&1");
	`$cmd > run.log 2>&1`;
	
	print "\n\n";	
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
