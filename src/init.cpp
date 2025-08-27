/** $glic$
 * Copyright (C) 2012-2015 by Massachusetts Institute of Technology
 * Copyright (C) 2010-2013 by The Board of Trustees of Stanford University
 * Copyright (C) 2011 Google Inc.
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

#include "init.h"
#include <list>
#include <sstream>
#include <stdlib.h>
#include <string>
#include <regex>
#include <sys/time.h>
#include <vector>
#include "cache.h"
#include "cache_arrays.h"
#include "config.h"
#include "constants.h"
#include "contention_sim.h"
#include "core.h"
#include "detailed_mem.h"
#include "detailed_mem_params.h"
#include "ddr_mem.h"
#include "debug_zsim.h"
#include "dramsim_mem_ctrl.h"
#include "event_queue.h"
#include "filter_cache.h"
#include "galloc.h"
#include "hash.h"
#include "ideal_arrays.h"
#include "locks.h"
#include "log.h"
#include "mem_ctrls.h"
#include "network.h"
#include "null_core.h"
#include "ooo_core.h"
#include "part_repl_policies.h"
#include "pin_cmd.h"
#include "prefetcher.h"
#include "proc_stats.h"
#include "process_stats.h"
#include "process_tree.h"
#include "profile_stats.h"
#include "repl_policies.h"
#include "scheduler.h"
#include "simple_core.h"
#include "stats.h"
#include "stats_filter.h"
#include "str.h"
#include "timing_cache.h"
#include "timing_core.h"
#include "timing_event.h"
#include "trace_driver.h"
#include "tracing_cache.h"
#include "virt/port_virtualizer.h"
#include "weave_md1_mem.h" //validation, could be taken out...
#include "analytical_mem.h"
#include "lookup_mem.h"
#include "zsim.h"

// Global variable to define a cachegroup.
/*  First dimension is cache level (concatenated) while the second or
 *  inner dimension(interleaved) are the banks present in that cache.
*/
typedef std::vector<std::vector<BaseCache *> > CacheGroup;
// Build each of the groups, starting with the LLC
std::unordered_map<std::string, CacheGroup *> cMap;


//std::unordered_map<std::string, CacheGroup *> cMap;

extern void EndOfPhaseActions(); //in zsim.cpp

/* zsim should be initialized in a deterministic and logical order, to avoid re-reading config vars
 * all over the place and give a predictable global state to constructors. Ideally, this should just
 * follow the layout of zinfo, top-down.
 */

// NOTE: frequency is SYSTEM frequency; mem freq specified in tech
DDRMemory *BuildDDRMemory(Config &config, uint32_t lineSize, uint32_t frequency,
                          uint32_t domain, g_string name, const std::string &prefix,
                          CXLInterface *interface) {
    uint32_t ranksPerChannel = config.get<uint32_t>(prefix + "ranksPerChannel", 4);
    uint32_t banksPerRank = config.get<uint32_t>(prefix + "banksPerRank", 8); // DDR3 std is 8
    uint32_t pageSize = config.get<uint32_t>(prefix + "pageSize", 8 * 1024); // 1Kb cols, x4 devices
    const char *tech = config.get<const char *>(prefix + "tech", "DDR3-1333-CL10"); // see cpp file for other techs
    const char *addrMapping = config.get<const char *>(prefix + "addrMapping", "rank:col:bank");
    // address splitter interleaves channels; row always on top

    // If set, writes are deferred and bursted out to reduce WTR overheads
    bool deferWrites = config.get<bool>(prefix + "deferWrites", true);
    bool closedPage = config.get<bool>(prefix + "closedPage", true);

    // Max row hits before we stop prioritizing further row hits to this bank.
    // Balances throughput and fairness; 0 -> FCFS / high (e.g., -1) -> pure FR-FCFS
    uint32_t maxRowHits = config.get<uint32_t>(prefix + "maxRowHits", 4);

    // Request queues
    uint32_t queueDepth = config.get<uint32_t>(prefix + "queueDepth", 16);
    uint32_t controllerLatency = config.get<uint32_t>(prefix + "controllerLatency", 10); // in system cycles

    bool no_latency = config.get<bool>(prefix + "no_latency", false);
    bool no_bw = config.get<bool>(prefix + "no_bw", false);

    auto mem = new DDRMemory(zinfo->lineSize, pageSize, ranksPerChannel, banksPerRank, frequency, tech,
                             addrMapping, controllerLatency, queueDepth, maxRowHits, deferWrites, closedPage,
                             no_latency, no_bw, domain, name, interface);
    return mem;
}

MemObject *BuildMemoryController(Config &config, const std::string &prefix, uint32_t lineSize, double frequency,
                                 uint32_t domain, g_string &name, uint32_t id, CXLInterface *interface) {
    //Type
    // std::string type = config.get<const char*>("sys.mem.type", "Simple");
    std::string type = config.get<const char *>(prefix + ".type", "Simple");

    //Latency
    uint32_t latency = (type == "DDR") ? -1 : config.get<uint32_t>(prefix + ".latency", 100);

    MemObject *mem = nullptr;
    if (type == "Simple") {
        mem = new SimpleMemory(latency, name);
    }
    else if (type == "MD1") {
        // The following params are for MD1 only
        // NOTE: Frequency (in MHz) -- note this is a sys parameter (not sys.mem). There is an implicit assumption of having
        // a single CCT across the system, and we are dealing with latencies in *core* clock cycles

        // Peak bandwidth (in MB/s)
        uint64_t maxMemBw = config.get<uint32_t>(prefix + ".bandwidthInMBPS", 6400);
        double utilityPerc = config.get<double>(prefix + ".utilityPerc", 100.0);
        uint64_t cpuFreqHz = 1000000 * frequency; // Convert MHz to Hz. Unit cycles/sec
        uint32_t zeroLoadLatencyNs = config.get<uint32_t>(prefix + ".zeroLoadLatencyNs",50);
        uint32_t controllerSysLatency = config.get<uint32_t>(prefix + ".controllerSysLatency",50);
        //mem = new MD1Memory(lineSize, frequency, bandwidth, latency, name);
        mem = new MD1Memory(id, name, lineSize, maxMemBw, utilityPerc, cpuFreqHz, zeroLoadLatencyNs, controllerSysLatency, interface);
    }
    else if (type == "WeaveMD1") {
        uint32_t bandwidth = config.get<uint32_t>(prefix + ".bandwidth", 6400);
        uint32_t boundLatency = config.get<uint32_t>(prefix + ".boundLatency", latency);
        mem = new WeaveMD1Memory(id, name, lineSize, (uint64_t)(frequency), bandwidth, latency, boundLatency, domain);
    }
    else if (type == "WeaveSimple") {
        uint32_t boundLatency = config.get<uint32_t>(prefix + ".boundLatency", 100);
        mem = new WeaveSimpleMemory(latency, boundLatency, domain, name);
    }
    else if (type == "DDR") {
        mem = BuildDDRMemory(config, lineSize, frequency, domain, name, prefix, interface);
    }
    else if (type == "DRAMSim2") {
        uint64_t cpuFreqHz = 1000000 * frequency; // Convert MHz to Hz. Unit cycles/sec
        uint32_t controllerSysLatency = config.get<uint32_t>(prefix + ".controllerSysLatency", 10); //
        uint32_t capacity = config.get<uint32_t>(prefix + ".capacity_MiB", 16384);
        std::string dramTechIni = config.get<const char *>(prefix + ".techIni");
        std::string dramSystemIni = config.get<const char *>(prefix + ".systemIni");
        std::string outputDir = config.get<const char *>(prefix + ".outputDir");
        std::string traceName = config.get<const char *>(prefix + ".traceName");
        mem = new DRAMsim2Memory(dramTechIni, dramSystemIni, outputDir, traceName,
                                 capacity, cpuFreqHz, controllerSysLatency, domain, name, id, interface);
    }
    else if (type == "DRAMsim3") {
        uint64_t cpuFreqHz = 1000000 * frequency; // Convert MHz to Hz. Unit cycles/sec
        uint32_t controllerSysLatency = config.get<uint32_t>(prefix + ".controllerSysLatency", 10); // cycles
        uint32_t capacity = config.get<uint32_t>(prefix + ".capacity_MiB", 16384);
        std::string dramConfig = config.get<const char *>(prefix + ".dramConfig");
        std::string outputDir = config.get<const char *>(prefix + ".outputDir");
        mem = new DRAMsim3Memory(dramConfig, outputDir, capacity, cpuFreqHz,
                                 controllerSysLatency, domain, name, id, interface);
    }
    else if (type == "Detailed") {
        // FIXME(dsm): Don't use a separate config file... see DDRMemory
        g_string mcfg = config.get<const char *>(prefix + ".paramFile", "");
        mem = new MemControllerBase(mcfg, lineSize, frequency, domain, name);
    }
    else if (type == "Analytical") {
        uint64_t cpuFreqHz = 1000000 * frequency; // Convert MHz to Hz. Unit cycles/sec
        g_string tech = config.get<const char *>(prefix + ".tech", "DDR5-4800");
        float utilityPerc = std::stod(config.get<const char *>(prefix + ".utilityPerc", "10.0"));
        mem = new AnalyticalMemory(id, name, tech, lineSize, utilityPerc, cpuFreqHz, interface);
    }
    else if (type == "Lookup") {
        uint64_t cpuFreqHz = 1000000 * frequency; // Convert MHz to Hz. Unit cycles/sec
        g_string tech = config.get<const char *>(prefix + ".tech", "DDR5-4800");
        float utilityPerc = config.get<double>(prefix + ".utilityPerc", 10.0);
        float stepSize = config.get<double>(prefix + ".stepSize", 1.0);
        g_string filePath = config.get<const char*>(prefix + ".file","");
        bool enableFixedLatency = config.get<bool>(prefix + ".enableFixedLatency",false);
        mem = new LookupMemory(id, name, tech, filePath, stepSize, lineSize, utilityPerc, cpuFreqHz, interface, enableFixedLatency);
    }
    else {
        panic("Invalid memory controller type %s", type.c_str());
    }
    return mem;
}

/**
 * @brief Builds and configures a cache bank of the BaseCache type based on the provided configuration.
 *
 * This function is responsible for constructing and configuring a cache bank (of type BaseCache) with
 * various options such as cache type, size, array type, replacement policy, and hash function.
 * The function supports multiple cache configurations such as Simple, Timing, and Tracing caches,
 * and provides flexibility in setting the cache's line size, replacement policy, and partitioning.
 * It also ensures that the cache's settings (e.g., bank size, cache array type, and replacement policy)
 * are valid and compatible.
 *
 * @param config A reference to the configuration object that contains cache-related settings.
 * @param prefix A string prefix used to retrieve specific settings for the cache from the configuration.
 * @param name The name of the cache, used for debugging and error reporting.
 * @param bankSize The size of the cache bank in bytes.
 * @param isTerminal A flag indicating whether the cache is terminal (e.g., L1 cache).
 * @param domain The domain identifier, relevant for multi-core or multi-threaded simulations.
 * @param level The cache level (e.g., L1, L2, L3) in the memory hierarchy.
 *
 * @return A pointer to a BaseCache object representing the configured cache bank.
 *
 * @details
 * This function performs the following tasks:
 * - Determines the cache type (e.g., "Simple", "TraceDriven", "Timing", "Tracing").
 * - Validates the bank size and ensures it's a multiple of the cache's line size.
 * - Configures hash functions based on the array type.
 * - Selects and configures a replacement policy (e.g., LRU, LFU, NRU, custom policies).
 * - Instantiates and configures the appropriate cache array type (e.g., SetAssoc, Z, IdealLRU).
 * - Configures cache latency and ensures compatibility for terminal caches (e.g., L1).
 * - Handles partitioning and mapping for certain replacement policies (e.g., WayPart, IdealLRUPart).
 * - Returns a pointer to the created cache bank.
 *
 * @note This function asserts and checks for invalid configurations (e.g., incompatible array types,
 *       invalid cache types, etc.), and will panic if an invalid configuration is detected.
 */
BaseCache *BuildCacheBank(Config &config, const std::string &prefix, g_string &name,
                          uint32_t bankSize, bool isTerminal, uint32_t domain, int level) {
    std::string type = config.get<const char *>(prefix + "type", "Simple");
    // Shortcut for TraceDriven type
    if (type == "TraceDriven") {
        assert(zinfo->traceDriven);
        assert(isTerminal);
        return new TraceDriverProxyCache(name);
    }

    uint32_t lineSize = zinfo->lineSize;
    assert(lineSize > 0); //avoid config deps
    if (bankSize % lineSize != 0) panic("%s: Bank size must be a multiple of line size. bankSize: %ld lineSize: %ld",
                                        name.c_str(), bankSize, lineSize);

    uint32_t numLines = bankSize / lineSize;

    //Array
    uint32_t numHashes = 1;
    uint32_t ways = config.get<uint32_t>(prefix + "array.ways", 4);
    std::string arrayType = config.get<const char *>(prefix + "array.type", "SetAssoc");
    uint32_t candidates = (arrayType == "Z") ? config.get<uint32_t>(prefix + "array.candidates", 16) : ways;

    //Need to know number of hash functions before instantiating array
    if (arrayType == "SetAssoc") {
        numHashes = 1;
    }
    else if (arrayType == "Z") {
        numHashes = ways;
        assert(ways > 1);
    }
    else if (arrayType == "IdealLRU" || arrayType == "IdealLRUPart") {
        ways = numLines;
        numHashes = 0;
    }
    else {
        panic("%s: Invalid array type %s", name.c_str(), arrayType.c_str());
    }

    // Power of two sets check; also compute setBits, will be useful later
    uint32_t numSets = numLines / ways;
    uint32_t setBits = 31 - __builtin_clz(numSets);
    //if ((1u << setBits) != numSets) panic("%s: Number of sets must be a power of two (you specified %d sets)", name.c_str(), numSets);

    //Hash function
    HashFamily *hf = nullptr;
    std::string hashType = config.get<const char *>(prefix + "array.hash", (arrayType == "Z") ? "H3" : "None");
    //zcaches must be hashed by default
    if (numHashes) {
        if (hashType == "None") {
            if (arrayType == "Z") panic("ZCaches must be hashed!"); //double check for stupid user
            assert(numHashes == 1);
            hf = new IdHashFamily;
        }
        else if (hashType == "H3") {
            //STL hash function
            size_t seed = _Fnv_hash_bytes(prefix.c_str(), prefix.size() + 1, 0xB4AC5B);
            //info("%s -> %lx", prefix.c_str(), seed);
            hf = new H3HashFamily(numHashes, setBits, 0xCAC7EAFFA1 + seed /*make randSeed depend on prefix*/);
        }
        else if (hashType == "SHA1") {
            hf = new SHA1HashFamily(numHashes);
        }
        else {
            panic("%s: Invalid value %s on array.hash", name.c_str(), hashType.c_str());
        }
    }

    //Replacement policy
    std::string replType = config.get<const char *>(prefix + "repl.type",
                                                    (arrayType == "IdealLRUPart") ? "IdealLRUPart" : "LRU");
    ReplPolicy *rp = nullptr;

    if (replType == "LRU" || replType == "LRUNoSh") {
        bool sharersAware = (replType == "LRU") && !isTerminal;
        if (sharersAware) {
            rp = new LRUReplPolicy<true>(numLines);
        } else {
            rp = new LRUReplPolicy<false>(numLines);
        }
    }
    else if (replType == "LFU") {
        rp = new LFUReplPolicy(numLines);
    }
    else if (replType == "LRUProfViol") {
        ProfViolReplPolicy<LRUReplPolicy<true> > *pvrp = new ProfViolReplPolicy<LRUReplPolicy<true> >(numLines);
        pvrp->init(numLines);
        rp = pvrp;
    }
    else if (replType == "TreeLRU") {
        rp = new TreeLRUReplPolicy(numLines, candidates);
    }
    else if (replType == "NRU") {
        rp = new NRUReplPolicy(numLines, candidates);
    }
    else if (replType == "Rand") {
        rp = new RandReplPolicy(candidates);
    }
    else if (replType == "WayPart" || replType == "Vantage" || replType == "IdealLRUPart" || replType == "DDIOPart") {
        if (replType == "WayPart" && arrayType != "SetAssoc") panic("WayPart replacement requires SetAssoc array");

        //Partition mapper
        // TODO: One partition mapper per cache (not bank).
        std::string partMapper = config.get<const char *>(prefix + "repl.partMapper", "Core");
        PartMapper *pm = nullptr;
        if (partMapper == "Core") {
            pm = new CorePartMapper(zinfo->numCores);
            //NOTE: If the cache is not fully shared, trhis will be inefficient...
        } else if (partMapper == "InstrData") {
            pm = new InstrDataPartMapper();
        } else if (partMapper == "InstrDataCore") {
            pm = new InstrDataCorePartMapper(zinfo->numCores);
        } else if (partMapper == "Process") {
            pm = new ProcessPartMapper(zinfo->numProcs);
        } else if (partMapper == "InstrDataProcess") {
            pm = new InstrDataProcessPartMapper(zinfo->numProcs);
        } else if (partMapper == "ProcessGroup") {
            pm = new ProcessGroupPartMapper();
        } else if (partMapper == "DDIO") {
            std::unordered_map<int, std::vector<std::string> > partMap;
            uint32_t num_partitions = config.get<uint32_t>(prefix + "repl.num_partitions", 0);
            for (int i = 0; i < zinfo->numProcs; i++) {
                std::string ways = config.get<const char *>(prefix + "repl.mapping.process" + std::to_string(i), "");
                if (ways == "") {
                    partMap[i] = {"all"};
                } else {
                    partMap[i] = ParseList<std::string>(ways, ",");
                }
            }
            pm = new DDIOPartMapper(zinfo->numProcs, num_partitions, partMap);
        } else {
            panic("Invalid repl.partMapper %s on %s", partMapper.c_str(), name.c_str());
        }

        // Partition monitor
        uint32_t umonLines = config.get<uint32_t>(prefix + "repl.umonLines", 256);
        uint32_t umonWays = config.get<uint32_t>(prefix + "repl.umonWays", ways);
        uint32_t buckets;
        if (replType == "WayPart") {
            buckets = ways; //not an option with WayPart
        } else {
            //Vantage or Ideal
            buckets = config.get<uint32_t>(prefix + "repl.buckets", 256);
        }

        PartitionMonitor *mon = new UMonMonitor(numLines, umonLines, umonWays, pm->getNumPartitions(), buckets);

        //Finally, instantiate the repl policy
        PartReplPolicy *prp;
        double allocPortion = 1.0;
        if (replType == "WayPart") {
            //if set, drives partitioner but doesn't actually do partitioning
            bool testMode = config.get<bool>(prefix + "repl.testMode", false);
            prp = new WayPartReplPolicy(mon, pm, numLines, ways, testMode);
        } else if (replType == "IdealLRUPart") {
            prp = new IdealLRUPartReplPolicy(mon, pm, numLines, buckets);
        } else if (replType == "DDIOPart") {
            bool testMode = config.get<bool>(prefix + "repl.testMode", false);
            uint32_t ddio_ways = config.get<uint32_t>(prefix + "repl.ddio_ways", 0);
            uint32_t policy = config.get<uint32_t>(prefix + "repl.policy", 0);
            prp = new DDIOPartReplPolicy(mon, pm, numLines, ways, testMode, ddio_ways, policy);
        } else {
            //Vantage
            uint32_t assoc = (arrayType == "Z") ? candidates : ways;
            allocPortion = .85;
            bool smoothTransients = config.get<bool>(prefix + "repl.smoothTransients", false);
            prp = new VantageReplPolicy(mon, pm, numLines, assoc, (uint32_t) (allocPortion * 100), 10, 50, buckets,
                                        smoothTransients);
        }
        rp = prp;

        if (replType != "DDIOPart") {
            // Partitioner
            // TODO: Depending on partitioner type, we want one per bank or one per cache.
            Partitioner *p = new LookaheadPartitioner(prp, pm->getNumPartitions(), buckets, 1, allocPortion);

            //Schedule its tick
            uint32_t interval = config.get<uint32_t>(prefix + "repl.interval", 5000); //phases
            zinfo->eventQueue->insert(new Partitioner::PartitionEvent(p, interval));
        }
    }
    else {
        panic("%s: Invalid replacement type %s", name.c_str(), replType.c_str());
    }
    assert(rp);


    //Alright, build the array first
    CacheArray *array = nullptr;
    if (arrayType == "SetAssoc") {
        array = new SetAssocArray(numLines, ways, rp, hf);
    }
    else if (arrayType == "Z") {
        array = new ZArray(numLines, ways, candidates, rp, hf);
    }
    else if (arrayType == "IdealLRU") {
        assert(replType == "LRU");
        assert(!hf);
        IdealLRUArray *ila = new IdealLRUArray(numLines);
        rp = ila->getRP();
        array = ila;
    }
    else if (arrayType == "IdealLRUPart") {
        assert(!hf);
        IdealLRUPartReplPolicy *irp = dynamic_cast<IdealLRUPartReplPolicy *>(rp);
        if (!irp) panic("IdealLRUPart array needs IdealLRUPart repl policy!");
        array = new IdealLRUPartArray(numLines, irp);
    }
    else {
        panic("This should not happen, we already checked for it!"); //unless someone changed arrayStr...
    }

    //Latency
    uint32_t latency = config.get<uint32_t>(prefix + "latency", 10);
    uint32_t accLat = (isTerminal) ? 0 : latency;
    //terminal caches has no access latency b/c it is assumed accLat is hidden by the pipeline
    uint32_t invLat = latency;

    // Inclusion?
    bool nonInclusiveHack = config.get<bool>(prefix + "nonInclusiveHack", false);
    //if (nonInclusiveHack) assert(type == "Simple" && !isTerminal);

    // Finally, build the cache
    Cache *cache;
    CC *cc;
    if (isTerminal) { // For L1 caches without any children
        cc = new MESITerminalCC(numLines, name);

    } else { // For all other caches including LLC
        cc = new MESICC(numLines, nonInclusiveHack, name);
    }
    rp->setCC(cc);


    if (!isTerminal) { // Caches other than L1

        if (type == "Simple") {
            cache = new Cache(numLines, cc, array, rp, accLat, invLat, name, level);
        }
        else if (type == "Timing") {
            uint32_t mshrs = config.get<uint32_t>(prefix + "mshrs", 16);
            uint32_t tagLat = config.get<uint32_t>(prefix + "tagLat", 5);
            uint32_t timingCandidates = config.get<uint32_t>(prefix + "timingCandidates", candidates);
            cache = new TimingCache(numLines, cc, array, rp, accLat, invLat, mshrs, tagLat, ways, timingCandidates,
                                    domain, name, level);
        }
        else if (type == "Tracing") {
            g_string traceFile = config.get<const char *>(prefix + "traceFile", "");
            if (traceFile.empty()) traceFile = g_string(zinfo->outputDir) + "/" + name + ".trace";
            cache = new TracingCache(numLines, cc, array, rp, accLat, invLat, traceFile, name);
        }
        else {
            panic("Invalid cache type %s", type.c_str());
        }

    } else { // Only L1 caches are considered terminal as they do not have any children
        //Filter cache optimization
        if (type != "Simple") panic("Terminal cache %s can only have type == Simple", name.c_str());
        if (arrayType != "SetAssoc" || hashType != "None" || replType != "LRU") panic(
            "Invalid FilterCache config %s", name.c_str());

        uint32_t extra_latency = config.get<uint32_t>(prefix + "extra_latency", 0);
        cache = new FilterCache(numSets, numLines, cc, array, rp, accLat, invLat, name, level, extra_latency);
    }

#if 0
    info("Built L%d bank, %d bytes, %d lines, %d ways (%d candidates if array is Z), %s array, %s hash, %s replacement, accLat %d, invLat %d name %s",
            level, bankSize, numLines, ways, candidates, arrayType.c_str(), hashType.c_str(), replType.c_str(), accLat, invLat, name.c_str());
#endif

    return cache;
}

/**
 * @brief Builds and configures a cache group based on the provided configuration.
 *
 * This function constructs a `CacheGroup` object and configures it based on the cache-related settings
 * in the configuration. The function supports two types of cache groups: a general cache group with a
 * specified number of caches and banks, and a prefetcher group. It dynamically allocates and initializes
 * cache banks or prefetchers as specified in the configuration, ensuring that the size and configuration
 * are consistent.
 *
 * @param config A reference to the configuration object that contains cache group-related settings.
 * @param name The name of the cache group, used for generating cache bank names and debugging.
 * @param isTerminal A flag indicating whether the cache group is terminal (e.g., L1 cache group).
 * @param level The cache level (e.g., L1, L2, L3) in the memory hierarchy.
 *
 * @return A pointer to a CacheGroup object representing the configured cache group.
 *
 * @details
 * This function performs the following tasks:
 * - Checks if the cache group is a prefetcher group (`isPrefetcher` flag). If so, it configures
 *   the group with the specified number of prefetchers and assigns them `StreamPrefetcher` objects.
 * - If not a prefetcher group, it configures the cache group with a specified number of caches and banks.
 * - Ensures that the cache size is divisible by the number of banks, and calculates the bank size accordingly.
 * - For each cache in the group, it calls `BuildCacheBank` to create and configure individual cache banks.
 * - Returns a pointer to the constructed `CacheGroup` object.
 *
 * @note The function uses the `BuildCacheBank` function to create individual cache banks within the group,
 *       and ensures that the cache group's configuration aligns with the provided parameters.
 */
CacheGroup *BuildCacheGroup(Config &config, const std::string &name, bool isTerminal, int level) {
    CacheGroup *cgp = new CacheGroup;
    CacheGroup &cg = *cgp;

    std::string prefix = "sys.caches." + name + ".";

    bool isPrefetcher = config.get<bool>(prefix + "isPrefetcher", false);
    if (isPrefetcher) {
        //build a prefetcher group
        uint32_t prefetchers = config.get<uint32_t>(prefix + "prefetchers", 1);
        cg.resize(prefetchers);
        for (std::vector<BaseCache *> &bg: cg) bg.resize(1);
        for (uint32_t i = 0; i < prefetchers; i++) {
            std::stringstream ss;
            ss << name << "-" << i;
            g_string pfName(ss.str().c_str());
            cg[i][0] = new StreamPrefetcher(pfName);
        }
        return cgp;
    }

    uint32_t size = config.get<uint32_t>(prefix + "size", 64 * 1024);
    uint32_t banks = config.get<uint32_t>(prefix + "banks", 1);
    uint32_t caches = config.get<uint32_t>(prefix + "caches", 1);

    uint32_t bankSize = size / banks;
    if (size % banks != 0) {
        panic("%s: banks (%d) does not divide the size (%d bytes)", name.c_str(), banks, size);
    }

    cg.resize(caches);
    for (std::vector<BaseCache *> &bg: cg) bg.resize(banks);

    for (uint32_t i = 0; i < caches; i++) {
        for (uint32_t j = 0; j < banks; j++) {
            std::stringstream ss;
            ss << name << "-" << i;
            if (banks > 1) {
                ss << "b" << j;
            }
            g_string bankName(ss.str().c_str());
            uint32_t domain = (i * banks + j) * zinfo->numDomains / (caches * banks);
            //(banks > 1)? nextDomain() : (i*banks + j)*zinfo->numDomains/(caches*banks);
            cg[i][j] = BuildCacheBank(config, prefix, bankName, bankSize, isTerminal, domain, level);
        }
    }

    return cgp;
}

static void InitSystem(Config &config, CXLInterface *interface) {
    // Build the cache hierarchy of the system
    std::unordered_map<std::string, std::string> parentMap; //child -> parent
    std::unordered_map<std::string, std::vector<std::vector<std::string> > > childMap;
    //parent -> children (a parent may have multiple children)

    auto parseChildren = [](std::string children) {
        // 1st dim: concatenated caches; 2nd dim: interleaved caches
        // Example: "l2-beefy l1i-wimpy|l1d-wimpy" produces [["l2-beefy"], ["l1i-wimpy", "l1d-wimpy"]]
        // If there are 2 of each cache, the final vector will be l2-beefy-0 l2-beefy-1 l1i-wimpy-0 l1d-wimpy-0 l1i-wimpy-1 l1d-wimpy-1
        std::vector<std::string> concatGroups = ParseList<std::string>(children);
        std::vector<std::vector<std::string> > cVec;
        for (std::string cg: concatGroups) cVec.push_back(ParseList<std::string>(cg, "|"));
        return cVec;
    };

    // If a network file is specified, build a Network
    std::string networkFile = config.get<const char *>("sys.networkFile", "");
    Network *network = (networkFile != "") ? new Network(networkFile.c_str()) : nullptr;

    // Build the caches
    std::vector<const char *> cacheGroupNames;
    config.subgroups("sys.caches", cacheGroupNames);
    std::string prefix = "sys.caches.";

    for (const char *grp: cacheGroupNames) {
        std::string group(grp);
        if (group == "mem") panic("'mem' is an invalid cache group name");
        if (childMap.count(group)) panic("Duplicate cache group %s", (prefix + group).c_str());

        std::string children = config.get<const char *>(prefix + group + ".children", "");
        childMap[group] = parseChildren(children);
        for (auto v: childMap[group])
            for (auto child: v) {
                if (parentMap.count(child)) {
                    panic("Cache group %s can have only one parent (%s and %s found)", child.c_str(),
                          parentMap[child].c_str(), grp);
                }
                parentMap[child] = group;
            }
    }

    // Check that children are valid (another cache)
    for (auto &it: parentMap) {
        bool found = false;
        for (auto &grp: cacheGroupNames) found |= it.first == grp;
        if (!found) panic("%s has invalid child %s", it.second.c_str(), it.first.c_str());
    }

    // Get the (single) LLC
    std::vector<std::string> parentlessCacheGroups;
    for (auto &it: childMap) {
        if (!parentMap.count(it.first)) {
            parentlessCacheGroups.push_back(it.first);
        }
    }

    if (parentlessCacheGroups.size() != 1) panic("Only one last-level cache allowed, found: %s",
                                                 Str(parentlessCacheGroups).c_str());
    std::string llc = parentlessCacheGroups[0];

    auto isTerminal = [&](std::string group) -> bool {
        return childMap[group].size() == 0;
    };

    // Build each of the groups, starting with the LLC
    //std::unordered_map<std::string, CacheGroup *> cMap;
    zinfo->cacheWarmedUp = false;
    zinfo->llcWarmupThreshold = config.get<double>("sim.llc_warmup_threshold",0.95);
    info("LLC Warmup Threshold %0.2f", zinfo->llcWarmupThreshold);

    std::list<std::string> fringe; // FIFO
    fringe.push_back(llc);
    std::list<int> lvls;
    lvls.push_back(1);
    int level;

    /*
    auto fringe_front = fringe.begin();
    std::cout << "fringe size:"<< fringe.size() << std::endl;
    for (uint32_t i = 0; i < fringe.size(); i++) {
        std::cout << *fringe_front << std::endl;
        std::advance(fringe_front, 1);
    }
    */
    while (!fringe.empty()) {
        std::string group = fringe.front();
        fringe.pop_front();
        level = lvls.front();
        lvls.pop_front();
        if (cMap.count(group)) panic("The cache 'tree' has a loop at %s", group.c_str());
        cMap[group] = BuildCacheGroup(config, group, isTerminal(group), level);
        for (auto &childVec: childMap[group]) {
            fringe.insert(fringe.end(), childVec.begin(), childVec.end());
            lvls.insert(lvls.end(), childVec.size(), level + 1);
        }
    }

    //Check single LLC
    if (cMap[llc]->size() != 1) panic("Last-level cache %s must have caches = 1, but %ld were specified", llc.c_str(),
                                      cMap[llc]->size());

    CacheGroup* llcGroup = cMap[llc];
    zinfo->numllc_banks = (*llcGroup)[0].size();
    zinfo->llc_banks = gm_memalign<BaseCache*>(CACHE_LINE_BYTES, 12);
    for(int i=0; i<zinfo->numllc_banks; ++i){
        zinfo->llc_banks[i] = (*llcGroup)[0][i];
    }


    //Populate global core info
    //assert(zinfo->numCores == coreIdx);
    //zinfo->cores = gm_memalign<Core *>(CACHE_LINE_BYTES, zinfo->numCores);
    //coreIdx = 0;
    //for (const char *group: coreGroupNames) {
    //    for (Core *core: coreMap[group]) {
    //        zinfo->cores[coreIdx++] = core;
    //        info("CoreGroup: %s  CoreIndex: %d", group, coreIdx-1);
    //    }
    //}


    /* Since we have checked for no loops, parent is mandatory, and all parents are checked valid,
     * it follows that we have a fully connected tree finishing at the LLC.
     */


    /* ------ Build the memory controllers --------------
       We want to provide the functionality to add different memory controllers
       First gather different memory groups from config file and build the controllers
    */

    std::vector<const char *> memoryGroupNames; // Parse and store the memory group names in this.
    config.subgroups("sys.memoryGroups", memoryGroupNames);
    prefix = "sys.memoryGroups.";

    uint32_t numMemControllers = 0; // Store the total number of memory controllers from all groups

    // MemoryMap stores the mem group and a pair with type of memory and number of controllers.
    std::unordered_map<std::string, std::pair<std::string, int> > memoryMap;

    // Extract the memory type and number of controllers for each memory group.
    for (const char *grp: memoryGroupNames) {
        std::string group(grp);
        // Check if this is a valid name or not
        if (!std::regex_match(group, std::regex("^memGroup-\\d+$"))) {
            panic("'%s' is an invalid memory group name", group.c_str());
        }

        // Ensure there are unique Memory group names
        auto it = memoryMap.find(group);
        if (it != memoryMap.end()) {
            panic("Duplicate memory group %s found", (prefix + group).c_str());
        }

        // Extract the type and number of controllers in each group.
        std::string type = config.get<const char *>(prefix + group + ".type", "NULL");
        uint32_t count = config.get<uint32_t>(prefix + group + ".numControllers", 0);
        if (type != "NULL" && count > 0) {
            memoryMap[group] = std::make_pair(type, count);
            numMemControllers += count;
        }
    }

    // todo: @divya Comment this part later
    // display the memory groups
    //for (const auto &entry: memoryMap) {
    //    const std::string &grp = entry.first;
    //    const auto &pair = entry.second;
    //    std::cout << grp << " - " << pair.first << " - " << pair.second << std::endl;
    //}


    // Here initialize the global memories array - mems.
    assert(numMemControllers>0); // By now we should know what are the total number of memory controllers
    g_vector<MemObject *> mems(numMemControllers, nullptr); // Initialize with nullptr, helpful later!

    zinfo->numMemControllers = numMemControllers;

    // Also initialize the perController page stats trackers.
    zinfo->memPageStats.resize(numMemControllers);


    zinfo->nic_ingress_bwdth = gm_calloc<float>(1000000);
    zinfo->nic_egress_bwdth = gm_calloc<float>(1000000);
    zinfo->nic_stat_len = 0;


    zinfo->mem_bwdth = gm_calloc<float *>(numMemControllers);
    zinfo->usedMemBws.resize(numMemControllers);
    zinfo->memArrvRatePerMillionCycles.resize(numMemControllers);


    // Here start building the memory controllers for each group based on type;
    for (const auto &entry: memoryMap) {
        const std::string &group = entry.first;
        const std::string type = entry.second.first;
        const uint32_t count = entry.second.second;

        // Extract the controller Ids;
        std::string linkedCtrlIds = config.get<const char *>(prefix + group + ".controllerIds", "");
        std::vector<uint32_t> memIds = ParseList<uint32_t>(linkedCtrlIds, ",");

        // Initialize each controller specified in the config file as per the type
        // and specific memory id
        for (auto id: memIds) {
            assert_msg(id<mems.size(),"mem id out-of-bounds!");
            if (mems[id] == nullptr) {
                std::stringstream ss;
                ss << "mem-" << id;
                g_string name(ss.str().c_str());
                //uint32_t domain = nextDomain(); //i*zinfo->numDomains/memControllers;
                uint32_t domain = id * zinfo->numDomains / numMemControllers;

                std::string prefixKey = prefix + group;

                if (interface != nullptr &&
                    std::find(interface->interfaceCtrls.begin(), interface->interfaceCtrls.end(), id) != interface->
                    interfaceCtrls.end()
                ) {
                    mems[id] = BuildMemoryController(config, prefixKey, zinfo->lineSize, zinfo->freqMHz, domain, name, id,
                                                     interface);
                    info("Attaching memory controller %u to shared CXL interface.\n", id);
                } else {
                    mems[id] = BuildMemoryController(config, prefixKey, zinfo->lineSize, zinfo->freqMHz, domain, name, id,
                                                     nullptr);
                    info("Memory controller %u is *NOT* connected to shared CXL interface.\n", id);
                }

                // Now also initialize the stats collecting entities
                zinfo->mem_bwdth[id] = ((DDRMemory*)mems[id])->mem_bwdth;

                zinfo->numMemReqTypes = 3;
                zinfo->usedMemBws[id].resize(3);
                zinfo->usedMemBws[id][0] = g_vector<float>(); // total BW
                zinfo->usedMemBws[id][1] = g_vector<float>(); // Read BW
                zinfo->usedMemBws[id][2] = g_vector<float>(); // Write BW

                zinfo->memArrvRatePerMillionCycles[id].resize(3);
                zinfo->memArrvRatePerMillionCycles[id][0] = g_vector <uint32_t> (); // total accesses
                zinfo->memArrvRatePerMillionCycles[id][1] = g_vector <uint32_t> (); // read accesses
                zinfo->memArrvRatePerMillionCycles[id][2] = g_vector <uint32_t> (); // write accesses

            }
            else {
                panic("Memory Id %u is already occupied by %s!", id, mems[id]->getName());
            }
        }
    }


    //uint32_t memControllers = config.get<uint32_t>("sys.mem.controllers", 1);
    //assert(memControllers > 0);

    //zinfo->numMemControllers = memControllers;

    //g_vector<MemObject*> mems;
    //mems.resize(memControllers);

    // zinfo->mem_bwdth = gm_calloc<float*>(memControllers);
    // // zinfo->mem_bwdth = new g_vector<float*>(memControllers);
    // // zinfo->mem_bwdth.resize(memControllers);
    // // zinfo->usedTotalBws.resize(memControllers);
    // // zinfo->usedReadBws.resize(memControllers);
    // // zinfo->usedWriteBws.resize(memControllers);

    // zinfo->usedMemBws.resize(memControllers);
    // zinfo->memArrvRatePerMillionCycles.resize(memControllers);

    /*
    for (uint32_t i = 0; i < numMemControllers; i++) {
        std::stringstream ss;
        ss << "mem-" << i;
        g_string name(ss.str().c_str());
        //uint32_t domain = nextDomain(); //i*zinfo->numDomains/memControllers;
        uint32_t domain = i*zinfo->numDomains/numMemControllers;
        if ( interface != nullptr && std::find(interface->interfaceCtrls.begin(), interface->interfaceCtrls.end(), i) != interface->interfaceCtrls.end() ) {
          mems[i] = BuildMemoryController(config, zinfo->lineSize, zinfo->freqMHz, domain, name, i, interface);
          info("Attaching memory controller %d to shared CXL interface.",i);
        } else {
          mems[i] = BuildMemoryController(config, zinfo->lineSize, zinfo->freqMHz, domain, name, i, nullptr);
          info("Memory controller %d is NOT connected to shared CXL interface.",i);
        }
        zinfo->mem_bwdth[i] = ((DDRMemory*)mems[i])->mem_bwdth;
        //zinfo->mem_bwdth->push_back(((DDRMemory*)mems[i])->mem_bwdth);

        // Divya: Use the new tracker.
        //zinfo->memBwTracker[name.c_str()] = GlobSimInfo::BwTracker();
        //zinfo->memBwTracker[name] = g_unordered_map<g_string,g_vector<float>>();
        //zinfo->memBwTracker[name] = GlobSimInfo::BwTracker();
        //zinfo->memBwTracker[name.c_str()] = std::unordered_map<std::string,std::vector<float>>();
        //zinfo->memBwTracker[name.c_str()]["wr"] = std::vector<float>();
        //zinfo->memBwTracker[name.c_str()]["rd"] = std::vector<float>();
        //zinfo->memBwTracker[name.c_str()]["total"] = std::vector<float>();

        //g_unordered_map<g_string, g_vector<float>> temp;
        //zinfo->memBwTracker[name] = gm_calloc<BwTracker*>
        //zinfo->mem_bwdth = gm_calloc<float*>(memControllers);
        //zinfo->memBwTracker["mem-0"] = gm_calloc<GlobSimInfo::BwTracker>(3);
        //GlobSimInfo::BwTracker* temp = gm_calloc<GlobSimInfo::BwTracker>(3);
        //temp[0].type = "rd"; temp[1].type = "wr"; temp[2].type = "total";
        //zinfo->memBwTracker.emplace(name,temp);

        //zinfo->usedTotalBws[i] = g_vector<float>();
        //zinfo->usedReadBws[i] = g_vector<float>();
        //zinfo->usedWriteBws[i] = g_vector<float>();

        zinfo->numMemReqTypes = 3;
        zinfo->usedMemBws[i].resize(3);
        zinfo->usedMemBws[i][0] = g_vector<float>(); // total BW
        zinfo->usedMemBws[i][1] = g_vector<float>(); // Read BW
        zinfo->usedMemBws[i][2] = g_vector<float>(); // Write BW

        zinfo->memArrvRatePerMillionCycles[i].resize(3);
        zinfo->memArrvRatePerMillionCycles[i][0] = g_vector <uint32_t> (); // total accesses
        zinfo->memArrvRatePerMillionCycles[i][1] = g_vector <uint32_t> (); // read accesses
        zinfo->memArrvRatePerMillionCycles[i][2] = g_vector <uint32_t> (); // write accesses
    }
    */

    /*for(auto &x: zinfo->memBwTracker){
        x.second["wr"] = std::vector<float>();
        x.second["rd"] = std::vector<float>();
        x.second["total"] = std::vector<float>();
    }*/

    /*
        //FIXME MARINA TO WORK WITH ALL KINDS OF MEM
        g_vector<BaseCache*> childrenVecMem;
        for (BaseCache* llcBank : (*cMap[llc])[0]) {
            childrenVecMem.push_back(llcBank);
        }
        for (MemObject* mem_obj : mems) {
            ((DDRMemory*)mem_obj)->setChildrenMem(childrenVecMem, network);
        }
    */

    // todo: Keep this for now - @Divya to check the utilty of this and comment out.
    if (numMemControllers > 1) {
        bool splitAddrs = config.get<bool>("sys.mem.splitAddrs", false);
        zinfo->useMemSplitAddrs = splitAddrs;
        if (splitAddrs) {
            MemObject *splitter = new SplitAddrMemory(mems, "mem-splitter");
            mems.resize(1);
            mems[0] = splitter;
        }
    }

    //Connect everything
    bool printHierarchy = config.get<bool>("sim.printHierarchy", false);

    // mem to llc is a bit special, only one llc
    uint32_t childId = 0;
    for (BaseCache *llcBank: (*cMap[llc])[0]) {
        llcBank->setParents(childId++, mems, network);
    }

    // Rest of caches
    for (const char *grp: cacheGroupNames) {
        if (isTerminal(grp)) continue; //skip terminal caches

        CacheGroup &parentCaches = *cMap[grp];
        uint32_t parents = parentCaches.size();
        assert(parents);

        // Linearize concatenated / interleaved caches from childMap cacheGroups
        CacheGroup childCaches;

        for (auto childVec: childMap[grp]) {
            if (!childVec.size()) continue;
            size_t vecSize = cMap[childVec[0]]->size();
            for (std::string child: childVec) {
                if (cMap[child]->size() != vecSize) {
                    panic("In interleaved group %s, %s has a different number of caches", Str(childVec).c_str(),
                          child.c_str());
                }
            }

            CacheGroup interleavedGroup;
            for (uint32_t i = 0; i < vecSize; i++) {
                for (uint32_t j = 0; j < childVec.size(); j++) {
                    interleavedGroup.push_back(cMap[childVec[j]]->at(i));
                }
            }

            childCaches.insert(childCaches.end(), interleavedGroup.begin(), interleavedGroup.end());
        }

        uint32_t children = childCaches.size();
        assert(children);

        uint32_t childrenPerParent = children / parents;
        if (children % parents != 0) {
            panic("%s has %d caches and %d children, they are non-divisible. "
                  "Use multiple groups for non-homogeneous children per parent!", grp, parents, children);
        }

        for (uint32_t p = 0; p < parents; p++) {
            g_vector<MemObject *> parentsVec;
            parentsVec.insert(parentsVec.end(), parentCaches[p].begin(), parentCaches[p].end());
            //BaseCache* to MemObject* is a safe cast

            uint32_t childId = 0;
            g_vector<BaseCache *> childrenVec;
            for (uint32_t c = p * childrenPerParent; c < (p + 1) * childrenPerParent; c++) {
                for (BaseCache *bank: childCaches[c]) {
                    bank->setParents(childId++, parentsVec, network);
                    childrenVec.push_back(bank);
                }
            }

            if (printHierarchy) {
                std::vector<std::string> cacheNames;
                std::transform(childrenVec.begin(), childrenVec.end(), std::back_inserter(cacheNames),
                               [](BaseCache *c) -> std::string {
                                   std::string s = c->getName();
                                   return s;
                               });

                std::string parentName = parentCaches[p][0]->getName();
                if (parentCaches[p].size() > 1) {
                    parentName += "..";
                    parentName += parentCaches[p][parentCaches[p].size() - 1]->getName();
                }
                info("Hierarchy: %s -> %s", Str(cacheNames).c_str(), parentName.c_str());
            }

            for (BaseCache *bank: parentCaches[p]) {
                bank->setChildren(childrenVec, network);
            }
        }
    }

    //Check that all the terminal caches have a single bank
    for (const char *grp: cacheGroupNames) {
        if (isTerminal(grp)) {
            uint32_t banks = (*cMap[grp])[0].size();
            if (banks != 1) panic("Terminal cache group %s needs to have a single bank, has %d", grp, banks);
        }
    }

    //Tracks how many terminal caches have been allocated to cores
    std::unordered_map<std::string, uint32_t> assignedCaches;
    for (const char *grp: cacheGroupNames) if (isTerminal(grp)) assignedCaches[grp] = 0;

    int app_cores;

    if (!zinfo->traceDriven) {
        //Instantiate the cores
        std::vector<const char *> coreGroupNames;
        std::unordered_map<std::string, std::vector<Core *> > coreMap;
        config.subgroups("sys.cores", coreGroupNames);

        uint32_t coreIdx = 0;
        for (const char *group: coreGroupNames) {
            if (parentMap.count(group)) panic("Core group name %s is invalid, a cache group already has that name",
                                              group);

            coreMap[group] = std::vector<Core *>();

            std::string prefix = std::string("sys.cores.") + group + ".";
            uint32_t cores = config.get<uint32_t>(prefix + "cores", 1);
            std::string type = config.get<const char *>(prefix + "type", "Simple");

            //Build the core group
            union {
                SimpleCore *simpleCores;
                TimingCore *timingCores;
                OOOCore *oooCores;
                NullCore *nullCores;
            };
            if (type == "Simple") {
                simpleCores = gm_memalign<SimpleCore>(CACHE_LINE_BYTES, cores);
            } else if (type == "Timing") {
                timingCores = gm_memalign<TimingCore>(CACHE_LINE_BYTES, cores);
            } else if (type == "OOO") {
                oooCores = gm_memalign<OOOCore>(CACHE_LINE_BYTES, cores);
                zinfo->oooDecode = true;
                //enable uop decoding, this is false by default, must be true if even one OOO cpu is in the system
            } else if (type == "Null") {
                nullCores = gm_memalign<NullCore>(CACHE_LINE_BYTES, cores);
            } else {
                panic("%s: Invalid core type %s", group, type.c_str());
            }

            if (type != "Null") {
                std::string icache = config.get<const char *>(prefix + "icache");
                std::string dcache = config.get<const char *>(prefix + "dcache");

                if (!assignedCaches.count(icache)) panic("%s: Invalid icache parameter %s", group, icache.c_str());
                if (!assignedCaches.count(dcache)) panic("%s: Invalid dcache parameter %s", group, dcache.c_str());

                for (uint32_t j = 0; j < cores; j++) {
                    std::stringstream ss;
                    ss << group << "-" << j;
                    g_string name(ss.str().c_str());
                    Core *core;

                    //Get the caches
                    CacheGroup &igroup = *cMap[icache];
                    CacheGroup &dgroup = *cMap[dcache];

                    if (config.get<uint32_t>(prefix + "app_core", 0) == 1) {
                        l1d_caches[j + 3] = dynamic_cast<FilterCache *>(dgroup[j][0]);
                    }

                    if (assignedCaches[icache] >= igroup.size()) {
                        panic("%s: icache group %s (%ld caches) is fully used, can't connect more cores to it",
                              name.c_str(), icache.c_str(), igroup.size());
                    }
                    FilterCache *ic = dynamic_cast<FilterCache *>(igroup[assignedCaches[icache]][0]);
                    assert(ic);
                    ic->setSourceId(coreIdx);
                    ic->setFlags(MemReq::IFETCH | MemReq::NOEXCL);
                    assignedCaches[icache]++;

                    if (assignedCaches[dcache] >= dgroup.size()) {
                        panic("%s: dcache group %s (%ld caches) is fully used, can't connect more cores to it",
                              name.c_str(), dcache.c_str(), dgroup.size());
                    }
                    FilterCache *dc = dynamic_cast<FilterCache *>(dgroup[assignedCaches[dcache]][0]);
                    assert(dc);
                    dc->setSourceId(coreIdx);
                    assignedCaches[dcache]++;

                    //Build the core
                    if (type == "Simple") {
                        core = new(&simpleCores[j]) SimpleCore(ic, dc, name);
                    } else if (type == "Timing") {
                        uint32_t domain = j * zinfo->numDomains / cores;
                        TimingCore *tcore = new(&timingCores[j]) TimingCore(ic, dc, domain, name);
                        zinfo->eventRecorders[coreIdx] = tcore->getEventRecorder();
                        zinfo->eventRecorders[coreIdx]->setSourceId(coreIdx);
                        core = tcore;
                    } else {
                        assert(type == "OOO");
                        uint32_t domain = j * zinfo->numDomains / cores;
                        std::string ingr, egr;
                        ingr = config.get<const char *>(prefix + "ingress", "mem");
                        // choices are: l1, l2, llc, mem, ideal
                        egr = config.get<const char *>(prefix + "egress", "mem"); // choices are: llc, mem, ideal
                        OOOCore *ocore = new(&oooCores[j]) OOOCore(ic, dc, domain, name, coreIdx, ingr, egr);
                        zinfo->eventRecorders[coreIdx] = ocore->getEventRecorder();
                        zinfo->eventRecorders[coreIdx]->setSourceId(coreIdx);
                        core = ocore;
                    }
                    coreMap[group].push_back(core);
                    coreIdx++;
                }
            } else {
                assert(type == "Null");
                for (uint32_t j = 0; j < cores; j++) {
                    std::stringstream ss;
                    ss << group << "-" << j;
                    g_string name(ss.str().c_str());
                    Core *core = new(&nullCores[j]) NullCore(name);
                    coreMap[group].push_back(core);
                    coreIdx++;
                }
            }
        }

        //Check that all the terminal caches are fully connected
        for (const char *grp: cacheGroupNames) {
            if (isTerminal(grp) && assignedCaches[grp] != cMap[grp]->size()) {
                panic("%s: Terminal cache group not fully connected, %ld caches, %d assigned", grp, cMap[grp]->size(),
                      assignedCaches[grp]);
            }
        }

        //Populate global core info
        assert(zinfo->numCores == coreIdx);
        zinfo->cores = gm_memalign<Core *>(CACHE_LINE_BYTES, zinfo->numCores);
        coreIdx = 0;
        for (const char *group: coreGroupNames) {
            for (Core *core: coreMap[group]) {
                zinfo->cores[coreIdx++] = core;
                info("CoreGroup: %s  CoreIndex: %d", group, coreIdx-1);
            }
        }


        //Init stats: cores
        for (const char *group: coreGroupNames) {
            AggregateStat *groupStat = new AggregateStat(true);
            groupStat->init(gm_strdup(group), "Core stats");
            for (Core *core: coreMap[group]) core->initStats(groupStat);
            zinfo->rootStat->append(groupStat);
        }
    } else {
        // trace-driven: create trace driver and proxy caches
        std::vector<TraceDriverProxyCache *> proxies;
        for (const char *grp: cacheGroupNames) {
            if (isTerminal(grp)) {
                for (std::vector<BaseCache *> cv: *cMap[grp]) {
                    assert(cv.size() == 1);
                    TraceDriverProxyCache *proxy = dynamic_cast<TraceDriverProxyCache *>(cv[0]);
                    assert(proxy);
                    proxies.push_back(proxy);
                }
            }
        }

        //FIXME: For now, we assume we are driving a single-bank LLC
        std::string traceFile = config.get<const char *>("sim.traceFile");
        std::string retraceFile = config.get<const char *>("sim.retraceFile", ""); //leave empty to not retrace
        zinfo->traceDriver = new TraceDriver(traceFile, retraceFile, proxies,
                                             config.get<bool>("sim.useSkews", true),
                                             // incorporate skews in to playback and simulator results, not only the output trace
                                             config.get<bool>("sim.playPuts", true),
                                             config.get<bool>("sim.playAllGets", true));
        zinfo->traceDriver->initStats(zinfo->rootStat);
    }

    //Init stats: caches, mem
    for (const char *group: cacheGroupNames) {
        AggregateStat *groupStat = new AggregateStat(true);
        groupStat->init(gm_strdup(group), "Cache stats");
        for (std::vector<BaseCache *> &banks: *cMap[group]) for (BaseCache *bank: banks) bank->initStats(groupStat);
        zinfo->rootStat->append(groupStat);
    }

    //Initialize event recorders
    //for (uint32_t i = 0; i < zinfo->numCores; i++) eventRecorders[i] = new EventRecorder();

    AggregateStat *memStat = new AggregateStat(true);
    memStat->init("mem", "Memory controller stats");
    for (auto mem: mems) mem->initStats(memStat);
    zinfo->rootStat->append(memStat);

    //alex - can't get this to work...
    //divya - Got this to Work! Just use unique names for the counters used for CXLInterface stats in mem_cntrls.cpp!
    if (nicInfo->interface != nullptr) {
        AggregateStat *ifaceStat = new AggregateStat(true);
        ifaceStat->init("CXLinterface", "CXL interface stats");
        nicInfo->interface->initStats(ifaceStat);
        zinfo->rootStat->append(ifaceStat);
    }


    //Odds and ends: BuildCacheGroup new'd the cache groups, we need to delete them
    //for (std::pair<std::string, CacheGroup *> kv: cMap) delete kv.second;
    //cMap.clear();

    std::string mem_type = config.get<const char *>("sys.mem.type", "Simple");
    if (mem_type == "Simple") {
        nicInfo->memtype = 0;
    } else {
        nicInfo->memtype = 1;
    }

    bool record_nic_access = config.get<bool>("sim.record_nic_access", true);
    nicInfo->record_nic_access = record_nic_access;

    //uint32_t num_cores_serving_nw = config.get<uint32_t>("sim.num_cores_serving_nw", (zinfo->numCores - 1));
    uint32_t num_cores_serving_nw = config.get<uint32_t>("sim.num_cores_serving_nw", (zinfo->numCores - 3));
    info("num server cores: %d\n", num_cores_serving_nw);
    nicInfo->expected_core_count = num_cores_serving_nw;
    nicInfo->registered_core_count = 0;
    nicInfo->nic_init_done = false;

    nicInfo->expected_non_net_core_count = config.get<uint32_t>("sim.num_non_net_cores",
                                                                (zinfo->numCores - 3 - num_cores_serving_nw));
    nicInfo->registered_non_net_core_count = 0;

    uint32_t hist_interval = config.get<uint32_t>("sim.hist_interval", 5000);
    nicInfo->hist_interval = hist_interval;

    uint32_t ceq_delay = config.get<uint32_t>("sim.ceq_delay", 0);
    nicInfo->ceq_delay = ceq_delay;

    uint32_t nw_roundtrip_delay = config.get<uint32_t>("sim.nw_roundtrip_delay", 100);
    nicInfo->nw_roundtrip_delay = nw_roundtrip_delay;

    bool send_in_loop = config.get<bool>("sim.send_in_loop", false);
    nicInfo->send_in_loop = send_in_loop;

    bool allow_packet_drop = config.get<bool>("sim.allow_packet_drop", false);
    nicInfo->allow_packet_drop = allow_packet_drop;

    uint32_t load_balance = config.get<uint32_t>("sim.load_balance", 0);
    nicInfo->load_balance = load_balance;
    uint32_t forced_packet_size = config.get<uint32_t>("sim.forced_packet_size", 512);
    nicInfo->forced_packet_size = forced_packet_size;


    bool enableIndependentIngressEgress = config.get<bool>("sim.enableIndependentIngressEgress",false);
    nicInfo->enableIndependentIngressEgress = enableIndependentIngressEgress;

    if(enableIndependentIngressEgress) {
        bool isContinuousInjectionEnabled = config.get<bool>("sim.isContinuousInjectionEnabled", false);
        nicInfo->isContinuousInjectionEnabled = isContinuousInjectionEnabled;
    }else{
        nicInfo->isContinuousInjectionEnabled = false;
    }

    uint32_t nonNwProcs = config.get<uint32_t>("sim.numNonNwAppProcs", 0);
    nicInfo->numNonNwAppProcs = nonNwProcs;
    nicInfo->numProcsEnteredRoi = 0;
    nicInfo->allProcsInRoi = false;

    zinfo->syncedFFProcs = nonNwProcs;

    uint32_t inval_read_rb = config.get<uint32_t>("sim.inval_read_rb", 0);
    nicInfo->inval_read_rb = inval_read_rb;

    for (uint64_t i = 0; i < zinfo->numCores; i++) {
        nicInfo->nic_elem[i].rb_left = nicInfo->recv_buf_pool_size / forced_packet_size;
    }
    //uint32_t memControllers = config.get<uint32_t>("sys.mem.controllers", 1);
    nicInfo->num_controllers = numMemControllers;

    uint32_t gmSize = config.get<uint32_t>("sim.gmMBytes", (1 << 14) /*default 1024MB*/);
    //int shmid = gm_init(((size_t)gmSize) << 20 /*MB to Bytes*/);
    nicInfo->gm_size = (uint64_t) gmSize << 20;
    info("init: gmSize: %d gm_size: %ld", gmSize, nicInfo->gm_size);


    //load_generator* lgp;
    //lgp=(load_generator*)gm_get_lg_ptr();

    //   uint32_t dist_type = config.get<uint32_t>("sim.load_dist", 0);
    //   lgp->RPCGen->set_load_dist(dist_type);

    //   //uint32_t num_keys = config.get<uint32_t>("sim.num_keys", 100);
    //   //lgp->RPCGen->set_num_keys(num_keys);
    //
    //   //uint32_t update_fraction = config.get<uint32_t>("sim.update_fraction", 10);
    //   //lgp->RPCGen->set_update_fraction(update_fraction);
    //   //lgp->interval = (zinfo->phaseLength) / (nicInfo->packet_injection_rate);
    //   uint32_t target_pacekt_count = config.get<uint32_t>("sim.packet_count", 10000);
    //   lgp->target_packet_count = (uint64_t) target_pacekt_count;
    //   uint32_t arrival_dist = config.get<uint32_t>("sim.arrival_dist", 0);
    //   lgp->arrival_dist = arrival_dist;

    //   lgp->last_core = 0;
    //lgp->sum_interval=0;


    //   // Build the load generators
    //   vector<const char*> loadGenNames;
    //   config.subgroups("sim.load_gen", loadGenNames);
    //   string lg_prefix = "sim.load_gen.";
    //   for (const char* lgi : loadGenNames) {
    //       info("loadGenName: %s", lgi);
    //       uint32_t lg_type = config.get<uint32_t>(lg_prefix+lgi+".type", 0);
    //       uint32_t lg_num_keys = config.get<uint32_t>(lg_prefix+lgi+".num_keys", 1024);

    //   }
    info("Initialized system");
}

/* Stats related helpers*/
static void PreInitStats() {
    zinfo->rootStat = new AggregateStat();
    zinfo->rootStat->init("root", "Stats");
}
static void PostInitStats(bool perProcessDir, Config &config) {
    zinfo->rootStat->makeImmutable();
    zinfo->trigger = 15000;

    std::string pathStr = zinfo->outputDir;
    pathStr += "/";

    // Absolute paths for stats files. Note these must be in the global heap.
    //const char *pStatsFile = gm_strdup((pathStr + "zsim.h5").c_str());
    //const char *evStatsFile = gm_strdup((pathStr + "zsim-ev.h5").c_str());
    //const char *cmpStatsFile = gm_strdup((pathStr + "zsim-cmp.h5").c_str());
    const char *statsFile = gm_strdup((pathStr + "zsim.out").c_str());

    if (zinfo->statsPhaseInterval) {
        const char *periodicStatsFilter = config.get<const char *>("sim.periodicStatsFilter", "");
        AggregateStat *prStat = (!strlen(periodicStatsFilter))
                                    ? zinfo->rootStat
                                    : FilterStats(zinfo->rootStat, periodicStatsFilter);
        if (!prStat) panic(
            "No stats match sim.periodicStatsFilter regex (%s)! Set interval to 0 to avoid periodic stats",
            periodicStatsFilter);


        //zinfo->periodicStatsBackend = new HDF5Backend(pStatsFile, prStat, (1 << 20) /* 1MB chunks */,
        //                                              zinfo->skipStatsVectors, zinfo->compactPeriodicStats);

        //zinfo->periodicStatsBackend->dump(true); //must have a first sample

        class PeriodicStatsDumpEvent : public Event {
        public:
            explicit PeriodicStatsDumpEvent(uint32_t period) : Event(period) {
            }

            void callback() {
                zinfo->trigger = 10000;
                //zinfo->periodicStatsBackend->dump(true /*buffered*/);
            }
        };

        //zinfo->eventQueue->insert(new PeriodicStatsDumpEvent(zinfo->statsPhaseInterval));
        //zinfo->statsBackends->push_back(zinfo->periodicStatsBackend);
    } else {
        zinfo->periodicStatsBackend = nullptr;
    }

    //zinfo->eventualStatsBackend = new HDF5Backend(evStatsFile, zinfo->rootStat, (1 << 17) /* 128KB chunks */,
    //                                              zinfo->skipStatsVectors, false /* don't sum regular aggregates*/);
    //zinfo->eventualStatsBackend->dump(true); //must have a first sample
    //zinfo->statsBackends->push_back(zinfo->eventualStatsBackend);

    if (zinfo->maxMinInstrs) {
        warn("maxMinInstrs IS DEPRECATED");
        for (uint32_t i = 0; i < zinfo->numCores; i++) {
            auto getInstrs = [i]() { return zinfo->cores[i]->getInstrs(); };
            auto dumpStats = [i]() {
                info("Dumping eventual stats for core %d", i);
                zinfo->trigger = i;
                //zinfo->eventualStatsBackend->dump(true /*buffered*/);
            };
            zinfo->eventQueue->insert(makeAdaptiveEvent(getInstrs, dumpStats, 0, zinfo->maxMinInstrs,
                                                        MAX_IPC * zinfo->phaseLength));
        }
    }

    // Convenience stats
    //StatsBackend *compactStats = new HDF5Backend(cmpStatsFile, zinfo->rootStat,
    //                                             0 /* no aggregation, this is just 1 record */, zinfo->skipStatsVectors,
    //                                             true); //don't dump a first sample.
    StatsBackend *textStats = new TextBackend(statsFile, zinfo->rootStat);
    //zinfo->statsBackends->push_back(compactStats);
    zinfo->statsBackends->push_back(textStats);
}
static void InitGlobalStats() {
    zinfo->profSimTime = new TimeBreakdownStat();
    const char *stateNames[] = {"init", "bound", "weave", "ff"};
    zinfo->profSimTime->init("time", "Simulator time breakdown", 4, stateNames);
    zinfo->rootStat->append(zinfo->profSimTime);

    ProxyStat *triggerStat = new ProxyStat();
    triggerStat->init("trigger", "Reason for this stats dump", &zinfo->trigger);
    zinfo->rootStat->append(triggerStat);

    ProxyStat *phaseStat = new ProxyStat();
    phaseStat->init("phase", "Simulated phases", &zinfo->numPhases);
    zinfo->rootStat->append(phaseStat);

    // Added by DIVYA to track the global cycles for simulation
    ProxyStat *globCycleStat = new ProxyStat();
    globCycleStat->init("globalCycles", "Global Phase Cycles", &zinfo->globPhaseCycles);
    zinfo->rootStat->append(globCycleStat);
}

void SimInit(const char *configFile, const char *outputDir, uint32_t shmid) {
    zinfo = gm_calloc<GlobSimInfo>();
    zinfo->outputDir = gm_strdup(outputDir);
    zinfo->statsBackends = new g_vector<StatsBackend *>();

    l1d_caches = gm_calloc<FilterCache *>(256);


    // Initialize the config file
    Config config(configFile);


    // Testing code ??COMMENT this out later - Divya
    //std::vector<const char*> specials;
    //config.subgroups("sys.specials",specials);
    //    dmsg("Length of specials is %d", specials.size());
    //for(const char* g: specials){
    //    dmsg("Sub-group: %s",g);
    //}

    //panic("END");

    //Debugging
    //NOTE: This should be as early as possible, so that we can attach to the debugger before initialization.
    zinfo->attachDebugger = config.get<bool>("sim.attachDebugger", false);
    zinfo->harnessPid = getppid();
    getLibzsimAddrs(&zinfo->libzsimAddrs);

    if (zinfo->attachDebugger) {
        gm_set_secondary_ptr(&zinfo->libzsimAddrs);
        notifyHarnessForDebugger(zinfo->harnessPid);
    }

    PreInitStats();

    zinfo->traceDriven = config.get<bool>("sim.traceDriven", false);

    if (zinfo->traceDriven) {
        zinfo->numCores = 0;
    } else {
        // Get the number of cores
        // TODO: There is some duplication with the core creation code. This should be fixed eventually.
        uint32_t numCores = 0;
        std::vector<const char *> groups;
        config.subgroups("sys.cores", groups);
        for (const char *group: groups) {
            uint32_t cores = config.get<uint32_t>(std::string("sys.cores.") + group + ".cores", 1);
            numCores += cores;
        }

        if (numCores == 0) panic("Config must define some core classes in sys.cores; sys.numCores is deprecated");
        zinfo->numCores = numCores;
        assert(numCores <= MAX_THREADS); //TODO: Is there any reason for this limit?
    }



    /****    SECTION INITIALIZING THE NIC RELATED FUNCTIONS ****/
    //init nic_elements ptr
    //glob_nic_elements* nicInfo= gm_calloc<glob_nic_elements>();
    nicInfo = gm_memalign<glob_nic_elements>(CACHE_LINE_BYTES); //gm_calloc<glob_nic_elements>();//
    futex_init(&(nicInfo->dpq_lock));
    futex_init(&(nicInfo->ptag_dbug_lock));

    uint32_t recv_buf_pool_size = config.get<uint32_t>("sim.recv_buf_pool_size", 524288);
    nicInfo->recv_buf_pool_size = recv_buf_pool_size;
    for (uint64_t i = 0; i < MAX_NUM_CORES; i++) {
        nicInfo->nic_elem[i].recv_buf = gm_memalign<z_cacheline>(CACHE_LINE_BYTES, recv_buf_pool_size);
        //gm_calloc<z_cacheline>(recv_buf_pool_size);
        nicInfo->nic_elem[i].rb_dir = gm_memalign<recv_buf_dir_t>(CACHE_LINE_BYTES, recv_buf_pool_size);
    }

    nicInfo->done_packet_q_head = NULL;
    nicInfo->done_packet_q_tail = NULL;

    futex_init(&(nicInfo->nic_lock));

    for (uint64_t i = 0; i < zinfo->numCores; i++) {
        nicInfo->nic_elem[i].wq = gm_memalign<rmc_wq_t>(CACHE_LINE_BYTES); //gm_calloc<rmc_wq_t>();//
        nicInfo->nic_elem[i].cq = gm_memalign<rmc_cq_t>(CACHE_LINE_BYTES); //gm_calloc<rmc_cq_t>();//
        futex_init(&nicInfo->nic_elem[i].rb_lock);
        futex_init(&nicInfo->nic_elem[i].ceq_lock);
        futex_init(&nicInfo->nic_elem[i].rcp_lock);
        nicInfo->nic_elem[i].rb_iterator = 0;
        nicInfo->nic_elem[i].cq_check_spin_count = 0;
        nicInfo->nic_elem[i].cq_check_inner_loop_count = 0;
        nicInfo->nic_elem[i].cq_check_outer_loop_count = 0;
        nicInfo->nic_elem[i].packet_pending = false;
        futex_init(&nicInfo->nic_elem[i].packet_pending_lock);
    }
    nicInfo->latencies = gm_memalign<uint64_t>(CACHE_LINE_BYTES,LAT_ARR_SIZE); // gm_calloc<uint64_t>(LAT_ARR_SIZE);//
    //nicInfo->latencies_list = gm_calloc<uint64_t>(LAT_ARR_SIZE);
    nicInfo->latencies_capa = LAT_ARR_SIZE;
    //nicInfo->latencies_list_capa = LAT_ARR_SIZE;


    //nicInfo->latencies = gm_calloc<uint64_t>(LAT_ARR_SIZE);
    nicInfo->clean_recv = config.get<uint32_t>("sim.clean_recv", 0);
    nicInfo->interface = nullptr;

    zinfo->nic_bw_gbps = config.get<uint32_t>("sim.nic_bw", 100);
    zinfo->nic_bw_BpC = ((double) zinfo->nic_bw_gbps * (1ul << 30)) / (8 * zinfo->freqMHz * 1000000.0);
    info("Instantiating NIC with bandwidth %d Gbps (%f Bytes per cycle)", zinfo->nic_bw_gbps, zinfo->nic_bw_BpC);


    zinfo->numDomains = config.get<uint32_t>("sim.domains", 1);
    uint32_t numSimThreads = config.get<uint32_t>("sim.contentionThreads", MAX((uint32_t)1, zinfo->numDomains/2));
    //gives a bit of parallelism, TODO tune
    zinfo->contentionSim = new ContentionSim(zinfo->numDomains, numSimThreads);
    zinfo->contentionSim->initStats(zinfo->rootStat);
    zinfo->eventRecorders = gm_calloc<EventRecorder *>(zinfo->numCores);

    zinfo->traceWriters = new g_vector<AccessTraceWriter *>();

    // Global simulation values
    zinfo->numPhases = 0;

    zinfo->phaseLength = config.get<uint32_t>("sim.phaseLength", 10000);
    zinfo->statsPhaseInterval = config.get<uint32_t>("sim.statsPhaseInterval", 100);
    zinfo->freqMHz = std::stod(config.get<const char *>("sys.CPUfrequency_MHz", "2403.846154"));
    info("CPU Frequency in MHz %lf, in Hz: %ld ", zinfo->freqMHz, (uint64_t)(zinfo->freqMHz*1e6));

    //Maxima/termination conditions
    zinfo->maxPhases = config.get<uint64_t>("sim.maxPhases", 0);
    zinfo->maxMinInstrs = config.get<uint64_t>("sim.maxMinInstrs", 0);
    zinfo->maxTotalInstrs = config.get<uint64_t>("sim.maxTotalInstrs", 0);

    uint64_t maxSimTime = config.get<uint32_t>("sim.maxSimTime", 0);
    zinfo->maxSimTimeNs = maxSimTime * 1000L * 1000L * 1000L;

    zinfo->maxProcEventualDumps = config.get<uint32_t>("sim.maxProcEventualDumps", 0);
    zinfo->procEventualDumps = 0;

    zinfo->skipStatsVectors = config.get<bool>("sim.skipStatsVectors", false);
    zinfo->compactPeriodicStats = config.get<bool>("sim.compactPeriodicStats", false);

    //Fast-forwarding and magic ops
    zinfo->ignoreHooks = config.get<bool>("sim.ignoreHooks", false);
    zinfo->ffReinstrument = config.get<bool>("sim.ffReinstrument", false);
    if (zinfo->ffReinstrument) {
        warn("sim.ffReinstrument = true, switching fast-forwarding on a multi-threaded process may be unstable");
    }

    zinfo->registerThreads = config.get<bool>("sim.registerThreads", false);
    zinfo->globalPauseFlag = config.get<bool>("sim.startInGlobalPause", false);

    zinfo->eventQueue = new EventQueue(); //must be instantiated before the memory hierarchy

    if (!zinfo->traceDriven) {
        //Build the scheduler
        uint32_t parallelism = config.get<uint32_t>("sim.parallelism", 2 * sysconf(_SC_NPROCESSORS_ONLN));
        if (parallelism < zinfo->numCores) info("Limiting concurrent threads to %d", parallelism);
        assert(parallelism > 0); //jeez...

        uint32_t schedQuantum = config.get<uint32_t>("sim.schedQuantum", 10000); //phases
        zinfo->sched = new Scheduler(EndOfPhaseActions, parallelism, zinfo->numCores, schedQuantum);
    } else {
        zinfo->sched = nullptr;
    }

    zinfo->blockingSyscalls = config.get<bool>("sim.blockingSyscalls", false);

    if (zinfo->blockingSyscalls) {
        warn("sim.blockingSyscalls = True, will likely deadlock with multi-threaded apps!");
    }

    // Initialize the CXL stuff here
    std::stringstream ss;
    ss << "CXL";
    g_string name(ss.str().c_str());
    uint32_t iface_bw = config.get<uint32_t>("sys.cxl.bandwidthPerDirection_GiBps", 128); //GB/s
    uint32_t iface_lat = config.get<uint32_t>("sys.cxl.latencyPerDirection_ns", 50); //ns
    zinfo->useCXL = config.get<bool>("sys.cxl.enableCXL", false);
    double load_thresh = config.get<double>("sys.cxl.loadThreshold", 0.9990);
    std::string linkedCtrls = config.get<const char *>("sys.cxl.memoryControllersAttachedToCXL", "");
    zinfo->useStateLessAlloc = config.get<bool>("sys.cxl.enableStatelessAllocation", false);
    zinfo->percStatelessAllocToCXL = config.get<double>("sys.cxl.percStatelessAllocToCXL", 0.00);
    if(zinfo->useStateLessAlloc){
        assert(zinfo->percStatelessAllocToCXL >= 0.00);
        info("Percent allocation to CXL is %0.2f",zinfo->percStatelessAllocToCXL);
    }

    zinfo->useRandPageAlloc = config.get<bool>("sys.cxl.enableRandomPageAllocation", false);
    zinfo->percRandPageAllocToCXL = config.get<double>("sys.cxl.percRandomPageAllocToCXL", 0.00);
    if(zinfo->useRandPageAlloc){
        assert(zinfo->percRandPageAllocToCXL >= 0.00);
        info("Percent random page allocation to CXL is %0.2f %%",(zinfo->percRandPageAllocToCXL * 100.0));
    }

    if (zinfo->useCXL) {
        info("Instantiating a CXL interface with %d GiB/s bandwidth and %d ns unloaded latency PER DIRECTION.\n",
             iface_bw, iface_lat);
        nicInfo->interface = new CXLInterface(iface_bw, iface_lat, load_thresh, name);

        nicInfo->interface->interfaceCtrls = ParseList<uint32_t>(linkedCtrls, ",");

        if (!nicInfo->interface->interfaceCtrls.size()) {
            info("None of the MCs is connected to the CXL interface.");
        } else {
            info("Attaching memory controllers to same single CXL interface - see below on which ones.");
            warn("Currently only DDRMemory support for CXL attachment has been implemented.\n")
            //should be easy to add support in other types of mem controllers
            for (auto iter = nicInfo->interface->interfaceCtrls.begin();
                 iter != nicInfo->interface->interfaceCtrls.end(); iter++) {
                info("MC %d is connected.", *iter);
            }
        }
    }

    InitGlobalStats();

    //Core stats (initialized here for cosmetic reasons, to be above cache stats)
    AggregateStat *allCoreStats = new AggregateStat(false);
    allCoreStats->init("core", "Core stats");
    zinfo->rootStat->append(allCoreStats);

    //Process tree needs this initialized, even though it is part of the memory hierarchy
    zinfo->lineSize = config.get<uint32_t>("sys.lineSize", 64);
    assert(zinfo->lineSize > 0);

    //Port virtualization
    for (uint32_t i = 0; i < MAX_PORT_DOMAINS; i++) zinfo->portVirt[i] = new PortVirtualizer();

    //Process hierarchy
    //NOTE: Due to partitioning, must be done before initializing memory hierarchy
    CreateProcessTree(config);
    zinfo->procArray[0]->notifyStart(); //called here so that we can detect end-before-start races

    zinfo->pinCmd = new PinCmd(
        &config, nullptr /*don't pass config file to children --- can go either way, it's optional*/, outputDir, shmid);




    /// ================================ init Load Generator ===========================================//
    void *lgp_void;
    lgp_void = gm_memalign<load_generator>(CACHE_LINE_BYTES); //gm_calloc<load_generator>(); //
    load_generator *lgp = (load_generator *) lgp_void;

    ((load_generator *) lgp)->ptag = 0;

    lgp->tc_map = gm_memalign<timestamp>(CACHE_LINE_BYTES, 65536); //gm_calloc<timestamp>(65536);//

    futex_init(&(((load_generator *) lgp)->ptc_lock));
    gm_set_lg_ptr(lgp_void);


    // Build the load generators
    std::vector<const char *> loadGenNames;
    config.subgroups("sim.load_gen", loadGenNames);
    std::string lg_prefix = "sim.load_gen.";
    uint32_t num_loadgen = loadGenNames.size();
    lgp->num_loadgen = num_loadgen;
    //dmsg("Length of the loadGenNames: %ld\n",loadGenNames.size());
    //for(auto str: loadGenNames){
    //    dmsg("str: %s", str);
    //}

    lgp->lgs = (load_gen_mod *) (gm_memalign<load_gen_mod>(CACHE_LINE_BYTES, num_loadgen));
    //(gm_calloc<load_gen_mod>(num_loadgen));//

    //uint32_t dist_type = config.get<uint32_t>("sim.load_dist", 0);
    //lgp->RPCGen->set_load_dist(dist_type);

    //uint32_t num_keys = config.get<uint32_t>("sim.num_keys", 100);
    //lgp->RPCGen->set_num_keys(num_keys);

    //uint32_t update_fraction = config.get<uint32_t>("sim.update_fraction", 10);
    //lgp->RPCGen->set_update_fraction(update_fraction);
    //lgp->interval = (zinfo->phaseLength) / (nicInfo->packet_injection_rate);
    //uint32_t target_pacekt_count = config.get<uint32_t>("sim.packet_count", 10000);
    //lgp->target_packet_count = (uint64_t) target_pacekt_count;
    //uint32_t arrival_dist = config.get<uint32_t>("sim.arrival_dist", 0);
    //lgp->arrival_dist = arrival_dist;
    lgp->sum_interval = 0;
    lgp->prev_cycle = 0;
    lgp->initialization_done = false;
    lgp->all_packets_sent = false;
    lgp->all_packets_completed = false;
    uint32_t burst_len = config.get<uint32_t>("sim.burst_len", 0);

    uint32_t tmp = 0;
    uint32_t start_core = 3; //2 nic cores + core for thread spawning master threads
    for (const char *lgi: loadGenNames) {
        info("loadGenName: %s", lgi);
        uint32_t lg_type = config.get<uint32_t>(lg_prefix + lgi + ".type", 0);
        uint32_t lg_num_keys = config.get<uint32_t>(lg_prefix + lgi + ".num_keys", 1024);
        uint32_t IR = config.get<uint32_t>(lg_prefix + lgi + ".packet_injection_rate", 10);
        uint32_t update_fraction = config.get<uint32_t>(lg_prefix + lgi + ".update_fraction", 25);
        uint32_t assoc_cores = config.get<uint32_t>(lg_prefix + lgi + ".assoc_cores", 16);
        uint32_t q_depth = config.get<uint32_t>(lg_prefix + lgi + ".q_depth", 1);
        //uint32_t arrival_dist_mod = config.get<uint32_t>(lg_prefix + lgi + ".arrival_dist", 100); //100 for not given
        uint32_t arrival_dist= config.get<uint32_t>(lg_prefix + lgi + ".arrival_dist", 100); //100 for not given
        uint32_t target_packet_count = config.get<uint32_t>(lg_prefix + lgi + ".packet_count", 10000);
        uint32_t dist_type = config.get<uint32_t>(lg_prefix + lgi + ".load_dist", 0);

        //if (arrival_dist_mod == 100) {
            //lgp->lgs[tmp].arrival_dist = lgp->arrival_dist;
            lgp->arrival_dist = arrival_dist;
        //} else {
            lgp->lgs[tmp].arrival_dist = arrival_dist;
        //}

        lgp->sent_packets = 0;
        lgp->lgs[tmp].sent_packets = 0;
        lgp->target_packet_count = (uint64_t) target_packet_count;
        lgp->lgs[tmp].target_packet_count = (uint64_t) target_packet_count;


        lgp->lgs[tmp].q_depth = q_depth;
        lgp->lgs[tmp].lg_type = lg_type;
        lgp->lgs[tmp].next_cycle = 0;
        lgp->lgs[tmp].interval = (zinfo->phaseLength) / (IR);
        lgp->lgs[tmp].burst_count = 0;
        lgp->lgs[tmp].burst_len = burst_len;
        lgp->lgs[tmp].last_core = 0;
        //start_core; - bugfix: last_core points to index of core_ids, not the actual core's id
        lgp->lgs[tmp].num_cores = assoc_cores;
        for (uint32_t i = 0; i < assoc_cores; i++) {
            lgp->lgs[tmp].core_ids[i] = start_core++;
        }
        if(nicInfo->isContinuousInjectionEnabled){
            lgp->lgs[tmp].core_ids[0]=0;
        }

        lgp->lgs[tmp].sum_interval=0;
        lgp->lgs[tmp].prev_cycle=0;

        lgp->lgs[tmp].RPCGen = new RPCGenerator(100, 10); // this call may change depending on loadgen TYPE

        lgp->lgs[tmp].RPCGen->set_lg_type(lg_type);
        lgp->lgs[tmp].RPCGen->set_load_dist(dist_type);
        lgp->lgs[tmp].RPCGen->set_num_keys(lg_num_keys);
        lgp->lgs[tmp].RPCGen->set_update_fraction(update_fraction);
        //start_core += assoc_cores;
        tmp++;
    }



    /// ================    Init independent load consumer  ============================ ///
    void *lcp_void;
    lcp_void = gm_memalign<load_consumer>(CACHE_LINE_BYTES); //gm_calloc<load_consumer>(); //
    load_consumer *lcp = (load_consumer *) lcp_void;

    ((load_consumer *) lcp)->ptag = 0;
    lcp->tc_map = gm_memalign<timestamp>(CACHE_LINE_BYTES, 65536); //gm_calloc<timestamp>(65536);//

    futex_init(&(((load_consumer *) lcp)->ptc_lock));
    gm_set_lc_ptr(lcp_void);


    // Build the load consumer
    std::vector<const char *> loadConNames;
    config.subgroups("sim.load_con", loadConNames);
    std::string lc_prefix = "sim.load_con.";
    uint32_t num_loadcon = loadConNames.size();
    lcp->num_loadcon = num_loadcon;
    lcp->lcs = (load_con_mod *) (gm_memalign<load_con_mod>(CACHE_LINE_BYTES, num_loadcon));
    lcp->all_packets_recv = false;
    lcp->all_packets_completed = false;
    //(gm_calloc<load_gen_mod>(num_loadgen));//
    tmp = 0;
    start_core = 3; //2 nic cores + core for thread spawning master threads
    for (const char *lci: loadConNames) {
        info("loadConName: %s", lci);
        uint32_t lc_type = config.get<uint32_t>(lc_prefix + lci + ".type", 0);
        uint32_t CR = config.get<uint32_t>(lc_prefix + lci + ".packet_consumption_rate", 10);
        uint32_t assoc_cores = config.get<uint32_t>(lc_prefix + lci + ".assoc_cores", 16);
        uint32_t q_depth = config.get<uint32_t>(lc_prefix + lci + ".q_depth", 1);
        //uint32_t arrival_dist_mod = config.get<uint32_t>(lg_prefix + lgi + ".arrival_dist", 100); //100 for not given
        uint32_t arrival_dist= config.get<uint32_t>(lc_prefix + lci + ".arrival_dist", 100); //100 for not given
        uint32_t target_packet_count = config.get<uint32_t>(lc_prefix + lci + ".packet_count", 10000);
        uint32_t dist_type = config.get<uint32_t>(lg_prefix + lci + ".load_dist", 0);

        lcp->arrival_dist = arrival_dist;
        lcp->lcs[tmp].arrival_dist = arrival_dist;

        lcp->recv_packets = 0;
        lcp->lcs[tmp].recv_packets = 0;
        lcp->target_packet_count = (uint64_t) target_packet_count;
        lcp->lcs[tmp].target_packet_count = (uint64_t) target_packet_count;


        lcp->lcs[tmp].q_depth = q_depth;
        lcp->lcs[tmp].lc_type = lc_type;
        lcp->lcs[tmp].next_cycle = 0;
        lcp->lcs[tmp].interval = (zinfo->phaseLength) / (CR);
        lcp->lcs[tmp].burst_count = 0;
        lcp->lcs[tmp].burst_len = burst_len;
        lcp->lcs[tmp].last_core = 0;
        //start_core; - bugfix: last_core points to index of core_ids, not the actual core's id
        lcp->lcs[tmp].num_cores = assoc_cores;
        for (uint32_t i = 0; i < assoc_cores; i++) {
            lcp->lcs[tmp].core_ids[i] = start_core++;
        }
        if(nicInfo->isContinuousInjectionEnabled){
            lcp->lcs[tmp].core_ids[0] = 1;
        }

        lcp->lcs[tmp].sum_interval=0;
        lcp->lcs[tmp].prev_cycle=0;

        tmp++;
    }


    //Caches, cores, memory controllers
    InitSystem(config, nicInfo->interface);

    //Sched stats (deferred because of circular deps)
    if (zinfo->sched) zinfo->sched->initStats(zinfo->rootStat);

    zinfo->processStats = new ProcessStats(zinfo->rootStat);

    const char *procStatsFilter = config.get<const char *>("sim.procStatsFilter", "");
    if (strlen(procStatsFilter)) {
        zinfo->procStats = new ProcStats(zinfo->rootStat, FilterStats(zinfo->rootStat, procStatsFilter));
    } else {
        zinfo->procStats = nullptr;
    }

    //It's a global stat, but I want it to be last...
    zinfo->profHeartbeats = new VectorCounter();
    zinfo->profHeartbeats->init("heartbeats", "Per-process heartbeats", zinfo->lineSize);
    zinfo->rootStat->append(zinfo->profHeartbeats);

    bool perProcessDir = config.get<bool>("sim.perProcessDir", false);
    PostInitStats(perProcessDir, config);

    zinfo->perProcessCpuEnum = config.get<bool>("sim.perProcessCpuEnum", false);

    //Odds and ends
    bool printMemoryStats = config.get<bool>("sim.printMemoryStats", false);
    if (printMemoryStats) {
        gm_stats();
    }

    //HACK: Read all variables that are read in the harness but not in init
    //This avoids warnings on those elements
    config.get<uint32_t>("sim.gmMBytes", (1 << 10));
    if (!zinfo->attachDebugger) config.get<bool>("sim.deadlockDetection", true);
    config.get<bool>("sim.aslr", false);

    //Write config out
    bool strictConfig = config.get<bool>("sim.strictConfig", true); //if true, panic on unused variables
    config.writeAndClose((std::string(zinfo->outputDir) + "/out.cfg").c_str(), strictConfig);

    zinfo->contentionSim->postInit();
    gm_set_nic_ptr(nicInfo);
    info("Initialization complete");


    //Causes every other process to wake up
    gm_set_glob_ptr(zinfo);
}
