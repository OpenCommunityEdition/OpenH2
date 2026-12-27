/* ---------- headers */

#include "xbox/shell.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- public code */

bool code_page_is_protected(void const *address)
{
	/* Check the live mapping, including any changes since the ELF was loaded. */
	FILE *maps = fopen("/proc/self/maps", "r");
	if (!maps)
		return false;

	unsigned long page = (unsigned long)address;
	bool protected_code = false;
	char *line = NULL;
	size_t size = 0;
	while (getline(&line, &size, maps) != -1)
	{
		unsigned long start, end;
		char permissions[5];
		if (sscanf(line, "%lx-%lx %4s", &start, &end, permissions) == 3 && start <= page && page < end)
		{
			protected_code = !strncmp(permissions, "r-x", 3);
			break;
		}
	}
	free(line);
	fclose(maps);
	return protected_code;
}
