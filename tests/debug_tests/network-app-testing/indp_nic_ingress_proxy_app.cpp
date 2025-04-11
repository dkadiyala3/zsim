#include <iostream>
#include <cstdint>
#include <stdlib.h>
#include <stdint.h>
#include <sched.h>
#include <unistd.h>
#include <pthread.h>
#include "zsim_nic_defines.hpp"
#include <sys/syscall.h>

using namespace std;

int main() {

	const int core_id = 0;

	const pid_t pid = getpid();
//	const pid_t pid = gettid();
	//const pid_t pid = syscall(SYS_gettid);

	// cpu_set_t: This data set is a bitset where each bit represents a CPU.

	cpu_set_t cpuset;

	// CPU_ZERO: This macro initializes the CPU set set to be the empty set.

	CPU_ZERO(&cpuset);

	// CPU_SET: This macro adds cpu to the CPU set set.

	CPU_SET(core_id, &cpuset);

	int setresult = sched_setaffinity(pid, sizeof(cpu_set_t), &cpuset);
	if(setresult!=0){
		std::cout<<"[INDP_NIC_INGRESS_PROXY_APP] - sched_setaffinity failed"<<std::endl<<std::flush;
	}

	//int setresult = pthread_setaffinity_np(pid, sizeof(cpuset), &cpuset);



	bool* nic_proc_on;
	register_buffer((void*)(&nic_proc_on), (void*)0xB);

    bool* temp_cq;
    register_buffer((void*)(&temp_cq), (void*)0x1);

    bool* client_done;
    register_buffer((void*)(&client_done), (void*)0XD);

    bool *client_ready;
    register_buffer((void*)(&client_ready), (void*)0x31);

	//std::cout<<"pid: "<<pid<<", setresult: " <<setresult<<std::endl;

    std::cout<<"[INDP_NIC_INGR_PROXY_APP] - independent nic ingress proxy app - starting"<<std::endl<<std::flush;
	int dummy=0;

	while ((*nic_proc_on)) {
		dummy++;
		//if (dummy % 10000 == 0) {
		//	std::cout << "nic proxy app running" << std::endl;
		//}
	}



	//register_buffer((void*) 0, (void*) 0xdead);
	std::cout<<"[NIC_INGR_PROXY_APP] - independent nic ingress proxy app - terminating"<<std::endl<<std::flush;
    return 0;
}
