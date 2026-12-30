/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/runtime_state.h"
#include "audio/sound_startup.h"
#include "cache/animation_cache.h"
#include "input/input_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "text/font_cache.h"
#include "xbox/shell.h"

#include <SDL3/SDL_stdinc.h>
#include <exception>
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
	bool halted = false;
	try
	{
		run();
	}
	catch (std::exception const &exception)
	{
		fprintf(stderr, "OpenH2 shell failure: %s\n", exception.what());
		halted = true;
	}
	catch (...)
	{
		halted = true;
	}
	if (halted)
		halt();

	/* A false return from shell_initialize leaves a live buffer. A halt
	   can also return after cseries starts but before allocation succeeds. */
	long size;
	if (halted || runtime_state_get_buffer_address(&size))
	{
		/* Game state closes its temporary files through the worker. */
		game_state_dispose();
		sound_dispose_after_fault();
		input_dispose();
		rasterizer_dispose();
		async_dispose();
		animation_cache_delete();
		font_cache_delete();
		shell_platform_dispose();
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
