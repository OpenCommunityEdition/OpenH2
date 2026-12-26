/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"
#include "xbox/shell.h"

#include <SDL3/SDL_stdinc.h>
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

void shell_platform_run(void (*run)(void), void (*halt)(void))
{
	/* Shipping has no debug-monitor filter. Unwind native exceptions
	   before entering the halt path. Leave hardware faults to the OS. */
	try
	{
		run();
	}
	catch (...)
	{
		halt();
	}

	/* A failed start or a returning halt can skip shell_dispose. */
	long size;
	if (runtime_state_get_buffer_address(&size))
	{
		runtime_state_shell_dispose();
		cseries_dispose();
	}
}

char const *shell_platform_launch_title(void)
{
	/* Only a title launch supplies this string. The game interprets it. */
	char const *title = SDL_getenv("OPENH2_LAUNCH_TITLE");
	return title && title[0] ? title : NULL;
}
