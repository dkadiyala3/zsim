#! usr/bin/perl
use strict;
use warnings;
use diagnostics;
use vars;
use Data::Dumper;
use List::MoreUtils qw(uniq);

## This script extracts the total runtime breakdown from each EndToEnd.csv file
## This script is primarily used for extracting the DLRM memory bandwidth senstivity
## analysis runs. Modify the script based on the requirement.



my ($path, $scriptsDir, %data, @configs, @bws);
chomp($scriptsDir = `realpath $0 | xargs dirname`);

## collect the list of all the files in this path
my @files = `find ./* -iname "EndToEnd.csv"`;
foreach (@files){
    chomp($_);
}

my %rawdata;
foreach my $file (@files){
    my ($mp,$dp,$bw);
    if($file =~ m/MP(\d+)\_DP(\d+).*BW(\d+)/){
        $mp=$1, $dp=$2; $bw = $3;
        #print "MP: $1 DP: $2 BW: $3 \n";
    }else{
        next;
    }

    my ($fwdComp, $wgComp, $igComp, $fwdExpComm, $wgExpComm, $igExpComm);
    open(my $fh, "<", $file)||die("Cannot open the file to read. $!\n");
    while(my $line = <$fh>){
        chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
        #print "Line: ->$line<--\n";
        my @contents = split(/\,/,$line);
        next if(scalar(@contents)==0);
        next if($contents[0] eq "");
        #print "@contents\n";
        $fwdComp += $contents[2];
        $wgComp += $contents[3];
        $igComp += $contents[4];
        $fwdExpComm += $contents[5];
        $wgExpComm += $contents[6];
        $igExpComm += $contents[7];
    }
    my @finalValues = ($fwdComp,$wgComp,$igComp,$fwdExpComm,$wgExpComm,$igExpComm);
    my $total =0;
    ($total += $_) foreach(@finalValues);
    push(@finalValues,$total);
    #print "total: $total us\n";
    #print "fwdComp\,wgComp\,igComp\,fwdExpComm\,wgExpComm\,igExpComm\,total(us)\n";
    $rawdata{$mp}{$dp}{$bw} = \@finalValues;
} 
#print Dumper \%rawdata;


## Upto here we found all the EndToEnd.csv files in the current work area, 
## parsed each file and stored the final extracted delays into %rawdata with
## following indexing.
##      $rawdata{mp}{dp}{bw} = \@finalvalues;

## Now, if we are using weak scaling we need to normalize these runtimes with 
## per batch. For this we need information on the batch-size.

my $batchSize = 32;
my %batchNormData;

foreach my $mp (sort {$b <=> $a} keys %rawdata){
	foreach my $dp (sort {$b <=> $a} keys %{$rawdata{$mp}}){
    	foreach my $bw (keys %{$rawdata{$mp}{$dp}}){
            #print "MP: $mp DP: $dp BW: $bw values: @{$rawdata{$mp}{$dp}{$bw}}\n";
        my @batchNormValues;
        foreach my $value (@{$rawdata{$mp}{$dp}{$bw}}){
            push(@batchNormValues,sprintf("%0.3f",$value/($dp*$batchSize)));
        }
        #print "cluster: $cluster bw: $bw Norm-values: @batchNormValues\n";
        $batchNormData{$mp}{$dp}{$bw} = \@batchNormValues;
            #print "--> MP: $mp DP: $dp BW: $bw values: @{$batchNormData{$mp}{$dp}{$bw}}\n";
    	}
	}
}

## Now report the final results in a sorted manner.

open (my $wh,">","results.csv") || die("Cannot open the file to write");
print $wh '[**WARNING**], The following results are normalized to per batch.'."\n";
print $wh "batch-size per DP\,$batchSize\n";
print $wh "clusterSize, bandwidth(GBPS), fwdComp, wgComp, igComp, fwdExpComm, wgExpComm, igExpComm, total\n";
foreach my $mp (sort {$b<=>$a} (keys %batchNormData)){
	foreach my $dp (sort {$a<=>$b} (keys %{$batchNormData{$mp}})){
    #print "$cluster\n";
    	foreach my $bw (sort {$a<=>$b} (keys %{$batchNormData{$mp}{$dp}})){
        	#print "\t$bw\n";
        	print $wh ("MP$mp\_DP$dp,$bw,");
        	foreach (@{$batchNormData{$mp}{$dp}{$bw}}){
            	print $wh "$_\,";
        	}
            	print $wh "\n";
    	}
	}
}
close ($wh);


## Now report the normalized results in a 2D heatmap format.
open ($wh,">","heatmap.csv") || die("Cannot open the file to write");
print $wh '[**WARNING**], The following results are normalized to per batch.'."\n";
print $wh "batch-size per DP\,$batchSize\n";
my $var = 0;
for ($var = 0.1; $var < 2.1; $var += 0.1) {
    print $wh "\,".sprintf("%0.1f",$var);
}  
    print $wh "\n";

foreach my $mp (sort {$b<=>$a} (keys %batchNormData)){
	foreach my $dp (sort {$a<=>$b} (keys %{$batchNormData{$mp}})){
    	print $wh "MP$mp\_DP$dp\,";
    	foreach my $bw (sort {$a<=>$b} (keys %{$batchNormData{$mp}{$dp}})){
    	    #print "\t$bw\n";
    	    print $wh @{$batchNormData{$mp}{$dp}{$bw}}[-1]."\,";
    	}
    	    print $wh "\n";
	}
}
close ($wh);
