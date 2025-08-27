#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;

my %nonIoData;
my %ioData;

my @contents = `find ./* -iname "summary.out"`;

my $latency = "NILL";
my $utility = "NILL";
my $frac = "NILL";

my $recvBuf = "NILL";
my $injRate = "NILL";
my $conRate = "NILL";

my %ioRef = (
    2   => "LOW",
    10  => "MED",
    16  => "HIGH"
);

foreach my $file (@contents){
    ($latency = $1) if($file=~m/\/CXL-RT-(\d+)ns\//);
    ($utility = $1) if($file=~m/\/cxl_utility_([^\/]+)/);
    ($frac = sprintf("%d",100*$1)) if($file=~m/\/frac-cxl-(\S+)\//);

    # These are specific to network based analysis.
    ($recvBuf = $1) if($file=~m/\/recv_buf_(\d)MB\//);
    if($file=~m/\/frac_cxl_(\S+)_inj_(\d+)_con_(\d+)\//) {  # overrides previously parsed value for io runs
        $frac = sprintf("%d", 100 * $1);
        $injRate = $ioRef{$2};
        $conRate = $ioRef{$3};
    }

    if($recvBuf eq "NILL") {
        chomp($nonIoData{$latency}{$utility}{$frac} = `cat $file`);
    }else{
        chomp($ioData{$latency}{$utility}{$recvBuf}{$frac}{$injRate}{$conRate} = `cat $file`);
    }
}




#print Dumper \%ioData;

## Extraction is done. Now time for reporting.
if(keys %nonIoData !=0 ) {
    my @fractions = (0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 70, 80, 90, 100);
    foreach my $lat (sort {$b <=> $a} keys(%nonIoData)) {
        foreach my $util (sort {$a <=> $b} keys(%{$nonIoData{$lat}})) {
            print "\n===== CXL-RT-${lat}ns\/cxl_utility_${util}\/=====\n";
            foreach my $frac (@fractions) {
                my $cxl = $frac;
                my $ddr = 100 - $cxl;
                my $perc = sprintf("%d", $util);

                if ($nonIoData{$lat}{$util}{$frac}) {
                    print "CXL-RT-${lat}ns\, CXL_utility\:${perc}\%\, $ddr\, $cxl\, " . $nonIoData{$lat}{$util}{$frac} . "\n";
                }
                else {
                    print "CXL-RT-${lat}ns\, CXL_utility\:${perc}\%\, $ddr\, $cxl\n";
                }
            }
            print "\n";
        }
    }
}

if(keys %ioData !=0 ) {
    foreach my $lat (sort {$b <=> $a} keys(%ioData)) {
        foreach my $util (sort {$a <=> $b} keys(%{$ioData{$lat}})) {
            foreach my $buf (sort {$a <=> $b} keys(%{$ioData{$lat}{$util}})){
                print "\n===== CXL-RT-${lat}ns\/cxl_utility_${util}\/recv_buf_${buf}MB\/ =====\n";
                foreach my $frac (sort {$a <=> $b} keys(%{$ioData{$lat}{$util}{$buf}})) {
                    my $cxl = $frac;
                    my $ddr = 100 - $cxl;
                    my $perc = sprintf("%d", $util);
                    my @ipcs;
                    my @bws;
                    my @amat_agg;
                    foreach my $ir (qw(LOW MED HIGH)) {
                        foreach my $cr (qw(LOW MED HIGH)) {
                            if (exists $ioData{$lat}{$util}{$buf}{$frac}{$ir}{$cr}) {
                                #print "${lat}ns\@${perc}\%\, \%DDR\:\%CXL\= $ddr\:$cxl\, $ir\, $cr\, ".$ioData{$lat}{$util}{$buf}{$frac}{$ir}{$cr}."\n";
                                my @tmp = split(/\,/,$ioData{$lat}{$util}{$buf}{$frac}{$ir}{$cr});
                                push(@ipcs,$tmp[-5]);
                                push(@amat_agg, $tmp[4]);
                                my $ddr_bw = (($tmp[-4]!~m/NILL/) ? $tmp[-4] : 0);
                                my $cxl_bw = (($tmp[-3]!~m/NILL/) ? $tmp[-3] : 0);
                                push(@bws, sprintf("%.2f",$ddr_bw+$cxl_bw));
                            }
                            else {
                                #print "${lat}ns\@${perc}\%\, \%DDR\:\%CXL\= $ddr\:$cxl\, $ir\, $cr\n";
                                push(@ipcs,"");
                                push(@amat_agg, "");
                                push(@bws,"");
                            }
                        }
                    }
                    ## Print the ipcs for all nw intereferneces for a given DDR:CXL combination here.
                    print "${lat}ns\@${perc}\%\,$ddr\,$cxl";
                    foreach my $ipc (@ipcs){
                        print "\,$ipc";
                    }
                    print"\,";
                    foreach my $amat (@amat_agg){
                        print "\,$amat";
                    }
                    print"\,";
                    foreach my $bw (@bws){
                        print "\,$bw";
                    }
                    print "\n";
                }
                print "\n";
            }
        }
    }
}



#@sorted = sort {
#    ($a =~ /frac-cxl-(\S+)\/summary.out/)[0] <=> ($b =~ /frac-cxl-(\S+)\/summary.out/)[0]
#} @contents;
#
#foreach(@sorted){
#    system("cat $_");
#}
