/** $lic$
 * Copyright (C) 2012-2015 by Massachusetts Institute of Technology
 * Copyright (C) 2010-2013 by The Board of Trustees of Stanford University
 *
 * This file is part of zsim.
 *
 * zsim is free software; you can redistribute it and/or modify it under the
 * terms of the GNU General Public License as published by the Free Software
 * Foundation, version 2.
 *
 * If you use this software in your research, we request that you reference
 * the zsim paper ("ZSim: Fast and Accurate Microarchitectural Simulation of
 * Thousand-Core Systems", Sanchez and Kozyrakis, ISCA-40, June 2013) as the
 * source of the simulator in any publications that use this software, and that
 * you send us a citation of your work.
 *
 * zsim is distributed in the hope that it will be useful, but WITHOUT ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "simple_core.h"
#include "filter_cache.h"
#include "zsim.h"
#include <iostream>

//NIC buffer variables
//extern UINT64 nic_buffer_addr;
UINT64 nic_buffer_addr=0;
UINT64 buffer_fill_addr=0;

UINT64 simple_count=0;
uint64_t next_packet_count=0;

INT32 buffer_ini_flag=0;
INT32 buffer_ini_flag2=0;

void get_nic_buffer_addr(VOID * ea){
	if (buffer_ini_flag==0)
	{
		//start transmission once buffer_fill is initialized to c0ffee
		if (*static_cast<UINT64*>(ea) == 0xc0ffee ) 
		{
			std::cout<<"PIN observed buffer_fill addr: "<<std::hex<<(UINT64)ea <<std::endl;
			buffer_ini_flag=1;
			//FIXME: hardcoding for now
		//	buffer_fill_addr=0x7fffffffea68;
		//	nic_buffer_addr=0x7fffffffea80;
			buffer_fill_addr = (UINT64)ea;
		}
	}


	if(buffer_ini_flag2==0)
	{
		if (*static_cast<UINT64*>(ea) == 0xdeadbeee ) 
		{
			buffer_ini_flag2++;
			nic_buffer_addr = (UINT64)ea;
			std::cout << "PIN: Got buffer address!: 0x" << std::hex << (UINT64)ea << std::endl;
			

		}
	}	


}


int wqcq_flag=0;
void nic_send_packet(THREADID tid)
{
	if(!wq_valid[tid]) return;
	if(!cq_valid[tid]) return;

	if(wqcq_flag==0)
	{
		wqcq_flag++;
		std::cout<<"NIC_SEND_PACKET: wq_addr:"<<std::hex<<wq_addr[tid]<<std::endl;
	}

	//FIXME: simple count is a testing var. remove when appropriate
	if(simple_count>14) return;
	if(next_packet_count<1000){
		next_packet_count++;
		return;
	}
	next_packet_count=0;

	//TODO: handle head and tail wrap around
	if(*wq_head[tid]>*wq_tail[tid]){
		//UINT64 * in_msg_addr =(UINT64*) wq_addr[tid]+((sizeof(uint64_t)) * (*wq_tail[tid]));
		UINT64 * in_msg_addr =(UINT64*) wq_addr[tid]+( (*wq_tail[tid]));

		std::cout<<"NIC_SEND_PACKET: inMsg_addr: wq["<<*wq_tail[tid]<<"]: "<<in_msg_addr<<std::endl;
		UINT64 incoming_msg = *static_cast<UINT64*>(in_msg_addr); 

		UINT64 out_msg = incoming_msg+0xaabb0000;

		//UINT64 * out_addr = (UINT64*) cq_addr[tid]+((sizeof(uint64_t)) * (*cq_head[tid]));
		UINT64 * out_addr = (UINT64*) cq_addr[tid]+( (*cq_head[tid]));
		*static_cast<UINT64*>((UINT64*)(out_addr)) = out_msg;

		//UINT64 next_cq_head = (*cq_head[tid]);	
		(*wq_tail[tid])++;
		(*cq_head[tid])++;
		std::cout<<"NIC_SEND_PACKET: wq_tail:"<<*wq_tail[tid]<<std::endl;
		std::cout<<"NIC_SEND_PACKET: cq_head:"<<*cq_head[tid]<<std::endl;
	}

	return;

	std::cout<<"write to nic_buffer"<<std::endl;
	
	*static_cast<UINT64*>((UINT64*)(nic_buffer_addr)) = simple_count;
	*static_cast<UINT64*>((UINT64*)(buffer_fill_addr)) = 0xaabb;
	//*static_cast<UINT64*>((UINT64*)(hack_addr)) = simple_count;
	simple_count++;
}



void nic_send_packet()
{
	//start transmission once buffer_fill is initialized to c0ffee
	if(buffer_ini_flag2<1) return;
	if(buffer_ini_flag<1) return;
	
	//FIXME: simple count is a testing var. remove when appropriate
	if(simple_count>14) return;
	if(next_packet_count<1000){
		next_packet_count++;
		return;
	}
	next_packet_count=0;


	std::cout<<"write to nic_buffer"<<std::endl;
	
	*static_cast<UINT64*>((UINT64*)(nic_buffer_addr)) = simple_count;
	*static_cast<UINT64*>((UINT64*)(buffer_fill_addr)) = 0xaabb;
	//*static_cast<UINT64*>((UINT64*)(hack_addr)) = simple_count;
	simple_count++;
}


SimpleCore::SimpleCore(FilterCache* _l1i, FilterCache* _l1d, g_string& _name) : Core(_name), l1i(_l1i), l1d(_l1d), instrs(0), curCycle(0), haltedCycles(0) {
}

void SimpleCore::initStats(AggregateStat* parentStat) {
    AggregateStat* coreStat = new AggregateStat();
    coreStat->init(name.c_str(), "Core stats");
    auto x = [this]() -> uint64_t { assert(curCycle >= haltedCycles); return curCycle - haltedCycles; };
    auto cyclesStat = makeLambdaStat(x);
    cyclesStat->init("cycles", "Simulated cycles");
    ProxyStat* instrsStat = new ProxyStat();
    instrsStat->init("instrs", "Simulated instructions", &instrs);
    coreStat->append(cyclesStat);
    coreStat->append(instrsStat);
    parentStat->append(coreStat);
}

uint64_t SimpleCore::getPhaseCycles() const {
    return curCycle % zinfo->phaseLength;
}

void SimpleCore::load(Address addr) {
    curCycle = l1d->load(addr, curCycle);
	//get_nic_buffer_addr((void*)addr);
	//nic_send_packet();
}

void SimpleCore::store(Address addr) {
    curCycle = l1d->store(addr, curCycle);
	//get_nic_buffer_addr((void*)addr);
}

void SimpleCore::bbl(Address bblAddr, BblInfo* bblInfo) {
    //info("BBL %s %p", name.c_str(), bblInfo);
    //info("%d %d", bblInfo->instrs, bblInfo->bytes);
    instrs += bblInfo->instrs;
    curCycle += bblInfo->instrs;

    Address endBblAddr = bblAddr + bblInfo->bytes;
    for (Address fetchAddr = bblAddr; fetchAddr < endBblAddr; fetchAddr+=(1 << lineBits)) {
        curCycle = l1i->load(fetchAddr, curCycle);
    }
}

void SimpleCore::contextSwitch(int32_t gid) {
    if (gid == -1) {
        l1i->contextSwitch();
        l1d->contextSwitch();
    }
}

void SimpleCore::join() {
    //info("[%s] Joining, curCycle %ld phaseEnd %ld haltedCycles %ld", name.c_str(), curCycle, phaseEndCycle, haltedCycles);
    if (curCycle < zinfo->globPhaseCycles) { //carry up to the beginning of the phase
        haltedCycles += (zinfo->globPhaseCycles - curCycle);
        curCycle = zinfo->globPhaseCycles;
    }
    phaseEndCycle = zinfo->globPhaseCycles + zinfo->phaseLength;
    //note that with long events, curCycle can be arbitrarily larger than phaseEndCycle; however, it must be aligned in current phase
    //info("[%s] Joined, curCycle %ld phaseEnd %ld haltedCycles %ld", name.c_str(), curCycle, phaseEndCycle, haltedCycles);
}


//Static class functions: Function pointers and trampolines

InstrFuncPtrs SimpleCore::GetFuncPtrs() {
    return {LoadFunc, StoreFunc, BblFunc, BranchFunc, PredLoadFunc, PredStoreFunc, FPTR_ANALYSIS, {0}};
}

void SimpleCore::LoadFunc(THREADID tid, ADDRINT addr) {
    static_cast<SimpleCore*>(cores[tid])->load(addr);
	nic_send_packet(tid);
}

void SimpleCore::StoreFunc(THREADID tid, ADDRINT addr) {
    static_cast<SimpleCore*>(cores[tid])->store(addr);
}


void SimpleCore::PredLoadFunc(THREADID tid, ADDRINT addr, BOOL pred) {
    if (pred){
		static_cast<SimpleCore*>(cores[tid])->load(addr);
		nic_send_packet(tid);
	}
}

void SimpleCore::PredStoreFunc(THREADID tid, ADDRINT addr, BOOL pred) {
    if (pred) static_cast<SimpleCore*>(cores[tid])->store(addr);
}

void SimpleCore::BblFunc(THREADID tid, ADDRINT bblAddr, BblInfo* bblInfo) {
    SimpleCore* core = static_cast<SimpleCore*>(cores[tid]);
    core->bbl(bblAddr, bblInfo);

    while (core->curCycle > core->phaseEndCycle) {
        assert(core->phaseEndCycle == zinfo->globPhaseCycles + zinfo->phaseLength);
        core->phaseEndCycle += zinfo->phaseLength;

        uint32_t cid = getCid(tid);
        //NOTE: TakeBarrier may take ownership of the core, and so it will be used by some other thread. If TakeBarrier context-switches us,
        //the *only* safe option is to return inmmediately after we detect this, or we can race and corrupt core state. If newCid == cid,
        //we're not at risk of racing, even if we were switched out and then switched in.
        uint32_t newCid = TakeBarrier(tid, cid);
        if (newCid != cid) break; /*context-switch*/
    }
}

