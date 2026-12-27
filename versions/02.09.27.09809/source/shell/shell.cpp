/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "editor/editor_stubs.h"
#include "input/input_xbox.h"
#include "main/game_preferences.h"
#include "main/main_time.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "sound/sound_manager.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shell\\shell.cpp"

/* tool and guerilla show no game */
#if defined(TOOL_BUILD) || defined(GUERILLA_BUILD)
#define SHELL_WITHOUT_GAME
#endif

/* The original has __DATE__ and __TIME__. */
#define BUILD_DATE "Sep 27 2004"
#ifdef TAG_BUILD
#define BUILD_CONFIGURATION "debug"
#define BUILD_PLATFORM "pc"
#if defined(TOOL_BUILD)
#define BUILD_TARGET "tool"
#define BUILD_TIME "19:25:42"
#elif defined(SAPIEN_BUILD)
#define BUILD_TARGET "sapien"
#define BUILD_TIME "19:25:09"
#elif defined(GUERILLA_BUILD)
#define BUILD_TARGET "guerilla"
#define BUILD_TIME "19:24:32"
#else
#define BUILD_TARGET "blam"
#define BUILD_TIME "19:26:12"
#endif
#else
#define BUILD_PLATFORM "xbox"
#define BUILD_TARGET "halo2"
#ifdef DEBUG
#define BUILD_TIME "03:37:42"
#else
#define BUILD_TIME "19:20:56"
#endif
#endif

/* ---------- types */

struct s_compatible_build
{
	long build_number;
	char const *build_string;
};

/* ---------- globals */

static s_compatible_build const k_compatible_builds[] =
{
	{ BUILD_NUMBER, BUILD_STRING }
};

static bool shell_application_paused = false;

/* ---------- public code */

bool shell_initialize(void)
{
	bool success = false;

	cseries_initialize();
	runtime_state_shell_initialize();
	system_debug_memory_internal("after cseries_initialize()", THIS_FILE, 57);

	if (shell_platform_initialize())
	{
		system_debug_memory_internal("after shell_platform_initialize()", THIS_FILE, 61);
#ifndef OPENH2_NATIVE
		/* port: Shipping goes straight to real_math_initialize without Profile reporting. */
		errors_initialize();
		system_debug_memory_internal("after errors_initialize()", THIS_FILE, 65);
#endif
		real_math_initialize();
		system_debug_memory_internal("after real_math_initialize()", THIS_FILE, 68);
		async_initialize();
		system_debug_memory_internal("after async_initialize()", THIS_FILE, 70);
		global_preferences_initialize();
		system_debug_memory_internal("after global_preferences_initialize()", THIS_FILE, 72);
#ifndef SHELL_WITHOUT_GAME
		font_initialize();
		system_debug_memory_internal("after font_initialize()", THIS_FILE, 75);
#endif
		tag_files_open();
		system_debug_memory_internal("after tag_files_open()", THIS_FILE, 78);
#ifdef SHELL_WITHOUT_GAME
		success = true;
#else
		animation_cache_new();
		system_debug_memory_internal("after animation_cache_new()", THIS_FILE, 84);
		game_state_initialize();
		system_debug_memory_internal("after game_state_initialize()", THIS_FILE, 86);
		rasterizer_initialize();
		system_debug_memory_internal("after rasterizer_initialize()", THIS_FILE, 88);

		if (rasterizer_is_initialized())
		{
			input_initialize();
			system_debug_memory_internal("after input_initialize()", THIS_FILE, 94);
			sound_initialize();
			system_debug_memory_internal("after sound_initialize()", THIS_FILE, 96);

			success = true;
		}
#endif

		shell_platform_verify();
	}

	return success;
}

void shell_dispose(void)
{
#ifndef SHELL_WITHOUT_GAME
	game_state_dispose();
	sound_dispose();
	input_dispose();
	rasterizer_dispose();
	animation_cache_delete();
#endif
	real_math_dispose();
	tag_files_close();
#ifndef OPENH2_NATIVE
	/* port: Shipping has no Profile error cache to flush. */
	errors_dispose();
#endif
#ifndef SHELL_WITHOUT_GAME
	font_dispose();
#endif
	async_dispose();
	shell_platform_dispose();
	runtime_state_shell_dispose();
	cseries_dispose();
}

bool shell_application_is_paused(void)
{
	return shell_application_paused;
}

void shell_application_pause(bool paused)
{
	if (shell_application_paused != paused)
	{
		shell_application_paused = paused;
		shell_screen_pause(paused);

		if (!paused)
		{
			main_time_reset();
		}
	}
}

e_shell_application_type shell_application_type(void)
{
#if defined(SAPIEN_BUILD)
	e_shell_application_type application_type = game_in_editor() ? _shell_application_editor : _shell_application_tool;
#elif defined(SHELL_WITHOUT_GAME)
	e_shell_application_type application_type = _shell_application_tool;
#else
	e_shell_application_type application_type = _shell_application_game;
#endif

	return application_type;
}

e_shell_tool_type shell_tool_type(void)
{
#if defined(TOOL_BUILD)
	e_shell_tool_type tool_type = _shell_tool_command_line;
#elif defined(SAPIEN_BUILD) || defined(GUERILLA_BUILD)
	e_shell_tool_type tool_type = _shell_tool_interactive;
#else
	e_shell_tool_type tool_type = _shell_tool_invalid;
#endif

	return tool_type;
}

char const *shell_get_version(void)
{
	return BUILD_TARGET "  " BUILD_CONFIGURATION " " BUILD_PLATFORM " " BUILD_STRING "  " BUILD_DATE " " BUILD_TIME;
}

char const *shell_get_target(void)
{
	return BUILD_TARGET;
}

bool shell_build_number_is_compatible(long build_number)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (build_number == k_compatible_builds[build_index].build_number)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool shell_build_string_is_compatible(char const *build_string)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (strcmp(build_string, k_compatible_builds[build_index].build_string) == 0)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}
