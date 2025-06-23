#! usr/bin/perl
use strict;
use warnings;
use diagnostics;
use vars;
use Data::Dumper;
use List::MoreUtils qw(uniq);

my $globalBatches = $ARGV[0];

## This script just extracts the data from completed runs and reports them
## 

my ($path, $scriptsDir, %data, @configs, @bws);

chomp($scriptsDir = `realpath $0 | xargs dirname`);
#print "$scriptsDir\n";

## collect the list of all the files in this path
my @files = `find ./* -iname \"EndToEnd\.csv\"`;
print @files;

# Now process each file and store the contents into a hash
foreach my $file (@files){
	chomp($file);
	(my $tag = $1) if ($file =~ m/.\/(.*)\/astra_allreduce_analytical\/EndToEnd\.csv/);
	print "File: $file  Tag: $1\n";
	my @pathTokens = split(/\//,$tag);

	my ($fwdComp, $wgComp, $igComp, $fwdExpComm, $wgExpComm, $igExpComm);
	open(my $fh, "<", $file)||die("Cannot open the file to read. $!\n");
	while(my $line = <$fh>){
		chomp($line); $line=~s/^\s+//; $line=~s/\s+$//;
		#print "Line: ->$line<--\n";
		my @contents = split(/\,/,$line);
		next if(scalar(@contents)==0);
		next if($contents[0] eq "");
		#print "@contents\n";
		$fwdComp += $contents[2];
		$wgComp += $contents[3];
		$igComp += $contents[4];
		$fwdExpComm += $contents[5];
		$wgExpComm += $contents[6];
		$igExpComm += $contents[7];
	}
	my @finalValues = ($fwdComp,$wgComp,$igComp,$fwdExpComm,$wgExpComm,$igExpComm);	
	my $total =0;
	($total += $_) foreach(@finalValues);
	push(@finalValues,$total);
	print "total: $total\n";

	$data{$pathTokens[0]}{$pathTokens[1]} = \@finalValues;
	push(@configs,$pathTokens[0]);
	push(@bws,$pathTokens[1]);
	close($fh);
	print "\n";

}


## find unique and sort the configs and bws.
@configs = sort {($b=~/MP(\d+)_DP\d+/)[0] <=> ($a=~m/MP(\d+)_DP\d+/)[0]} (uniq @configs);
@bws = sort {($b=~/BW(\d+)/)[0] <=> ($a=~m/BW(\d+)/)[0]} (uniq @bws);

print "sorted configs: @configs\n";
print "sorted bandwidths: @bws\n";

#print Dumper \%data;
# Generate final report:
# print the final values.
open(my $wh, ">", "summary.csv");
print $wh "config\,bandwidth\,fwd_compute\,wg_compute\,ig_comp\,fwd_Exp_Comm\,wg_Exp_Comm\,ig_Exp_Comm\,total (in us)\n";

foreach my $config (sort {($b=~/MP(\d+)_DP\d+/)[0] <=> ($a=~m/MP(\d+)_DP\d+/)[0] } keys %data){
	foreach my $bw (sort {($b=~/BW(\d+)/)[0] <=> ($a=~m/BW(\d+)/)[0] } keys %{$data{$config}}) {
		my @values = @{$data{$config}{$bw}};
		print $wh "$config\,$bw\,";
		(print $wh sprintf("%.2f",$_)."\,") foreach(@values);
		print $wh "\n";
	}
}
close($wh);


## Gather all the runtime/batch and normalize it.
my @runtimePerBatch;
my $row = 0;
my @totalRuntimes;

foreach my $config (@configs){
	my @runtimes;
	my $DP;
	if($config=~m/MP\d+\_DP(\d+)/i){
		$DP = $1;
	}else{
		print "ERROR: Cannot find the DP value in $config!! \n\n"; exit;
	}
	foreach my $bw (@bws){
		my @values = @{$data{$config}{$bw}};
		#push(@totalRuntimes,sprintf("%.3f",($values[-1]/(32*$DP))));
		push(@runtimes,($values[-1]/($globalBatches)));
	}
	@{runtimePerBatch}[$row]=\@runtimes;
	push(@totalRuntimes,@runtimes);
	$row++;
}

## Normalize to the the lowest values.
my @normRuntimePerBatch;
my $lowestRuntimePerBatch=0;
my @sorted = sort {$a <=> $b} @totalRuntimes;
print "@sorted\n";
while($lowestRuntimePerBatch == 0){
	$lowestRuntimePerBatch = shift(@sorted);
}

print "lowest runtime/batch = $lowestRuntimePerBatch\n";
print "Num configs: ".scalar(@runtimePerBatch)."  Num BWs: ".scalar(@runtimePerBatch)."\n";
foreach my $row (0..scalar(@configs)-1){
	foreach my $col (0..scalar(@bws)-1){
		$normRuntimePerBatch[$row][$col] = $runtimePerBatch[$row][$col]/$lowestRuntimePerBatch;
	}
}


open($wh, ">", "heatmap.csv")||die("Error! Cannot open a file to write!");
print $wh "\,";
print $wh ("$_\,") foreach(@bws);
print $wh "\n";

foreach my $row (0..scalar(@configs)-1){
	print $wh "$configs[$row]\,";
	foreach my $col (0..scalar(@bws)-1){
		print $wh sprintf("%0.3f",$normRuntimePerBatch[$row][$col])."\,";
	}
		print $wh "\n";
}

close($wh);

print "\nDumped ./summary.csv\n";
print "Dumped ./heatmap.csv\n\n";

#print Dumper \%data;
#print Dumper \@runtimePerBatch;
#print Dumper \@totalRuntimes;
#print Dumper \@normRuntimePerBatch;
