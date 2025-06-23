#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;

my @sorted;
my @contents = `find ./* -iname "summary.out"`;
@sorted = sort {
    ($b =~ /ddr-to-cxl-(\d+)-/)[0] <=> ($a =~ /ddr-to-cxl-(\d+)-/)[0]
} @contents;

foreach(@sorted){
    system("cat $_");
}
