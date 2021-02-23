#include <iostream>
#include <cstdint>

using namespace std;

int main() {
    uint64_t arr[16];
	//uint64_t buffer_fill=0;
	//uint64_t nic_buffer=0;

	uint64_t * buffer_fill=(uint64_t*)calloc(1,sizeof(uint64_t)); 
	uint64_t * nic_buffer=(uint64_t*)calloc(1,sizeof(uint64_t)); 

	std::cout<<"App2: buffer_fill init "<<std::hex<<*buffer_fill<<std::endl;
	std::cout<<"App2: nic_buffer  init "<<std::hex<<*nic_buffer<<std::endl;
	*buffer_fill=0xc0ffee;
	*nic_buffer=0xdeadbeee;

	std::cout<<"App2: buffer_fill: "<<*buffer_fill<<std::endl;
	std::cout<<"App2: nic_buffer : "<<*nic_buffer<<std::endl;
	std::cout << "App2: buffer_fill_addr: " << std::hex <<  (buffer_fill) << std::endl;
	std::cout << "App2: nic_buffer_addr: " << std::hex <<  (nic_buffer) << std::endl;

    for (uint64_t i = 0; i < 16; i++) {
        arr[i] = 0;
    }


	arr[0]=0xdeadbeed;
    //for (uint64_t i = 0; i < 16; i++) {
    //    arr[i] = 0xdeadbeed;
    //}


	//std::cout << "App: array_start_addr: " << std::hex <<  &(arr[0]) << std::endl;
    
	int i;
	int count=0;
	while(1)
	{
		//if(buffer_fill==0xaabb)
		if(*buffer_fill==0xaabb)
		{
			std::cout<<"App2: buffer fill is aabb "<<std::endl;
			*buffer_fill=0;
			//std::cout<<"App: buffer recvd value: "<<arr[0]<<std::endl;
			std::cout<<"App2: buffer recvd value: "<<*nic_buffer<<std::endl;
			count++;
		}
		//if(arr[0]==16)
		if(count>5)
		{
			std::cout<<"app:recvd last packet"<<std::endl;
			break;
		}
	}

    return 0;
}
