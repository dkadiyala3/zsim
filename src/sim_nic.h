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

	glob_nic_elements* glob_nicInfo;
	glob_nicInfo= static_cast<glob_nic_elements*>(gm_get_nic_ptr());
	
	uint64_t cq_head = glob_nicInfo->nic_elem[procIdx].cq_head;
	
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
	glob_nicInfo->nic_elem[procIdx].cq_head=cq_head;
	return 0;

}

void run_NIC_proc(){
	
	glob_nic_elements* glob_nicInfo;
	glob_nicInfo= static_cast<glob_nic_elements*>(gm_get_nic_ptr());

	int procIdx=0;
	uint32_t count=0;
	while(1){
		if (count>5) break;
		usleep(100);
		if(!glob_nicInfo->nic_elem[0].wq_valid) continue;
		if(!glob_nicInfo->nic_elem[0].cq_valid) continue;

		int ncq_success;
		rmc_cq_t * p0_cq = glob_nicInfo->nic_elem[0].cq;
		uint32_t success=0x7F;
		uint32_t tid = 0xdd0 + count;
		uint64_t recv_buf_addr=0xee0 + count;

		//TODO: fill in correct felds
		ncq_success=create_cq_entry(procIdx, p0_cq, p0_cq->SR,success, tid, recv_buf_addr);
		if(ncq_success==0){
			std::cout<<"NIC: cq entry enqueued successfully\n success:"<<p0_cq->q[procIdx].success<<std::endl;
		}

		rmc_wq_t * p0_wq=glob_nicInfo->nic_elem[0].wq;
		while(p0_wq->q[glob_nicInfo->nic_elem[procIdx].wq_tail].valid==0 && (p0_wq->SR)!=(p0_wq->q[glob_nicInfo->nic_elem[procIdx].wq_tail].SR)){
			usleep(500);
		}

		wq_entry_t cur_wq_entry=p0_wq->q[glob_nicInfo->nic_elem[procIdx].wq_tail];
		glob_nicInfo->nic_elem[procIdx].wq_tail=glob_nicInfo->nic_elem[procIdx].wq_tail +1;
		if(glob_nicInfo->nic_elem[procIdx].wq_tail>=MAX_NUM_WQ){
			glob_nicInfo->nic_elem[procIdx].wq_tail=0;
			//REVERSE SR
		}

		std::cout<<"NIC:wq entry- op:"<<cur_wq_entry.op<<std::hex<<", buf_addr:"<<cur_wq_entry.buf_addr<<", cid:"<<cur_wq_entry.cid<<", nid:"<<cur_wq_entry.nid<<std::endl;

		count++;

//		uint8_t wq_head = glob_nicInfo->nic_elem[0].wq->head;
//		//uint8_t wq_tail = glob_nicInfo->nic_elem[0].wq_tail;
//		uint8_t wq_tail = 0;
//		wq_entry_t cur_wq_entry=glob_nicInfo->nic_elem[0].wq->q[wq_tail];
//		while(cur_wq_entry.valid!=1 || cur_wq_entry.SR!=glob_nicInfo->nic_elem[0].wq->SR){
//			cur_wq_entry=glob_nicInfo->nic_elem[0].wq->q[wq_tail];
//			//std::cout<<"cur_wq_entryt.valdi="<<cur_wq_entry.valid<<", cur_wq_entry.SR="<<cur_wq_entry.SR<<",wq->SR="<<glob_nicInfo->nic_elem[0].wq->SR<<std::endl;
//			usleep(500);
//		}
//
//		uint16_t wq_entry_op = cur_wq_entry.op;
//
//		std::cout<<"wq_entry op is "<<std::hex<<wq_entry_op<<std::endl;
//
//		glob_nicInfo->nic_elem[0].cq->q[0].tid=0xab;
//		glob_nicInfo->nic_elem[0].cq->q[0].SR=glob_nicInfo->nic_elem[0].cq->SR;
//
//		break;

		//if(glob_nicInfo->nic_elem[procIdx].wq_head > glob_nicInfo->nic_elem[procIdx].wq_tail){
		//	uint64_t incoming_msg = (uint64_t) glob_nicInfo->nic_elem[procIdx].wq[glob_nicInfo->nic_elem[procIdx].wq_tail];
		//	uint64_t out_msg = incoming_msg+0xaabb0000;
		//	glob_nicInfo->nic_elem[procIdx].cq[glob_nicInfo->nic_elem[procIdx].cq_head] = out_msg;
		//	glob_nicInfo->nic_elem[procIdx].wq_tail++;
		//	glob_nicInfo->nic_elem[procIdx].cq_head++;
		//	count++;
		//}
	}


	exit(0);



}


#endif // _SIM_NIC_H_
