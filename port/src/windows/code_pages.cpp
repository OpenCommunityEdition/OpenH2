/* ---------- headers */

#include "xbox/shell.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ---------- public code */

bool code_page_is_protected(void const *address)
{
	MEMORY_BASIC_INFORMATION info;
	return VirtualQuery(address, &info, sizeof(info)) == sizeof(info) &&
		info.AllocationBase == GetModuleHandleW(NULL) && info.Type == MEM_IMAGE &&
		info.State == MEM_COMMIT && info.Protect == PAGE_EXECUTE_READ;
}
