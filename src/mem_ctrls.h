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

#ifndef MEM_CTRLS_H_
#define MEM_CTRLS_H_

#include "g_std/g_string.h"
#include "memory_hierarchy.h"
#include "pad.h"
#include "stats.h"
#include "pagestats.h"

#define CXL_LINK_EFF 0.939

/* Simple memory (or memory bank), has a fixed latency */
class SimpleMemory : public MemObject {
    private:
      g_string name;
      uint32_t latency;

    public:
        uint64_t access(MemReq& req);

        const char* getName() {return name.c_str();}

        SimpleMemory(uint32_t _latency, g_string& _name) : name(_name), latency(_latency) {}
};

class CXLInterface  : public GlobAlloc {
  private:
    uint64_t lastTXPhase;
    uint64_t lastRXPhase;
    uint64_t lastPrintPhase;
    double bandwidth;
    double effectiveBandwidth;
    double smoothedBytesTXed;
    double smoothedBytesRXed;
    uint32_t zeroLoadLatency;
    uint32_t curLatencyTX;
    uint32_t curLatencyRX;

    double smoothedBytesTXMem;
    double smoothedBytesRXMem;
    double smoothedBytesTXIo;
    double smoothedBytesRXIo;
    double smoothedBytesTXMetaData;
    double smoothedBytesRXMetaData;

    double smoothedBytesTXtotal;
    double smoothedBytesRXtotal;

    uint32_t latency;
    double loadThresh;

    PAD();

    Counter profLoadTX;
    Counter profLoadRX;
    Counter profUpdatesTX;
    Counter profUpdatesRX;
    Counter profClampedLoadsRX;
    Counter profClampedLoadsTX;
    Counter curPhaseTXBytes;
    Counter curPhaseRXBytes;
    Counter curPhaseTXBytesMem;
    Counter curPhaseRXBytesMem;
    Counter curPhaseTXBytesIO;
    Counter curPhaseRXBytesIO;
    Counter curPhaseTXBytesMetaData;
    Counter curPhaseRXBytesMetaData;
    Counter curPhaseTXBytesTotal;
    Counter curPhaseRXBytesTotal;

    // adding counter to measure the Avg Access Latency
    Counter profMemTX;
    Counter profMemRX;
    Counter profMemTXLat;
    Counter profMemRXLat;

    Counter profIoTX;
    Counter profIoRX;
    Counter profIoTXLat;
    Counter profIoRXLat;



    g_string name; //barely used
    lock_t updateTXLock, updateRXLock, printLock;
    PAD();

  public:
    std::vector<uint32_t> interfaceCtrls;

    CXLInterface(uint32_t bandwidth, uint32_t latency,
                 double loadThresh, g_string& _name);

    void initStats(AggregateStat* parentStat);
    /*void initStats(AggregateStat* parentStat) {
        AggregateStat* interfaceStats = new AggregateStat();
        interfaceStats->init(name.c_str(), "Interface stats");
        profLoadTX.init("load", "Sum of TX load factors (0-100) per update"); interfaceStats->append(&profLoadTX);
        profLoadRX.init("load", "Sum of RX load factors (0-100) per update"); interfaceStats->append(&profLoadRX);
        profUpdatesTX.init("ups", "Number of TX latency updates"); interfaceStats->append(&profUpdatesTX);
        profUpdatesRX.init("ups", "Number of RX latency updates"); interfaceStats->append(&profUpdatesRX);
        profClampedLoadsRX.init("clampedLoadsRX", "Number of updates where the RX load was clamped to 95%"); interfaceStats->append(&profClampedLoadsRX);
        profClampedLoadsTX.init("clampedLoadsTX", "Number of updates where the TX load was clamped to 95%"); interfaceStats->append(&profClampedLoadsTX);
        curPhaseTXBytes.init("curPhaseTXBytes", "Bytes transmitted this phase"); interfaceStats->append(&curPhaseTXBytes);
        curPhaseRXBytes.init("curPhaseRXBytes", "Bytes received this phase"); interfaceStats->append(&curPhaseRXBytes);
        curPhaseTXBytesMem.init("curPhaseTXBytesMem", "Bytes transmitted due to memory traffic this phase"); interfaceStats->append(&curPhaseTXBytesMem);
        curPhaseRXBytesMem.init("curPhaseRXBytesMem", "Bytes received due to memory traffic this phase"); interfaceStats->append(&curPhaseRXBytesMem);
        curPhaseTXBytesIO.init("curPhaseTXBytesIO", "Bytes transmitted due to IO traffic this phase"); interfaceStats->append(&curPhaseTXBytesIO);
        curPhaseRXBytesIO.init("curPhaseRXBytesIO", "Bytes received due to IO traffic this phase"); interfaceStats->append(&curPhaseRXBytesIO);

        parentStat->append(interfaceStats);
    }*/

    //uint32_t access(Address lineAddr, AccessType type, uint32_t childId, MESIState* state /*both input and output*/, MESIState initialState, lock_t* childLock);
    uint64_t accessTX(uint32_t bytes, std::string source, std::string tag);
    uint64_t accessRX(uint32_t bytes, std::string source, std::string tag);

    const char* getName() {return name.c_str();}
    uint32_t getUnloadedLat() {return zeroLoadLatency;}
    uint32_t currentExtraLatencyRX() {return curLatencyRX - zeroLoadLatency;}
    uint32_t currentExtraLatencyTX() {return curLatencyTX - zeroLoadLatency;}


  private:
    void updateTXLatency();
    void updateRXLatency();
    void printBandwidth();
};


/* Implements a memory controller with limited bandwidth, throttling latency
 * using an M/D/1 queueing model.
 */
class MD1Memory : public MemObject {
    private:
        const uint32_t id;
        const g_string name;
        const uint32_t requestSize;
        const uint64_t sysFreqHz;
        const double maxMemoryBwInMBPS;
        const double utilityPerc;
        double availableBw;

        PAD();
        uint32_t curPhaseAccesses;
        uint32_t smoothedPhaseAccesses;
        uint32_t zeroLoadLatency;
        uint32_t curLatencyInCycles;

        lock_t updateLock;
        lock_t pageProfileLock;

        PAD();
        Counter profReads;
        Counter profWrites;
        Counter profTotalRdLat;
        Counter profTotalWrLat;
        Counter profLoad;
        Counter profUpdates;
        Counter profClampedLoads;
        Counter dirty_evict_ing, dirty_evict_egr;
        Counter nic_ingr_get,rb_dirty_evic_count;

        PAD();

        // Memory interface latency parameters
        uint32_t controllerSysLatency;
        uint32_t minInterfaceLatencyPerDirection;
        uint32_t minWrLatency, minRdLatency;
        uint32_t preDelay, postDelayRd, postDelayWr;

        PAD();
        uint64_t totalReads;
        uint64_t totalWrites;
        uint64_t totalAccesses;

        uint64_t lastAccesses;
        uint64_t lastRdAcc;
        uint64_t lastWrAcc;
        uint64_t lastPhase;
        uint64_t lastPrintPhase;
        PAD();

        static const uint32_t BINSIZE = 5, NUMBINS = 400;
        VectorCounter latencyHist;

        CXLInterface *interface;

        // Local PageState object to collect page-level stats
        pagestats_::PageStats memPageStats;

    public:
        MD1Memory(const uint32_t _id, const g_string& _name, const uint32_t _requestSize,
                  const double _maxMemoryBwInMBPS, const double _utilityPerc, const uint64_t _sysFreqHz,
                  const uint32_t _zeroLoadLatencyNs, const uint32_t _controllerSysLatency,
                  CXLInterface* _interface);

        void initStats(AggregateStat* parentStat);

        //uint32_t access(Address lineAddr, AccessType type, uint32_t childId, MESIState* state /*both input and output*/, MESIState initialState, lock_t* childLock);
        uint64_t access(MemReq& req);

        const char* getName() {return name.c_str();}
        bool inline isCXLMem(){return (interface!= nullptr);}
        uint32_t inline getId(){return id;}

    private:
        void updateLatency();
        void EstimateBandwidth();
        bool is_rb_addr_mine(Address lineaddr);
        void profilePage(MemReq& req);
};

#endif  // MEM_CTRLS_H_
