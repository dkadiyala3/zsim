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

//#include "timing_event.h"
//#include "event_recorder.h"
#include "mem_ctrls.h"
#include "zsim.h"

uint64_t SimpleMemory::access(MemReq& req) {
    switch (req.type) {
        case PUTS:
        case PUTX:
            *req.state = I;
            break;
        case GETS:
            *req.state = req.is(MemReq::NOEXCL)? S : E;
            break;
        case GETX:
            *req.state = M;
            break;

        default: panic("!?");
    }

    uint64_t respCycle = req.cycle + latency;
    assert(respCycle > req.cycle);
/*
    if ((req.type == GETS || req.type == GETX) && eventRecorders[req.srcId]) {
        Address addr = req.lineAddr<<lineBits;
        MemAccReqEvent* memEv = new (eventRecorders[req.srcId]->alloc<MemAccReqEvent>()) MemAccReqEvent(nullptr, false, addr);
        TimingRecord tr = {addr, req.cycle, respCycle, req.type, memEv, memEv};
        eventRecorders[req.srcId]->pushRecord(tr);
    }
*/
    return respCycle;
}


// ------ CXL interface implemented as simple MD1 Queue using MD1memory format
/*
    Flit formatting in CXL-3.0 LO mode: 256B flit, split into two sub-flits of 128B
    236B + 20B of overhead

    Manage interface as x16, with 16B slots. Only 15/16 slots are useful data, rest are metadata (CRC, FEC, ..)
    Each 16B slots is either a Data slot or a Header slot . (Please refer to Figure 6-10. Standard 256B Flit Applied to Physical Lanes (x16)
    in CXL 3.2 specification document.)
    A header slot carries addresses, and is either a DRS (Data response) or an NDR (non-data response)
    Addresses can be batched together into a single header slot - apparently supported batches are DRS+NDR, 2DRS, 2NDR, 3DRS, maybe more possible combos
    For simplicity, assume that packing of 2 headers per slot is achieved. Emulate this by incurring 8B of data transfer per header
    Currently this is done by having the caller of accessTX(), accessRX() include these additional bytes

    ========== LATEST UPDATE BY DIVYA ===============
    Considering the implementation specifics we shall stick to 64B flit mode in both the Physical Layer and Link Layer.
    Flit formatting in CXL-3.2 for 68B flit: In 68B Flit mode, a 16-bit Protocol ID field is associated with each
    528-bit flit payload (512 bits of payload + 16 bits of CRC) received from the link layer, which is striped
    across the lanes on an 8-bit granularity. (Refer to section 6.2.2 in CXL-3.2 spec)

    A x16 CXL link has a raw bandwidth of 64 (128) GB/s per direction at 32.0 (64.0) GT/s data rate. However, there are
    protocol overheads due to the link transferring data besides the actual payload including headers, CRC, and protocol
    ID/Flit HDR (see Section 3.2). Additionally, different workloads lead to different request and response patterns and
    use up Flit slots differently. Thus, the realizable data bandwidth is determined by a multi-layer interaction between
    workload, protocol, and underlying IP. ( ** REFERENCE **: Please refer section 6.3 of Debendra Das Sharma, Robert Blankenship,
    and Daniel Berger. 2024. An Introduction to the Compute Express Link (CXL) Interconnect. ACM Comput. Surv. 56, 11,
    Article 290 (November 2024), 37 pages. https://doi.org/10.1145/3669900 )

    Depending on CXL.io or CXL.mem, there are different link efficiencies.
    For CXL.io in 68-Byte Flit mode, assuming a 2% DLLP overhead, link efficiency is 0.906 and 0.92 with sync Hdr
    on or off, respectively

    CXL.cache+mem in 68-Byte Flit mode (CXL 1.1-2.0) has three common overheads: 128/130 represents the sync Hdr overhead
    (unless sync Hdr bypass is supported), 374/375 represents the bandwidth loss due to SKP Ordered Sets for common clock
    (higher for other modes), and 64/68 represents the Flit overhead (2 Bytes each for protocol ID and Flit CRC).
    This results in a link efficiency of 0.924 with sync Hdr on and 0.939 when sync Hdr is off, respectively.
    ( ** REFERENCE **: Please refere section "Realizable Bandwidth on a x16 CXL Link" of D. D. Sharma, "Compute Express Link
    (CXL): Enabling Heterogeneous Data-Centric Computing With Heterogeneous Memory Hierarchy," in IEEE Micro, vol. 43,
    no. 2, pp. 99-109, 1 March-April 2023, doi: 10.1109/MM.2022.3228561.)

    Assuming Sync HDR OFF,  we shall use a link efficiency of 0.939.
*/


CXLInterface::CXLInterface(uint32_t _bandwidth, uint32_t _latency, double _loadThresh,
                           g_string& _name
                           ):
                           bandwidth(_bandwidth), latency(_latency),
                           loadThresh(_loadThresh),name(_name){
  lastTXPhase = 0;
  lastRXPhase = 0;

  //effectiveBandwidth = bandwidth * 15.0 / 16.0; //read above why
  //double bytesPerCycle = ((double)effectiveBandwidth * (1ull << 30)) / ((double)zinfo->freqMHz * 1000000);
  //assert(bytesPerCycle > 0.0);

  effectiveBandwidth = bandwidth * CXL_LINK_EFF; //read above why
  zeroLoadLatency = (uint32_t)((double)latency * zinfo->freqMHz / 1000); //convert ns to cycles

  info("%s initiated with zero load latency of %d cycles and effective bandwidth of %f GB/s.", name.c_str(), zeroLoadLatency, effectiveBandwidth);

  smoothedBytesTXed = 0.0;
  smoothedBytesRXed = 0.0;

  smoothedBytesTXtotal = 0.0;
  smoothedBytesRXtotal = 0.0;
  smoothedBytesTXMem = 0.0;
  smoothedBytesRXMem = 0.0;
  smoothedBytesTXIo = 0.0;
  smoothedBytesRXIo = 0.0;
  smoothedBytesTXMetaData = 0.0;
  smoothedBytesRXMetaData = 0.0;

  curPhaseTXBytes.set(0);
  curPhaseRXBytes.set(0);

  curPhaseTXBytesTotal.set(0);
  curPhaseRXBytesTotal.set(0);
  curPhaseTXBytesMem.set(0);
  curPhaseRXBytesMem.set(0);
  curPhaseTXBytesIO.set(0);
  curPhaseRXBytesIO.set(0);
  curPhaseTXBytesMetaData.set(0);
  curPhaseRXBytesMetaData.set(0);



  curLatencyTX = zeroLoadLatency;
  curLatencyRX = zeroLoadLatency;

  lastPrintPhase = 0;

  futex_init(&updateTXLock);
  futex_init(&updateRXLock);
  futex_init(&printLock);

  profMemRX.set(0);
  profMemTX.set(0);
  profMemRXLat.set(0);
  profMemTXLat.set(0);

  profIoRX.set(0);
  profIoTX.set(0);
  profIoRXLat.set(0);
  profIoTXLat.set(0);
}
void CXLInterface::printBandwidth() {
    futex_lock(&printLock);

        uint64_t phaseCycles = (zinfo->numPhases - lastRXPhase) * zinfo->phaseLength;

        smoothedBytesTXtotal = curPhaseTXBytesTotal.get() * 0.5 + smoothedBytesTXtotal * 0.5;
        smoothedBytesRXtotal = curPhaseRXBytesTotal.get() * 0.5 + smoothedBytesRXtotal * 0.5;

        smoothedBytesTXMem = curPhaseTXBytesMem.get() * 0.5 + smoothedBytesTXMem * 0.5;
        smoothedBytesRXMem = curPhaseRXBytesMem.get() * 0.5 + smoothedBytesRXMem * 0.5;

        smoothedBytesTXIo  = curPhaseTXBytesIO.get() * 0.5  + smoothedBytesTXIo * 0.5;
        smoothedBytesRXIo  = curPhaseRXBytesIO.get() * 0.5  + smoothedBytesRXIo * 0.5;

        smoothedBytesTXMetaData = curPhaseTXBytesMetaData.get() * 0.5 + smoothedBytesTXMetaData * 0.5;
        smoothedBytesRXMetaData = curPhaseRXBytesMetaData.get() * 0.5 + smoothedBytesRXMetaData * 0.5;

        // double conversion = ((zinfo->freqMHz * 1000000.0)/(1ul<<30)) / cycles;  // this gives in GiB/s
        // double conversion = ((zinfo->freqMHz * 1000000.0) / 1e9) / cycles;  // This gives in GB/s
        double conversion = (zinfo->freqMHz * 1e-3) / phaseCycles;
        // Append the bandwidth in the following order and update to global structure
        // TX_mem, TX_io, TX_ack, RX_mem, RX_io, RX_ack
        float curTXBw = smoothedBytesTXtotal * conversion;
        float curRXBw = smoothedBytesRXtotal * conversion;
        float curMemTXBw = smoothedBytesTXMem * conversion;
        float curMemRXBw = smoothedBytesRXMem * conversion;
        float curIoTXBw = smoothedBytesTXIo * conversion;
        float curIoRXBw = smoothedBytesRXIo * conversion;
        float curMetaDataTXBw = smoothedBytesTXMetaData * conversion;
        float curMetaDataRXBw = smoothedBytesRXMetaData * conversion;

        //g_vector<float> bandwidths = {curTXBw, curMemTXBw, curIoTXBw, curMetaDataTXBw, curRXBw, curMemRXBw, curIoRXBw, curMetaDataRXBw};
        //zinfo->cxlInterfaceBw.push_back(bandwidths);

        uint64_t printCycles = (zinfo->numPhases - lastPrintPhase) * zinfo->phaseLength;

        if (printCycles >= 1000000) {
            info("\n---------------------------------------");
            info("Effective CXL Bandwidth in use: %0.2f GB/s",this->effectiveBandwidth);
            //info("Cycles passed: %d, TX bytes IO: %d, RX bytes IO: %d", cycles, curPhaseTXBytesIO.get(), curPhaseRXBytesIO.get());
            //info("Phase %d CXL interface (BYTES PER KILO-CYCLE) -\n TX usage: %f GB/s mem, %f GB/s IO\n RX usage: %f GB/s mem, %f GB/s IO", zinfo->numPhases, curPhaseTXBytesMem.get() * 1000.0 / cycles, curPhaseTXBytesIO.get() * 1000.0 / cycles, curPhaseRXBytesMem.get() * 1000.0 / cycles, curPhaseRXBytesIO.get() * 1000.0 / cycles);
            info("Phase %lu CXL interface:", zinfo->numPhases);
            info("\tTX usage: totalTX - %0.2f GB/s, mem - %0.2f GB/s, IO - %0.2f GB/s, MetaData - %0.2f GB/s",
                 curTXBw, curMemTXBw, curIoTXBw, curMetaDataTXBw);

            info("\tRX usage: totalRX - %0.2f GB/s, mem - %0.2f GB/s, IO - %0.2f GB/s, MetaData - %0.2f GB/s",
                 curRXBw, curMemRXBw, curIoRXBw, curMetaDataRXBw);

            info("\n---------------------------------------");
            lastPrintPhase = zinfo->numPhases;
        }

        curPhaseTXBytesTotal.set(0);
        curPhaseRXBytesTotal.set(0);

        curPhaseTXBytesMem.set(0);
        curPhaseRXBytesMem.set(0);

        curPhaseTXBytesIO.set(0);
        curPhaseRXBytesIO.set(0);

        curPhaseTXBytesMetaData.set(0);
        curPhaseRXBytesMetaData.set(0);
        __sync_synchronize();

    futex_unlock(&printLock);
}
void CXLInterface::updateTXLatency() {

  uint32_t phaseCycles = (zinfo->numPhases - lastTXPhase)*(zinfo->phaseLength);
  //if (phaseCycles < 1000) return; //Skip with short phases

  smoothedBytesTXed =  (curPhaseTXBytes.get()*0.5) + (smoothedBytesTXed*0.5);
  double demand = smoothedBytesTXed/((double)phaseCycles);
  double load = demand/effectiveBandwidth;

  //Clamp load
  if (load > loadThresh) {
      //warn("MC: Load exceeds limit, %f, clamping, curPhaseAccesses %d, smoothed %f, phase %ld", load, curPhaseAccesses, smoothedPhaseAccesses, zinfo->numPhases);
       warn("CXL_INTERFACE: Load exceeds limit on TX path, %f, clamping, bandwidth %f, curPhaseAccesses %lu, smoothed %f, phase %ld",
            load, bandwidth, curPhaseTXBytes.get(), smoothedBytesTXed, zinfo->numPhases);
      load = loadThresh;
      profClampedLoadsTX.inc();
      curLatencyTX = (uint32_t) (1000.0 * zinfo->freqMHz/1000); // Capping the latency at 1000 nanoseconds.
  }else {

      double latMultiplier = 1.0 + 0.5 * load / (1.0 - load); //See Pollancek-Khinchine formula
      curLatencyTX = (uint32_t) (latMultiplier * zeroLoadLatency);
  }
  //info("%s: Load %.2f, latency multiplier %.2f, latency %d", name.c_str(), load, latMultiplier, curLatencyTX);
  uint32_t intLoad = (uint32_t)(load*100.0);
  profLoadTX.inc(intLoad);
  profUpdatesTX.inc();

  curPhaseTXBytes.set(0);
  __sync_synchronize();

  lastTXPhase = zinfo->numPhases;
  __sync_synchronize();
}
void CXLInterface::updateRXLatency() {

  uint32_t phaseCycles = (zinfo->numPhases - lastRXPhase) * (zinfo->phaseLength);
  //if (phaseCycles < 1000) return; //Skip with short phases

  smoothedBytesRXed =  ((double)curPhaseRXBytes.get()*0.5) + (smoothedBytesRXed*0.5);
  double demand = smoothedBytesRXed/((double)phaseCycles);
  double load = demand/effectiveBandwidth;

  //Clamp load
  if (load > loadThresh) {
      //warn("MC: Load exceeds limit, %f, clamping, curPhaseAccesses %d, smoothed %f, phase %ld", load, curPhaseAccesses, smoothedPhaseAccesses, zinfo->numPhases);
      warn("CXL_INTERFACE: Load exceeds limit on RX path, %f, clamping, bandwidth %f, curPhaseAccesses %lu, smoothed %f, phase %lu",
           load, bandwidth, curPhaseRXBytes.get(), smoothedBytesRXed, zinfo->numPhases);
      load = loadThresh;
      profClampedLoadsRX.inc();
      curLatencyRX = (uint32_t) (1000.0 * zinfo->freqMHz/1000); // Capping the latency at 1000 nanoseconds.
  }else {

      double latMultiplier = 1.0 + 0.5 * load / (1.0 - load); //See Pollancek-Khinchine formula
      curLatencyRX = (uint32_t) (latMultiplier * zeroLoadLatency);
  }

  //info("%s: Load %.2f, latency multiplier %.2f, latency %d", name.c_str(), load, latMultiplier, curLatencyRX);
  uint32_t intLoad = (uint32_t)(load*100.0);
  profLoadRX.inc(intLoad);
  profUpdatesRX.inc();

  curPhaseRXBytes.set(0);
  __sync_synchronize();

  lastRXPhase = zinfo->numPhases;
  __sync_synchronize();
}

uint64_t CXLInterface::accessTX(uint32_t bytes, std::string source, std::string tag) {

  //printBandwidth();
  if (zinfo->numPhases > lastTXPhase) {
      futex_lock(&updateTXLock);
      //Recheck, someone may have updated value of lastTXPhase already
      if (zinfo->numPhases > lastTXPhase) {
          updateTXLatency();
      }
      futex_unlock(&updateTXLock);
  }

  curPhaseTXBytes.atomicInc(bytes);  // Increment the total bytes moved on TX in this transaction.
  curPhaseTXBytesTotal.atomicInc(bytes); // For bandwidth reporting purposes.

  if (source.compare("io") == 0) {
    curPhaseTXBytesIO.atomicInc(bytes);
    profIoTX.atomicInc();
    profIoTXLat.atomicInc(curLatencyTX);
    //info("Interface received %d bytes on TX - bytes received so far: %d\n RX path received %d bytes. Dummy counter: %d", bytes, curPhaseTXBytesIO.get(), curPhaseRXBytesIO.get(), dummy_counter);
  } else if (source.compare("mem") == 0) {
    curPhaseTXBytesMem.atomicInc(bytes);
    profMemTX.atomicInc();
    profMemTXLat.inc(curLatencyTX);
    //info("Interface received %d bytes of memory traffic on TX - bytes received so far: %d", bytes, curPhaseTXBytesMem.get());
  }else {
      panic("Unknown source of interface TX traffic");
  }

  if (tag == "M2S-Req"){
     curPhaseTXBytesMetaData.inc(16);
  } else if(tag == "M2S-RwD"){
     curPhaseTXBytesMetaData.inc(16);
  } else if(tag == "NULL"){
     curPhaseTXBytesMetaData.inc(0);
  }
  else{
      panic("Incorrect tag \"%s\" on interface TX (CPU to Device) traffic", tag.c_str());
  }


  //TODO - add statistics
  return curLatencyTX;
}
uint64_t CXLInterface::accessRX(uint32_t bytes, std::string source, std::string tag) {

  if (zinfo->numPhases > lastRXPhase) {
      futex_lock(&updateRXLock);
      //Recheck, someone may have updated value of lastTXPhase already
      if (zinfo->numPhases > lastRXPhase) {
          printBandwidth();
          updateRXLatency();
      }
      futex_unlock(&updateRXLock);
  }

  curPhaseRXBytes.atomicInc(bytes);
  curPhaseRXBytesTotal.atomicInc(bytes); // For bandwidth reporting purposes.

  if (source.compare("io") == 0) {
    curPhaseRXBytesIO.atomicInc(bytes);
    profIoRX.atomicInc();
    profIoRXLat.atomicInc(curLatencyRX);
    //info("Interface received %d bytes on RX - bytes received so far: %d\n TX path received %d bytes. Dummy counter: %d", bytes, curPhaseRXBytesIO.get(), curPhaseTXBytesIO.get(), dummy_counter);
  }
  else if (source.compare("mem") == 0) {
    curPhaseRXBytesMem.atomicInc(bytes);
    profMemRX.atomicInc();
    profMemRXLat.atomicInc(curLatencyRX);
    //info("Interface received %d bytes of memory traffic on RX - bytes received so far: %d", bytes, curPhaseRXBytesMem.get());
  }
  else {
    panic("Unknown source of interface RX traffic");
  }

  if (tag == "S2M-NDR"){
      curPhaseRXBytesMetaData.inc(16);
  }
  else if(tag == "S2M-DRS"){
      curPhaseRXBytesMetaData.inc(16);
  }
  else if(tag == "NULL"){
      curPhaseRXBytesMetaData.inc(0);
  }
  else{
      panic("Incorrect tag \"%s\" on interface RX (Device to CPU) traffic", tag.c_str());
  }

  return curLatencyRX;
}


void CXLInterface::initStats(AggregateStat* parentStat) {
    AggregateStat* interfaceStats = new AggregateStat();
    interfaceStats->init(name.c_str(), "Interface stats");
    profLoadTX.init("TXload", "Sum of TX load factors (0-100) per update"); interfaceStats->append(&profLoadTX);
    profLoadRX.init("RXload", "Sum of RX load factors (0-100) per update"); interfaceStats->append(&profLoadRX);
    profUpdatesTX.init("TXupdates", "Number of TX latency updates"); interfaceStats->append(&profUpdatesTX);
    profUpdatesRX.init("RXupdates", "Number of RX latency updates"); interfaceStats->append(&profUpdatesRX);
    profClampedLoadsRX.init("clampedLoadsRX", "Number of updates where the RX load was clamped to 95%"); interfaceStats->append(&profClampedLoadsRX);
    profClampedLoadsTX.init("clampedLoadsTX", "Number of updates where the TX load was clamped to 95%"); interfaceStats->append(&profClampedLoadsTX);
    curPhaseTXBytes.init("curPhaseTXBytes", "Bytes transmitted this phase"); interfaceStats->append(&curPhaseTXBytes);
    curPhaseRXBytes.init("curPhaseRXBytes", "Bytes received this phase"); interfaceStats->append(&curPhaseRXBytes);
    curPhaseTXBytesMem.init("curPhaseTXBytesMem", "Bytes transmitted due to memory traffic this phase"); interfaceStats->append(&curPhaseTXBytesMem);
    curPhaseRXBytesMem.init("curPhaseRXBytesMem", "Bytes received due to memory traffic this phase"); interfaceStats->append(&curPhaseRXBytesMem);
    curPhaseTXBytesIO.init("curPhaseTXBytesIO", "Bytes transmitted due to IO traffic this phase"); interfaceStats->append(&curPhaseTXBytesIO);
    curPhaseRXBytesIO.init("curPhaseRXBytesIO", "Bytes received due to IO traffic this phase"); interfaceStats->append(&curPhaseRXBytesIO);
    profMemTX.init("memTX", "Number of Memory TX accesses"); interfaceStats->append(&profMemTX);
    profMemRX.init("memRX", "Number of Memory RX accesses"); interfaceStats->append(&profMemRX);
    profMemTXLat.init("memTXLatency", "Total Latency for Mem TX accesses"); interfaceStats->append(&profMemTXLat);
    profMemRXLat.init("memRXLatency", "Total Latency for Mem RX accesses"); interfaceStats->append(&profMemRXLat);

    profIoTX.init("ioTX", "Number of I/O TX accesses"); interfaceStats->append(&profIoTX);
    profIoRX.init("ioRX", "Number of I/O RX accesses"); interfaceStats->append(&profIoRX);
    profIoTXLat.init("ioTXLatency", "Total Latency for I/O TX accesses"); interfaceStats->append(&profIoTXLat);
    profIoRXLat.init("ioRXLatency", "Total Latency for I/O RX accesses"); interfaceStats->append(&profIoRXLat);

    parentStat->append(interfaceStats);
}


 // =================================================================================================================== //
 // =================================================================================================================== //

// ---- Below is to deal with a simple MD1Memory
MD1Memory::MD1Memory(const uint32_t _id, const g_string& _name, const uint32_t _requestSize,
                     const double _maxMemoryBwInMBPS, const double _utilityPerc, const uint64_t _sysFreqHz,
                     const uint32_t _zeroLoadLatencyNs, const uint32_t _controllerSysLatency,
                     CXLInterface* _interface)
                     : id(_id), name(_name), requestSize(_requestSize),
                       maxMemoryBwInMBPS(_maxMemoryBwInMBPS), utilityPerc(_utilityPerc),
                       sysFreqHz(_sysFreqHz), controllerSysLatency(_controllerSysLatency),
                       interface(_interface), memPageStats(_name) {

    // Set the available bw here
    availableBw = maxMemoryBwInMBPS * 1e6 * utilityPerc / 100.0; // unit is Bytes/s;
    assert(availableBw > 0.0);

    // Assign zero load latency in cycles. (seconds * (cycles/sec));
    zeroLoadLatency = (uint32_t)(_zeroLoadLatencyNs * 1e-9 * sysFreqHz);  // unit is cycles

    smoothedPhaseAccesses = 0.0;
    curPhaseAccesses = 0;
    curLatencyInCycles = zeroLoadLatency;

    totalAccesses = 0;
    totalReads = 0;
    totalWrites = 0;

    lastRdAcc = 0;
    lastWrAcc = 0;
    lastAccesses = 0;
    lastPhase = 0;
    lastPrintPhase = 0;

    futex_init(&updateLock);
    futex_init(&pageProfileLock);
    std::cout<<std::endl;
    info("%s : Instantiated an MD1Memory with unloaded latency of %d cycles at %0.2f%% utilization ( %0.2f GB/s)!",
         name.c_str(),zeroLoadLatency, utilityPerc, availableBw/1e9);

    // Assign controller's system latency in cycles. (seconds * (cycles/sec))
    info("Memory controller Roundtrip system latency: %d", controllerSysLatency);

    // Note: all these latencies are in cycles!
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

void MD1Memory::profilePage(MemReq &req) {
    // Shift the lineAddress by another 6 bits to get page address.(cacheline size is 64 bytes)
    uint64_t pageAddr = req.lineAddr >> 6;
    if (zinfo->cacheWarmedUp) {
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
bool MD1Memory::is_rb_addr_mine(Address lineaddr){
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
void MD1Memory::initStats(AggregateStat *parentStat) {
    AggregateStat* memStats = new AggregateStat();
    memStats->init(name.c_str(), "Memory controller stats");
    profReads.init("rd", "Read requests"); memStats->append(&profReads);
    profWrites.init("wr", "Write requests"); memStats->append(&profWrites);
    profTotalRdLat.init("rdlat", "Total latency experienced by read requests"); memStats->append(&profTotalRdLat);
    profTotalWrLat.init("wrlat", "Total latency experienced by write requests"); memStats->append(&profTotalWrLat);
    profUpdates.init("latUpdates", "Number of latency updates"); memStats->append(&profUpdates);
    profClampedLoads.init("clampedLoads", "Number of updates where the load was clamped to 95%"); memStats->append(&profClampedLoads);
    latencyHist.init("mlh", "latency histogram for memory requests", NUMBINS); memStats->append(&latencyHist);
    dirty_evict_ing.init("recv_dirty_evict", "dirty evicted recv lines"); memStats->append(&dirty_evict_ing);
    dirty_evict_egr.init("lbuf_dirty_evict", "dirty evicted lbuf lines"); memStats->append(&dirty_evict_egr);
    nic_ingr_get.init("nic_ingr_get", "dma nic writes"); memStats->append(&nic_ingr_get);
    parentStat->append(memStats);
}
void MD1Memory::updateLatency() {
    if(!zinfo->cacheWarmedUp){
        curPhaseAccesses = 0;
        profReads.set(0);
        profWrites.set(0);
    }
    else {
        uint32_t phaseCycles = (zinfo->numPhases - lastPhase) * (zinfo->phaseLength);
        //if (phaseCycles < 10000) return; //Skip with short phases

        smoothedPhaseAccesses = (uint32_t)( (curPhaseAccesses + smoothedPhaseAccesses) * 0.5);
        double requestsPerCycle = (double)(smoothedPhaseAccesses) / phaseCycles;
        double loadFraction = (requestsPerCycle * requestSize * (double) sysFreqHz / availableBw);

        //Clamp load
        if (loadFraction > 0.95) { // Clamp load to 0.95
            //warn("MC: Load exceeds limit, %f, clamping, curPhaseAccesses %d, smoothed %f, phase %ld", load, curPhaseAccesses, smoothedPhaseAccesses, zinfo->numPhases);
            loadFraction = 0.95;
            profClampedLoads.inc();
            info("Load exceeded threshold! Clamping load to 0.95");
        }

        double latMultiplier = 1.0 + 0.5 * loadFraction / (1.0 - loadFraction); //See Pollancek-Khinchine formula
        curLatencyInCycles = (uint32_t) (latMultiplier * zeroLoadLatency);

        //info("%s: Load %.2f, latency multiplier %.2f, latency %d", name.c_str(), load, latMultiplier, curLatency);
        uint32_t intLoad = (uint32_t)(std::round((loadFraction * 100.0)));
        profLoad.inc(intLoad);
        profUpdates.inc();

        // Update the memory bandwidth trackers for each phase here
        totalReads = profReads.get();
        totalWrites = profWrites.get();
        totalAccesses = totalReads + totalWrites;
        // Formula to compute the bandwidth:
        // bytes     cycles      1         GiB
        // -----  *  ------  *  ---    =   ----
        // cycle     sec       (10^9)      sec
        float curBandwidth = ((totalAccesses - lastAccesses) * requestSize * sysFreqHz * 1e-9) /
                             ((zinfo->numPhases - lastPhase) * (zinfo->phaseLength)); //((realTime-lastTime)*0.001);
        float curRdBw = ((totalReads - lastRdAcc) * requestSize * sysFreqHz * 1e-9) /
                        ((zinfo->numPhases - lastPhase) * (zinfo->phaseLength)); //((realTime-lastTime)*0.001);
        float curWrBw = ((totalWrites - lastWrAcc) * requestSize * sysFreqHz * 1e-9) /
                        ((zinfo->numPhases - lastPhase) * (zinfo->phaseLength)); //((realTime-lastTime)*0.001);

        zinfo->usedMemBws[id][0].push_back(curBandwidth);
        zinfo->usedMemBws[id][1].push_back(curRdBw);
        zinfo->usedMemBws[id][2].push_back(curWrBw);

        // Also for every million cycles display the memory bandwidth to the terminal
        uint64_t cycles = (zinfo->numPhases - lastPrintPhase) * zinfo->phaseLength;
        if (cycles >= 1000000) {
            info("phase %ld mem-%d bandwidth in use: %0.2f GB/s", zinfo->numPhases, id, curBandwidth);
            lastPrintPhase = zinfo->numPhases;
        }
        // reset the counters for next print phase.
        lastAccesses = totalAccesses;
        lastRdAcc = totalReads;
        lastWrAcc = totalWrites;
        curPhaseAccesses = 0;
    }
    lastPhase = zinfo->numPhases;
    __sync_synchronize();
}
uint64_t MD1Memory::access(MemReq& req) {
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
    profilePage(req);

    // Update the latency for each phase based on
    // number of accesses received in last phase
    if (zinfo->numPhases > lastPhase) {
        futex_lock(&updateLock);
        //Recheck, someone may have updated already
        if (zinfo->numPhases > lastPhase) {
            updateLatency();
        }
        futex_unlock(&updateLock);
    }
    futex_unlock(&pageProfileLock);

    switch (req.type) {
        case PUTS: {
            //Not a real access -- memory must treat clean wbacks as if they never happened.
            *req.state = I;
            break;
        }
        case PUTX: {
            //Dirty wback
            profWrites.atomicInc();
            profTotalWrLat.atomicInc(curLatencyInCycles);
            __sync_fetch_and_add(&curPhaseAccesses, 1);
            *req.state = I;

            // NIC related actions
            if (req.type == PUTX) { // PUTS case doesn't break, so add this if
                if (this->is_rb_addr_mine(req.lineAddr)) {
                    //increment rb dirty eviction count
                    rb_dirty_evic_count.inc();
                }
            }
            break;
        }
        case GETS: { // shared reads
            profReads.atomicInc();
            profTotalRdLat.atomicInc(curLatencyInCycles);
            __sync_fetch_and_add(&curPhaseAccesses, 1);
            // NIC related actions
            if(!(req.flags & MemReq::PKTOUT)) {
                *req.state = req.is(MemReq::NOEXCL) ? S : E;
            }
            break;
        }
        case GETX:
            profReads.atomicInc();
            profTotalRdLat.atomicInc(curLatencyInCycles);
            __sync_fetch_and_add(&curPhaseAccesses, 1);

            // NIC related actions
            if (req.flags & MemReq::PKTIN || req.flags & MemReq::PKTOUT) {
            } else {
                *req.state = M;
            }
            break;

        default: panic("Unknown memory request type");
    }

    // Declare a respCycle timepoint
    uint64_t respCycle = req.cycle; //default response cycle
    assert(respCycle >= req.cycle); // Response should never be in past time point!

    // return the response immediately.
    if (no_record){ return respCycle; }

    if (req.type != PUTS /*discard clean writebacks*/){
        // check if the req is a read or a write
        bool isWrite = (req.type == PUTX || req.flags & MemReq::PKTIN);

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

    return (respCycle + ((req.type == PUTS)? 0 /*PUTS is not a real access*/ : curLatencyInCycles));
}
