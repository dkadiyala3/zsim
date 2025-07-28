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

my $ffiStart =  200_000_000_000;
my $ffiEnd   =      200_000_000; #10_000_000_000_000
   $ffiEnd  +=          980_000;

#my $env = 'TBENCH_QPS=100 TBENCH_MAXREQS=5000 TBENCH_WARMUPREQS=5000 TBENCH_MINSLEEPNS=10000';
#my $cmd = '/home/mount/Tailbench/tailbench/moses/bin/moses_integrated -config /home/mount/Tailbench/tailbench/moses/moses.ini -input-file /home/mount/Tailbench/tailbench.inputs/moses/testTerms -threads 1 -num-tasks 10000 -verbose 0';

my $env = 'TBENCH_QPS=2000 TBENCH_MAXREQS=100000 TBENCH_WARMUPREQS=5000 TBENCH_MINSLEEPNS=10000';
my $cmd = '/home/mount/Tailbench/tailbench/moses/bin/moses_integrated -config /home/mount/Tailbench/tailbench/moses/moses.ini -input-file /home/mount/Tailbench/tailbench.inputs/moses/testTerms -threads 1 -num-tasks 100000 -verbose 0';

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
