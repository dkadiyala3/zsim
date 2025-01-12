//
// Created by dkadiyala3 on 1/11/25.
//

#ifndef PAGESTATS_H
#define PAGESTATS_H

#include "g_std/g_unordered_map.h"
#include "g_std/g_vector.h"
#include "g_std/g_string.h"

#include "pad.h"
#include <map>
#include <unordered_map>
#include <vector>
#include <string>


/*
 * What does this class provide?
 * This class has the required data structures and methods to track and report
 * page related statistics at a given component level (e.g. memory, core, etc.)
 */
namespace pagestats_ {
    // AccessTypes to be used within pagestats
    enum class AccessType {
        read, load = 0,
        write, store = 1,
        null
    };
    // struct holding the summary of pagestats for a run
    typedef struct pageStatsSummary {
        uint32_t numReadOnly;
        uint32_t numReadWrite;
        uint32_t numWriteOnly;
        uint32_t totalUniquePages;

        uint32_t totalReads;
        uint32_t totalWrites;
        uint32_t totalMemAccesses;
    } pageStatsSummary;
    // struct holding a simple page tracking entry
    struct BaseEntry {
        uint64_t pageAddr;
        uint32_t numReads;
        uint32_t numWrites;
    };



    // PageTracker is a HashMap with <pageAddr, count>;
    // Counts how many accesses happened to a page.
    template<typename K, typename V>
    using unorderedMapType = g_unordered_map<K, V>;
    template<typename K, typename V>
    using orderedMapType = std::map<K, V>;

    // Custom pair type the hold the page info
    template<typename K, typename V>
    using PairType = std::pair<K, V>;

    // Type definitions
    typedef uint64_t PageAddr;
    typedef unorderedMapType<uint64_t, uint32_t> PageTracker;
    typedef g_vector<BaseEntry> PageVector;

    struct PhaseEntry{
        uint32_t phase;
        uint32_t reads;
        uint32_t writes;
        uint32_t accesses;
    };
    //typedef unorderedMapType<uint64_t,g_vector<PhaseEntry>> PerPageStatsType;
    typedef std::unordered_map<uint64_t,std::vector<PhaseEntry>> PerPageStatsType;

    // Helper functions;
    class PageStats {
    private:
        g_string prefix = "NULL";

        /* Need a structure to track the reads and writes for all the phases*/
        PageTracker pageReads;
        PageTracker pageWrites;

        /* private methods used within the class*/
        int countPages(PageTracker *_pageReads, PageTracker *_pageWrites,
                       pageStatsSummary *entry);
        uint32_t countMemoryAccesses(PageTracker *_tracker);
        int computePageAccessHistogram(PageTracker *_pageTracker,
                                       std::map<uint32_t, uint32_t> *_outHist);
        void dumpRawPageAccessData(PageTracker &_tracker, g_string &filename);
        void addPageToTracker(PageAddr _pageAddr, PageTracker& _tracker);

        /* Need a temporary per-phase phase trackers*/
        PageTracker perPhasePageReads;
        PageTracker perPhasePageWrites;

        /* store the cumulative per-phase page data */
        uint64_t lastPhaseUpdate;
        g_vector<PageVector> perPhasePageData;

        //unorderedMapType<uint64_t, g_vector<float>> pageToBwArray;
        //void populatePageToBwArray(uint32_t& phaseLength, uint64_t& numPhases);
        //float computeReqsPerCycle(uint32_t& phaseLength, BaseEntry& entry);

        PerPageStatsType perPageToPhaseDataMap;
        void populatePerPageStats(uint32_t& phaseLength, uint32_t& numPhases);


    public:
        explicit PageStats(const g_string &_prefix):prefix(_prefix) {
            this->lastPhaseUpdate=0;
        }

        /* Define methods to interact with the class*/
        void enqueuePage(PageAddr _pgAddr, pagestats_::AccessType _type);
        void populatePageStatsSummary(pageStatsSummary* _pageStats);

        g_string getName() { return prefix; }

        /*reset the trackers*/
        void resetPageStats();

        /* functions to process the structures and report the data to file */
        void reportPageStatsSummary(pageStatsSummary* _pageStats);
        void dumpMemoryAccessHistograms();
        void dumpPageAccessCDF();
        void dumpRawPageStats();
        void updateAndResetPerPhaseTrackers(uint32_t numPhases);
        //void dumpPerPhaseBwContribution(uint32_t& phaseLength, uint64_t& numPhases);

        void dumpPerPhaseBwContribution(uint32_t& linesize,
                                       uint32_t& cpuMHz,
                                       uint32_t& phaseLength,
                                       float& deviceBwMBps);
        void dumpPerPageBwContribution(uint32_t& linesize,
                                       uint32_t& cpuMHz,
                                       uint32_t& phaseLength,
                                       uint32_t numPhases);
    };
}

#endif //PAGESTATS_H
