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

#ifndef DRAMSIM2_MEM_CTRL_H_
#define DRAMSIM2_MEM_CTRL_H_

#include <map>
#include <string>
#include <queue>
#include <functional>
#include "g_std/g_string.h"
#include "memory_hierarchy.h"
#include "pad.h"
#include "stats.h"
#include "mem_ctrls.h" // To add the cxl functionality!


class DRAMSimAccEvent;

//DRAMSIM does not support non-pow2 channels, so:
// - Encapsulate multiple DRAMSim controllers
// - Fan out addresses interleaved across banks, and change the address to a "memory address"
class SplitAddrMemory : public MemObject {
    private:
        const g_vector<MemObject*> mems;
        const g_string name;
    public:
        SplitAddrMemory(const g_vector<MemObject*>& _mems, const char* _name) : mems(_mems), name(_name) {}

        uint64_t access(MemReq& req) {
            Address addr = req.lineAddr;
            uint32_t mem = addr % mems.size();
            Address ctrlAddr = addr/mems.size();
            req.lineAddr = ctrlAddr;
            uint64_t respCycle = mems[mem]->access(req);
            req.lineAddr = addr;
            return respCycle;
        }

        const char* getName() {
            return name.c_str();
        }

        void initStats(AggregateStat* parentStat) {
            for (auto mem : mems) mem->initStats(parentStat);
        }
};

class DRAMSimMemory : public MemObject {
    protected:
        g_string name;
        uint32_t id;
        uint32_t domain;
        uint32_t capacityMiB;

        // Tracks the inflight memory requests enqueued in DRAMsim core
        std::multimap<uint64_t, DRAMSimAccEvent*> inflightRequests;

        // DRAM interface latency parameters
        uint32_t controllerSysLatency;
        uint32_t minInterfaceLatencyPerDirection;
        uint32_t minWrLatency, minRdLatency;
        uint32_t preDelay, postDelayRd, postDelayWr;

        // Lock to edit stats
        lock_t statsLock;
        uint32_t lineSize;
        uint32_t memBusBits;


        PAD();
        uint64_t cpuFreqHz;
        uint64_t curCycle; //processor cycle, used in callbacks
        uint64_t lastAccesses;
        uint64_t lastRdAcc;
        uint64_t lastWrAcc;
        uint64_t lastPrintPhase_arrvTotlAccs;
        uint64_t lastPrintPhase_arrvRdAccs;
        uint64_t lastPrintPhase_arrvWrAccs;
        uint64_t lastPhase;
        uint64_t lastPrintPhase;

        Counter profReads;
        Counter profWrites;
        Counter profTotalRdLat;
        Counter profTotalWrLat;
        Counter profAccs;
        Counter total_access_count;
        Counter dirty_evict_ing, dirty_evict_egr;
        Counter nic_ingr_get,rb_dirty_evic_count;
        Counter arrvRdAccs, arrvWrAccs;
        PAD ();

        static const uint32_t BINSIZE = 5, NUMBINS = 400;
        VectorCounter latencyHist;
        VectorCounter pendingQueueSizeHist;

        CXLInterface *interface;

    public:
        DRAMSimMemory( const g_string& _name, uint32_t _id, uint32_t _domain, uint32_t _capacityMiB,
                uint32_t _controllerSysLatency,uint64_t _cpuFreqHz, CXLInterface* _interface
                ):
            name(_name),id(_id),domain(_domain), capacityMiB(_capacityMiB),
            controllerSysLatency(_controllerSysLatency), cpuFreqHz(_cpuFreqHz),
            interface(_interface){

            // Initialize the clock
            curCycle = 0;
            futex_init(&statsLock);

            // Initializing some variables for stats collection
            lastPhase = 0;
            lastAccesses = 0;
            lastRdAcc = 0;
            lastWrAcc = 0;
            lastPrintPhase_arrvTotlAccs=0;
            lastPrintPhase_arrvRdAccs=0;
            lastPrintPhase_arrvWrAccs=0;
            lastPrintPhase = 0;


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
        };

        virtual const char* getName() { return name.c_str(); }
        virtual void initStats(AggregateStat* parentStat);

        virtual bool is_rb_addr_mine(Address lineaddr);

        // Record accesses
        virtual uint64_t access(MemReq& req) = 0;

        // Event-driven simulation (phase 2)
        virtual uint32_t tick(uint64_t cycle) = 0;
        virtual void enqueue(DRAMSimAccEvent* ev, uint64_t cycle) = 0;

        //virtual void EstimateBandwidth();
        virtual void EstimateBandwidth();
        float mem_bwdth[200000];
        int midx = 0;
};


#include "DRAMSim.h"
class DRAMsim2Memory : public DRAMSimMemory { //one DRAMSim controller
    private:
        std::string dramTechIni;
        std::string dramSystemIni;
        std::string outputDir;
        std::string traceName;

        DRAMSim::MultiChannelMemorySystem* dramCore;

    public:
        DRAMsim2Memory(std::string& _dramTechIni, std::string& _dramSystemIni,
                   std::string& _outputDir, std::string& _traceName,
                   uint32_t _capacityMiB, uint64_t _cpuFreqHz,
                   uint32_t _controllerSysLatency, uint32_t _domain,
                   const g_string& _name, uint32_t _id, CXLInterface* _interface);

    // Record accesses
    uint64_t access(MemReq& req) override;

    // Event-driven simulation (phase 2)
    uint32_t tick(uint64_t cycle) override;
    void enqueue(DRAMSimAccEvent* ev, uint64_t cycle) override;


private:
    void DRAM_return_cb(uint32_t id, uint64_t addr, uint64_t returnCycle);
};

#include "dramsim3.h"
class DRAMsim3Memory : public DRAMSimMemory { //one DRAMSim controller
    private:
        std::string dramConfig;
        std::string outputDir;

        uint64_t dramFreqHz;
        double dramtCKInNs;
        double dramToCPUFreqRatio;
        double accumulatedFractionalDRAMCycle=0.0;

        uint32_t dramBurstLength;


        // pending queue to hold the memory requests
        std::queue<DRAMSimAccEvent*> pendingQueue;

        dramsim3::MemorySystem* dramCore;


    public:
        DRAMsim3Memory(std::string& _dramConfig, std::string& _outputDir,
                       uint32_t _capacityMiB, uint64_t _cpuFreqHz,
                       uint32_t _controllerSysLatency, uint32_t _domain,
                       const g_string& _name, uint32_t _id, CXLInterface* _interface);


        ~DRAMsim3Memory(){
            // Print the stats
            dramCore->PrintStats();
        }
    // Record accesses
    uint64_t access(MemReq& req) override;

    // Event-driven simulation (phase 2)
    uint32_t tick(uint64_t cycle) override;
    void enqueue(DRAMSimAccEvent* ev, uint64_t cycle) override;


private:
    void DRAM_return_cb(uint64_t _addr);
    uint64_t dramCycleToSysCycle(uint64_t cycles){
        dmsg("cpuFreqHz: %lu  cycles: %ld dramFreqHz: %lu", cpuFreqHz, cycles, dramFreqHz);
        return (cpuFreqHz * cycles + dramFreqHz - 1) / dramFreqHz; // equivalent to ceil(cpuFreqHz * cycle / dramFreqHz)
    }
};
#endif  // DRAMSIM_MEM_CTRL_H_
