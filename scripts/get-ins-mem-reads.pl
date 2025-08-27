#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use Data::Dumper;
use POSIX qw();
use v5.10;

my @files = `find ./* -iname "run.log.bz2"`;
my %data;
foreach my $file (@files){
    chomp($file);
    print "File: $file\n";
    my $frac = -1;
    ($frac = sprintf("%0.2f",$1*100)) if ($file=~m/frac-cxl-(\S+)\//);

    my $ins=0; my $mem_0 =0; my $mem_1=0;
    open(my $rh, "-|", "bunzip2 -cdk $file")||die("cannot open file to read");
    while(my $line = <$rh>){
        chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
        if($line=~m/Average:,.*/){
            my @tmp = split(/\,/,$line);
            $ins = $tmp[1];
        }
        if($line=~m/mem-0\,\s+\d+\,\s+(\d+)\,\s+\d+\.\d+$/){
            $mem_0 = $1;
        }
        if($line=~m/mem-1\,\s+\d+\,\s+(\d+)\,\s+\d+\.\d+$/){
            $mem_1 = $1;
        }
        $data{$frac} = "$ins\, ".($mem_0+$mem_1);
    }
    close($rh);
}

print"\n";
foreach my $frac (sort{$a<=>$b} keys(%data)){
    print "$data{$frac}\n";
}
