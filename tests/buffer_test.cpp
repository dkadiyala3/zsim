#include <iostream>
#include <cstdint>
#include <stdlib.h>
#include "magic_insts.hpp"

using namespace std;

int main() {
	//uint64_t buffer_fill=0;
	//uint64_t nic_buffer=0;
	uint64_t * buffer_fill=(uint64_t*)calloc(1,sizeof(uint64_t));
	uint64_t * nic_buffer=(uint64_t*)calloc(16,sizeof(uint64_t));
	//std::cout<<"App: buffer_fill init "<<std::hex<<*buffer_fill<<std::endl;
	
	//zsim fails to capture nic_buffer addr without this print statement..
	std::cout<<"App: nic_buffer  init "<<std::hex<<*nic_buffer<<std::endl;
	*buffer_fill=0xc0ffee;
	*nic_buffer=0xdeadbeee;

	std::cout<<"App: buffer_fill: "<<*buffer_fill<<std::endl;
	std::cout<<"App: nic_buffer : "<<*nic_buffer<<std::endl;
	std::cout << "App: buffer_fill_addr: " << std::hex <<  (buffer_fill) << std::endl;
	std::cout << "App: nic_buffer_addr: " << std::hex <<  (nic_buffer) << std::endl;

    //for (uint64_t i = 0; i < 16; i++) {
    //}

	register_buffer((void*) nic_buffer, (void*)0xaa);
    
	int count=0;
	while(1)
	{
		if(*buffer_fill==0xaabb)
		{
			std::cout<<"App: buffer fill is aabb "<<std::endl;
			*buffer_fill=0;
			std::cout<<"App: buffer recvd value: "<<*nic_buffer<<std::endl;
			count++;
		}
		if(count>5)
		{
			std::cout<<"app:recvd last packet"<<std::endl;
			break;
		}
	}

    return 0;
}
