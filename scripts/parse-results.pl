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
    ($a =~ /frac-cxl-(\S+)\/summary.out/)[0] <=> ($b =~ /frac-cxl-(\S+)\/summary.out/)[0]
} @contents;

foreach(@sorted){
    system("cat $_");
}
