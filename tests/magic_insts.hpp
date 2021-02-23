

int register_buffer(void * buffer_addr)
{
	int dummy;
	asm(
		"movq %1, %%rbx;"
		"xchg %%rbx, %%rbx;"
		//"movq %%rbx, %0"
		:"=r" (dummy)
		:"r"(buffer_addr)
	);
	return 0;
}
