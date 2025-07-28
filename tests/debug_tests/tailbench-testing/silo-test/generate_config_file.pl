#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;


# A simple handy way to generate the process commands for given number of cores
# 
# --- Edit the following as you wish --- #
my $numCores = 12;
my $startProc = 0;
my $startMask = 3;

my $ffiStart =    10_000_000;
#my $ffiStart =   10_000_000_000;
#my $ffiStart =     1_000;
#my $ffiEnd   =     200_000_000;
my $ffiEnd   =     200_000_000; #10_000_000_000_000


#my $cmd = './decoder_integrated -t 1';
#my $input = 'bwaves_2.in';
#my $env = 'TBENCH_QPS=1 TBENCH_MAXREQS=25 TBENCH_WARMUPREQS=10 TBENCH_MINSLEEPNS=10000 TBENCH_AN4_CORPUS=/home/mount/Tailbench/tailbench.inputs/sphinx TBENCH_AUDIO_SAMPLES=audio_samples';

my $env = 'TBENCH_QPS=2000 TBENCH_MAXREQS=500000000 TBENCH_WARMUPREQS=20000 TBENCH_MINSLEEPNS=10000';
my $cmd = '/home/mount/Tailbench/tailbench/silo/out-perf.masstree/benchmarks/dbtest_integrated --verbose --bench tpcc --num-threads 1 --scale-factor 1  --retry-aborted-transactions --ops-per-worker 500000000';


my $wfh;
open($wfh,">","procs.ext")||die("Cannot open the file to write\n");

for(my $core = 0; $core<$numCores; ++$core){
   
    &logS($wfh, "\n"); 
    &logS($wfh,'// OOO-Core-'.$core."\;\n"); 
    &logS($wfh,'process'.($startProc + $core).' = {'.$/); 
    &logS($wfh,'    startFastForwarded = true;'.$/); 
    &logS($wfh,'    syncedFastForward = "Never";'.$/); 
    &logS($wfh,'    mask = "'.($startMask + $core).'";'.$/); 
    &logS($wfh,'    ffiPoints = "'."$ffiStart $ffiEnd".'";'.$/);
    &logS($wfh,'    env = "'."$env".'";'.$/);
    &logS($wfh,'    command = "'.$cmd.'";'.$/);
    &logS($wfh,'};'.$/); 
    
}

close($wfh);

sub logS {
    my $fh = shift(@_);
    my $text =shift(@_);

    print $fh $text;
    print $text;
}
