#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;

my $infile = "zsim.out.trigger_20000";

if(! -f -e $infile){
    system("perl /home/mount/zSim/scripts/split_zsim_dump.pl zsim.out");
}

print "Found the file! ";
my %data = %{from_json(`bzip2 -cdk "$infile.json.bz2"`)}; print "The input file is $infile.json.bz2 \n";


my @cores = (0..15);


print "l3-bank, hGETS, hGETX, mGETS, mGETXIM, mGETXSM, PUTS, PUTX, PUTXEvicts, PUTSEvicts, INV, INVX, appMiss, appHit, appPutHit, appPutMiss, cleanHit, cleanMiss\n";

foreach(@cores){    
    my $ref     = $data{"root"}{"l3"};
    my $hGETS   = $ref->{"l3-0b$_"}{"hGETS"}{"value"};
    my $hGETX   = $ref->{"l3-0b$_"}{"hGETX"}{"value"};
    my $mGETS   = $ref->{"l3-0b$_"}{"mGETS"}{"value"};
    my $mGETXIM   = $ref->{"l3-0b$_"}{"mGETXIM"}{"value"};
    my $mGETXSM   = $ref->{"l3-0b$_"}{"mGETXSM"}{"value"};
    my $PUTS    = $ref->{"l3-0b$_"}{"PUTS"}{"value"};
    my $PUTX    = $ref->{"l3-0b$_"}{"PUTX"}{"value"};
    my $PUTXEvicts   = $ref->{"l3-0b$_"}{"PUTXEvicts"}{"value"};
    my $PUTSEvicts   = $ref->{"l3-0b$_"}{"PUTSEvicts"}{"value"};
    my $INV     = $ref->{"l3-0b$_"}{"INV"}{"value"};
    my $INVX    = $ref->{"l3-0b$_"}{"INVX"}{"value"};
    my $appMiss = $ref->{"l3-0b$_"}{"appMiss"}{"value"};
    my $appHit  = $ref->{"l3-0b$_"}{"appHit"}{"value"};
    my $appPutHit = $ref->{"l3-0b$_"}{"appPutHit"}{"value"};
    my $appPutMiss  = $ref->{"l3-0b$_"}{"appPutMiss"}{"value"};
    my $cleanHit = $ref->{"l3-0b$_"}{"cleanHit"}{"value"};
    my $cleanMiss  = $ref->{"l3-0b$_"}{"cleanMiss"}{"value"};


    print "l3-0b$_, $hGETS, $hGETX, $mGETS, $mGETXIM, $mGETXSM, $PUTS, $PUTX, $PUTXEvicts, $PUTSEvicts, $INV, $INVX, $appMiss, $appHit, $appPutHit, $appPutMiss, $cleanHit, $cleanMiss\n";
}
