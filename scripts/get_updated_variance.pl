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

&error("File $infileInitial does not exist") if (! (-e -f -r $infileInitial));
&error("File $infileFinal does not exist") if (! (-e -f -r $infileFinal));

&computeStats($infileInitial, $infileFinal, 5);

# Quantile subroutine (linear interpolation)
sub quantile {
    my ($q, $bins_ref, $cumfreq_ref, $total) = @_;
    my $target = $q * $total;
    for my $i (0 .. $#$cumfreq_ref) {
        if ($cumfreq_ref->[$i] >= $target) {
            if ($i == 0) {
                return $bins_ref->[0];
            } else {
                my $prev_cum = $cumfreq_ref->[$i-1];
                my $prev_bin = $bins_ref->[$i-1];
                my $curr_cum = $cumfreq_ref->[$i];
                my $curr_bin = $bins_ref->[$i];
                my $frac = ($target - $prev_cum) / ($curr_cum - $prev_cum);
                return $prev_bin + $frac * ($curr_bin - $prev_bin);
            }
        }
    }
    return $bins_ref->[-1];
}

sub computeStats{
    my $infileInitial = shift(@_); ## This is trigger_30000;
    my $infileFinal   = shift(@_); ## This is trigger_20000;
    my $binWidth      = shift(@_);

    my %dataInitial = %{from_json(`bzip2 -cdk $infileInitial`)};
    my %dataFinal = %{from_json(`bzip2 -cdk $infileFinal`)};

    my %mergedFreq;

    my @headers = qw(memory mean variance std_dev Q1 Median Q3 WhiskerLo WhiskerHi IQR OutlierLo OutlierHi);
    my @widths = (6, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11);
    my $data_format = join(", ", "%${widths[0]}s", map { "%${widths[$_]}s" } 1..11). "\n";
    printf($data_format, @headers);
    my $dashes = join(", ", "-" x ${widths[0]}, map { "-" x ${widths[$_]} } 1..11). "\n";
    print "$dashes";

    foreach my $mem ( sort keys %{$dataInitial{"root"}{"mem"}} ){ ## for each memory module
        if($mem =~ m/mem\-\d+/){
            my $refLow = $dataInitial{"root"}{"mem"}{$mem}{"mlh"} // $dataInitial{"root"}{"mem"}{$mem}{"rdlathist"};
            my $refUp  = $dataFinal{"root"}{"mem"}{$mem}{"mlh"} // $dataFinal{"root"}{"mem"}{$mem}{"rdlathist"};
            my %freq;
            my $totalFreq = 0;
            my $weightedSum = 0.0;

            foreach my $bin (sort {$a<=>$b} grep { $_ ne "desc" } keys %{$refUp}){
                my $binCenter = $bin * $binWidth + $binWidth/2;
                my $count = $refUp->{$bin}{"value"} - $refLow->{$bin}{"value"};
                $count = 0 if $count < 0; # sanity check
                $freq{$binCenter} = $count;
                $totalFreq += $count;
                $weightedSum += $binCenter * $count;

                $mergedFreq{$binCenter} += $count;
            }

            next if $totalFreq == 0;

            # Compute mean
            my $mean = $weightedSum / $totalFreq;

            # Compute variance
            my $variance_sum = 0.0;
            foreach my $binCenter (keys %freq) {
                $variance_sum += (($binCenter - $mean) ** 2) * $freq{$binCenter};
            }
            my $variance = $variance_sum / $totalFreq;
            my $std_dev = sqrt($variance);

            # Sort bins and counts for quantiles
            my @bins = sort {$a <=> $b} keys %freq;
            my @counts = map { $freq{$_} } @bins;

            # Build cumulative frequency array
            my @cumfreq;
            my $cum = 0;
            for my $i (0 .. $#counts) {
                $cum += $counts[$i];
                push @cumfreq, $cum;
            }

            my $q1 = quantile(0.25, \@bins, \@cumfreq, $totalFreq);
            my $med = quantile(0.5, \@bins, \@cumfreq, $totalFreq);
            my $q3 = quantile(0.75, \@bins, \@cumfreq, $totalFreq);
            my $iqr = $q3 - $q1;

            # Whiskers limits
            my $whislo_limit = $q1 - 1.5 * $iqr;
            my $whishi_limit = $q3 + 1.5 * $iqr;

            # Whisker low: smallest binCenter >= whislo_limit
            my $whislo;
            foreach my $b (@bins) {
                if ($b >= $whislo_limit) {
                    $whislo = $b;
                    last;
                }
            }
            $whislo = $bins[0] unless defined $whislo;

            # Whisker high: largest binCenter <= whishi_limit
            my $whishi;
            foreach my $b (reverse @bins) {
                if ($b <= $whishi_limit) {
                    $whishi = $b;
                    last;
                }
            }
            $whishi = $bins[-1] unless defined $whishi;

            # Outliers (must have freq >= 1)
            my $outlierLow = undef;
            foreach my $b (@bins) {
                if ($b < $whislo_limit && $freq{$b} >= 1) {
                    $outlierLow = $b if !defined($outlierLow) || $b < $outlierLow;
                }
            }

            my $outlierHigh = undef;
            foreach my $b (reverse @bins) {
                if ($b > $whishi_limit && $freq{$b} >= 1) {
                    $outlierHigh = $b if !defined($outlierHigh) || $b > $outlierHigh;
                }
            }

            printf("%6s, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11s, %11s\n",
                $mem, $mean, $variance, $std_dev, $q1, $med, $q3, $whislo, $whishi, $iqr,
                defined $outlierLow ? sprintf("%.3f", $outlierLow) : "NA",
                defined $outlierHigh ? sprintf("%.3f", $outlierHigh) : "NA");
        }
    }

    # Merged statistics
    my $totalFreq = 0;
    my $weightedSum = 0.0;
    foreach my $binCenter (keys %mergedFreq) {
        $totalFreq += $mergedFreq{$binCenter};
        $weightedSum += $binCenter * $mergedFreq{$binCenter};
    }
    if ($totalFreq > 0) {
        my $mean = $weightedSum / $totalFreq;

        my $variance_sum = 0.0;
        foreach my $binCenter (keys %mergedFreq) {
            $variance_sum += (($binCenter - $mean) ** 2) * $mergedFreq{$binCenter};
        }
        my $variance = $variance_sum / $totalFreq;
        my $std_dev = sqrt($variance);

        my @bins = sort {$a <=> $b} keys %mergedFreq;
        my @counts = map { $mergedFreq{$_} } @bins;

        my @cumfreq;
        my $cum = 0;
        for my $i (0 .. $#counts) {
            $cum += $counts[$i];
            push @cumfreq, $cum;
        }

        my $q1 = quantile(0.25, \@bins, \@cumfreq, $totalFreq);
        my $med = quantile(0.5, \@bins, \@cumfreq, $totalFreq);
        my $q3 = quantile(0.75, \@bins, \@cumfreq, $totalFreq);
        my $iqr = $q3 - $q1;

        my $whislo_limit = $q1 - 1.5 * $iqr;
        my $whishi_limit = $q3 + 1.5 * $iqr;

        my $whislo;
        foreach my $b (@bins) {
            if ($b >= $whislo_limit) {
                $whislo = $b;
                last;
            }
        }
        $whislo = $bins[0] unless defined $whislo;

        my $whishi;
        foreach my $b (reverse @bins) {
            if ($b <= $whishi_limit) {
                $whishi = $b;
                last;
            }
        }
        $whishi = $bins[-1] unless defined $whishi;

        my $outlierLow = undef;
        foreach my $b (@bins) {
            if ($b < $whislo_limit && $mergedFreq{$b} >= 1) {
                $outlierLow = $b if !defined($outlierLow) || $b < $outlierLow;
            }
        }

        my $outlierHigh = undef;
        foreach my $b (reverse @bins) {
            if ($b > $whishi_limit && $mergedFreq{$b} >= 1) {
                $outlierHigh = $b if !defined($outlierHigh) || $b > $outlierHigh;
            }
        }

        printf("merged, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11.3f, %11s, %11s\n",
            $mean, $variance, $std_dev, $q1, $med, $q3, $whislo, $whishi, $iqr,
            defined $outlierLow ? sprintf("%.3f", $outlierLow) : "NA",
            defined $outlierHigh ? sprintf("%.3f", $outlierHigh) : "NA");
    }
}

sub printUsage{

}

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