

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
