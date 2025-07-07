#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use Data::Dumper;
use v5.10;

my @workerThreads = ("1","3","4","12");
#my @workerThreads = ("1");
my $threads;
my %data;

my $qps_start = 100;
my $qps_end   = 2000;

print "\n";
print "====== STARTING TO PROFILE =====";

foreach $threads (@workerThreads){
    for(my $qps=$qps_start; $qps<=$qps_end; $qps=$qps+100){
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
   for(my $qps=$qps_start; $qps<=$qps_end; $qps=$qps+100){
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

    `rm -rf scratch/log/*`;
    `cp cmdfile.template cmdfile`;
    `cp shore.conf.template shore.conf`;
    my $tmp = 'sed -i -e "s#@NTHREADS#'.$threads.'#g" cmdfile';
    `$tmp`;
    $tmp = 'sed -i -e "s#@NTHREADS#'.$threads.'#g" shore.conf';
    `$tmp`;
    $tmp = 'sed -i -e "s#@REQS#'."1000000".'#g" cmdfile';
    `$tmp`;

    my $cmd = "THREADS=$threads TBENCH_QPS=$qps TBENCH_MAXREQS=5000 TBENCH_WARMUPREQS=250 TBENCH_MINSLEEPNS=10000 ".
              'nice -n -10 /home/mount/Tailbench/tailbench/shore/shore-kits/shore_kits_integrated -i cmdfile';

    return $cmd;
}