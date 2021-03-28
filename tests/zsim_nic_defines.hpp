#include <stdint.h>
#define MAX_NUM_WQ 128

typedef struct wq_entry{
	//first double-word (8 bytes)
	uint32_t op;        //up to 64 soNUMA ops
	volatile bool SR;        //sense reverse bit
	volatile bool valid;    //set with a new WQ entry, unset when entry completed. Required for pipelining async ops
	uint64_t buf_addr;
	uint32_t cid;
	uint32_t nid;
	//second double-word (8 bytes)
	uint64_t offset;
	uint64_t length;
} wq_entry_t;

typedef struct cq_entry{
    volatile bool SR;     //sense reverse bit
    volatile bool success; /* Success bit/type */
    //volatile unsigned int tid; /* Uses tid to specify incoming send id and qp */
    uint32_t tid; /* Uses tid to specify incoming send id and qp */
    uint64_t recv_buf_addr; /* Incoming recv buf block address (42 bits) */
} cq_entry_t;

typedef struct rmc_wq {
    wq_entry_t q[MAX_NUM_WQ];
    uint32_t head;
    bool SR ;    //sense reverse bit
} rmc_wq_t;

typedef struct rmc_cq {
    cq_entry_t q[MAX_NUM_WQ];
    uint32_t tail;
    bool SR ;    //sense reverse bit
    //uint32_t SR ;    //sense reverse bit
} rmc_cq_t;

typedef struct {
	uint32_t success, op;
	uint32_t tid;
	uint64_t recv_buf_addr;
} successStruct;

//int register_buffer(void * val, void* field)
//{
////variables: start addr of WQ/CQ
////			 size of WQ/CQ
////can distinguish the type of variable depending on value of rbx?
//	int dummy;
//	asm(
//		"movq %1, %%rbx;"
//		"movq %2, %%rcx;"
//		"xchg %%rbx, %%rbx;"
//		:"=r" (dummy)
//		:"r"(val), "r"(field)
//		:"%rbx","%rcx" //clobbered registers
//	);
//	return 0;
//}

int register_buffer(void * val, void* field);
int reg_wq(rmc_wq_t ** wq);
int reg_cq(rmc_cq_t **cq);

//int reg_wq(rmc_wq_t ** wq){
//	register_buffer((void*) (wq), (void*) 0);
//	return 0;
//}
//
//int reg_cq(rmc_cq_t **cq){
//	register_buffer((void*) (cq), (void*) 1);
//	return 0;
//}

successStruct rmc_check_cq(rmc_wq_t *wq, rmc_cq_t *cq);
