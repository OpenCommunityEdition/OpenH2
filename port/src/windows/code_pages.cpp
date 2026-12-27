/* ---------- headers */

#include "xbox/code_pages.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>

/* ---------- public code */

bool code_page_is_protected(void const *address)
{
	MEMORY_BASIC_INFORMATION info;
	return VirtualQuery(address, &info, sizeof(info)) == sizeof(info) &&
		info.AllocationBase == GetModuleHandleW(NULL) && info.Type == MEM_IMAGE &&
		info.State == MEM_COMMIT && info.Protect == PAGE_EXECUTE_READ;
}

bool shell_get_code_module(void const *address, void const **base, unsigned long *size)
{
	MODULEINFO module;
	if (!code_page_is_protected(address) ||
		!GetModuleInformation(GetCurrentProcess(), GetModuleHandleW(NULL), &module, sizeof(module)))
		return false;
	*base = module.lpBaseOfDll;
	*size = module.SizeOfImage;
	return true;
}
