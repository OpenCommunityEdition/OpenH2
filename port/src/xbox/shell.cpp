/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/runtime_state.h"
#include "audio/sound_startup.h"
#include "cache/animation_cache.h"
#include "cache/retail.h"
#include "files/dvd.h"
#include "files/player_storage.h"
#include "input/input_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "text/font_cache.h"
#include "xbox/shell.h"
#include "xbox/preferences.h"
#include "xbox/font_files.h"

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

bool shell_platform_mount(void)
{
	char const *image = SDL_getenv("OPENH2_RETAIL_ISO");
	char const *directory = SDL_getenv("OPENH2_UTILITY_ROOT");
	long caches, references;
	if (!dvd_open(image))
	{
		fprintf(stderr, "OpenH2 cannot open OPENH2_RETAIL_ISO: %s\n", SDL_GetError());
		return false;
	}
	if (retail_verify(&caches, &references))
	{
		if (!directory || !*directory)
		{
			fprintf(stderr, "OpenH2: no OPENH2_UTILITY_ROOT, preferences will not persist\n");
			return true;
		}
		if (retail_mount_utility_drives(directory) && preferences_key_initialize() &&
			player_storage_mount(SDL_getenv("OPENH2_PLAYER_ROOT")))
			return true;
	}
	fprintf(stderr, "OpenH2 mount failed: %s\n", SDL_GetError());
	preferences_key_dispose();
	dvd_close();
	return false;
}

void shell_platform_unmount(void)
{
	font_reset();
	global_preferences_reset();
	player_storage_unmount();
	preferences_key_dispose();
	dvd_close();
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
