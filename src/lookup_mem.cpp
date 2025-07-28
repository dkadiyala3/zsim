//
// Created by dkadiyala3 on 12/31/24.
//

#include "lookup_mem.h"
#include "zsim.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <iomanip>
#include <cmath>
#include "ooo_core.h"

bool LookupMemory::is_rb_addr_mine(Address lineaddr){
    if(nicInfo->isContinuousInjectionEnabled){
        uint64_t rb_base = (uint64_t) nicInfo->nic_elem[0].recv_buf;
        uint64_t rb_top = rb_base + nicInfo->recv_buf_pool_size;
        uint64_t rb_base_line = rb_base >> lineBits;
        uint64_t rb_top_line = rb_top >> lineBits;
        if(zinfo->useMemSplitAddrs) {
            //mem uses address splitter, so apply same to rb addresses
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
bool LookupMemory::verifyDemandRange(double stepSize) {
    if (!demandLatencyMap.empty()){
        for (double demand = 0.0; demand <= 100.0; demand += stepSize) {
            if (demandLatencyMap.find(demand) == demandLatencyMap.end()) {
                warn("Missing demand value for: %0.2f %%",demand);
                return false;
            }
        }
        return true;
    }
    return false;
}
void LookupMemory::processFile(const std::string& filePath){

    std::ifstream inputFile(filePath);
    std::string line;
    double demand, latency;

    // Verify if the input file is accessible or not.
    if (!inputFile.is_open()) {
        panic("Error opening file: %s", filePath.c_str());
    }

    // Read line-by-line from the file
    while (std::getline(inputFile, line)) {
        // Ignore empty lines and lines starting with '#'
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // Read the demand % and the latency values.
        std::istringstream lineStream(line);
        lineStream >> demand >> latency;

        // Check if the latency value is missing (assuming it's a valid number)
        if (lineStream.fail()) {
            panic("Missing or invalid latency value at demand: %0.2f %%",demand);
        }

        // Check if the demand value already exists in the map and insert
        auto result = demandLatencyMap.find(demand);
        if (result==demandLatencyMap.end()){
            demandLatencyMap.emplace(demand,latency);
        }else{
            panic("Duplicate value found for demand: %0.2f with latency: %0.2f %%",demand,latency);
        }
    }

    // Verify that all demand values from 0 to 100 with step size 0.5 are present
    if (!verifyDemandRange(stepSize)) {
        panic("Not all demand values from 0.0%% to 100.0%% are present in the input file! Please check again");
    }

    // If everything is correct, print the map content
    //std::cout << "Demand(%)  Latency(ns)" << std::endl;
    //for (const auto& entry : demandLatencyMap) {
    //    std::cout << std::fixed << std::setprecision(1) << entry.first << " " << entry.second << std::endl;
    //}

    inputFile.close();
}
void LookupMemory::profilePage(MemReq &req) {
    // Shift the lineAddress by another 6 bits to get page address.(cacheline size is 64 bytes)
    uint64_t pageAddr = req.lineAddr>>6;
    if(zinfo->cacheWarmedUp) {
        switch (req.type) {
            // count the page writes.
            // Only dirty writebacks are actual writebacks to memory.
            case PUTX: {
                this->memPageStats.enqueuePage(pageAddr, pagestats_::AccessType::write);
                break;
            }
                // count the page reads.
            case GETS:
            case GETX: {
                this->memPageStats.enqueuePage(pageAddr, pagestats_::AccessType::read);
                break;
            }
            default: {
                // ignore all other things;
            }
        }
    }
}


LookupMemory::LookupMemory(uint32_t _id, const g_string &_name, const g_string &_tech,
                           const g_string& _filePath, const double _stepSize,
                           uint32_t _requestSize, double _utilityPerc,
                           uint64_t _sysFreqHz, CXLInterface *_interface, bool _isFixedLatency)
                           : id(_id), name(_name), tech(_tech), filePath(_filePath),
                             stepSize(_stepSize), requestSize(_requestSize), sysFreqHz(_sysFreqHz),
                             utilityPerc(_utilityPerc),
                             interface(_interface),
                             isFixedLatency(_isFixedLatency),
                             memPageStats(_name) {
    // Process the input File here
    if (!filePath.empty()){
        // Process the input file path.
        processFile(filePath.c_str());
    }


    if(tech=="DDR5-4800"){ /* Theoretical Peak BW is 38.4 GB/s */
        availableBw = 38.4 * 1e9 * utilityPerc / 100.0; // Unit is Bytes/sec
    }
    else if(tech == "DDR4-3200"){ /* Theoretical Peak BW is 25.6 GB/s */
        availableBw = 25.6 * 1e9 * utilityPerc / 100.0; //Unit is Bytes / sec
    }else{
        panic("Cannot find the technology parameter!");
    }

    // Assign zero load latency in cycles. (seconds * (cycles/sec));
    zeroLoadLatency = (uint32_t)(demandLatencyMap[0.0] * 1e-9 * sysFreqHz); // unit is cycles

    smoothedPhaseAccesses = 0.0;
    smoothedPhaseReads = 0.0;
    smoothedPhaseWrites = 0.0;

    curPhaseAccesses = 0;
    curPhaseReads = 0;
    curPhaseWrites = 0;

    curLatencyInCycles = zeroLoadLatency;

    lastPhase = 0;
    lastPrintPhase = 0;

    futex_init(&updateLock);
    futex_init(&pageProfileLock);
    std::cout<<std::endl;
    info("%s : Instantiated a %s Lookup Memory with unloaded latency of %d cycles at %0.2f%% utilization ( %0.2f GB/s)!",
                                                                name.c_str(), tech.c_str(),zeroLoadLatency, utilityPerc, availableBw/1e9);

    controllerSysLatency = 0; // For now keep this as dummy
    info("Memory controller Roundtrip system latency: %d", controllerSysLatency);

    minInterfaceLatencyPerDirection = 0; // To account for the cases where CXL interface is not enabled!
    if(interface != nullptr) {
        minInterfaceLatencyPerDirection = interface->getUnloadedLat(); // Additional CXL bus latency.
    }

    minRdLatency = minInterfaceLatencyPerDirection + controllerSysLatency + minInterfaceLatencyPerDirection;
    minWrLatency = minInterfaceLatencyPerDirection + controllerSysLatency;
    preDelay = minInterfaceLatencyPerDirection + controllerSysLatency;
    postDelayRd = minRdLatency - preDelay;
    postDelayWr = 0;

    // Link the local trackers to the global handlers in zinfo struct.
    zinfo->memPageStats[id] = &(this->memPageStats);
}

void LookupMemory::initStats(AggregateStat *parentStat) {
    AggregateStat* memStats = new AggregateStat();
    memStats->init(name.c_str(), "Memory controller stats");
    profReads.init("rd", "Read requests"); memStats->append(&profReads);
    profWrites.init("wr", "Write requests"); memStats->append(&profWrites);
    profTotalRdLat.init("rdlat", "Total latency experienced by read requests"); memStats->append(&profTotalRdLat);
    profTotalWrLat.init("wrlat", "Total latency experienced by write requests"); memStats->append(&profTotalWrLat);
    profUpdates.init("latUpdates", "Number of latency updates"); memStats->append(&profUpdates);
    profClampedLoads.init("clampedLoads", "Number of updates where the load was clamped to 95%"); memStats->append(&profClampedLoads);
    latencyHist.init("memlathist", "latency histogram for memory requests", NUMBINS); memStats->append(&latencyHist);
    readLatencyHist.init("rdlathist", "latency histogram for memory reads", NUMBINS); memStats->append(&readLatencyHist);
    writeLatencyHist.init("wrlathist", "latency histogram for memory writes", NUMBINS); memStats->append(&writeLatencyHist);
    dirty_evict_ing.init("recv_dirty_evict", "dirty evicted recv lines"); memStats->append(&dirty_evict_ing);
    dirty_evict_egr.init("lbuf_dirty_evict", "dirty evicted lbuf lines"); memStats->append(&dirty_evict_egr);
    nic_ingr_get.init("nic_ingr_get", "dma nic writes"); memStats->append(&nic_ingr_get);
    parentStat->append(memStats);
}
void LookupMemory::EstimateBandwidth() {

}
void LookupMemory::updateLatency() {
    if(!zinfo->cacheWarmedUp){
        curPhaseAccesses = 0;
        profReads.set(0);
        profWrites.set(0);
        profTotalRdLat.set(0);
        profTotalWrLat.set(0);
    }
    else {
        // Calculate the number of cyes elapsed in this phase.
        uint32_t phaseCycles = (zinfo->numPhases - lastPhase) * (zinfo->phaseLength);
        smoothedPhaseAccesses = (curPhaseAccesses * 0.5) + (smoothedPhaseAccesses * 0.5);
        double requestsPerCycle = smoothedPhaseAccesses / ((double) phaseCycles);
        double loadFraction = (requestsPerCycle * requestSize * (double) sysFreqHz) / availableBw;

        if (loadFraction >= 0.90) { /* Clamp the latency to 500 ns if load excceds 90%*/
            profClampedLoads.atomicInc();
            //info("Load exceeded threshold! Clamping the latency to 1000ns")
            if(!isFixedLatency) {
                curLatencyInCycles = (uint32_t) (1000.0 * 1e-9 * sysFreqHz); // ns * (cycles/sec)
            }else {
                /* enable this when measuring the per-core-bw with fixed zeroload latency DRAM */
                curLatencyInCycles = (uint32_t) (demandLatencyMap[0] * 1e-9 * sysFreqHz); // ns * (cycles/sec)
            }
        } else {
          //double nearestHalf = std::round(loadFraction * 100.0 * 2.0f) / 2.0f;
          //curLatencyInCycles = demandLatencyMap[nearestHalf] * 1e-9 * sysFreqHz;
          double nearest = std::round(loadFraction * 100.0 * 1.0f) / 1.0f;
          if(!isFixedLatency) {
              curLatencyInCycles = demandLatencyMap[nearest] * 1e-9 * sysFreqHz; // ns * (cycles/sec)
              //info("Phase: %u Utilization: %0.2f CurLatency: %u",zinfo->numPhases,loadFraction*100.0,curLatencyInCycles); // In cycles
              //info("Phase: %u Utilization: %0.2f CurLatency(ns): %0.2f", zinfo->numPhases, loadFraction*100.0, demandLatencyMap[nearest]); // In ns
          }else{
             curLatencyInCycles = demandLatencyMap[0] * 1e-9 * sysFreqHz;
          }
        }

        profUpdates.atomicInc();
        //info("Phase: %ld, loadFraction: %0.2f, load(GB/s): %0.2f, curLatencyInCycles(cycles): %d, curLatencyInCycles(ns): %d", zinfo->numPhases,
        //     loadFraction,
        //     (loadFraction*38.4),
        //     curLatencyInCycles,
        //     (uint32_t)ceilf(((double)curLatencyInCycles / sysFreqHz) * 1e9));


        // Updating the way memory bandwidth is calculated. Consider the smoothedBytes for computing bandwidth.

        smoothedPhaseReads =  curPhaseReads * 0.5 + smoothedPhaseReads * 0.5;
        double smoothedPhaseReadsBytes = smoothedPhaseReads * requestSize;

        smoothedPhaseWrites =  curPhaseWrites * 0.5 + smoothedPhaseWrites * 0.5;
        double smoothedPhaseWritesBytes = smoothedPhaseWrites * requestSize;

        double smoothedPhaseAccessesBytes = smoothedPhaseAccesses * requestSize;

        // Formula to compute the bandwidth:
        // bytes     cycles      1         GiB
        // -----  *  ------  *  ---    =   ----
        // cycles     sec       (10^9)      sec
        float curBandwidth = (smoothedPhaseAccessesBytes * sysFreqHz * 1e-9) / phaseCycles;
        float curRdBw = (smoothedPhaseReadsBytes * sysFreqHz * 1e-9) / phaseCycles;
        float curWrBw = (smoothedPhaseWritesBytes * sysFreqHz * 1e-9) / phaseCycles;

        zinfo->usedMemBws[id][0].push_back(curBandwidth);
        zinfo->usedMemBws[id][1].push_back(curRdBw);
        zinfo->usedMemBws[id][2].push_back(curWrBw);

        uint64_t printCycles = (zinfo->numPhases - lastPrintPhase) * zinfo->phaseLength;

        // Print for every million cycles to std:out
        if (printCycles >= 1000000) {
            //OOOCore *core = static_cast<OOOCore *>(zinfo->cores[procIdx+3]);
            //uint64_t amat = (uint64_t) ((double)profTotalRdLat.get() / profReads.get() * 1e9) / sysFreqHz ;
            info("phase %ld mem-%d bandwidth in use: %0.2f GB/s", zinfo->numPhases, id, curBandwidth);
            //info("phase %ld mem-%d bandwidth in use: %0.2f GB/s  Instrs: %ld      AMAT(ns): %ld", zinfo->numPhases, id, curBandwidth, core->getInstrs(), amat);
            lastPrintPhase = zinfo->numPhases;
        }

        // reset the counters for next print phase.
        curPhaseAccesses = 0;
        curPhaseReads = 0;
        curPhaseWrites = 0;
    }
    lastPhase = zinfo->numPhases;
    __sync_synchronize();
}
uint64_t LookupMemory::access(MemReq &req) {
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

    futex_lock(&pageProfileLock);
    if(!nicInfo->enableIndependentIngressEgress){ profilePage(req); }

    // Update the latency for each phase based on
    // number of accesses received in last phase
    if(zinfo->numPhases > lastPhase){
        futex_lock(&updateLock);
        // Recheck, someone may have already updated value of lastTXPhase already
        if(zinfo->numPhases > lastPhase){
            updateLatency();
        }
        futex_unlock(&updateLock);
    }
    futex_unlock(&pageProfileLock);

    uint32_t writeLat = curLatencyInCycles + minWrLatency + ((interface!=nullptr) ? interface->currentExtraLatencyTX() : 0);
    uint32_t readLat = curLatencyInCycles + minRdLatency +
                      ((interface!=nullptr) ? (interface->currentExtraLatencyTX()+interface->currentExtraLatencyRX()): 0 );

    switch(req.type){
        case PUTS:{
            // Not a real access -- ignore the clean writebacks. Not required to writeback to memory
            *req.state = I;
            break;
        }
        case PUTX:{ // dirty writebacks
            profWrites.atomicInc();
            profTotalWrLat.atomicInc(writeLat);
            __sync_fetch_and_add(&curPhaseWrites, 1);
            __sync_fetch_and_add(&curPhaseAccesses, 1);
            *req.state=I;

            // NIC related actions
            if (req.type == PUTX) { // PUTS case doesn't break, so add this if
                if (this->is_rb_addr_mine(req.lineAddr)) {
                    //increment rb dirty eviction count
                    rb_dirty_evic_count.inc();
                }
            }
            break;
        }
        case GETS:{ // shared reads
            profReads.atomicInc();
            profTotalRdLat.atomicInc(readLat);
            __sync_fetch_and_add(&curPhaseReads, 1);
            __sync_fetch_and_add(&curPhaseAccesses, 1);

             // NIC related actions
             if(!(req.flags & MemReq::PKTOUT)) {
                 *req.state = req.is(MemReq::NOEXCL) ? S : E;
             }
             break;
        }
        case GETX:{ // Exclusive reads
            profReads.atomicInc();
            profTotalRdLat.atomicInc(readLat);
            __sync_fetch_and_add(&curPhaseReads, 1);
            __sync_fetch_and_add(&curPhaseAccesses, 1);

            // NIC related actions
            if (req.flags & MemReq::PKTIN || req.flags & MemReq::PKTOUT) {
            } else {
                *req.state = M;
            }

            break;
        }
        default: panic("Unknown memory request type");
    }




    // Declare a respCycle timepoint
    uint64_t respCycle = req.cycle; //default response cycle
    assert(respCycle >= req.cycle); // Response should never be in past time point!

    // return the response immediately.
    if (no_record){ return respCycle; }

    // If cache is not warmed up then also return immediately
    if(!zinfo->cacheWarmedUp) return respCycle+1;

    if (req.type != PUTS /*discard clean writebacks*/){
        // check if the req is a read or a write
        bool isWrite = (req.type == PUTX || req.flags & MemReq::PKTIN);

        // Record the memory access latency histogram here.
        // Also capture the read latency histogram for the memory requests.
        //uint32_t bucket = std::min(NUMBINS - 1, curLatencyInCycles / BINSIZE);
        uint32_t bucket;
        if(isWrite) {
            bucket = std::min(NUMBINS - 1, writeLat / BINSIZE);
            writeLatencyHist.atomicInc(bucket,1);
        }else{
            bucket = std::min(NUMBINS - 1, readLat / BINSIZE);
            readLatencyHist.atomicInc(bucket,1);
        }

        if(zinfo->cacheWarmedUp){  latencyHist.atomicInc(bucket, 1); }


        // Compute the estimated response time here for a read or write request
        // for the bound phase.
        respCycle = req.cycle + (isWrite? minWrLatency : minRdLatency);
        assert(respCycle >= req.cycle);

        // If CXL interface is attached, then pass the traffic through it!
        if (interface != nullptr && zinfo->cacheWarmedUp) {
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
            assert(interface->currentExtraLatencyTX() >= 0);
            assert(interface->currentExtraLatencyRX() >= 0);

            respCycle += isWrite ? /* CXL latency for write*/  interface->currentExtraLatencyTX() :
                                   /* CXL Latency for read */ (interface->currentExtraLatencyTX() +
                                                               interface->currentExtraLatencyRX());
            assert(respCycle >= req.cycle);
        }

        // NIC specific functions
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

    }
    return (respCycle + ((req.type == PUTS) ? 0 /*PUTS is not a real access*/ : curLatencyInCycles));
}
