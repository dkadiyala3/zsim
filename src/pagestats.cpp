//
// Created by dkadiyala3 on 1/11/25.
//
#include "pagestats.h"
#include "log.h"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <iomanip>

using namespace pagestats_;

// Helper functions local to pagestats to perform sorting on BaseEntry struct
bool sortByReads (const struct BaseEntry& lhs, const struct BaseEntry& rhs){
    return (lhs.numReads > rhs.numReads);
}
bool sortByWrites (const struct BaseEntry& lhs, const struct BaseEntry& rhs){
    return (lhs.numWrites > rhs.numWrites);
}
bool sortByAccesses (const struct BaseEntry& lhs, const struct BaseEntry& rhs){
    return ((lhs.numReads + lhs.numWrites) > (rhs.numReads + rhs.numWrites));
}


/* Constructor for the class*/
/*PageStats::PageStats(g_string & _prefix,
                     uint32_t& _phaseLength):
                    prefix(_prefix), phaseLength(_phaseLength){
    this->lastPhaseUpdate = 0;
}*/

/* Public exposed reporting functions */
void PageStats::enqueuePage(PageAddr _pageAddr, pagestats_::AccessType _type){
    assert( 0 <= _pageAddr && _pageAddr < UINT64_MAX);

    if(_type == pagestats_::AccessType::load || _type == pagestats_::AccessType::read ){
        this->addPageToTracker(_pageAddr, this->pageReads);
        this->addPageToTracker(_pageAddr, this->perPhasePageReads);
    }
    else if(_type == pagestats_::AccessType::store || _type == pagestats_::AccessType::write){
        this->addPageToTracker(_pageAddr,this->pageWrites);
        this->addPageToTracker(_pageAddr, this->perPhasePageWrites);
    }
    else{
        panic("unknown memory access type\n");
    }
}
void PageStats::populatePageStatsSummary(pageStatsSummary* _pageStats) {
    // In this we populate the externally passed pageStatsSummary with
    // the required type of summary.
    _pageStats->numReadOnly= 0;
    _pageStats->numReadWrite = 0;
    _pageStats->numWriteOnly = 0;
    _pageStats->totalUniquePages = 0;
    _pageStats->totalReads = 0;
    _pageStats->totalWrites = 0;
    _pageStats->totalMemAccesses = 0;

    /*Count the total memory accesses*/
    _pageStats->totalReads = this->countMemoryAccesses(&this->pageReads);
    _pageStats->totalWrites = this->countMemoryAccesses(&this->pageWrites);
    _pageStats->totalMemAccesses = _pageStats->totalReads + _pageStats->totalWrites;


    /*Count the pages stats*/
    countPages(&this->pageReads, &this->pageWrites, _pageStats);
}
void PageStats::resetPageStats() {
    this->pageWrites.clear();
    this->pageReads.clear();
}
void PageStats::reportPageStatsSummary(pageStatsSummary* _pageStats){
    std::ofstream wh;
    g_string outFileName(this->prefix+"_page-stats.summary");
    wh.open(outFileName.c_str(), std::ofstream ::out);

    if(wh.is_open()){
        wh << "# Page statistics for "<<prefix<<std::endl;
        wh << "total-unique-pages,"<<_pageStats->totalUniquePages<<std::endl;
        wh << "read-only-pages,"<<_pageStats->numReadOnly<<std::endl;
        wh << "read-write-pages,"<<_pageStats->numReadWrite<<std::endl;
        wh << "write-only-pages,"<<_pageStats->numWriteOnly<<std::endl;
        wh << "total-memory-accesses,"<<_pageStats->totalMemAccesses<<std::endl;
        wh << "mem-read-accesses,"<<_pageStats->totalReads<<std::endl;
        wh << "mem-write-accesses,"<<_pageStats->totalWrites<<std::endl;
    }
    else{
        panic("Cannot open the file to write!");
    }

    wh.close();

}
void PageStats::dumpMemoryAccessHistograms() {
    /* Compute the Histogram for pageReads and pageWrites*/
    std::map<uint32_t, uint32_t> histPageReads;
    std::map<uint32_t, uint32_t> histPageWrites;

    computePageAccessHistogram(&this->pageReads, &histPageReads);
    computePageAccessHistogram(&this->pageWrites, &histPageWrites);

    std::ofstream wh;
    g_string outFileName(this->prefix+"_page-reads.histogram");
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        wh <<"#reads-per-page, count"<<std::endl;
        for(auto &pair: histPageReads){
            wh << pair.first <<","<< pair.second<<std::endl;
        }
    }else{
        panic("Cannot open file to write");
    }
    wh.close();

    outFileName = this->prefix+"_page-writes.histogram";
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        wh <<"#writes-per-page, count"<<std::endl;
        for(auto &pair: histPageWrites){
            wh << pair.first <<","<< pair.second<<std::endl;
        }
    }else{
        panic("Cannot open file to write");
    }
    wh.close();

}
void PageStats::dumpPageAccessCDF() {
    // This function sorts each page by the total number of accesses
    uint32_t totalMemoryAccesses=0;

    // Need a folder to hold all the page info entries
    PageVector pageFolder;

    PageTracker::iterator _pageItr;

    // Usually the writes to a page are subset of reads to a page at memory level.
    for(auto &pair: this->pageReads){
        struct BaseEntry entry;
        entry.pageAddr = pair.first;

        _pageItr = this->pageWrites.find(pair.first);
        if(_pageItr != this->pageWrites.end()){
            entry.numReads = pair.second;
            entry.numWrites = _pageItr->second; // capture num writes for the page
        }
        else{
            entry.numReads = pair.second;
            entry.numWrites = 0;
        }

        totalMemoryAccesses += entry.numWrites + entry.numReads;
        pageFolder.emplace_back(entry);
    }

    // this is redundant step, but for a sanity check to catch any rare corner cases
    for(auto& pair: this->pageWrites){
        struct BaseEntry entry;
        entry.pageAddr = pair.first;

        _pageItr = this->pageReads.find(pair.first);
        if(_pageItr == this->pageReads.end()) {
            entry.numReads = 0;
            entry.numWrites = pair.second;

            totalMemoryAccesses += entry.numWrites + entry.numReads;
            pageFolder.emplace_back(entry);
        }
    }


    // sort the pageFolder vector
    std::sort(pageFolder.begin(),pageFolder.end(),sortByAccesses);


    // Now report the CDF
    std::ofstream wh;
    g_string outFileName(this->prefix+"_page-memory-access.cdf");
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        wh <<"#pageAddr, #reads, #writes, #total, #%reads, #%writes, CDF"<<std::endl;

        // Compute the CDF
        uint64_t runningSum = 0;
        double CDF = 0.0; double percReads =0.0; double percWrites = 0.0;
        for(auto &entry: pageFolder){
            runningSum += entry.numReads + entry.numWrites;
            CDF = (double) runningSum / totalMemoryAccesses;
            percReads = (double) entry.numReads / (entry.numReads + entry.numWrites);
            percWrites = (double) entry.numWrites / (entry.numReads + entry.numWrites);

            wh << entry.pageAddr  <<","
               << entry.numReads  <<","
               << entry.numWrites <<","
               << (entry.numReads + entry.numWrites) <<","
               << std::setprecision(4) << std::fixed << percReads <<","
               << std::setprecision(4) << std::fixed << percWrites <<","
               << std::setprecision(4) << std::fixed << CDF
               << std::endl;
        }
    }
    else{ panic("Cannot open file to write");}
    wh.close();
}
void PageStats::dumpRawPageStats(){
    g_string outFileName = "_page-reads.raw";
    this->dumpRawPageAccessData(this->pageReads,outFileName);

    outFileName = "_page-writes.raw";
    this->dumpRawPageAccessData(this->pageWrites, outFileName);
}
void PageStats::updateAndResetPerPhaseTrackers(uint32_t numPhases){

    uint32_t delta = numPhases - lastPhaseUpdate;
    if( delta > 1 ){
        for(uint32_t i=0; i<(delta-1); ++i){
            PageVector temp;
            this->perPhasePageData.emplace_back(temp);
            lastPhaseUpdate = this->perPhasePageData.size();
        }
    }

    PageVector temp;
    PageTracker::iterator _pageItr;

    // Cannot write to a page without reading it first from memory.
    for (auto &pair: this->perPhasePageReads) {
        struct BaseEntry entry;
        entry.pageAddr = pair.first;

        _pageItr = this->perPhasePageWrites.find(pair.first);
        if (_pageItr != this->perPhasePageWrites.end()) {
            entry.numReads = pair.second;
            entry.numWrites = _pageItr->second;
        } else {
            entry.numReads = pair.second;
            entry.numWrites = 0;
        }

        temp.emplace_back(entry);
    }

    // this is redundant step, but for a sanity check to catch any rare corner cases
    for (auto &pair: this->perPhasePageWrites) {
        struct BaseEntry entry;
        entry.pageAddr = pair.first;

        _pageItr = this->perPhasePageReads.find(pair.first);
        if (_pageItr == this->perPhasePageReads.end()) {
            entry.numReads = 0;
            entry.numWrites = pair.second;

            temp.emplace_back(entry);
        }
    }

    // update this entry to main tracking structure.
    this->perPhasePageData.emplace_back(temp);

    // Now reset the perPhase trackers for tracking next phase.
    this->perPhasePageReads.clear();
    this->perPhasePageWrites.clear();

    // update the lastPhase to current
    lastPhaseUpdate = numPhases;

}

/*
void PageStats::dumpPerPhaseBwContribution(uint32_t& phaseLength, uint64_t& numPhases) {

    uint64_t totalPhases = numPhases;
    if(numPhases != this->perPhasePageData.size()) {
        totalPhases = this->perPhasePageData.size();
    }
    std::cout << this->prefix << " Reported Phases: " << numPhases
              << " Measured Phases: " << this->perPhasePageData.size()
              << std::endl;

    // Holds the Bytes/cycle for each page in each phase.
    this->populatePageToBwArray(phaseLength, totalPhases);


    // Dump the summarized pageToBwArray
    std::ofstream wh;
    g_string outFileName(this->prefix+"_page-to-BW.csv");
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        //wh <<"#pageAddr, #reads, #writes, #total, #%reads, #%writes, CDF"<<std::endl;

        // Compute the CDF
        //uint64_t runningSum = 0;
        //double CDF = 0.0; double percReads =0.0; double percWrites = 0.0;
        for(auto &entry: this->pageToBwArray){
                wh << entry.first<<", ";
            for(auto &value: entry.second) {
                wh <<std::setprecision(2) << std::fixed << value <<", ";
            }
                wh << std::endl;
        }
    }
    else{ panic("Cannot open file to write");}
    wh.close();

}
*/

void PageStats::dumpPerPhaseBwContribution(uint32_t& linesize, uint32_t& cpuFreqMHz,
                                          uint32_t &phaseLength, float& deviceBwMBps) {

    uint32_t totalPhases = this->perPhasePageData.size();

    // just per phase!
    uint32_t totalCycles = phaseLength;
    uint32_t phaseIdx = 0;

    float convFactor = ((float) linesize/totalCycles)*(cpuFreqMHz);

    struct PhaseBwInfo{
        uint32_t phaseIdx= 0 ;
        uint32_t reads = 0;
        uint32_t writes = 0;
        uint32_t accesses = 0;
        uint32_t pageCount = 0;
        float readBw = 0;
        float writeBw = 0;
        float totalBw = 0;
    };

    std::vector<PhaseBwInfo> perPhaseBwDataForEntireExecution;

    for (auto &pagevector: perPhasePageData) {
        PhaseBwInfo temp;
        temp.phaseIdx = phaseIdx;
        temp.pageCount = pagevector.size();
        for (auto &entry: pagevector) {
            // inner loop corresponds to the page entries in a phase.
            temp.reads += entry.numReads;
            temp.writes += entry.numWrites;
            temp.accesses += (entry.numWrites + entry.numReads);
        }
            temp.readBw = (float) temp.reads * convFactor;
            temp.writeBw = (float) temp.writes * convFactor;
            temp.totalBw = (float) temp.accesses * convFactor;

            perPhaseBwDataForEntireExecution.emplace_back(temp);
        // outer loop corresponds to phase count in perPhasePageData.
        ++phaseIdx;
    }

    // finally print this to a file.
    std::ofstream wh;
    g_string outFileName(this->prefix+"_per-phase-BW.csv");
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        wh <<"# Reports the per-phase BW (MB/S) in each phase"<<std::endl;
        wh <<"# lineSize:, "<<linesize<<std::endl;
        wh <<"# cpuFreq(MHz):, "<<cpuFreqMHz<<std::endl;
        wh <<"# total phases:, "<<totalPhases<<std::endl;
        wh <<"# phaseLength:, "<<phaseLength<<std::endl;
        wh <<"# maxDeviceBw(MB/s):, "<<deviceBwMBps<<std::endl;
        wh <<"#phase, numReads, numWrites, totalAccesses, numPages, readBw(MB/s), writeBw(MB/s), totalBw(MB/s), %deltaBW(MB/s)"<<std::endl;

        for(auto &entry: perPhaseBwDataForEntireExecution){
            wh << entry.phaseIdx<<", "
               << entry.reads<<", "
               << entry.writes<<", "
               << entry.accesses<<", "
               << entry.pageCount<<", "
               << std::setprecision(3)<<std::fixed<<entry.readBw<<", "
               << std::setprecision(3)<<std::fixed<<entry.writeBw<<", "
               << std::setprecision(3)<<std::fixed<<entry.totalBw<<", "
               << std::setprecision(3)<<std::fixed<<((entry.totalBw-deviceBwMBps)*100.0/deviceBwMBps)<<"%"
               << std::endl;
        }
    }
    else{ panic("Cannot open file to write");}
    wh.close();
}
void PageStats::dumpPerPageBwContribution(uint32_t& linesize, uint32_t& cpuFreqMHz,
                                          uint32_t &phaseLength, uint32_t numPhases) {
    uint32_t totalPhases = numPhases;
    if(numPhases != this->perPhasePageData.size()) {
        totalPhases = this->perPhasePageData.size();
    }
    std::cout << this->prefix << " Reported Phases: " << numPhases
              << " Measured Phases: " << this->perPhasePageData.size()
              << std::endl;

    // generate per page stats info.
    this->populatePerPageStats(phaseLength, totalPhases);

    uint64_t totalCycles = phaseLength*totalPhases;

    float convFactor = ((float) linesize/totalCycles)*(cpuFreqMHz);

    struct PageBwInfo{
        uint64_t pageAddr = 0;
        uint32_t reads = 0;
        uint32_t writes = 0;
        uint32_t accesses = 0;
        uint32_t phaseCount = 0;
        float readBw = 0;
        float writeBw = 0;
        float totalBw = 0;
    };

    std::vector<PageBwInfo> perPageBwDataForEntireExecution;
    // For each page report the readBw contrib, write Bw contribution and
    // total Bw contribution for entire execution.
    for(auto& pair: this->perPageToPhaseDataMap){
        PageBwInfo temp;
        temp.pageAddr = pair.first;
        temp.phaseCount = pair.second.size();
        for(auto& entry: pair.second) {
            temp.reads += entry.reads;
            temp.writes += entry.writes;
            temp.accesses += entry.accesses;
        }
            temp.readBw  = (float) temp.reads * convFactor;
            temp.writeBw = (float) temp.writes * convFactor;
            temp.totalBw = (float) temp.accesses * convFactor;
            perPageBwDataForEntireExecution.emplace_back(temp);
    }

    // sort this array by max contribution
    std::sort(perPageBwDataForEntireExecution.begin(),
              perPageBwDataForEntireExecution.end(),
              [](PageBwInfo& lhs, PageBwInfo& rhs){
                    return(lhs.totalBw > rhs.totalBw);
    });

    // finally print this to a file.
    std::ofstream wh;
    g_string outFileName(this->prefix+"_per-page-BW.csv");
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        wh <<"# Reports the per-page BW (MB/S) for entire execution"<<std::endl;
        wh <<"# lineSize:, "<<linesize<<std::endl;
        wh <<"# cpuFreq(MHz):, "<<cpuFreqMHz<<std::endl;
        wh <<"# total phases:, "<<totalPhases<<std::endl;
        wh <<"# phaseLength:, "<<phaseLength<<std::endl;
        wh <<"#pageAddr, numReads, numWrites, totalAccesses, numPhases, readBw(MB/s), writeBw(MB/s), totalBw(MB/s)"<<std::endl;

        for(auto &entry: perPageBwDataForEntireExecution){
            wh << entry.pageAddr<<", "
               << entry.reads<<", "
               << entry.writes<<", "
               << entry.accesses<<", "
               << entry.phaseCount<<", "
               << std::setprecision(3)<<std::fixed<<entry.readBw<<", "
               << std::setprecision(3)<<std::fixed<<entry.writeBw<<", "
               << std::setprecision(3)<<std::fixed<<entry.totalBw
               << std::endl;
        }
    }
    else{ panic("Cannot open file to write");}
    wh.close();
}





/* private methods exclusive to the class */
void PageStats::addPageToTracker(pagestats_::PageAddr _pageAddr,
                                 pagestats_::PageTracker& _tracker) {
    PageTracker::iterator _pageItr;
    _pageItr = _tracker.find(_pageAddr);
    if(_pageItr != _tracker.end()){
        // If the page already exists in the tracker, then increase its count;
        _tracker[_pageAddr] += 1;
    }
    else{
        // Adding the page to the tracker for first time
        _tracker.emplace(_pageAddr, 1);
    }
}
int PageStats::computePageAccessHistogram(PageTracker* _pageTracker,
                                          std::map<uint32_t, uint32_t>* _outHist) {

    /* Prepares the histogram for how many times a page has been accessed
       Basically counts the frequency of how many pages had given bin # of accesses
    */

    std::map<uint32_t, uint32_t>::iterator bin; // Iterator to iterate over histogram.

    for(auto &pair : *(_pageTracker) ){
        bin = _outHist->find(pair.second);

        // Count frequency of accesses type per page.
        if(bin != _outHist->end()){
            bin->second += 1;
        }else{
            _outHist->emplace(pair.second,1);
        }
    }
    return 0;
}
int PageStats::countPages(PageTracker *_pageReads, PageTracker *_pageWrites,
                          pageStatsSummary *entry) {

    if(_pageReads == nullptr || _pageWrites == nullptr) return -1;

    PageTracker::iterator _pageItr;

    for(auto &pair: *(_pageReads)){
        _pageItr = _pageWrites->find(pair.first);
        if(_pageItr != _pageWrites->end()){
            entry->numReadWrite += 1;
        }
        else{
            entry->numReadOnly += 1;
        }
    }

    entry->numWriteOnly = _pageWrites->size() - entry->numReadWrite;
    entry->totalUniquePages = entry->numReadOnly + entry->numWriteOnly + entry->numReadWrite;
    return 0;
}
uint32_t PageStats::countMemoryAccesses(PageTracker* _tracker) {
    if(_tracker == nullptr) return -1;
    uint32_t count = 0;
    for(auto pair: *(_tracker)){
        count += pair.second;
    }
    return count;
}
void PageStats::dumpRawPageAccessData(PageTracker& _tracker, g_string& filename) {
    std::ofstream wh;
    g_string outFileName(this->prefix+filename);
    wh.open(outFileName.c_str(), std::ofstream ::out);
    if(wh.is_open()){
        wh <<"#pageAddr, #accesses"<<std::endl;
        std::vector<std::pair<uint64_t,uint32_t>> keyValuePairs(_tracker.begin(),
                                                                _tracker.end());

        std::sort(keyValuePairs.begin(),keyValuePairs.end(),
                  [](const PairType<uint64_t, uint32_t>& lhs,
                     const PairType<uint64_t, uint32_t>& rhs){
                      return lhs.first < rhs.first;
                  });

        for(auto& pair: keyValuePairs){
            wh <<pair.first<<","<<pair.second<<std::endl;
        }
    }
    else{panic("Cannot open file to write");}
    wh.close();
}
/*float PageStats::computeReqsPerCycle(uint32_t &phaseLength, pagestats_::BaseEntry &entry) {
    return ( (float)(entry.numReads+entry.numWrites) / phaseLength);
}*/
/*void PageStats::populatePageToBwArray(uint32_t& phaseLength, uint64_t& numPhases){

    unorderedMapType<uint64_t, g_vector<float>>::iterator it;
    uint64_t page = 0;
    uint64_t phaseIdx = 0;

    for(auto& folder: perPhasePageData){
        // outer-loop corresponds to the phases;
        for(auto& entry: folder){
            // inner loop corresponds to the entries in a phase.
            page = entry.pageAddr;
            it = this->pageToBwArray.find(page);
            if(it!=this->pageToBwArray.end()){
                // Already an entry for this page exists in the tracker.
                // Just update the corresponding phase's Req/cycle;
                this->pageToBwArray[page][phaseIdx]= computeReqsPerCycle(phaseLength, entry);
            }
            else{
                // Entering the page into the tracker for the first time.
                // Initialize the vector and add the entry
                g_vector<float> temp(numPhases, 0.0);
                temp[phaseIdx] = computeReqsPerCycle(phaseLength, entry);//compute the Req/cycle ;
                this->pageToBwArray.emplace(page,temp);
            }
        }
        // update the phase index;
        ++phaseIdx;
    }
}*/
void PageStats::populatePerPageStats(uint32_t& phaseLength, uint32_t& numPhases) {

    PerPageStatsType::iterator it;
    uint64_t pageAddr = 0;
    uint32_t phaseIdx = 0;

    for (auto &pagevector: perPhasePageData) {
        for (auto &entry: pagevector) {
            // inner loop corresponds to the page entries in a phase.
            struct PhaseEntry temp = {phaseIdx,
                               entry.numReads,
                               entry.numWrites,
                               (entry.numReads + entry.numWrites)};

            pageAddr = entry.pageAddr;
            it = this->perPageToPhaseDataMap.find(pageAddr);
            if (it != this->perPageToPhaseDataMap.end()) {
                // Page already exists in the tracker. Append the phase data to the page key
                this->perPageToPhaseDataMap[pageAddr].emplace_back(temp);
            } else {
                // Entering the page into the tracker for the first time.
                //g_vector<PhaseEntry> phaseEntryVector = {temp};
                std::vector<PhaseEntry> phaseEntryVector = {temp};
                this->perPageToPhaseDataMap.emplace(pageAddr, phaseEntryVector);
            }
        }

        // outer loop corresponds to phase count in perPhasePageData.
        ++phaseIdx;
    }
}