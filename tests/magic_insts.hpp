
#define MAX_NUM_WQ 128

typedef struct wq_entry{
	//first double-word (8 bytes)
	uint8_t op;        //up to 64 soNUMA ops
	volatile bool SR;        //sense reverse bit
	volatile bool valid;    //set with a new WQ entry, unset when entry completed. Required for pipelining async ops
	uint64_t buf_addr;
	uint8_t cid;
	uint16_t nid;
	//second double-word (8 bytes)
	uint64_t offset;
	uint64_t length;
} wq_entry_t;

typedef struct cq_entry{
    volatile bool SR;     //sense reverse bit
    volatile bool success; /* Success bit/type */
    volatile unsigned int tid; /* Uses tid to specify incoming send id and qp */
    volatile uint64_t recv_buf_addr; /* Incoming recv buf block address (42 bits) */
} cq_entry_t;

typedef struct rmc_wq {
    wq_entry_t q[MAX_NUM_WQ];
    uint8_t head;
    uint8_t SR ;    //sense reverse bit
} rmc_wq_t;

typedef struct rmc_cq {
    cq_entry_t q[MAX_NUM_WQ];
    uint8_t tail;
    uint8_t SR ;    //sense reverse bit
} rmc_cq_t;


int register_buffer(void * val, void* field)
{
//variables: start addr of WQ/CQ
//			 size of WQ/CQ
//can distinguish the type of variable depending on value of rbx?
	int dummy;
	asm(
		"movq %1, %%rbx;"
		"movq %2, %%rcx;"
		"xchg %%rbx, %%rbx;"
		:"=r" (dummy)
		:"r"(val), "r"(field)
		:"%rbx","%rcx" //clobbered registers
	);
	return 0;
}
