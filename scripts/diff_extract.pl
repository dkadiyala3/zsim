#!/usr/bin/perl
use strict;
use warnings;
use vars;
use Data::Dumper;
use POSIX qw(ceil);
use JSON;

## first extract the numbers from zsim.out

system("perl /home/mount/zSim/scripts/split_zsim_dump.pl zsim.out");
my @contents1 = `egrep -A 2 -nrHi "Simulated unhalted cycles" zsim.out.trigger_20000`;
my @contents0 = `egrep -A 2 -nrHi "Simulated unhalted cycles" zsim.out.trigger_30000`;

my $infile0 = "zsim.out.trigger_30000";
my %data0 = %{from_json(`bzip2 -cdk "$infile0.json.bz2"`)};

my $infile1 = "zsim.out.trigger_20000";
my %data1 = %{from_json(`bzip2 -cdk "$infile1.json.bz2"`)};
#my %data = %{from_json(`bzip2 -cdk zsim.out.trigger_20000.json.bz2`)};

#my @rdtscCycles;
#my $smoothPhaseAccs=0; my $count=0;
#
#open(my $fh , "<", 'run.log') || die("Cannot open run.log. $!\n\n");
#while(my $line = <$fh>){
#    chomp($line);
#    (push(@rdtscCycles,$1)) if ($line=~m/cycles elapsed\: (\d+)/);
#
#    if ($line=~m/smoothedPhaseAccesses\: (\S+)/){
#        $smoothPhaseAccs += $1;
#        ++$count;
#    }
#}
#
#close($fh);

##print "Average smoothedPhase accesses are : ".($smoothPhaseAccs/$count)."\n\n";


my %cumlative=(
    "instrs"      => 0,
    "phases"      => 0,
    "cycles"      => 0,
    "cCyles"      => 0,
    "ipc"         => 0
);

my ($amat0, $amat1) = ("NILL","NILL");
my ($amatRX, $amatTX) = ("NILL","NILL");
my ($bwMem0, $bwMem1) = ("NILL","NILL");
my $meanipc = 0;

my @cores = (0..11);
   print "core, #instrs, #phases, #cycles, #cCyles, ipc\n";
foreach (@cores) {
    my $ref0 = $data0{"root"}{"OCore1"};
    my $ref1 = $data1{"root"}{"OCore1"};
    my $instrs = $ref1->{"OCore1-$_"}{"instrs"}{"value"} - $ref0->{"OCore1-$_"}{"instrs"}{"value"};;
    my $cycles = $ref1->{"OCore1-$_"}{"cycles"}{"value"} - $ref0->{"OCore1-$_"}{"cycles"}{"value"} ;
    my $cCycles = $ref1->{"OCore1-$_"}{"cCycles"}{"value"} - $ref0->{"OCore1-$_"}{"cCycles"}{"value"};
    my $phases = ceil($cycles/1000);
    my $ipc = sprintf("%0.2f",$instrs/$cycles);

    print "OCore1-$_\,$instrs\, $phases\, $cycles\, $cCycles, $ipc\n";

    $cumlative{"instrs"} += $instrs;
    $cumlative{"phases"} += $phases;
    $cumlative{"cycles"} += $cycles;
    $cumlative{"cCycles"} += $cCycles;
    $cumlative{"ipc"} += $ipc;
}
print "--------------------------------------------------------\n";
printf("Average:, %d, %d, %d, %d, %0.2f\n",
         ceil($cumlative{"instrs"}/scalar(@cores)),
         ceil($cumlative{"phases"}/scalar(@cores)),
         ceil($cumlative{"cycles"}/scalar(@cores)),
         ceil($cumlative{"cCycles"}/scalar(@cores)),
         $cumlative{"ipc"}/scalar(@cores)
);
$meanipc = sprintf("%0.2f", $cumlative{"ipc"}/scalar(@cores));
print "--------------------------------------------------------\n";


system("python3 /home/mount/zSim/scripts/parse_used_mem_bw.py used_memory_bandwidth.csv");

my @content = `python3 /home/mount/zSim/scripts/parse_used_mem_bw.py used_memory_bandwidth.csv`;
foreach my $line (@content){
    chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
    ($bwMem0 = $1) if($line=~m/Memory Controller 0.0 - Average BW: (\S+) GB\/s/);
    ($bwMem1 = $1) if($line=~m/Memory Controller 1.0 - Average BW: (\S+) GB\/s/);
}

print "\nmem, rdlat, rd, AMAT(cycles)\n";
print "----------------------------\n";
foreach my $mem ( sort keys(%{$data0{"root"}{"mem"}})){
    if($mem=~m/mem\-\d+/){
      my $ref0 = $data0{"root"}{"mem"}{$mem};
      my $ref1 = $data1{"root"}{"mem"}{$mem};
      my $rdlat = $ref1->{"rdlat"}{"value"} - $ref0->{"rdlat"}{"value"};
      my $rd = $ref1->{"rd"}{"value"} - $ref0->{"rd"}{"value"};
      my $amat = 0;
        ($amat = sprintf("%0.2f",$rdlat/$rd)) if ($rd>0);
      printf("%-4s, %15d, %10d, %4.2f\n", $mem, $rdlat, $rd, $amat);
      #print "$mem, $rdlat, $rd, $amat\n";
        ($amat0 = $amat) if($mem eq "mem-0");
        ($amat1 = $amat) if($mem eq "mem-1")
    }
}
print "\n";
print "CXL, Latency, Accesses, AMAT(cycles)\n";
print "----------------------------\n";
my $ref0 = $data0{"root"}{"CXLinterface"}{"CXL"};
my $ref1 = $data1{"root"}{"CXLinterface"}{"CXL"};
my $totalTX = $ref1->{"memTX"}{"value"} - $ref0->{"memTX"}{"value"};
my $totalRX = $ref1->{"memRX"}{"value"} - $ref0->{"memRX"}{"value"};
my $TXlat = $ref1->{"memTXLatency"}{"value"} - $ref0->{"memTXLatency"}{"value"};
my $RXlat = $ref1->{"memRXLatency"}{"value"} - $ref0->{"memRXLatency"}{"value"};

if($totalRX){
    printf("%-4s, %15d, %10d, %4.2f\n", "RX", $RXlat, $totalRX, ($RXlat/$totalRX));
    $amatRX = sprintf("%0.2f",$RXlat/$totalRX);
}

if($totalTX) {
    printf("%-4s, %15d, %10d, %4.2f\n", "TX", $TXlat, $totalTX, ($TXlat / $totalTX));
    $amatTX = sprintf("%0.2f",$TXlat/$totalTX);
}

#print "TX, $TXlat, $totalTX, ".sprintf("%0.2f",$TXlat/$totalTX)."\n";
#print "RX, $RXlat, $totalRX, ".sprintf("%0.2f",$RXlat/$totalRX)."\n";

print "\n";
print "$amat0, $amat1, $amatRX, $amatTX, $meanipc, $bwMem0, $bwMem1\n";
system `echo "$amat0, $amat1, $amatRX, $amatTX, $meanipc, $bwMem0, $bwMem1" > summary.out`;
print "\n";

exit;


#foreach my $trig (@triggers) {
#    my @array = `egrep -r "# Read requests| rdlat| globalCycles" zsim.out.trigger_${trig}`;
#    foreach my $line (@array) {
#        chomp($line);
#        $line =~ s/\s+//;
#        $line =~ s/\s+$//;
#        ($data{$trig}{$1} = $2)  if ($line =~ m/(rdlat):\s+(\d+)/);
#        ($data{$trig}{$1} = $2)  if ($line =~ m/(rd):\s+(\d+)/);
#        ($data{$trig}{$1} = $2)  if ($line =~ m/(globalCycles):\s+(\d+)/);
#    }
#}
#print "\nrdlat,    rd,    AMAT(cycles)\n";
#my $rdlat = $data{20000}{'rdlat'} - $data{30000}{'rdlat'};
#my $rd = $data{20000}{'rd'} - $data{30000}{rd};
#printf("%d\, %d\, %0.3f\n",$rdlat,$rd,$rdlat/$rd);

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

