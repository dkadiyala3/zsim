#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;


# A simple handy way to generate the process commands for given number of cores
# 
# --- Edit the following as you wish --- #
my $numCores = 32;
my $startProc = 2;
my $startMask = 3;

my $ffiStart = (7134)*100_000_000;
my $ffiEnd   = $ffiStart + 100_000_000;
my $cmd = './lbm_r_base.specrate_ref_with_bugs_fixed-m64 3000 reference.dat 0 0 100_100_130_ldc.of';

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
