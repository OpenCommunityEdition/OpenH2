/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "input/input_xbox.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "sound/sound_manager.h"
#include "text/font_group.h"

/* ---------- constants */

#if defined(_XBOX)
#define BUILD_TIME "23:54:15"
#elif defined(GUERILLA_BUILD)
#define BUILD_APPLICATION "guerilla"
#define BUILD_TIME "23:53:46"
#elif defined(SAPIEN_BUILD)
#define BUILD_APPLICATION "sapien"
#define BUILD_TIME "23:54:18"
#elif defined(BLAM_BUILD)
#define BUILD_APPLICATION "blam"
#define BUILD_TIME "23:54:34"
#else
#define BUILD_APPLICATION "tool"
#define BUILD_TIME "23:54:04"
#endif

/* the programs that run the game, and not only its tags */
#if defined(_XBOX) || defined(SAPIEN_BUILD) || defined(BLAM_BUILD)
#define SHELL_RUNS_GAME
#endif

/* ---------- globals */

static unsigned char shell_application_paused = false;

/* ---------- public code */

unsigned char shell_initialize(void)
{
	unsigned char success = false;

	cseries_initialize();
	runtime_state_initialize();
	system_debug_memory("after cseries_initialize()");

	if (shell_platform_initialize())
	{
		system_debug_memory("after shell_platform_initialize()");
		real_math_initialize();
		system_debug_memory("after real_math_initialize()");
		async_initialize();
		system_debug_memory("after async_initialize()");
#ifdef SHELL_RUNS_GAME
		font_initialize();
		system_debug_memory("after font_initialize()");
#endif
		errors_initialize();
		system_debug_memory("after errors_initialize()");
		tag_files_open();
		system_debug_memory("after tag_files_open()");
#ifdef SHELL_RUNS_GAME
		game_state_initialize();
		system_debug_memory("after game_state_initialize()");
		rasterizer_initialize();
		system_debug_memory("after rasterizer_initialize()");

		if (rasterizer_is_initialized())
		{
			input_initialize();
			system_debug_memory("after input_initialize()");
			sound_initialize();
			system_debug_memory("after sound_initialize()");

			success = true;
		}
#else
		success = true;
#endif

		shell_platform_verify();
	}

	return success;
}

void shell_dispose(void)
{
#ifdef SHELL_RUNS_GAME
	sound_dispose();
	input_dispose();
	rasterizer_dispose();
#endif
	real_math_dispose();
	tag_files_close();
	errors_dispose();
#ifdef SHELL_RUNS_GAME
	font_dispose();
#endif
	async_dispose();
	shell_platform_dispose();
	runtime_state_dispose();
	cseries_dispose();
}

unsigned char shell_application_is_paused(void)
{
	return shell_application_paused;
}

void shell_application_pause(unsigned char paused)
{
	if (shell_application_paused != paused)
	{
		shell_application_paused = paused;
		shell_screen_pause(paused);
	}
}

long shell_application_type(void)
{
#if defined(_XBOX) || defined(BLAM_BUILD)
	long application_type = _shell_application_game;
#elif defined(SAPIEN_BUILD)
	long application_type = _shell_application_editor;
#else
	long application_type = _shell_application_tool;
#endif

	return application_type;
}

char const *shell_get_version(void)
{
	return BUILD_VERSION_STRING;
}
