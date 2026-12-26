/* ---------- headers */

#include "xbox/shell.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- public code */

void write_protect_code(void)
{
	/* The desktop loader protects the code mapping before main. Check the
	   same address as Profile without removing execute permission. */
	if (!code_page_is_protected((void const *)write_protect_code))
	{
		fprintf(stderr, "OpenH2 could not verify read-only executable code at startup\n");
		exit(EXIT_FAILURE);
	}
}
