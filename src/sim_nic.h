#include "galloc.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdlib.h>
#include <string>
#include "zsim.h"

#ifndef _SIM_NIC_H_
#define _SIM_NIC_H_


int create_cq_entry(uint32_t procIdx, rmc_cq_t * cq, bool SR, uint32_t success, uint32_t tid, uint64_t recv_buf_addr){

	glob_nic_elements* nicInfo;
	nicInfo= static_cast<glob_nic_elements*>(gm_get_nic_ptr());
	
	uint64_t cq_head = nicInfo->nic_elem[procIdx].cq_head;
	
	if(cq->SR==cq->q[cq_head].SR){
		return -1;
	}
	cq_entry_t ncq_entry;
	ncq_entry.SR=cq->SR;
	ncq_entry.success=success;
	ncq_entry.tid=tid;
	ncq_entry.recv_buf_addr=recv_buf_addr;

	cq->q[cq_head]=ncq_entry;

	//increment head here? or outside
	cq_head=cq_head+1;
	if(cq_head >= MAX_NUM_WQ){ cq_head=0; }
	nicInfo->nic_elem[procIdx].cq_head=cq_head;
	//TODO: flip SR!
	return 0;

}

//int create_cq_entry(uint32_t procIdx, rmc_cq_t * cq, bool SR, uint32_t success, uint32_t tid, uint64_t recv_buf_addr){
//TODO: write this funciton. return type may have to be some type of
//succesStruct
int poll_wq(uint32_t procIdx, rmc_wq_t * wq){

//TODO: poll on wq. should we account for open CQ entry at cq_head?
//TODO: increment wq_tail and flip SR if necessary.
//TODO: if wq entry op is RMC_RECV, unset valid bit in CQ and free recv buffer
	return 0;
}

void run_NIC_proc(){
	
	glob_nic_elements* nicInfo;
	nicInfo= static_cast<glob_nic_elements*>(gm_get_nic_ptr());

	int procIdx=0;
	uint32_t count=0;
	while(1){
		if (count>10) break;
		usleep(100);
		if(!nicInfo->nic_elem[0].wq_valid) continue;
		if(!nicInfo->nic_elem[0].cq_valid) continue;

		int ncq_success;
		rmc_cq_t * p0_cq = nicInfo->nic_elem[0].cq;
		uint32_t success=0x7F;
		uint32_t tid = 0xdd0 + count;
		//uint64_t recv_buf_addr=0xee0 + count;
		uint64_t recv_buf_addr=(uint64_t)(&(nicInfo->nic_elem[0].recv_buf[count]));
		nicInfo->nic_elem[0].recv_buf[count]=0xabc0+count;


		//TODO: fill in correct felds
		ncq_success=create_cq_entry(procIdx, p0_cq, p0_cq->SR,success, tid, recv_buf_addr);
		if(ncq_success==0){
			std::cout<<"NIC: cq entry enqueued successfully\n success:"<<p0_cq->q[procIdx].success<<std::endl;
		}

		rmc_wq_t * p0_wq=nicInfo->nic_elem[procIdx].wq;
		while(p0_wq->q[nicInfo->nic_elem[procIdx].wq_tail].valid==0 && (p0_wq->SR)!=(p0_wq->q[nicInfo->nic_elem[procIdx].wq_tail].SR)){
			usleep(500);
		}

		wq_entry_t cur_wq_entry=p0_wq->q[nicInfo->nic_elem[procIdx].wq_tail];
		nicInfo->nic_elem[procIdx].wq_tail=nicInfo->nic_elem[procIdx].wq_tail +1;
		if(nicInfo->nic_elem[procIdx].wq_tail>=MAX_NUM_WQ){
			nicInfo->nic_elem[procIdx].wq_tail=0;
			//REVERSE SR
		}

		std::cout<<"NIC:wq entry- op:"<<cur_wq_entry.op<<std::hex<<", buf_addr:"<<cur_wq_entry.buf_addr<<", cid:"<<cur_wq_entry.cid<<", nid:"<<cur_wq_entry.nid<<std::endl;

		if(cur_wq_entry.op==RMC_SEND)
		{
			std::cout<<"NIC: wq op is RMC_SEND - lbuf addr:"<<cur_wq_entry.buf_addr<<", lbuf_val:"<<*((uint32_t*)(cur_wq_entry.buf_addr))<<std::endl;
		}

		count++;
	}


	exit(0);



}


#endif // _SIM_NIC_H_



//		uint8_t wq_head = nicInfo->nic_elem[0].wq->head;
//		//uint8_t wq_tail = nicInfo->nic_elem[0].wq_tail;
//		uint8_t wq_tail = 0;
//		wq_entry_t cur_wq_entry=nicInfo->nic_elem[0].wq->q[wq_tail];
//		while(cur_wq_entry.valid!=1 || cur_wq_entry.SR!=nicInfo->nic_elem[0].wq->SR){
//			cur_wq_entry=nicInfo->nic_elem[0].wq->q[wq_tail];
//			//std::cout<<"cur_wq_entryt.valdi="<<cur_wq_entry.valid<<", cur_wq_entry.SR="<<cur_wq_entry.SR<<",wq->SR="<<nicInfo->nic_elem[0].wq->SR<<std::endl;
//			usleep(500);
//		}
//
//		uint16_t wq_entry_op = cur_wq_entry.op;
//
//		std::cout<<"wq_entry op is "<<std::hex<<wq_entry_op<<std::endl;
//
//		nicInfo->nic_elem[0].cq->q[0].tid=0xab;
//		nicInfo->nic_elem[0].cq->q[0].SR=nicInfo->nic_elem[0].cq->SR;
//
//		break;

		//if(nicInfo->nic_elem[procIdx].wq_head > nicInfo->nic_elem[procIdx].wq_tail){
		//	uint64_t incoming_msg = (uint64_t) nicInfo->nic_elem[procIdx].wq[nicInfo->nic_elem[procIdx].wq_tail];
		//	uint64_t out_msg = incoming_msg+0xaabb0000;
		//	nicInfo->nic_elem[procIdx].cq[nicInfo->nic_elem[procIdx].cq_head] = out_msg;
		//	nicInfo->nic_elem[procIdx].wq_tail++;
		//	nicInfo->nic_elem[procIdx].cq_head++;
		//	count++;
		//}

