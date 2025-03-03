#!/usr/bin/perl
use strict;
use warnings;
use vars;

my $file = $ARGV[0];
print("File name: $file\n");
open(my $fh, "<", $file)||die("Cannot open the file to read");
my ($total,$mem_0, $mem_1, $pages) = (0,0,0,0);
while(my $line = <$fh>){
    chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
    if($line=~m/.*Page\:\s+(\d+)\s+allocated to mem-(\d+)/){
        #print $line."\n";
        $pages++;
        $mem_0++ if($2 == 0);
        $mem_1++ if($2 == 1);
    }

    #if($line=~m/DEBUG .* getParentId.*\s+ParentId\:\s+(\d)/){
    #    $mem_0++ if($1 == 0);
    #    $mem_1++ if($1 == 1);
    #}
}
$total = $mem_0 + $mem_1;

print "pages: $pages Total: $total  mem-0: $mem_0  mem-1: $mem_1 perc: ".sprintf("%0.2f", $mem_1/$total)."\n";