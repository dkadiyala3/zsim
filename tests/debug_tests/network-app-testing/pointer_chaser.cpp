#define _GNU_SOURCE
#include <err.h>
#include <sched.h>

#include <iostream>
#include <cstdint>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <pthread.h>
//#include "memhog_mt.hpp"
#include <getopt.h>
#include <random>
#include <malloc.h>
#include "zsim_nic_defines.hpp"
#include "zsim_hooks.h"


rmc_wq_t *wq;
rmc_cq_t *cq;

#define NLINES 8
//#define NSIZE ((NLINES*8)-1)
#define NSIZE ((NLINES*64)-1)
struct pc_node{
    uint64_t val[NSIZE];
    struct pc_node * next;
};
typedef struct pc_node pc_node;


int pc_shuffle(pc_node* arr, uint64_t arrlen){
//we don't have smart prefetcher, so this should be "random" enough
    for(uint64_t i=0; i<arrlen;i+=5){
        if(i+5>=arrlen) break;
        arr[i].next=&(arr[i+4]);
        arr[i+1].next=&(arr[i+2]);
        arr[i+2].next=&(arr[i+5]);
        arr[i+3].next=&(arr[i+1]);
        arr[i+4].next=&(arr[i+3]);
        for(int j=0;j<NSIZE;j++){
            arr[i].val[j]=i+j+1;
        }
    }

    return 0;
}


uint64_t getRdtsc(){
    uint64_t a,d;
    __asm__ __volatile__ ("rdtsc":"=a"(a), "=d"(d));
    return a|(d<<32);
}

int main(int argc, char* argv[]) {

    // register the variable with zsim here
    // keep polling on this variable until it is cleared
    // register_buffer((void*) var, (void*) field);
    //zsim_roi_end(); // -> step out of the ROI mode and enter into FF

    // Pin the core to a specific core to avoid contention
    // with the network app herd
    /*const pid_t pid = getpid();
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);

    int core_to_pin = 8;
    CPU_SET(core_to_pin,&cpuset);

    int error = sched_setaffinity(pid, sizeof(cpu_set_t), &cpuset);
    if (error) {
        printf("[POINTER_CHASER] Could not bind pointer_chaser app (PID: %d) to core %d!\n",pid,core_to_pin);
    } else {
        printf("[POINTER_CHASER] Bound pointer_chaser app (PID: %d) to core %d\n",pid,core_to_pin);
    }*/

    std::cout<<"[POINTER_CHASER] size of pc_node: "<<sizeof(pc_node)<<std::endl;
	int numthreads = 1;
	uint64_t start_core = 0;
	//uint64_t ws_size=33554432;
	uint64_t ws_size=8388608;
        uint64_t arrlen = 65536; // 16384;
        //pc_node * arr = (pc_node *)calloc(sizeof(pc_node),arrlen);
        pc_node * arr = (pc_node *)memalign(sizeof(pc_node), sizeof(pc_node)*arrlen);
        std::cout<<"[POINTER_CHASER] memalgin returend"<<std::endl;
        pc_shuffle(arr, arrlen);

        uint64_t sums[NSIZE];

        std::cout<<"[POINTER_CHASER] done init, Exiting FF"<<std::endl;
        //exit FF

        int stride = 0;
        //int stride = rand()%(arrlen/2);
        //std::cout<<"[POINTER_CHASER] stride ="<<stride<<std::endl;

        uint64_t sum=0;
        pc_node* head = arr;

        //bool* zsim_done;

        // CAVEAT: The very first register_buffer instruction somehow
        // does not get executed correctly.
        // Gives the following error:
        //      [S 3] WARN: [0] ContextChange, reason FATAL_SIGNAL, inSyscall 0
        //      [S 3] [0] Fatal signal caught, finishing
        // To work around this, either add the register_buffer statement two times at the start
        // Or, add the custom nop using register_buffer(0x20);
        // Later on, register_buffer works even if it is appears single time.

        uint64_t startCycles=0;
        uint64_t endCycles = 0;

        // ROI Begin
        //zsim_roi_begin();
        //register_buffer((void*)(nullptr), (void*)0x20); // Custom NOP. Does nothing.

        startCycles = getRdtsc();
        //register_buffer((void*)(&zsim_done), (void*)0x18); // Register this as MEMHOG app

        //register_buffer((void*)(nullptr), (void*)0x15); // Register this as non-network core

        //while (!(*zsim_done)) {
            //for(stride=0; stride<16; stride+=8) {
                pc_node *curHead = arr + stride;
                while (curHead) {
                    for (int i = 0; i < NSIZE; i += 8) {
                        sums[i] += curHead->val[i];
                    }
                    curHead = curHead->next;
                }

                for (int i = 0; i < NSIZE; i += 8) {
                    std::cout << "[POINTER_CHASER] stride: "<<stride<<" sum[" << i << "] :" << sums[i] << std::endl;
                    sums[i] = 0;
                }
            //}
           //head = arr;
        //}

        endCycles = getRdtsc();

        // DUMP Stats here
        //zsim_dump(0);

        // Signal to turn off the NIC egress app.
        //register_buffer((void*) 0, (void*) 0x30);

        // ROI End
        //zsim_roi_end();

        printf("[POINTER_CHASER] cycles elapsed: %ld\n",(endCycles-startCycles));

        // Signal to turn off the NIC egress app.
        //register_buffer((void*) 0, (void*) 0xdead);
        return 0;
}


