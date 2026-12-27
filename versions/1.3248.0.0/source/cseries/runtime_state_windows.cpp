#include "cseries/runtime_state.h"
#include "cseries/debug_memory.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\runtime_state_windows.cpp"

void *runtime_state_allocate_buffer(long size)
{
	return debug_malloc(size, 0, THIS_FILE, 6, NULL, NULL, NULL);
}

void runtime_state_free_buffer(void *buffer)
{
	debug_free(buffer, THIS_FILE, 12);
}
