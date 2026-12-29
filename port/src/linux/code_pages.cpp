/* ---------- headers */

#include "xbox/code_pages.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- private code */

static bool pages_accessible(void const *address, unsigned int length, bool code)
{
	if (!length)
		return true;
	unsigned long first = (unsigned long)address;
	if (!first || length - 1 > ~0UL - first)
		return false;

	/* Check the live mapping, including any changes since the ELF was loaded. */
	FILE *maps = fopen("/proc/self/maps", "r");
	if (!maps)
		return false;

	unsigned long last = first + length - 1;
	bool accessible = false;
	char *line = NULL;
	size_t size = 0;
	while (getline(&line, &size, maps) != -1)
	{
		unsigned long start, end;
		char permissions[5];
		if (sscanf(line, "%lx-%lx %4s", &start, &end, permissions) != 3 || end <= first)
			continue;
		if (start > first || permissions[0] != 'r' || (code && strncmp(permissions, "r-x", 3)))
			break;
		if (last < end)
		{
			accessible = true;
			break;
		}
		first = end;
	}
	free(line);
	fclose(maps);
	return accessible;
}

/* ---------- public code */

bool code_page_is_protected(void const *address)
{
	return pages_accessible(address, 1, true);
}

/* TU datum_initialize uses this snapshot for Debug assertions only. */
extern "C" int __stdcall IsBadReadPtr(void const *pointer, unsigned int size)
{
	return !pages_accessible(pointer, size, false);
}

bool shell_get_code_module(void const *address, void const **base, unsigned long *size)
{
	/* The native game link uses LLD's main executable bounds. */
	extern char __executable_start;
	extern char _end;
	unsigned long start = (unsigned long)&__executable_start;
	unsigned long end = (unsigned long)&_end;
	if ((unsigned long)address < start || (unsigned long)address >= end || !code_page_is_protected(address))
		return false;
	*base = &__executable_start;
	*size = end - start;
	return true;
}
