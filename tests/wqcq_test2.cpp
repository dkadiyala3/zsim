#include <iostream>
#include <cstdint>
#include <stdlib.h>
#include "magic_insts.hpp"

using namespace std;

int main() {
	//uint64_t * wq_head=(uint64_t*)calloc(1,sizeof(uint64_t));
	//uint64_t * wq_tail=(uint64_t*)calloc(1,sizeof(uint64_t));
	//uint64_t * cq_head=(uint64_t*)calloc(1,sizeof(uint64_t));
	//uint64_t * cq_tail=(uint64_t*)calloc(1,sizeof(uint64_t));
	
	uint64_t wq_head=0;
	uint64_t wq_tail=0;
	uint64_t cq_head=0;
	uint64_t cq_tail=0;
	uint64_t * wq=(uint64_t*)calloc(32,sizeof(uint64_t));
	uint64_t * cq=(uint64_t*)calloc(32,sizeof(uint64_t));
	//std::cout<<"App: buffer_fill init "<<std::hex<<*buffer_fill<<std::endl;
	
	std::cout << "App2: wq_addr: " << std::hex <<  wq << std::endl;
	std::cout << "App2: cq_addr: " << std::hex <<  cq << std::endl;
	std::cout << "App2: wq_head_addr: " << std::hex <<  &wq_head << std::endl;
	std::cout << "App2: wq_tail_addr: " << std::hex <<  &wq_tail << std::endl;
	std::cout << "App2: cq_head_addr: " << std::hex <<  &cq_head << std::endl;
	std::cout << "App2: cq_tail_addr: " << std::hex <<  &cq_tail << std::endl;


	//register_buffer((void*) nic_buffer, (void*)0xaa);
	register_buffer((void*) (&wq_head), (void*) 2);
	register_buffer((void*) (&wq_tail), (void*) 3);
	register_buffer((void*) (&cq_head), (void*) 4);
	register_buffer((void*) (&cq_tail), (void*) 5);
	register_buffer((void*) wq, (void*) 0);
	register_buffer((void*) cq, (void*) 1);
	

	std::cout<<"app2: wq[1] addr: "<<&(wq[1])<<std::endl;

	int count=0;
	while(1)
	{
		wq[wq_head]=0xccd0+wq_head;
		wq_head++;
		while(cq_head==cq_tail)
		{
		}
		std::cout<<"app2: cq["<<cq_tail<<"] returned: "<<std::hex<<cq[cq_tail]<<std::endl;
		cq_tail++;
		count++;
		if(count>5)
		{
			std::cout<<"app2: recvd last packet"<<std::endl;
			break;
		}
	}

	register_buffer((void*) 0, (void*) 0xdead);
    return 0;
}
