#!/usr/bin/perl

## ===================================================================================
## Copyright (C) 2024-2027 by Georgia Institute of Technology
## Copyright (C) 2024-2024 by The Board of Trustees of University System of Georgia.
## This program you can redistribute it and/or modify it under the
## terms of the GNU General Public License as published by the Free Software
## Foundation, version 2.
## This program is distributed in the hope that it will be useful, but WITHOUT ANY
## WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
## FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
## details.
## You should have received a copy of the GNU General Public License along with
## this program. If not, see <http://www.gnu.org/licenses/>.
## ======================================================================================

use strict;
use warnings;
use vars;
use Data::Dumper;
use POSIX qw();
use JSON;

# ======================================================================================= #
# 
# Created by: Divya Kiran Kadiyala (dkadiyala3@gatech.edu)
# Created on: February 28, 2024
# Description: 
# This script is used to parse the results for a single zsim.out dump and convert it into 
# a JSON file for later processing.
# Input: zsim.out (single dump)
# output: zsim.out.json
# For any questions or queries please contact Divya Kiran Kadiyala, NArSyL lab
# ======================================================================================= #


# The high-level idea is to parse the zsim.out line-by-line and store it into a nested hashmap
# Later convert the nested hashmap into a json file.
# Perl JSON::to_decode provides a method to read a json and convert back to hashmap.
# We use a stack to track the depth of parent node and leaf node contents while processing zsim.out 

# Global variables
my $dbg=0; # **NOTE** Enable this for detailed debug prints!

my %data; # Hashmap to store the processed contents
my $file = $ARGV[0]; chomp($file);  
&info("Input Filename is $file");

## Parse zsim.out and store into a Hashmap.
%data = %{&parseToHashMap($file)};
(print Dumper \%data) if ($dbg);

## Now we convert the parsed data from hashmap into JSON format and print it to output file.
chomp(my $fileName = `basename $file`);
&convertToJsonFormat(\%data,$fileName);
exit;



#### Sub-routines
sub parseToHashMap{
    my $file = shift(@_);
    
    my %hashMap; 
    my $curRef = \%hashMap; # pointer to local Hashmap. Initialized to top most node.
    my @stack; # Array to use as stack to for tracking the depth of levels
    my ($curLvl,$preLvl) = (0,0); # Trackers to identify the depth. 

    # Open the file to parse
    open(my $fh,"<",$file) || die(&panic("Cannot open the file to read"));
    while(my $line = <$fh>){
    	# Pre-processing
    	chomp($line);  # remove newline character, if any
    	next if $line =~m/^\#.*/; # skip if the line starts with "#" symbol
    	next if $line =~m/^\=\=\=/; # skip if the line starts with "===" 
    
    	# Process each line from the zsim.out
    
    	if($line=~m/^(\S+)\:\s(\#.*)$/) # start of root section. top most node
    	{
    		# Match the line for root. format |<key>:<space><desc>|
    		# e.g. |root: # Stats|
    		my ($key, $val, $desc) = ($1,"",$2);  # parse contents
    		
    		&debug("\n");
    		&debug("[ROOTNODE] curLvl: $curLvl, preLvl: $preLvl, key: $key, val: $val\n");
    		&debug("[ROOTNODE] before pop: @stack\n");
    
    
    		$curRef->{$key}{"desc"} = $desc;  # At the current reference (level 0), insert a leaf node with desc.
    		push(@stack,$curRef->{$key});     # Push the reference to the leaf node onto stack (for Level 1);
    		$curRef = $curRef->{$key};        # Update the current reference to point to leaf node		
    		$preLvl = $curLvl;                # Update the level for next iteration.
    
    		&debug("[ROOTNODE] after insertion: @stack\n");
    	}
        elsif($line=~m/^(\s*)(\S+)\:\s(\d+)\s?(\#.*)?/) # a leaf section
        {
    		# Match the line for leaf sections.  format |<spaces><key>:<space><value><spaces><desc>|
    		# e.g. are 
    		#      | init: 453945941| 
    		#      | uops: 4457886 # Retired micro-ops|
    		#      | trigger: 2 # Reason for this stats dump| <-- This is bit ambiguous leaf node
    		
    		my ($key, $val, $desc) = ($2,$3,$4);  # parse contents
    		$curLvl = length($1);	# current level is determined by number of leading spaces
    		
    		&debug("\n");
    		&debug("[LEAFNODE] curLvl: $curLvl, preLvl: $preLvl, key: $key, val: $val\n");		
    		&debug("[LEAFNODE] before pop: @stack\n");
    		
    		# create a new hash for leaf node
    		my %newHash;
    		$newHash{$key}{"desc"} = $desc;
    		$newHash{$key}{"value"} = $val;	
    
    
    		if($curLvl < $preLvl) # current level < previous level
    		{
    			# If current level is less than previous level,
    			# then we need to traverse back to the node
    			# at the current level on stack.
    			# e.g. lines are:
    			# |  weave: 17866254586|                      <-- Parent node [ Level n+1 ]
                # |  ff: 962532409|                           <-- Leaf node   [ Level n+1 ]
                # | trigger: 2 # Reason for this stats dump|  <-- Leaf node   [ Level n ]
    			
    			# Pop the stack to get to the right level.
                # e.g. Say, if we are at level 2 and previous level is at 3, then we 
                # pop stack by 2 times to get to the parent node of current level, which is 1.
    
    			for(my $i=0; $i<=$preLvl-$curLvl; ++$i){
    				$curRef = pop(@stack);
    			}				
    			&debug("[LEAFNODE] after pop: @stack\n");
    
    			# Now, the current reference is at right parent node.
    			# Earlier, the pop operation removed the node from stack.
    			# Therefore, before we modify parent node, first push it 
    			# onto stack (required for future leaf nodes), and then 
    			# append the leaf hash node to the parent node.
    			push(@stack,$curRef);
    			%{$curRef} = (%{$curRef},%newHash);
    			#push(@stack,$curRef->{$key});  # DO NOT push the leaf node reference onto stack!
    			#$curRef = $curRef->{$key};     # DO NOT update the current reference to leaf node yet!
    			$preLvl = $curLvl;
    			&debug("[LEAFNODE] after push: @stack\n");
    		}
    		else  # current level >= previous level
            {	
    	      	# If current level is either same or greater than previous level, 
    	      	# then just append the leaf node at current level 
    	      	# to the parent node. e.g. lines are
    	      	# |time: # Simulator time breakdown|   <-- Parent node [ Level n ]
    	      	# | init: 453945941|                   <-- Leaf node   [ Level n+1 ]
    	     	# | bound: 10267725589|                <-- Leaf node   [ Level n+1 ]
    	      	%{$curRef} = (%{$curRef},%newHash);
    	      	#push(@stack,$curRef->{$key}); # DO NOT push the leaf node hash reference onto stack!
    	      	#$curRef = $curRef->{$key};    # DO NOT update the current reference to leaf node yet!
    	      	$preLvl = $curLvl;	           # update the level for next iteration.
            }
    
    		&debug("[LEAFNODE] after Insertion: @stack\n");
    	}
    	elsif($line=~m/^(\s*)(\S+)\:\s(\#.*)$/) # a sub-section
    	{
    		# Match the line for sub-sections.  format |<spaces><key>:<space><desc>|
    		# e.g. are 
    		#      | contetion: # Contention simulation stats| 
    		#      | time: # Simulator time breakdown|
    		#      |  NicInCore: # Core stats|
            #      |   NicInCore-0: # Core stats| 
    
    		my ($key, $val, $desc) = ($2,"",$3);
    		$curLvl = length($1);		
    
    		&debug("\n");
    		&debug("[SUBSECTION] curLvl: $curLvl, preLvl: $preLvl, key: $key, val: $val\n");	
    		&debug("[SUBSECTION] before pop: @stack\n");
    		
    		my %newHash;
    		$newHash{$key}{"desc"} = $desc;
    		
    		if($curLvl < $preLvl){ # current level < previous level
    			# If current level is less than previous level,
    			# then we need to traverse back to the node
    			# at the current level on stack.
    			# e.g. lines are:
    			# | contention: # Contention simulation stats|          <-- sub-section node   [ Level n ]
                # |  domain-0: # Domain stats|                          <-- sub-section node   [ Level n+1 ]
       			# |   time: 16738114987 # Weave simulation time|        <-- Leaf node          [ Level n+2 ]
    			# | time: # Simulator time breakdown|                   <-- sub-section node   [ Level n ]
    				
    			# Pop the stack to get to the right level.
    			# e.g. Say, if we are at level 1 and previous level is at 3, then we pop stack by 3 times to get to 
    			# the parent node of current level, which is 1.
    			for(my $i=0; $i<=$preLvl-$curLvl; ++$i){
    				$curRef = pop(@stack);
    			}	
    			&debug("[SUBSECTION] after pop: @stack\n");
    
    			# Now, the current reference is at right parent node.
    			# Earlier, the pop operation removed the node from stack.
    			# Therefore, before we modify parent node, first push it 
    			# onto stack (required for future leaf nodes), and then 
    			# append the leaf hash node to the parent node.
    			push(@stack,$curRef);
    
    			%{$curRef} = (%{$curRef},%newHash);   # At the current reference, insert the sub-section node
    			push(@stack,$curRef->{$key});         # Push the sub-section node reference onto stack!
    			$curRef = $curRef->{$key};            # Update the reference to sub-section node.
    			$preLvl = $curLvl;                    # update the level for next iteration.
    
    			&debug("[SUBSECTION] after insertion: @stack\n");
    		}
    		else # current level >= previous level
    		{
    	      	# If current level is either same or greater than previous level, 
    	      	# then just append the sub-section node at current level 
    	      	# to the parent node. e.g. lines are
    			# | contention: # Contention simulation stats|          <-- sub-section node   [ Level n ]
    			# |  domain-0: # Domain stats|                          <-- sub-section node   [ Level n+1 ]
    			# |   time: 16738114987 # Weave simulation time|        <-- Leaf node          [ Level n+2 ]
    			%{$curRef} = (%{$curRef},%newHash);  # At the current reference, insert the sub-section node
    			push(@stack,$curRef->{$key});        # Push the sub-section node reference onto stack!
    			$curRef = $curRef->{$key};           # Update the reference to sub-section node.
    			$preLvl = $curLvl;                   # update the level for next iteration.
    		}
    		
    		&debug("[SUBSECTION] after insertion: @stack\n");
    	}
    }
    close($fh); # Close the read file handle.

    # return the reference to the Hashmap
    return(\%hashMap);
}
sub convertToJsonFormat{
    my $ref    = shift(@_);
    my $outfile = shift(@_);
    chomp($outfile = "${outfile}.json");

    open (my $wh, ">", $outfile) || die(&panic("Cannot open the file to write $!"));
    my $json_data = to_json($ref, {pretty => 1});
    print $wh "$json_data\n";
    close ($wh);
    
    # Compress the json file to .bz2 frmat
    system("bunzip2 -zf $outfile");
    &info("Output Filename is ${outfile}.bz2\n");
    #print "$json_data\n";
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









































































































