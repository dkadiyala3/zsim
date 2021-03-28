#include <iostream>
#include <cstdint>
#include <stdlib.h>
#include <stdint.h>
#include "zsim_nic_defines.hpp"

using namespace std;

int main() {


	rmc_wq_t * wq;
	rmc_cq_t * cq;

	uint64_t *wq_head;
	uint8_t *wq_SR;
	
	register_buffer((void*) (&wq_head), (void*) 2);
	std::cout<<"APP: wq_head="<<std::hex<<wq_head<<std::endl;
	register_buffer((void*) (&wq), (void*) 0);
	register_buffer((void*) (&cq), (void*) 1);

	//std::cout<<"APP: wq_head="<<std::hex<<wq_head<<std::endl;
	//std::cout<<"APP: *wq_head="<<std::hex<<*wq_head<<std::endl;


	std::cout<<"APP: wq="<<std::hex<<wq<<std::endl;

	int count=0;

	//uint8_t wq_head = wq->head;
	//uint8_t wq_head = (*wq).head;
	uint8_t cq_tail = cq->tail;
	//uint8_t wq_SR = wq->SR;
	uint8_t cq_SR = cq->SR;


	//std::cout<<"wq->head="<<wq_head<<", wq->SR="<<wq_SR<<"cq->SR="<<cq_SR<<std::endl;

	wq->q[wq->head].op=0xcc;
	wq->q[wq->head].valid=true;
	wq->q[wq->head].SR=wq->SR;

	while(cq->q[cq->tail].SR!=cq->SR)
	{
	}

	unsigned int cq_tid=cq->q[cq->tail].tid;

	std::cout<<"cq_tid returned "<<cq_tid<<std::endl;


//	while(1)
//	{
//		wq[*wq_head]=0xccd0+*wq_head;
//		//*wq_head++;
//		*wq_head = (*wq_head)+1;
//		std::cout<<"APP: *wq_head="<<*wq_head<<std::endl;
//		while(*cq_head==*cq_tail)
//		{
//		}
//		std::cout<<"app: cq["<<*cq_tail<<"] returned: "<<std::hex<<cq[*cq_tail]<<std::endl;
//		//*cq_tail++;
//		*cq_tail=(*cq_tail)+1;
//		count++;
//		if(count>5)
//		{
//			std::cout<<"app: recvd last packet"<<std::endl;
//			break;
//		}
//	}

	register_buffer((void*) 0, (void*) 0xdead);
    return 0;
}
