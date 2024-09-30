#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;
use POSIX qw();


my $dbg = 1;
my ($scriptsDir, $inFile, $fileName, @outFiles);
chomp($scriptsDir = `readlink -f $0 \| xargs dirname`);
chomp($inFile = $ARGV[0]);
chomp($fileName = `basename $inFile`);

print "$scriptsDir $inFile $fileName\n"; 

my $rfh;
my @dump;
my $parse=0;
my $trigIdx=-1;
open($rfh,"<",$inFile)||die(&panic("Cannot Open the file to read $!\n"));
while(my $line = <$rfh>){
    chomp($line);
    if($parse==1 && $line=~m/\s?\=\=\=.*/){
        $parse = 0;

        # Generate the output file and push the filename to array;
        push(@outFiles,&dumpToFile(\@dump,$trigIdx,$fileName));
            
        # reset the array;
        @dump=();
        $trigIdx = -1;
    }
    if($line=~m/\s?root\:\s(\#.*)/){
        $parse=1;
    }
    if($line=~m/\s+?trigger\:\s(\d+)\s\#.*/){
        $trigIdx = $1;
    }
    if($parse){
        push(@dump,$line);
    }
}
close($rfh);


## Print the names of the files
&info("Output file names are: ");
foreach (@outFiles){
    print "\t$_\n";
}

# Parse and generate the .json files
print "\n";
&info("Parsing each output file to generate the .json objects\n");
(system("$scriptsDir/parse_single_dump.pl $_")) foreach(@outFiles);



sub dumpToFile{
    my $ref = shift(@_);
    my $trigger = shift(@_);
    my $outFileName= shift(@_).".trigger_${trigger}";
    open(my $wfh, ">",$outFileName)||die(&panic("Unable to write to the file $!\n"));
    foreach my $entry (@{$ref}){
        print $wfh "$entry\n";
    }
    close($wfh);
    return($outFileName);
}



# sub-routines for output formatting
sub debug{
    if($dbg){
        print("[DEBUG]: ".shift(@_));
    }
}

sub info{
    print("[INFO]: ".shift(@_)."\n");
}

sub panic{
    print("\n[ERROR]: ".shift(@_)."\n\n");
    exit;
}

