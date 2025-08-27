#!/usr/bin/perl
use strict;
use warnings;
use vars;
use diagnostics;
use v5.10;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;

print"\n\n";
my $curPath;
chomp($curPath=`readlink -f .`);

my $scriptToRun;
chomp($scriptToRun = `readlink -f $ARGV[0]`);

if(!(-e -f -x $scriptToRun)){
    print "ERROR: Unable to use the script file\n\n";
    exit;
}

my @contents = `find ./* -iname "summary.out"`;
my @folders;
foreach my $file (@contents){
    chomp($file); $file=~s/^\s+//; $file=~s/\s+$//;
    chomp($file=`readlink -f $file`);
    print "File: $file\n";
    my $dirName;
    chomp($dirName= `dirname $file`);
    #print("DirName: $dirName\n");
    if(-e -d $dirName){
        push(@folders, $dirName);
    }else{
        print "[WARN]: Unable to find this directory: $dirName\n";
    }
}
print "\n";
print "[INFO] Running script \"$scriptToRun\" in ".scalar(@folders)." directories\n\n";
my $count=0;
foreach my $folder (@folders){
    chdir($folder);
    my @content = `perl $scriptToRun`;
    $count++;
    print "[DONE][ $count ]: $folder\n";
}

chdir($curPath);
print "\n\n Done running the script \" $scriptToRun \" in all the folders containing \"summary.out\"\n\n";
exit;