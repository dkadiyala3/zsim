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

#include <map>
#include <string>
#include <cmath>
#include "event_recorder.h"
#include "tick_event.h"
#include "timing_event.h"
#include "zsim.h"
#include <functional>

#include "dramsim_mem_ctrl.h"

// Weave phase timing event scheduled by the access function during the bound phase.
class DRAMSimAccEvent : public TimingEvent {
    private:
        DRAMSimMemory* dram;
        bool write;
        Address addr;
        std::string msg;
        uint32_t preDelay, postDelay;
        uint64_t cxlExtraLatencyTX, cxlExtraLatencyRX;
    public:
        uint64_t sCycle;
        DRAMSimAccEvent(DRAMSimMemory* _dram, bool _write,
                        Address& _addr, uint32_t domain,
                        uint32_t _preDelay, uint32_t _postDelay,
                        uint64_t _cxlExtraLatencyTX, uint64_t _cxlExtraLatencyRX
                        ):
                        TimingEvent(_preDelay, _postDelay, domain),
                        dram(_dram), write(_write), addr(_addr),
                        preDelay(_preDelay), postDelay(_postDelay),
                        cxlExtraLatencyTX(_cxlExtraLatencyTX),/* store current cxl queuing latencies*/
                        cxlExtraLatencyRX(_cxlExtraLatencyRX){}

        bool isWrite() const {
            return write;
        }
        Address getAddr() const {
            return addr;
        }

        // Event is executed at the startCycle specified by the thread contention simulation (Weave) phase
        // by enqueueing the memory request into dram queue.
        void simulate(uint64_t startCycle) {
            sCycle = startCycle;
            dram->enqueue(this, startCycle);
        }

        // Function to display more information about the event
        std::string str() override{
            std::stringstream ss;
            ss << "DRAMSimAccEvent scheduled at startCycle: " << sCycle
               << ", iswrite " << write
               << ", addr: " << addr
               << ", predelay: " << preDelay
               << ", postdelay: " << postDelay << "\n";
            return msg;
        }

        // Helpers to return the stored cxl queueing latencies
        uint64_t getCxlExtraLatencyTX(){return this->cxlExtraLatencyTX;}
        uint64_t getCxlExtraLatencyRX(){return this->cxlExtraLatencyRX;}

        // Helpers to return the stored cxl queueing latencies
        uint32_t getPreDelay(){return this->preDelay;}
        uint32_t getPostDelay(){return this->postDelay;}
};

bool DRAMSimMemory::is_rb_addr_mine(Address lineaddr){
    if(nicInfo->isContinuousInjectionEnabled){
        uint64_t rb_base = (uint64_t) nicInfo->nic_elem[0].recv_buf;
        uint64_t rb_top = rb_base + nicInfo->recv_buf_pool_size;
        uint64_t rb_base_line = rb_base >> lineBits;
        uint64_t rb_top_line = rb_top >> lineBits;
        //mem uses address splitter, so apply same to rb addresses
        if(zinfo->useMemSplitAddrs) {
            rb_base_line = rb_base_line / (nicInfo->num_controllers);
            rb_top_line = rb_top_line / (nicInfo->num_controllers);
        }
        if (lineaddr >= rb_base_line && lineaddr <= rb_top_line) {
            return true;
        }
    }else {
        uint64_t num_cores = zinfo->numCores;
        for (int i = 0; i < num_cores; i++) {
            uint64_t rb_base = (uint64_t) nicInfo->nic_elem[i].recv_buf;
            uint64_t rb_top = rb_base + nicInfo->recv_buf_pool_size;
            uint64_t rb_base_line = rb_base >> lineBits;
            uint64_t rb_top_line = rb_top >> lineBits;
            //mem uses address splitter, so apply same to rb addresses
            rb_base_line = rb_base_line / (nicInfo->num_controllers);
            rb_top_line = rb_top_line / (nicInfo->num_controllers);
            if (lineaddr >= rb_base_line && lineaddr <= rb_top_line) {
                return true;
            }
        }
    }
    return false;
}

void DRAMSimMemory::initStats(AggregateStat* parentStat) {
    AggregateStat* memStats = new AggregateStat();
    memStats->init(name.c_str(), "Memory controller stats");
    profReads.init("rd", "Read requests"); memStats->append(&profReads);
    profWrites.init("wr", "Write requests"); memStats->append(&profWrites);
    profTotalRdLat.init("rdlat", "Total latency experienced by read requests"); memStats->append(&profTotalRdLat);
    profTotalWrLat.init("wrlat", "Total latency experienced by write requests"); memStats->append(&profTotalWrLat);

    dirty_evict_ing.init("recv_dirty_evict", "dirty evicted recv lines"); memStats->append(&dirty_evict_ing);
    dirty_evict_egr.init("lbuf_dirty_evict", "dirty evicted lbuf lines"); memStats->append(&dirty_evict_egr);
    nic_ingr_get.init("nic_ingr_get", "dma nic writes"); memStats->append(&nic_ingr_get);
    arrvRdAccs.init("arrvRdAccs", "GETS+GETX reaching mem in bound"); memStats->append(&arrvRdAccs);
    arrvWrAccs.init("arrvWrAccs", "PUTX reaching mem in bound"); memStats->append(&arrvWrAccs);
    total_access_count.init("total_accesses", "count all requests at access method"); memStats->append(&total_access_count);
    rb_dirty_evic_count.init("rb_dirty_evic", "count recv buf dirty evictinos to mem"); memStats->append(&rb_dirty_evic_count);


    latencyHist.init("mlh", "latency histogram for memory requests", NUMBINS); memStats->append(&latencyHist);
    pendingQueueSizeHist.init("pqsizeHist", "histogram for pending queue sizes", NUMBINS); memStats->append(&pendingQueueSizeHist);

    parentStat->append(memStats);
}
void DRAMSimMemory::EstimateBandwidth() {
    // Access Count
    // Parse the controller id from its name
    uint32_t id = std::stoi(name.substr(4).c_str());
    uint64_t totalAccesses = profReads.get() + profWrites.get();

    // lineSize= dramCore->getTransactionSize();  // Somehow this keeps giving zeros randomly in different phases.
    //if(dramCore->getTransactionSize() != 64) {
    //    dmsg("Phase: %ld  mem-%d  TRANSACTION_SIZE: %d", zinfo->numPhases, id, dramCore->getTransactionSize());
    //}
    // std::cout<<"Phase: "<<zinfo->numPhases<<" mem-"<<id<<" TRANSACTION_SIZE: "<<lineSize<<std::endl;

    // Formula to compute the bandwidth:
    // bytes     cycles      1         GiB
    // -----  *  ------  *  ---    =   ----
    // cycle     sec       (10^9)      sec


    float curBandwidth = ((totalAccesses - lastAccesses) * lineSize * cpuFreqHz * 1e-9) / ((zinfo->numPhases - lastPhase) * (zinfo->phaseLength)); //((realTime-lastTime)*0.001);
    float curRdBw = ((profReads.get() - lastRdAcc) * lineSize * cpuFreqHz * 1e-9) / ((zinfo->numPhases - lastPhase) * (zinfo->phaseLength)); //((realTime-lastTime)*0.001);
    float curWrBw = ((profWrites.get() - lastWrAcc) * lineSize * cpuFreqHz * 1e-9) / ((zinfo->numPhases - lastPhase) * (zinfo->phaseLength)); //((realTime-lastTime)*0.001);
    zinfo->usedMemBws[id][0].push_back(curBandwidth);
    zinfo->usedMemBws[id][1].push_back(curRdBw);
    zinfo->usedMemBws[id][2].push_back(curWrBw);

    uint64_t cycles =  (zinfo->numPhases - lastPrintPhase) * zinfo->phaseLength;

    // Print for every million cycles to std:out
    if(cycles >= 1000000) {
        info("phase %ld mem-%d bandwidth in use: %f GB/s",zinfo->numPhases,id,curBandwidth);
        lastPrintPhase = zinfo->numPhases;
        // Also update the arrival rates here itself for every 1000 phases.
        uint64_t arrvTotlAccs = arrvRdAccs.get() + arrvWrAccs.get();
        zinfo->memArrvRatePerMillionCycles[id][0].push_back(arrvTotlAccs - lastPrintPhase_arrvTotlAccs);
        zinfo->memArrvRatePerMillionCycles[id][1].push_back(arrvRdAccs.get() - lastPrintPhase_arrvRdAccs);
        zinfo->memArrvRatePerMillionCycles[id][2].push_back(arrvWrAccs.get() - lastPrintPhase_arrvWrAccs);
        info("phase %ld mem-%d arrival rate per Million cycles: %d",zinfo->numPhases,id,
             zinfo->memArrvRatePerMillionCycles[id][0][zinfo->memArrvRatePerMillionCycles[id][0].size()-1]);
        // update the counts
        lastPrintPhase_arrvTotlAccs = arrvTotlAccs;
        lastPrintPhase_arrvRdAccs = arrvRdAccs.get();
        lastPrintPhase_arrvWrAccs = arrvWrAccs.get();
    }

    // old bandwidth estimation code.
    if(midx<200000-1){
        mem_bwdth[midx++] = curBandwidth;
        mem_bwdth[midx] = 1000000.0;
        if(mem_bwdth==zinfo->mem_bwdth[0]){
            zinfo->mem_bw_len=midx;
        }
    }

    // reset the counters for next print phase.
    lastAccesses = totalAccesses;
    lastRdAcc = profReads.get();
    lastWrAcc = profWrites.get();

    lastPhase = zinfo->numPhases;
}

#define _WITH_DRAMSIM3_
#if defined(_WITH_DRAMSIM2_) || defined(_WITH_DRAMSIM3_) // was compiled with DRAMSIM

// Constructor to initialize the DRAMSim2Memory instance.
DRAMsim2Memory::DRAMsim2Memory(
        std::string& _dramTechIni, std::string& _dramSystemIni,
        std::string& _outputDir, std::string& _traceName,
        uint32_t _capacityMiB, uint64_t _cpuFreqHz,
        uint32_t _controllerSysLatency, uint32_t _domain,
        const g_string& _name, uint32_t _id, CXLInterface* _interface
        ):
        DRAMSimMemory(_name, _id, _domain, _capacityMiB,
                      _controllerSysLatency, _cpuFreqHz,
                      _interface),
        dramTechIni(_dramTechIni), dramSystemIni(_dramSystemIni),
        outputDir(_outputDir), traceName(_traceName){


    // NOTE: this will alloc DRAM on the heap and not the glob_heap, make sure only one process ever handles this
    dramCore = DRAMSim::getMemorySystemInstance(dramTechIni, dramSystemIni, outputDir, traceName, capacityMiB);
    dramCore->setCPUClockSpeed(cpuFreqHz);

    //TransactionCompleteCB *read_cb = new Callback<DRAMSim2Memory, void, unsigned, uint64_t, uint64_t>(this, &DRAMSim2Memory::DRAM_read_return_cb);
    //TransactionCompleteCB *write_cb = new Callback<DRAMSim2Memory, void, unsigned, uint64_t, uint64_t>(this, &DRAMSim2Memory::DRAM_write_return_cb);
    DRAMSim::TransactionCompleteCB *read_cb = new DRAMSim::Callback<DRAMsim2Memory, void, unsigned, uint64_t, uint64_t>(this, &DRAMsim2Memory::DRAM_return_cb);
    DRAMSim::TransactionCompleteCB *write_cb = new DRAMSim::Callback<DRAMsim2Memory, void, unsigned, uint64_t, uint64_t>(this, &DRAMsim2Memory::DRAM_return_cb);
    dramCore->RegisterCallbacks(read_cb, write_cb, nullptr);

    info(" ** Initialized DRAMSim2 memory **");

    // Make sure to add this call in the DRAMSim2 wrappers.
    // add the function call in DRAMsim.h and MultiChannelMemorySystem.h
    // return TRANSACTION_SIZE in the function definition, which is defined in
    // iniReader.cpp as TRANSACTION_SIZE	= JEDEC_DATA_BUS_BITS / 8 * BL;
    lineSize = dramCore->getTransactionSize();


    // Tick event to run the DRAMSim tick by tick in sync with zSim during simulation phase
    TickEvent<DRAMsim2Memory>* tickEv = new TickEvent<DRAMsim2Memory>(this, domain);
    tickEv->queue(0);  // start the sim at time 0
}

uint64_t DRAMsim2Memory::access(MemReq& req) {

    // check if this is a no-record control message.
    bool no_record = ((req.flags) & (MemReq::NORECORD)) != 0;

    if(req.type == CLEAN) {
        *req.state = I;
        return req.cycle;
    }

    if(req.type == CLEAN_S) {
        *req.state = S;
        return req.cycle;
    }

    //Added by Divya
    futex_lock(&statsLock);
    //Recheck, someone may have updated already
    if (zinfo->numPhases > lastPhase) {
        DRAMSimMemory::EstimateBandwidth();
    }
    futex_unlock(&statsLock);

    /*if (nicInfo->ready_for_inj==0xabcd && zinfo->numPhases > lastPhase) {
        futex_lock(&statsLock);
        //Recheck, someone may have updated already
        if (zinfo->numPhases > lastPhase) {
            EstimateBandwidth();
        }
        futex_unlock(&statsLock);
    }*/

    switch (req.type) {
        case PUTS: {
            total_access_count.inc();
            *req.state = I;
            break;
        }
        case PUTX: {
            total_access_count.inc();
            futex_lock(&statsLock);
                arrvWrAccs.inc();
            futex_unlock(&statsLock);
            *req.state = I;

            // NIC related actions
            if (req.type == PUTX) { // PUTS case doesn't break, so add this if
                if (is_rb_addr_mine(req.lineAddr)) {
                    //increment rb dirty eviction count
                    rb_dirty_evic_count.inc();
                }
            }
            break;
        }
        case GETS: {
            total_access_count.inc();
            futex_lock(&statsLock);
                arrvRdAccs.inc();
            futex_unlock(&statsLock);

            // NIC related actions
            if (!(req.flags & MemReq::PKTOUT)) {
                *req.state = req.is(MemReq::NOEXCL) ? S : E;
            }
            break;
        }
        case GETX: {
            total_access_count.inc();
            futex_lock(&statsLock);
            arrvRdAccs.inc();
            futex_unlock(&statsLock);

            // NIC related actions
            if (req.flags & MemReq::PKTIN || req.flags & MemReq::PKTOUT) {
            } else {
                *req.state = M;
            }
            break;
        }
        default: panic("!?");
    }

    uint64_t respCycle = req.cycle + controllerSysLatency; // default response cycle when CXL not enabled
    assert(respCycle > req.cycle);

    if (no_record) {
        return respCycle;
    }

    // For GETS, GETX, and PUTX, need to simulate memory contention in weave phase!
    if (req.type != PUTS /*discard clean writebacks*/) {

        // Get the cacheblock address
        Address addr = req.lineAddr << lineBits; // We use cacheblock granularity for DRAMSim transactions
        bool isWrite = (req.type == PUTX || req.flags & MemReq::PKTIN);

        // Compute the estimated response time here for a read or write request
        // for the bound phase.
        respCycle = req.cycle + (isWrite? minWrLatency : minRdLatency);
        assert(respCycle > req.cycle);



        // If CXL interface is attached, then pass the traffic through it!
        if (interface != nullptr) {
            // Account for the memory access through CXL interface.
            if (isWrite) {
                interface->accessTX(64+16, "mem", "M2S-RwD"); //CPU to Device (M2S Request With Data)
                interface->accessRX(16, "mem","S2M-NDR"); //ack returning from memory. S2M No Data Response
                //interface->accessRX(64); //extra time to return from device
                //info("Interface added %d cycles to write memory access latency.", extraLat);
            } else {
                interface->accessTX(16, "mem", "M2S-Req"); //send request to device (M2S Request)
                interface->accessRX(64+16, "mem","S2M-DRS"); //get cache block back with meta data. S2M Data Response.
                //info("Interface added %d cycles to read memory access latency.", extraLat);
            }

            // Here we add the current Queueing latencies from the CXL interface based on the mem request type
            // Remember, the current queueing latencies reported during this bound phase are computed based on CXL
            // accesses happened during previous bound phase! Refer to CXLInterface::accessTX and CXLInterface::accessRX
            respCycle += isWrite ? interface->currentExtraLatencyTX() :
                                   (interface->currentExtraLatencyTX() + interface->currentExtraLatencyRX());
        }

        // NIC specific functions.
        if (req.type == PUTX) {
            if (req.is(MemReq::INGR_EVCT)) {
                dirty_evict_ing.inc();
            } else if (req.is(MemReq::EGR_EVCT)) {
                dirty_evict_egr.inc();
            }
        }
        if (req.is(MemReq::PKTIN)) {
            nic_ingr_get.inc();
        }

        if(zinfo->eventRecorders[req.srcId]) {
            DRAMSimAccEvent *memEv;
            if(interface != nullptr) {
                memEv = new(zinfo->eventRecorders[req.srcId]) DRAMSimAccEvent((DRAMSimMemory*) this, isWrite, addr,
                                                                              domain,
                                                                              preDelay,
                                                                              (isWrite ? postDelayWr : postDelayRd),
                                                                              interface->currentExtraLatencyTX(),
                                                                              interface->currentExtraLatencyRX());
            }else{
                memEv = new(zinfo->eventRecorders[req.srcId]) DRAMSimAccEvent((DRAMSimMemory*) this, isWrite, addr,
                                                                              domain,
                                                                              preDelay,
                                                                              (isWrite ? postDelayWr : postDelayRd),
                                                                              0,0);
            }
            memEv->setMinStartCycle(req.cycle);
            TimingRecord tr = {addr, req.cycle, respCycle, req.type, memEv, memEv};
            zinfo->eventRecorders[req.srcId]->pushRecord(tr);
        }
    }


    return respCycle;
}
uint32_t DRAMsim2Memory::tick(uint64_t cycle) {
    dramCore->update();
    curCycle++;
    //dmsg("Tick event: StartCycle: %ld  Nextcycle: %ld", cycle, cycle+1);
    return 1;
}

// Issues the memory request to DRAMSim core and places the issued request
// into a tracker for later response!
void DRAMsim2Memory::enqueue(DRAMSimAccEvent* ev, uint64_t cycle) {
    //info("[%s] %s access to %lx added at %ld, %ld inflight reqs", getName(), ev->isWrite()? "Write" : "Read", ev->getAddr(), cycle, inflightRequests.size());
    //dmsg("Adding transaction to DRAMSim. addr: %ld  isWrite: %d  cycle: %ld",ev->getAddr(), ev->isWrite(), cycle);
    if(dramCore->willAcceptTransaction(ev->getAddr())) {
        dramCore->addTransaction(ev->isWrite(), ev->getAddr());
        inflightRequests.insert(std::pair<Address, DRAMSimAccEvent *>(ev->getAddr(), ev));
        ev->hold();
    }
    else {
        warn("Memory transaction queue full at cycle %d! Rescheduling memory event to cycle %d.", cycle, cycle + 1);
        ev->requeue(cycle+1);
    }
}

// DRAMSim callback functions
void DRAMsim2Memory::DRAM_return_cb(uint32_t id, uint64_t addr, uint64_t returnCycle) {

    std::multimap<uint64_t, DRAMSimAccEvent *>::iterator it = inflightRequests.find(addr);
    assert((it != inflightRequests.end()));

    DRAMSimAccEvent *ev = it->second;
    //dmsg("id: %d write: %d addr: %ld startCycle: %ld  currCycle: %ld returnCycle: %ld", id, ev->isWrite(), addr, ev->sCycle, curCycle, returnCycle);

    // Compute the cycle at which DRAMSim callback came in.
    // Remember we do not rely on the DRAMsim's clock, instead we count time on zSim side
    // When the DRAMSim responds with a callback, we lookup the event based on the addr and
    // process the compute the difference between the zsim's clock timestamps for start and done cycles.
    uint64_t doneCycle = curCycle + 1;
    uint32_t lat = 0;

    if (ev->isWrite()) {
        if (interface != nullptr) {
            // Add the cxl queueing latencies stored inside the event to avoid
            // timing issues. Read the git commit message to understand more!
            // For write we ignore the RX path on CXL
            doneCycle += ev->getCxlExtraLatencyTX();
        }

        // Include the preDelay and postDelay of the event to compute the total latency of the request
        lat = (doneCycle + ev->getPreDelay() + ev->getPostDelay()) - ev->sCycle;
        profWrites.inc();
        profTotalWrLat.inc(lat);

    } else {
        if (interface != nullptr) {
            // Add the cxl queueing latencies stored inside the event to avoid
            // timing issues. Read the git commit message to understand more!
            // For read TX and RX paths of CXL are involved
            doneCycle += ev->getCxlExtraLatencyTX() + ev->getCxlExtraLatencyRX();
        }

        // Include the preDelay and postDelay of the event to compute the total latency of the request
        lat = (doneCycle + ev->getPreDelay() + ev->getPostDelay()) - ev->sCycle;
        profReads.inc();
        profTotalRdLat.inc(lat);

        // Also capture the read latency histogram for the memory requests.
        uint32_t bucket = std::min(NUMBINS - 1, lat / BINSIZE);
        latencyHist.inc(bucket, 1);
    }

    // Done processing the event. Release and mark it done and remove it from the tracker.
    ev->release();
    //std::cout<<"id: "<<id<<" write: "<<ev->isWrite()<<" addr: "<<addr<<" doneCycle: "<<doneCycle<<" startCycle: "<<ev->sCycle<<std::endl;

    // Note: Here we only pass the doneCycle to the event, since the timing event's done() and parentDone() functions
    // add the preDelay and postDelay to the doneCycle;
    ev->done(doneCycle);
    inflightRequests.erase(it);
}
/*void DRAMSim2Memory::DRAM_read_return_cb(uint32_t id, uint64_t addr, uint64_t memCycle) {
    std::multimap<uint64_t, DRAMSimAccEvent*>::iterator it = inflightRequests.find(addr);
    assert((it != inflightRequests.end()));
    DRAMSimAccEvent* ev = it->second;

    uint32_t lat = curCycle+1 - ev->sCycle;
    if (ev->isWrite()) {
        profWrites.inc();
        profTotalWrLat.inc(lat);
    } else {
        profReads.inc();
        profTotalRdLat.inc(lat);
        uint32_t bucket = std::min(NUMBINS-1, lat/BINSIZE);
        latencyHist.inc(bucket, 1);
    }

    ev->release();
    ev->done(curCycle+1);
    inflightRequests.erase(it);
    //info("[%s] %s access to %lx DONE at %ld (%ld cycles), %ld inflight reqs", getName(), it->second->isWrite()? "Write" : "Read", it->second->getAddr(), curCycle, curCycle-it->second->sCycle, inflightRequests.size());
}*/
/*
void DRAMSim2Memory::DRAM_read_return_cb(uint32_t id, uint64_t addr, uint64_t memCycle) {
    std::multimap<uint64_t, DRAMSimAccEvent*>::iterator it = inflightRequests.find(addr);
    assert((it != inflightRequests.end()));
    DRAMSimAccEvent* ev = it->second;
    assert_msg(!ev->isWrite(),"Request in not a read complete callback for addr: %lx",ev->getAddr());
    uint64_t doneCycle = curCycle+1;
    if(interface!= nullptr) {
        doneCycle += interface->currentExtraLatencyTX() + interface->currentExtraLatencyRX();
    }
    uint32_t lat = doneCycle - ev->sCycle;
    profReads.inc();
    profTotalRdLat.inc(lat);

    uint32_t bucket = std::min(NUMBINS-1, lat/BINSIZE);
    latencyHist.inc(bucket, 1);
    ev->release();
    ev->done(doneCycle);
    inflightRequests.erase(it);
    //info("[%s] %s access to %lx DONE at %ld (%ld cycles), %ld inflight reqs", getName(), it->second->isWrite()? "Write" : "Read", it->second->getAddr(), curCycle, curCycle-it->second->sCycle, inflightRequests.size());
}
void DRAMSim2Memory::DRAM_write_return_cb(uint32_t id, uint64_t addr, uint64_t memCycle) {
    //Same as read for now
    //DRAM_read_return_cb(id, addr, memCycle);
    std::multimap<uint64_t, DRAMSimAccEvent*>::iterator it = inflightRequests.find(addr);
    assert((it != inflightRequests.end()));
    DRAMSimAccEvent* ev = it->second;
    assert_msg(ev->isWrite(),"Request in not a write complete callback for addr: %lx",ev->getAddr());
    uint64_t doneCycle = curCycle+1;
    if(interface!= nullptr) {
        doneCycle += interface->currentExtraLatencyTX();
    }
    uint32_t lat = doneCycle - ev->sCycle;
    profWrites.inc();
    profTotalWrLat.inc(lat);
    ev->release();
    ev->done(doneCycle);
    inflightRequests.erase(it);
}
*/

// Constructor to initialize the DRAMSim3Memory instance.
DRAMsim3Memory::DRAMsim3Memory(
        std::string& _dramConfig, std::string& _outputDir,
        uint32_t _capacityMiB, uint64_t _cpuFreqHz,
        uint32_t _controllerSysLatency, uint32_t _domain,
        const g_string& _name, uint32_t _id, CXLInterface* _interface
        ):
        DRAMSimMemory(_name, _id, _domain,_capacityMiB,
                      _controllerSysLatency, _cpuFreqHz,
                      _interface),
        dramConfig(_dramConfig), outputDir(_outputDir){


    // NOTE: this will alloc DRAM on the heap and not the glob_heap, make sure only one process ever handles this
    dramCore = dramsim3::GetMemorySystem(
            dramConfig,
            outputDir,
            [this](uint64_t addr) { this->DRAM_return_cb(addr); },
            [this](uint64_t addr) { this->DRAM_return_cb(addr); }
    );

    info("** mem-%d: Initialized DRAMsim3 memory **", id);

    // get the tCK from the DRAMsim3 core
    dramtCKInNs = dramCore->GetTCK();
    info("** mem-%d: DRAM core of clock cycle is %0.3f ns **",id,dramtCKInNs);

    dramFreqHz = (uint64_t)std::ceil(1e9/(dramtCKInNs));
    info("** mem-%d: DRAM core frequency is %ld Hz **",id,dramFreqHz);

    // compute the DRAM to CPU freq ratio
    dramToCPUFreqRatio = (double)dramFreqHz/cpuFreqHz;

    // Return the BUS SiZE which is defined in config file
    memBusBits = dramCore->GetBusBits();
    info("** mem-%d: DRAM bus size in bits %d **", id, memBusBits);

    // Return the burst length which is defined in config file
    dramBurstLength = dramCore->GetBurstLength();
    info("** mem-%d: DRAM burst length is %d **",id, dramBurstLength);

    // Return the mem request size
    lineSize = (memBusBits / 8) * dramBurstLength;
    info("** mem-%d: DRAM memory request size is %d **", id, lineSize);

    // Tick event to run the DRAMSim tick by tick in sync with zSim during simulation phase
    TickEvent<DRAMsim3Memory>* tickEv = new TickEvent<DRAMsim3Memory>(this, domain);
    tickEv->queue(0);  // start the sim at time 0

}

uint64_t DRAMsim3Memory::access(MemReq& req) {

    // check if this is a no-record control message.
    bool no_record = ((req.flags) & (MemReq::NORECORD)) != 0;

    if(req.type == CLEAN) {
        *req.state = I;
        return req.cycle;
    }

    if(req.type == CLEAN_S) {
        *req.state = S;
        return req.cycle;
    }

    //Added by Divya
    futex_lock(&statsLock);
    //Recheck, someone may have updated already
    if (zinfo->numPhases > lastPhase) {
        DRAMSimMemory::EstimateBandwidth();
    }
    futex_unlock(&statsLock);

    /*if (nicInfo->ready_for_inj==0xabcd && zinfo->numPhases > lastPhase) {
        futex_lock(&statsLock);
        //Recheck, someone may have updated already
        if (zinfo->numPhases > lastPhase) {
            EstimateBandwidth();
        }
        futex_unlock(&statsLock);
    }*/

    switch (req.type) {
        case PUTS: {
            total_access_count.inc();
            *req.state = I;
            break;
        }
        case PUTX: {
            total_access_count.inc();
            futex_lock(&statsLock);
            arrvWrAccs.inc();
            futex_unlock(&statsLock);
            *req.state = I;

            // NIC related actions
            if (req.type == PUTX) { // PUTS case doesn't break, so add this if
                if (is_rb_addr_mine(req.lineAddr)) {
                    //increment rb dirty eviction count
                    rb_dirty_evic_count.inc();
                }
            }
            break;
        }
        case GETS: {
            total_access_count.inc();
            futex_lock(&statsLock);
            arrvRdAccs.inc();
            futex_unlock(&statsLock);

            // NIC related actions
            if (!(req.flags & MemReq::PKTOUT)) {
                *req.state = req.is(MemReq::NOEXCL) ? S : E;
            }
            break;
        }
        case GETX: {
            total_access_count.inc();
            futex_lock(&statsLock);
            arrvRdAccs.inc();
            futex_unlock(&statsLock);

            // NIC related actions
            if (req.flags & MemReq::PKTIN || req.flags & MemReq::PKTOUT) {
            } else {
                *req.state = M;
            }
            break;
        }
        default: panic("!?");
    }

    uint64_t respCycle = req.cycle + controllerSysLatency; // default response cycle when CXL not enabled
    assert(respCycle > req.cycle);

    if (no_record) {
        return respCycle;
    }

    // For GETS, GETX, and PUTX, need to simulate memory contention in weave phase!
    if (req.type != PUTS /*discard clean writebacks*/) {

        // Get the cacheblock address
        Address addr = req.lineAddr << lineBits; // We use cacheblock granularity for DRAMSim transactions
        bool isWrite = (req.type == PUTX || req.flags & MemReq::PKTIN);

        // Compute the estimated response time here for a read or write request
        // for the bound phase.
        respCycle = req.cycle + (isWrite? minWrLatency : minRdLatency);
        assert(respCycle > req.cycle);



        // If CXL interface is attached, then pass the traffic through it!
        if (interface != nullptr) {
            // Account for the memory access through CXL interface.
            if (isWrite) {
                interface->accessTX(64+8, "mem", "M2S-RwD"); //CPU to Device (M2S Request With Data)
                interface->accessRX(8, "mem","S2M-NDR"); //ack returning from memory. S2M No Data Response
                //interface->accessRX(64); //extra time to return from device
                //info("Interface added %d cycles to write memory access latency.", extraLat);
            } else {
                interface->accessTX(8, "mem", "M2S-Req"); //send request to device (M2S Request)
                interface->accessRX(64+8, "mem","S2M-DRS"); //get cache block back with meta data. S2M Data Response.
                //info("Interface added %d cycles to read memory access latency.", extraLat);
            }

            // Here we add the current Queueing latencies from the CXL interface based on the mem request type
            // Remember, the current queueing latencies reported during this bound phase are computed based on CXL
            // accesses happened during previous bound phase! Refer to CXLInterface::accessTX and CXLInterface::accessRX
            assert(interface->currentExtraLatencyTX() >= 0);
            assert(interface->currentExtraLatencyRX() >= 0);
            respCycle += isWrite ? interface->currentExtraLatencyTX() :
                         (interface->currentExtraLatencyTX() + interface->currentExtraLatencyRX());
        }

        // NIC specific functions.
        if (req.type == PUTX) {
            if (req.is(MemReq::INGR_EVCT)) {
                dirty_evict_ing.inc();
            } else if (req.is(MemReq::EGR_EVCT)) {
                dirty_evict_egr.inc();
            }
        }
        if (req.is(MemReq::PKTIN)) {
            nic_ingr_get.inc();
        }

        if(zinfo->eventRecorders[req.srcId]) {
            DRAMSimAccEvent *memEv;
            if(interface != nullptr) {
                memEv = new(zinfo->eventRecorders[req.srcId]) DRAMSimAccEvent((DRAMSimMemory*) this, isWrite, addr,
                                                                              domain,
                                                                              preDelay,
                                                                              (isWrite ? postDelayWr : postDelayRd),
                                                                              interface->currentExtraLatencyTX(),
                                                                              interface->currentExtraLatencyRX());
            }else{
                memEv = new(zinfo->eventRecorders[req.srcId]) DRAMSimAccEvent((DRAMSimMemory*) this, isWrite, addr,
                                                                              domain,
                                                                              preDelay,
                                                                              (isWrite ? postDelayWr : postDelayRd),
                                                                              0,0);
            }
            memEv->setMinStartCycle(req.cycle);
            TimingRecord tr = {addr, req.cycle, respCycle, req.type, memEv, memEv};
            zinfo->eventRecorders[req.srcId]->pushRecord(tr);
        }
    }

    return respCycle;
}
uint32_t DRAMsim3Memory::tick(uint64_t cycle) {

    // Here for each CPU tick we need to tick DRAM relative to CPU frequency
    accumulatedFractionalDRAMCycle += dramToCPUFreqRatio; // Accumulate fractional DRAM ticks

    // While accumulatedDRAM is greater than or equal to 1, increment dramTicks
    while(accumulatedFractionalDRAMCycle >= 1.000){
        dramCore->ClockTick();
        accumulatedFractionalDRAMCycle -= 1.0000; // Remove the cycle to account for remaining fractional ticks

        // Keep processing the pending queue if it is not empty
        while(  !pendingQueue.empty() &&
                dramCore->WillAcceptTransaction(pendingQueue.front()->getAddr(),
                                                pendingQueue.front()->isWrite())
             ){

            // DRAM core is ready to accept the transactions
            dramCore->AddTransaction(pendingQueue.front()->getAddr(), pendingQueue.front()->isWrite());
            inflightRequests.insert(std::pair<Address, DRAMSimAccEvent *>(pendingQueue.front()->getAddr(),
                                                                          pendingQueue.front()));

            // Now pop the element from pending Queue
            pendingQueue.pop();
        }

    }

    // Increment the CPU cycle
    curCycle++;
    return 1; // Schedule a tick event for next CPU cycle.
}
// Issues the memory request to DRAMSim core and places the issued request
// into a tracker for later response!
void DRAMsim3Memory::enqueue(DRAMSimAccEvent* ev, uint64_t cycle) {
    //info("[%s] %s access to %lx added at %ld, %ld inflight reqs", getName(), ev->isWrite()? "Write" : "Read", ev->getAddr(), cycle, inflightRequests.size());
    //dmsg("Adding transaction to DRAMSim. addr: %ld  isWrite: %d  cycle: %ld",ev->getAddr(), ev->isWrite(), cycle);
    if( dramCore->WillAcceptTransaction(ev->getAddr(), ev->isWrite()) ) {
        dramCore->AddTransaction(ev->getAddr(), ev->isWrite());
        inflightRequests.insert(std::pair<Address, DRAMSimAccEvent *>(ev->getAddr(), ev));

    }else{
        // dramsim core is full and unable to accept transactions at the moment
        // Push this request into pending queue.
        //warn("DRAMsim3 transaction queue full at cycle %d! Pushing event pending queue. Size: %lu", cycle, pendingQueue.size());
        pendingQueue.push(ev);

        uint32_t bucket = std::min((uint64_t)(NUMBINS - 1), pendingQueue.size() / BINSIZE);
        pendingQueueSizeHist.inc(bucket, 1);
        if(pendingQueue.size()>=400){
            dmsg("Pending Queue size exceeded! Size: %ld Phase: %ld", pendingQueue.size(), zinfo->numPhases);
        }


    }
    ev->hold();
}
// DRAMSim callback functions
void DRAMsim3Memory::DRAM_return_cb(uint64_t _addr) {

    std::multimap<uint64_t, DRAMSimAccEvent *>::iterator it = inflightRequests.find(_addr);
    assert((it != inflightRequests.end()));

    DRAMSimAccEvent *ev = it->second;
    //dmsg("id: %d write: %d addr: %ld startCycle: %ld  currCycle: %ld returnCycle: %ld", id, ev->isWrite(), addr, ev->sCycle, curCycle, returnCycle);

    // Compute the cycle at which DRAMSim callback came in.
    // Remember, DRAMsim3's clock is ticked everytime by the zsim using tick() function.
    // Therefore when the DRAMSim responds with a callback we calculate the cycles taken by DRAMsim
    // by taking the difference between curCycle and event's start cycle.

    uint64_t doneCycle = curCycle+1;
    uint32_t lat = 0;

    if (ev->isWrite()) {
        if (interface != nullptr) {
            // Add the cxl queueing latencies stored inside the event to avoid
            // timing issues. Read the git commit message to understand more!
            // For write we ignore the RX path on CXL
            doneCycle += ev->getCxlExtraLatencyTX();
        }

        // Include the preDelay and postDelay of the event to compute the total latency of the request
        lat = (doneCycle + ev->getPreDelay() + ev->getPostDelay()) - ev->sCycle;
        profWrites.inc();
        profTotalWrLat.inc(lat);

    } else {
        if (interface != nullptr) {
            // Add the cxl queueing latencies stored inside the event to avoid
            // timing issues. Read the git commit message to understand more!
            // For read TX and RX paths of CXL are involved
            doneCycle += ev->getCxlExtraLatencyTX() + ev->getCxlExtraLatencyRX();
        }

        // Include the preDelay and postDelay of the event to compute the total latency of the request
        lat = (doneCycle + ev->getPreDelay() + ev->getPostDelay()) - ev->sCycle;
        profReads.inc();
        profTotalRdLat.inc(lat);

        // Also capture the read latency histogram for the memory requests.
        uint32_t bucket = std::min(NUMBINS - 1, lat / BINSIZE);
        latencyHist.inc(bucket, 1);
    }

    // Done processing the event. Release and mark it done and remove it from the tracker.
    ev->release();

    // Note: Here we only pass the doneCycle to the event, since the timing event's done() and parentDone() functions
    // add the preDelay and postDelay to the doneCycle;
    doneCycle = curCycle+1;
    ev->done(doneCycle);
    inflightRequests.erase(it);
}

#else //no dramsim, have the class fail when constructed
panic("Cannot use DRAMSim2Memory, zsim was not compiled with DRAMSim");
//using std::string;
//
//DRAMSimMemory::DRAMSimMemory(string& dramTechIni, string& dramSystemIni, string& outputDir, string& traceName,
//        uint32_t capacityMB, uint64_t cpuFreqHz, uint32_t _minLatency, uint32_t _domain, const g_string& _name)
//{
//    panic("Cannot use DRAMSim2Memory, zsim was not compiled with DRAMSim");
//}
//
//void DRAMSimMemory::initStats(AggregateStat* parentStat) { panic("???"); }
//uint64_t DRAMSimMemory::access(MemReq& req) { panic("???"); return 0; }
//uint32_t DRAMSimMemory::tick(uint64_t cycle) { panic("???"); return 0; }
//void DRAMSimMemory::enqueue(DRAMSimAccEvent* ev, uint64_t cycle) { panic("???"); }
//void DRAMSimMemory::DRAM_read_return_cb(uint32_t id, uint64_t addr, uint64_t memCycle) { panic("???"); }
//void DRAMSimMemory::DRAM_write_return_cb(uint32_t id, uint64_t addr, uint64_t memCycle) { panic("???"); }

#endif

