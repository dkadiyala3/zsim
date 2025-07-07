#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use Data::Dumper;
use v5.10;

#my @workerThreads = ("1","3","4","12");
my @workerThreads = ("1","3","4","12");
#my @workerThreads = ("1");
my $threads;
my %data;

my $qps_start = 10;
my $qps_end   = 200;

print "\n";
print "====== STARTING TO PROFILE =====";

foreach $threads (@workerThreads){
    for(my $qps=$qps_start; $qps<=$qps_end; $qps=$qps+10){
        system("rm -rf lats.bin lats.txt");
        my $cmd = &getCmd($qps,$threads)."\n";
        print "\n======== Running: ";
        print "$cmd\n\n";
        system("$cmd");
        my @out = `/home/mount/Tailbench/tailbench/utilities/parselats.py lats.bin`;
        #print "@out";

        foreach my $line (@out){
            chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
            $line=~m/(\S+)\: mean (\S+) ms \| p95 (\S+) ms \| p99 (\S+) ms \| max (\S+) ms/;
            $data{$threads}{$qps}{$1}{'mean'} = $2;
            $data{$threads}{$qps}{$1}{'p95'} = $3;
            $data{$threads}{$qps}{$1}{'p99'} = $4;
            $data{$threads}{$qps}{$1}{'max'} = $5;

            print"$threads $qps $1: $3 ms\n";
        }
    }
}

## ==== Print and output the results ===
open(my $wh, ">", 'summary-lats.txt')||die("Cannot write to the file. $!\n");
print("\n");
foreach $threads (@workerThreads){
   printf("%-10s %-10s %-15s %-15s\n","QPS","WORKERS","p95-SVC(ms)", "p95-END2END(ms)");
   printf $wh ("%-10s %-10s %-15s %-15s\n","QPS","WORKERS","p95-SVC(ms)", "p95-END2END(ms)");
   for(my $qps=$qps_start; $qps<=$qps_end; $qps=$qps+10){
       my $p95svc=$data{$threads}{$qps}{'svc'}{'p95'};
       my $p95e2e=$data{$threads}{$qps}{'end2end'}{'p95'};
       printf("%-10s %-10s %10.3f %10.3f\n",$qps,$threads,$p95svc, $p95e2e);
       printf $wh ("%-10s %-10s %10.3f %10.3f\n",$qps,$threads,$p95svc, $p95e2e);
   }
   print $wh ("\n");
   print "\n";

}



sub getCmd{
    my $qps = shift(@_);
    my $threads = shift(@_);

    my $cmd = "TBENCH_QPS=$qps TBENCH_MAXREQS=500 TBENCH_WARMUPREQS=10 TBENCH_MINSLEEPNS=10000 ".
              'TBENCH_AN4_CORPUS=/home/mount/Tailbench/tailbench.inputs/sphinx TBENCH_AUDIO_SAMPLES=audio_samples '.
              'nice -n -10 /home/mount/Tailbench/tailbench/sphinx/decoder_integrated '.
              "-t $threads";

    return $cmd;
}