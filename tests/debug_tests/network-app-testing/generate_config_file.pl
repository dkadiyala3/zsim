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

my $ffiStart = 100000;
my $ffiEnd   = 100000000;
my $cmd = './stream_pointer_chaser 256';

my $wfh;
open($wfh,">","procs.ext")||die("Cannot open the file to write\n");

for(my $core = 0; $core<$numCores; ++$core){
   
    &logS($wfh, "\n"); 
    &logS($wfh,'// OOO-Core-'.$core."\;\n"); 
    &logS($wfh,'process'.($startProc + $core).' = {'.$/); 
    &logS($wfh,'    startFastForwarded = true;'.$/); 
    &logS($wfh,'    syncedFastForward = "Always";'.$/);
    &logS($wfh,'    mask = "'.($startMask + $core).'";'.$/); 
    #&logS($wfh,'    ffiPoints = "'."$ffiStart $ffiEnd".'";'.$/);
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
