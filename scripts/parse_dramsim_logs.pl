#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;
use Math::NumberCruncher;


## This script parses the dramsim logs for each memory controller.
## Generates the output file dramsim_mem_bw_stats.csv with average bandwidth used,
## standard deviation and variance.
## Also the script can accept the percentage to skip in the begin and end of the data
## perl parse_dramsim_logs.pl <%skipFront> <%skipEnd>

my %data;
our ($skipFrontInPerc,$skipEndInPerc) = ($ARGV[0],$ARGV[1]);

($skipFrontInPerc = 0) if(!defined($skipFrontInPerc));
($skipEndInPerc = 0) if(!defined($skipEndInPerc));



my @logs = glob("dramsim.log dramsim.*.log");
foreach(@logs){
    print "parsing $_". $/;
}

print "\nSummary:\n";
print "----------\n";

open (my $wh,">", 'dramsim_mem_bw_stats.csv');
print $wh "#mem-id,Avg-Bw(GB/s),Std-Dev,Variance\n";

foreach my $file (@logs){
    &parseAvgBw($file,$wh,\%data);
}
close($wh);

exit;

sub parseAvgBw{
    my $file = shift(@_);
    my $wfh  = shift(@_);
    my $ref  = shift(@_);
    my $memId = -1;
    my @aggBws;

    chomp($file = `basename $file`);
    
    ($memId=0) if($file=~m/dramsim\.log/);
    ($memId=$1) if($file=~m/dramsim\.(\d+)\.log/);

    if($memId != -1){
        open(my $rfh,"<",$file) || die("Cannot open the file to read\n");
        while(my $line = <$rfh>){
            chomp($line);
            (push(@aggBws,$1)) if($line=~m/.*aggregate average bandwidth (\d+\.\d+)GB\/s/);        
        }



        my $startRange = sprintf("%d",scalar(@aggBws)*$skipFrontInPerc/100);       
        my $endRange   = sprintf("%d",scalar(@aggBws)*(1-$skipEndInPerc/100));        
        
        ($endRange=0)if($endRange < 0);
        print "total: ".scalar(@aggBws)." startIdx: $startRange endIdx: ".(${endRange}-1)."\n";
 
        my @newBws;
        for(my $i=$startRange; $i<$endRange; ++$i){
            push(@newBws,$aggBws[$i]) 
        }
        

        my $mean = sprintf("%.3f",Math::NumberCruncher::Mean(\@newBws));
        my $stdDev = Math::NumberCruncher::StandardDeviation(\@newBws,3);
        my $variance = Math::NumberCruncher::Variance(\@newBws,3);
        print "Controller: $memId, Avg-BW: ${mean}GB/s, StdDev: $stdDev, Variance: $variance\n";
        print $wfh ("$memId,${mean},$stdDev,$variance\n");
                  
 
        my @tuple = ($mean, $stdDev, $variance);
        $data{$memId} = \@tuple;  
        close($rfh); 
    }
}

