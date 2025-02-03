//
// Created by dkadiyala3 on 12/31/24.
//

#ifndef LOOKUP_MEM_H_
#define LOOKUP_MEM_H_

#include "g_std/g_string.h"
#include "memory_hierarchy.h"
#include "pad.h"
#include "stats.h"
#include "mem_ctrls.h"
#include "pagestats.h"
#include "g_std/g_unordered_map.h"

class LookupMemory : public MemObject {
    private:
        uint32_t id;
        g_string name;
        g_string tech;
        g_string filePath;
        uint32_t requestSize;
        uint64_t sysFreqHz;
        double availableBw;
        double utilityPerc;
        double stepSize;
        uint32_t smoothedPhaseAccesses;
        uint32_t zeroLoadLatency;
        uint32_t curLatencyInCycles;
        uint32_t curPhaseAccesses;
        lock_t updateLock;
        lock_t pageProfileLock;
        g_unordered_map<double, double> demandLatencyMap;

        // Create a local PageStats object to collect page-level stats
        pagestats_::PageStats memPageStats;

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

        Counter profReads;
        Counter profWrites;
        Counter profTotalRdLat;
        Counter profTotalWrLat;
        Counter profUpdates;
        Counter profClampedLoads;
        Counter dirty_evict_ing, dirty_evict_egr;
        Counter nic_ingr_get,rb_dirty_evic_count;
        PAD();

        static const uint32_t BINSIZE = 5, NUMBINS = 400;
        VectorCounter latencyHist;

        CXLInterface *interface;

        // Declare the private methods here
        void updateLatency();
        bool is_rb_addr_mine(Address lineaddr);
        void EstimateBandwidth();
        void processFile(const std::string& filePath);
        bool verifyDemandRange(double stepSize);
        void profilePage(MemReq& req);

public:
        LookupMemory(uint32_t _id, const g_string& _name, const g_string& _tech,
                     const g_string& _filePath, const double _stepSize,
                     uint32_t _requestSize, double _utilityPerc, uint64_t _sysFreqHz,
                     CXLInterface* _interface);
        uint64_t access(MemReq& req);
        const char* getName() {return name.c_str();}
        void initStats (AggregateStat* parentStat);
        bool inline isCXLMem(){return (interface!= nullptr);}
        uint32_t inline getId(){return id;}
};
#endif //LOOKUP_MEM_H_
