#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;
use v5.10;

my $verbose = 1;
my ($infileInitial, $infileFinal)=("NILL","NILL");

my $dir;
chomp($dir = `readlink -f $ARGV[0]`);
$infileInitial = "$dir/zsim.out.trigger_30000.json.bz2";
$infileFinal = "$dir/zsim.out.trigger_20000.json.bz2";

#&error("Please provide two json trigger files (zsim.out.trigger_20000.json.bz2 and zsim.out.trigger_30000.json.bz2)") if(!(defined($ARGV[0]) && defined($ARGV[1])));
#chomp($infileInitial = `readlink -f $ARGV[0]`);
#chomp($infileFinal = `readlink -f $ARGV[1]`);

&error("File $infileInitial does not exist")if(! (-e -f -r $infileInitial));
&error("File $infileFinal does not exist")if(! (-e -f -r $infileFinal));

&computeStats($infileInitial, $infileFinal, 5);

sub computeStats{
    my $infileInitial = shift(@_); ## This is trigger_30000;
    my $infileFinal   = shift(@_); ## This is trigger_20000;
    my $binWidth      = shift(@_);

    my %dataInitial = %{from_json(`bzip2 -cdk $infileInitial`)};
    my %dataFinal = %{from_json(`bzip2 -cdk $infileFinal`)};

    #my $hist_ref = $dataFinal{"root"}{"mem"}{"mem-0"}{"mlh"} // $dataFinal{"root"}{"mem"}{"mem-0"}{"memlathist"};
    #print Dumper $hist_ref;

    my %mergedFreq;

    ## Parse and compute the mean, variance, std_deviation for each memory.
    print "memory, mean, variance, std_dev\n";
    foreach my $mem ( sort keys(%{$dataInitial{"root"}{"mem"}})){ ## for each memory module
        if($mem=~m/mem\-\d+/){
            my $refLow = $dataInitial{"root"}{"mem"}{$mem}{"mlh"} // $dataInitial{"root"}{"mem"}{$mem}{"rdlathist"};
            my $refUp  = $dataFinal{"root"}{"mem"}{$mem}{"mlh"} // $dataFinal{"root"}{"mem"}{$mem}{"rdlathist"};
            my %freq;
            my $totalFreq = 0;
            my $weightedSum = 0.0;
            my $mean = 0.0;
            my $variance = 0.0;
            my $std_dev = 0.0;
            foreach my $bin (sort {$a<=>$b}grep { $_ ne "desc" } keys(%{$refUp})){
                # Get the bin center value;
                my $binCenter = $bin * $binWidth + $binWidth/2;

                # Get the Frequency delta
                $freq{$binCenter} = $refUp->{$bin}{"value"} - $refLow->{$bin}{"value"};
                $totalFreq += $freq{$binCenter}; # Increment the total frequency value.
                #print "$binCenter $freq{$binCenter}\n";

                # increment the weighted sum or the weighted first moment of the distribution
                $weightedSum += $binCenter * $freq{$binCenter};

                ## Also update the merged data counters.
                $mergedFreq{$binCenter} += $freq{$binCenter};
            }

            ## Now compute the mean and variance
            if($totalFreq > 0) {
                $mean = sprintf("%0.3f", $weightedSum / $totalFreq);

                $weightedSum = 0.0;
                foreach my $binCenter (sort {$a <=> $b} keys(%freq)) {
                    $weightedSum += (($binCenter - $mean) ** 2) * $freq{$binCenter};
                }
                $variance = sprintf("%0.3f", $weightedSum / $totalFreq);

                $std_dev = sprintf("%0.3f", sqrt($variance));
                print "$mem\, $mean\, $variance\, $std_dev\n";
            }
        }
    }

    ## Print for merged stats here
    my $weightedSum = 0.0; my $totalFreq = 0;
    foreach my $binCenter (sort{$a <=> $b} keys(%mergedFreq)){
        $weightedSum += $binCenter* $mergedFreq{$binCenter};
        $totalFreq += $mergedFreq{$binCenter};
    }
    my $mean = sprintf("%0.3f", $weightedSum / $totalFreq) ;

    $weightedSum = 0.0;
    foreach my $binCenter (sort{$a <=> $b} keys(%mergedFreq)){
        $weightedSum += (($binCenter - $mean) ** 2) * $mergedFreq{$binCenter};
    }
    my $variance = sprintf("%0.3f", $weightedSum / $totalFreq);
    my $std_dev = sprintf("%0.3f", sqrt($variance));
    print "merged\, $mean\, $variance\, $std_dev\n";
}


sub printUsage{

}

# subroutine to display the INFO messages from the script.
sub info{
    (print("[INFO]: ".shift(@_)."\n") ) if($verbose == 1);
}

sub warn{
    (print("[WARN]: ".shift(@_)."\n") ) if($verbose == 1);
}
sub error{
    print("\n[***ERROR***]: ".shift(@_)."\n\n");
    &printUsage;
}