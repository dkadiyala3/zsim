#include "galloc.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdlib.h>
#include <string>
#include "zsim.h"

#ifndef _SIM_NIC_H_
#define _SIM_NIC_H_

void run_NIC_proc(){

	glob_nic_elements* glob_nicInfo;
	glob_nicInfo= static_cast<glob_nic_elements*>(gm_get_nic_ptr());

	int procIdx=0;
	int count=0;
	while(1){
		if (count>5) break;
		usleep(100);
		if(!glob_nicInfo->nic_elem[0].wq_valid) continue;
		if(!glob_nicInfo->nic_elem[0].cq_valid) continue;

		uint8_t wq_head = glob_nicInfo->nic_elem[0].wq->head;
		//uint8_t wq_tail = glob_nicInfo->nic_elem[0].wq_tail;
		uint8_t wq_tail = 0;
		wq_entry_t cur_wq_entry=glob_nicInfo->nic_elem[0].wq->q[wq_tail];
		while(cur_wq_entry.valid!=1 || cur_wq_entry.SR!=glob_nicInfo->nic_elem[0].wq->SR){
			cur_wq_entry=glob_nicInfo->nic_elem[0].wq->q[wq_tail];
			//std::cout<<"cur_wq_entryt.valdi="<<cur_wq_entry.valid<<", cur_wq_entry.SR="<<cur_wq_entry.SR<<",wq->SR="<<glob_nicInfo->nic_elem[0].wq->SR<<std::endl;
			usleep(500);
		}

		uint16_t wq_entry_op = cur_wq_entry.op;

		std::cout<<"wq_entry op is "<<std::hex<<wq_entry_op<<std::endl;

		glob_nicInfo->nic_elem[0].cq->q[0].tid=0xab;
		glob_nicInfo->nic_elem[0].cq->q[0].SR=glob_nicInfo->nic_elem[0].cq->SR;

		break;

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
