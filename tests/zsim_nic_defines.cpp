#include "zsim_nic_defines.hpp"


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
int reg_wq(rmc_wq_t ** wq){
	register_buffer((void*) (wq), (void*) 0);
	return 0;
}

int reg_cq(rmc_cq_t **cq){
	register_buffer((void*) (cq), (void*) 1);
	return 0;
}


successStruct rmc_check_cq(rmc_wq_t *wq, rmc_cq_t *cq){
	successStruct ret;

	uint32_t tid;
	uint32_t wq_head = wq->head;
	uint32_t cq_tail = cq->tail;
	ret.success=1;




	return ret;
}
