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
    Each 16B slots is either a Data slot or a Header slot
    A header slot carries addresses, and is either a DRS (Data response) or an NDR (non-data response)
    Addresses can be batched together into a single header slot - apparently supported batches are DRS+NDR, 2DRS, 2NDR, 3DRS, maybe more possible combos
    For simplicity, assume that packing of 2 headers per slot is achieved. Emulate this by incurring 8B of data transfer per header
    Currently this is done by having the caller of accessTX(), accessRX() include these additional bytes
*/
CXLInterface::CXLInterface(uint32_t _bandwidth, uint32_t _latency, double _loadThresh,
                           g_string& _name
                           ):
                           bandwidth(_bandwidth), latency(_latency),
                           loadThresh(_loadThresh),name(_name){
  lastTXPhase = 0;
  lastRXPhase = 0;

  effectiveBandwidth = bandwidth * 15.0 / 16.0; //read above why
  double bytesPerCycle = ((double)effectiveBandwidth * (1ull << 30)) / ((double)zinfo->freqMHz * 1000000);
  assert(bytesPerCycle > 0.0);

  zeroLoadLatency = (uint32_t)((double)latency * zinfo->freqMHz / 1000); //convert ns to cycles
  info("%s initiated with zero load latency of %d cycles and effective bandwidth of %f GB/s.", name.c_str(), zeroLoadLatency, effectiveBandwidth);

  smoothedBytesTXed = 0;
  smoothedBytesRXed = 0;
  curPhaseTXBytes.set(0);
  curPhaseRXBytes.set(0);
  curPhaseTXBytesMem.set(0);
  curPhaseTXBytesIO.set(0);
  curPhaseRXBytesMem.set(0);
  curPhaseRXBytesIO.set(0);

  curLatencyTX = zeroLoadLatency;
  curLatencyRX = zeroLoadLatency;

  lastPrintPhase = 0;

  futex_init(&updateTXLock);
  futex_init(&updateRXLock);
  futex_init(&printLock);
}
void CXLInterface::printBandwidth() {

  futex_lock(&printLock);
  bool print = false;
  uint64_t cycles = (zinfo->numPhases - lastPrintPhase) * zinfo->phaseLength;
  if (cycles >= 1000000) {
    print = true;
    lastPrintPhase = zinfo->numPhases;
  }
  futex_unlock(&printLock);
  if (!print) return;

  double conversion = ((zinfo->freqMHz * 1000000.0)/(1ul<<30)) / cycles;
  info("\n---------------------------------------");
  info("Effective CXL Bandwidth in use: %f",this->effectiveBandwidth);
  //info("Cycles passed: %d, TX bytes IO: %d, RX bytes IO: %d", cycles, curPhaseTXBytesIO.get(), curPhaseRXBytesIO.get());
  //info("Phase %d CXL interface (BYTES PER KILO-CYCLE) -\n TX usage: %f GB/s mem, %f GB/s IO\n RX usage: %f GB/s mem, %f GB/s IO", zinfo->numPhases, curPhaseTXBytesMem.get() * 1000.0 / cycles, curPhaseTXBytesIO.get() * 1000.0 / cycles, curPhaseRXBytesMem.get() * 1000.0 / cycles, curPhaseRXBytesIO.get() * 1000.0 / cycles);
  info("Phase %lu CXL interface:", zinfo->numPhases);
  info("\tTX usage: %f GB/s mem, %f GB/s IO", curPhaseTXBytesMem.get() * conversion, curPhaseTXBytesIO.get() * conversion);
  info("\tRX usage: %f GB/s mem, %f GB/s IO", curPhaseRXBytesMem.get() * conversion, curPhaseRXBytesIO.get() * conversion);
  info("\n---------------------------------------");

  curPhaseTXBytesMem.set(0);
  curPhaseTXBytesIO.set(0);
  curPhaseRXBytesMem.set(0);
  curPhaseRXBytesIO.set(0);

}
void CXLInterface::updateTXLatency() {

  uint32_t phaseCycles = (zinfo->numPhases - lastTXPhase)*(zinfo->phaseLength);
  //if (phaseCycles < 1000) return; //Skip with short phases

  smoothedBytesTXed =  (curPhaseTXBytes.get()*0.5) + (smoothedBytesTXed*0.5);
  double demand = smoothedBytesTXed/((double)phaseCycles);
  double load = demand/bandwidth;

  //Clamp load
  if (load > loadThresh) {
      //warn("MC: Load exceeds limit, %f, clamping, curPhaseAccesses %d, smoothed %f, phase %ld", load, curPhaseAccesses, smoothedPhaseAccesses, zinfo->numPhases);
       warn("MC: Load exceeds limit on TX path, %f, clamping, bandwidth %f, curPhaseAccesses %lu, smoothed %f, phase %ld",
            load, bandwidth, curPhaseTXBytes.get(), smoothedBytesTXed, zinfo->numPhases);
      load = loadThresh;
      profClampedLoadsTX.inc();
  }

  double latMultiplier = 1.0 + 0.5*load/(1.0 - load); //See Pollancek-Khinchine formula
  curLatencyTX = (uint32_t)(latMultiplier*zeroLoadLatency);

  //info("%s: Load %.2f, latency multiplier %.2f, latency %d", name.c_str(), load, latMultiplier, curLatencyTX);
  uint32_t intLoad = (uint32_t)(load*100.0);
  profLoadTX.inc(intLoad);
  profUpdatesTX.inc();

  curPhaseTXBytes.set(0);

  __sync_synchronize();
  lastTXPhase = zinfo->numPhases;
}
void CXLInterface::updateRXLatency() {

  uint32_t phaseCycles = (zinfo->numPhases - lastRXPhase)*(zinfo->phaseLength);
  //if (phaseCycles < 1000) return; //Skip with short phases

  smoothedBytesRXed =  ((double)curPhaseRXBytes.get()*0.5) + (smoothedBytesRXed*0.5);
  double demand = smoothedBytesRXed/((double)phaseCycles);
  double load = demand/bandwidth;

  //Clamp load
  if (load > loadThresh) {
      //warn("MC: Load exceeds limit, %f, clamping, curPhaseAccesses %d, smoothed %f, phase %ld", load, curPhaseAccesses, smoothedPhaseAccesses, zinfo->numPhases);
      warn("MC: Load exceeds limit on RX path, %f, clamping, bandwidth %f, curPhaseAccesses %lu, smoothed %f, phase %lu",
           load, bandwidth, curPhaseRXBytes.get(), smoothedBytesRXed, zinfo->numPhases);
      load = loadThresh;

      profClampedLoadsRX.inc();
  }

  double latMultiplier = 1.0 + 0.5*load/(1.0 - load); //See Pollancek-Khinchine formula
  curLatencyRX = (uint32_t)(latMultiplier*zeroLoadLatency);

  //info("%s: Load %.2f, latency multiplier %.2f, latency %d", name.c_str(), load, latMultiplier, curLatencyRX);
  uint32_t intLoad = (uint32_t)(load*100.0);
  profLoadRX.inc(intLoad);
  profUpdatesRX.inc();

  curPhaseRXBytes.set(0);
  __sync_synchronize();
  lastRXPhase = zinfo->numPhases;
}

uint64_t CXLInterface::accessTX(uint32_t bytes, std::string source) {

  //printBandwidth();
  if (zinfo->numPhases > lastTXPhase) {
      futex_lock(&updateTXLock);
      //Recheck, someone may have updated value of lastTXPhase already
      if (zinfo->numPhases > lastTXPhase) {
          updateTXLatency();
      }
      futex_unlock(&updateTXLock);
  }
  curPhaseTXBytes.atomicInc(bytes);

  if (source.compare("io") == 0) {
    curPhaseTXBytesIO.atomicInc(bytes);
    //info("Interface received %d bytes on TX - bytes received so far: %d\n RX path received %d bytes. Dummy counter: %d", bytes, curPhaseTXBytesIO.get(), curPhaseRXBytesIO.get(), dummy_counter);
  } else if (source.compare("mem") == 0) {
    curPhaseTXBytesMem.atomicInc(bytes);
    //info("Interface received %d bytes of memory traffic on TX - bytes received so far: %d", bytes, curPhaseTXBytesMem.get());
  } else {
    panic("Unknown source of interface TX traffic");
  }
  //TODO - add statistics
  return curLatencyTX;
}
uint64_t CXLInterface::accessRX(uint32_t bytes, std::string source) {

  printBandwidth();
  if (zinfo->numPhases > lastRXPhase) {
      futex_lock(&updateRXLock);
      //Recheck, someone may have updated value of lastTXPhase already
      if (zinfo->numPhases > lastRXPhase) {
          updateRXLatency();
      }
      futex_unlock(&updateRXLock);
  }

  curPhaseRXBytes.atomicInc(bytes);

  if (source.compare("io") == 0) {
    curPhaseRXBytesIO.atomicInc(bytes);
    //info("Interface received %d bytes on RX - bytes received so far: %d\n TX path received %d bytes. Dummy counter: %d", bytes, curPhaseRXBytesIO.get(), curPhaseTXBytesIO.get(), dummy_counter);
  } else if (source.compare("mem") == 0) {
    curPhaseRXBytesMem.atomicInc(bytes);
    //info("Interface received %d bytes of memory traffic on RX - bytes received so far: %d", bytes, curPhaseRXBytesMem.get());
  } else {
    panic("Unknown source of interface RX traffic");
  }
  //TODO - add statistics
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

    parentStat->append(interfaceStats);
}




// ---- Below is to deal with a simple MD1Memory
MD1Memory::MD1Memory(uint32_t requestSize, uint32_t megacyclesPerSecond,
                     uint32_t megabytesPerSecond, uint32_t _zeroLoadLatency,
                     g_string& _name
                     ):
                     zeroLoadLatency(_zeroLoadLatency), name(_name){

    lastPhase = 0;

    double bytesPerCycle = ((double)megabytesPerSecond)/((double)megacyclesPerSecond);
    maxRequestsPerCycle = bytesPerCycle/requestSize;
    assert(maxRequestsPerCycle > 0.0);

    zeroLoadLatency = _zeroLoadLatency;

    smoothedPhaseAccesses = 0.0;
    curPhaseAccesses = 0;
    curLatency = zeroLoadLatency;

    futex_init(&updateLock);
}

void MD1Memory::updateLatency() {
    uint32_t phaseCycles = (zinfo->numPhases - lastPhase)*(zinfo->phaseLength);
    if (phaseCycles < 10000) return; //Skip with short phases

    smoothedPhaseAccesses =  (curPhaseAccesses*0.5) + (smoothedPhaseAccesses*0.5);
    double requestsPerCycle = smoothedPhaseAccesses/((double)phaseCycles);
    double load = requestsPerCycle/maxRequestsPerCycle;

    //Clamp load
    if (load > 0.95) {
        //warn("MC: Load exceeds limit, %f, clamping, curPhaseAccesses %d, smoothed %f, phase %ld", load, curPhaseAccesses, smoothedPhaseAccesses, zinfo->numPhases);
        load = 0.95;
        profClampedLoads.inc();
    }

    double latMultiplier = 1.0 + 0.5*load/(1.0 - load); //See Pollancek-Khinchine formula
    curLatency = (uint32_t)(latMultiplier*zeroLoadLatency);

    //info("%s: Load %.2f, latency multiplier %.2f, latency %d", name.c_str(), load, latMultiplier, curLatency);
    uint32_t intLoad = (uint32_t)(load*100.0);
    profLoad.inc(intLoad);
    profUpdates.inc();

    curPhaseAccesses = 0;
    __sync_synchronize();
    lastPhase = zinfo->numPhases;
}

uint64_t MD1Memory::access(MemReq& req) {
    if (zinfo->numPhases > lastPhase) {
        futex_lock(&updateLock);
        //Recheck, someone may have updated already
        if (zinfo->numPhases > lastPhase) {
            updateLatency();
        }
        futex_unlock(&updateLock);
    }

    switch (req.type) {
        case PUTX:
            //Dirty wback
            profWrites.atomicInc();
            profTotalWrLat.atomicInc(curLatency);
            __sync_fetch_and_add(&curPhaseAccesses, 1);
            //Note no break
        case PUTS:
            //Not a real access -- memory must treat clean wbacks as if they never happened.
            *req.state = I;
            break;
        case GETS:
            profReads.atomicInc();
            profTotalRdLat.atomicInc(curLatency);
            __sync_fetch_and_add(&curPhaseAccesses, 1);
            *req.state = req.is(MemReq::NOEXCL)? S : E;
            break;
        case GETX:
            profReads.atomicInc();
            profTotalRdLat.atomicInc(curLatency);
            __sync_fetch_and_add(&curPhaseAccesses, 1);
            *req.state = M;
            break;

        default: panic("!?");
    }
    return req.cycle + ((req.type == PUTS)? 0 /*PUTS is not a real access*/ : curLatency);
}
