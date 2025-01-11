#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;

## first extract the numbers from zsim.out

system("perl /home/mount/zSim/scripts/split_zsim_dump.pl zsim.out");
my @contents = `egrep -A 2 -nrHi "Simulated unhalted cycles" zsim.out.trigger_20000`;

my $infile = "zsim.out.trigger_20000";

my %data = %{from_json(`bzip2 -cdk "$infile.json.bz2"`)};
#my %data = %{from_json(`bzip2 -cdk zsim.out.trigger_20000.json.bz2`)};

my @rdtscCycles;
my $smoothPhaseAccs=0; my $count=0;

open(my $fh , "<", 'run.log') || die("Cannot open run.log. $!\n\n");
while(my $line = <$fh>){
    chomp($line);
    (push(@rdtscCycles,$1)) if ($line=~m/cycles elapsed\: (\d+)/);  
          
    if ($line=~m/smoothedPhaseAccesses\: (\S+)/){
        $smoothPhaseAccs += $1;
        ++$count;
    }  
}

close($fh);

##print "Average smoothedPhase accesses are : ".($smoothPhaseAccs/$count)."\n\n";


my %cumlative=(
    "rdtscCycles" => 0,
    "instrs"      => 0,
    "phases"      => 0,
    "cycles"      => 0,
    "cCyles"      => 0,
    "ipc"         => 0
);

#my @cores = (0..11);
my @cores = (0..3);
   print "core, rdtscCycles, #instrs, #phases, #cycles, #cCyles, ipc\n";
foreach (@cores) {
    my $ref = $data{"root"}{"OCore1"};
    my $instrs = $ref->{"OCore1-$_"}{"instrs"}{"value"};
    my $cycles = $ref->{"OCore1-$_"}{"cycles"}{"value"};
    my $cCycles = $ref->{"OCore1-$_"}{"cCycles"}{"value"};
    my $phases = ceil($cycles/1000);
    my $ipc = sprintf("%0.2f",$instrs/$cycles);

    if($rdtscCycles[$_]){
	    print "OCore1-$_\, $rdtscCycles[$_]\, $instrs\, $phases\, $cycles\, $cCycles, $ipc\n";
    	    $cumlative{"rdtscCycles"} += $rdtscCycles[$_];
    }else{

	    print "OCore1-$_\, \,$instrs\, $phases\, $cycles\, $cCycles, $ipc\n";
    }
    $cumlative{"instrs"} += $instrs;
    $cumlative{"phases"} += $phases;
    $cumlative{"cycles"} += $cycles;
    $cumlative{"cCycles"} += $cCycles;
    $cumlative{"ipc"} += $ipc;
}
print "--------------------------------------------------------\n";
printf("Average:, %d, %d, %d, %d, %d, %0.2f\n",
         ceil($cumlative{"rdtscCycles"}/scalar(@cores)),
         ceil($cumlative{"instrs"}/scalar(@cores)),
         ceil($cumlative{"phases"}/scalar(@cores)),
         ceil($cumlative{"cycles"}/scalar(@cores)),
         ceil($cumlative{"cCycles"}/scalar(@cores)),
         $cumlative{"ipc"}/scalar(@cores)
);
print "--------------------------------------------------------\n";

system("python3 /home/mount/zSim/scripts/parse_bw_updated.py");
system("python3 /home/mount/zSim/scripts/parse_used_mem_bw.py 0 0");
system('egrep -r "# Read requests| rdlat| globalCycles" zsim.out.trigger_20000');


#if($infile=~m/.*\.bz2$/){
#	$|=1;
#	open($fh,"-|","bzip2 -cdk $infile")||die("\n\t[***ERROR***] Cannot open the file $infile to read\n");
#}else{
#	open($fh,"<",$infile) || die("\n\t[***ERROR***] Cannot open the file $infile to read\n");
#}

#my $json_text;
#my $json_text = `bzip2 -cdk zsim.out.trigger_20000.json.bz2`;
#my $jsonOut = from_json(${json_text},{utf8 => 1});
#my $jsonOut = from_json(`bzip2 -cdk zsim.out.trigger_20000.json.bz2`);
#my %data = %{from_json(`bzip2 -cdk zsim.out.trigger_20000.json.bz2`)};

#my %data = %{$jsonOut};

#print Dumper \%data;

