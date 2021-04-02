#include <iostream>
#include <cstdint>
#include <stdlib.h>
#include <stdint.h>
#include "zsim_nic_defines.hpp"

using namespace std;

int main() {


	rmc_wq_t * wq;
	rmc_cq_t * cq;

	uint32_t * lbuf_base;
	uint32_t * lbuf_ptr;
	//register lbuf_base

	register_buffer((void*) (&lbuf_base), (void*) 2);
	register_buffer((void*) (&wq), (void*) 0);
	register_buffer((void*) (&cq), (void*) 1);

	//std::cout<<"APP: wq_head="<<std::hex<<wq_head<<std::endl;
	//std::cout<<"APP: *wq_head="<<std::hex<<*wq_head<<std::endl;


	std::cout<<"APP: wq="<<std::hex<<wq<<std::endl;

	uint64_t send_count=0;
	uint64_t send_serviced=0;

	while(send_count<20)
	{
		successStruct recv_completion;
		do{
			recv_completion = rmc_check_cq(wq,cq);
		} while (recv_completion.op != (RMC_INCOMING_SEND));


		//test_prints
		std::cout<<"APP - recvd incoming msg\ttid:"<<recv_completion.tid<<"\trecv_buf_addr:"<<recv_completion.recv_buf_addr<<"\trecv_buf val:"<<*(uint32_t*)(recv_completion.recv_buf_addr)<<std::endl;


		send_serviced++;
		uint32_t target_node = recv_completion.tid;

		//calcualte lbuf_ptr address
		int ctx_id=0;
		int send_ret;
		//FIXME: figure out what to do with msg_entry_size
		uint64_t msg_entry_size=1;
		//lbuf_ptr=(void*) (0xaa0+send_count);
		lbuf_ptr=lbuf_base+send_count;
		std::cout<<"APP: lbuf_Ptr="<<lbuf_ptr<<std::endl;
		*lbuf_ptr=0xabcd0+send_count;
		do{
			send_ret=rmc_hw_send(wq, ctx_id, lbuf_ptr, msg_entry_size, target_node);
		} while (send_ret);
		send_count++;
		rmc_hw_recv(wq, ctx_id, (void*) recv_completion.recv_buf_addr, msg_entry_size);
	}

	register_buffer((void*) 0, (void*) 0xdead);
    return 0;
}
//
//	int count=0;
//
//	uint32_t wq_head = wq->head;
//	uint32_t cq_tail = cq->tail;
//	bool wq_SR = wq->SR;
//	bool cq_SR = cq->SR;
//
//	bool cq_entry_SR = cq->q[0].SR;
//
//	std::cout<<"wq->head="<<wq_head<<", wq->SR="<<wq_SR<<", cq->SR="<<cq_SR<<", cq_entry_SR="<<cq_entry_SR<<std::endl;
//
//	wq->q[wq->head].op=0xcc;
//	wq->q[wq->head].valid=true;
//	wq->q[wq->head].SR=wq->SR;
//
//	while(cq->q[cq->tail].SR!=cq->SR)
//	{
//	}
//
//	unsigned int cq_tid=cq->q[cq->tail].tid;
//
//	std::cout<<"cq_tid returned "<<cq_tid<<std::endl;
//
//	register_buffer((void*) 0, (void*) 0xdead);
//    return 0;
//}
