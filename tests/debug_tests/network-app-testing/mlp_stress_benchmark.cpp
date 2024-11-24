//
// Created by dkadiyala3 on 10/8/24.
//
#include <iostream>
#include <random>
#include <malloc.h>
#include "zsim_nic_defines.hpp"
#include "zsim_hooks.h"

#define CACHEBLOCK_SIZE 64
typedef struct pc_node{
    uint64_t* val;
    struct pc_node* next;
} pc_node;

// Find the entries required to make one cacheblock
uint64_t NUM_LINES = CACHEBLOCK_SIZE/sizeof(uint64_t);

// Set the memory level parallelism here. a.k.a number of cacheblocks to lookup
uint64_t MLP = 1;
uint64_t NSIZE = (NUM_LINES * MLP);

int pc_link(pc_node** arr, uint64_t arrlen){
    for(uint64_t i=0; i<arr)
}


int pc_shuffle(pc_node** arr, uint64_t arrlen){
//we don't have smart prefetcher, so this should be "random" enough
    for(uint64_t i=0; i<arrlen;i+=16){
        if(i+16>=arrlen) break;
        arr[i]->next=arr[i+11];
        arr[i+1]->next=arr[i+2];
        arr[i+2]->next=arr[i+14];
        arr[i+3]->next=arr[i+6];
        arr[i+4]->next=arr[i+15];
        arr[i+5]->next=arr[i+16];
        arr[i+6]->next=arr[i+5];
        arr[i+7]->next=arr[i+3];
        arr[i+8]->next=arr[i+9];
        arr[i+9]->next=arr[i+10];
        arr[i+10]->next=arr[i+4];
        arr[i+11]->next=arr[i+12];
        arr[i+12]->next=arr[i+13];
        arr[i+13]->next=arr[i+1];
        arr[i+14]->next=arr[i+7];
        arr[i+15]->next=arr[i+8];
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

    // Check if the number of arguments is correct
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <MLP>" << std::endl;
        return 1;
    }

    // Parse NUM_CACHEBLOCKS from the command line argument
    MLP = std::stoul(argv[1]);

    // Calculate NSIZE dynamically
    NSIZE = NUM_LINES * MLP;

    //uint64_t arrlen = 65536; // 16384;
    uint64_t arrlen = 16384; // 16384;

    std::cout<<std::endl;
    std::cout<<"[POINTER_CHASER] Length of array containing pc_node structs: "<<arrlen<<std::endl;

    //uint64_t total_size = sizeof(pc_node*) * arrlen; // total size to hold the pointers of arr
    //pc_node** arr = (pc_node **)memalign(64,total_size);
    uint64_t total_size = sizeof(pc_node) * arrlen + (1024 * 1024 * (arrlen - 1)); // Allocate enough space for 1024KB gap between each pc_node
    pc_node* memory_block = (pc_node*)memalign(64, total_size); // Use 64-byte alignment for the start of the block

    if (memory_block == nullptr) {
        std::cerr << "[ERROR] Memory allocation for arr failed!" << std::endl;
        return 1;
    }


    // Create an array of pc_node* pointers within the large allocated memory block
    pc_node** arr = (pc_node**)malloc(sizeof(pc_node*) * arrlen); // Allocate the array of pc_node pointers
    // Initialize each pc_node and allocate memory for the val array
    for(uint64_t i=0; i<arrlen; ++i){
        //arr[i] = (pc_node*)memalign(64, sizeof(pc_node));
        arr[i] = (pc_node*)((char*)memory_block + i * 1024 * 1024); // Offset by 1024KB for each pc_node


        arr[i]->val = (uint64_t*)memalign(64, sizeof(uint64_t) * (NSIZE - 1));

        if(arr[i] == nullptr || arr[i]->val == nullptr){
            std::cerr << "[ERROR] Memory allocation for pc_node " << i << " failed!" << std::endl;
            return 1;
        }
    }

    std::cout<<"[POINTER_CHASER] size of pc_node: "
             << sizeof(uint64_t) * (NSIZE - 1) + sizeof(arr[0]->next) <<" bytes, "
             <<" num cacheblocks in each node [MLP]: "<<(sizeof(uint64_t)*NSIZE/64)<<std::endl;
    std::cout<<"[POINTER_CHASER] memalign returned. Each pc_node is on a separate cacheline"<<std::endl;

    pc_shuffle(arr, arrlen);

    std::cout<<"[POINTER_CHASER] done init, Exiting FF"<<std::endl<<std::endl;

    int stride = 0;
    //int stride = rand()%(arrlen/2);
    //std::cout<<"[POINTER_CHASER] stride ="<<stride<<std::endl;

    uint64_t count=0;

    /*
     CAVEAT: The very first register_buffer instruction somehow
     does not get executed correctly.
     Gives the following error:
          [S 3] WARN: [0] ContextChange, reason FATAL_SIGNAL, inSyscall 0
          [S 3] [0] Fatal signal caught, finishing
     To work around this, either add the register_buffer statement two times at the start
     Or, add the custom nop using register_buffer(0x20);
     Later on, register_buffer works even if it is appears single time.
    */
    uint64_t startCycles=0;
    uint64_t endCycles = 0;

    startCycles = getRdtsc();
    //register_buffer((void*)(&zsim_done), (void*)0x18); // Register this as MEMHOG app
    //register_buffer((void*)(nullptr), (void*)0x15); // Register this as non-network core

    uint64_t sums[NSIZE-1];
    uint64_t blocksRead=0;
    pc_node *curHead = arr[0];

    // ROI Begin
    //zsim_roi_begin();
    //register_buffer((void*)(nullptr), (void*)0x20); // Custom NOP. Does nothing.

    while (curHead) {
        printf("currHead: %p\n", curHead);
        // Issue parallel memory reads for the val array
        for(int i=0; i<NSIZE-1; i += NUM_LINES){
            sums[i] += curHead->val[i];
            blocksRead++;
        }

        curHead = curHead->next;
        count++;
    }
    //zsim_roi_end();
    //register_buffer((void*)(nullptr), (void*)0x20); // Custom NOP. Does nothing.

    for(uint64_t i=0; i<NSIZE-1; i+=NUM_LINES){
        //std::cout<<"[POINTER_CHASER] sums["<<i<<"] : "<<sums[i]<<std::endl;
        sums[i]=0;
    }

    std::cout<<std::endl;
    std::cout<<"Summary: "<<std::endl;
    std::cout << "[POINTER_CHASER] Number of pointers chased: " << count << std::endl;
    std::cout << "[POINTER_CHASER] Number of cacheblocks(64B) fetched: " << blocksRead << std::endl;
    std::cout << "[POINTER_CHASER] total data fetched (in Bytes): " << blocksRead*CACHEBLOCK_SIZE << std::endl;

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


