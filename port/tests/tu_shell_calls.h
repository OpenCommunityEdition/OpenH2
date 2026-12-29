#pragma once

/* ---------- globals */

static long next_call;
static bool ready;
static long fault;

/* ---------- code */

/* Observe missing services in the order required by TU shell_initialize and shell_dispose. */
static void called(char const *name)
{
	static char const *const calls[] =
	{
		"rasterizer_preinitialize", "cseries_initialize",
		"errors_initialize", "real_math_initialize", "async_initialize", "global_preferences_initialize",
		"font_initialize", "tag_files_open", "animation_cache_new", "game_state_initialize",
		"rasterizer_initialize", "rasterizer_is_initialized", "input_initialize", "sound_initialize",
		"main_loop", "game_state_dispose", "sound_dispose", "input_dispose", "rasterizer_dispose",
		"animation_cache_delete", "real_math_dispose", "tag_files_close", "errors_dispose",
		"font_dispose", "async_dispose", "cseries_dispose"
	};
	CHECK(next_call < NUMBEROF(calls) && !strcmp(name, calls[next_call]));
	next_call++;
	if (next_call == fault)
		throw 1;
}

#define OBSERVE(name) void name(void) { called(#name); }
OBSERVE(async_initialize)
OBSERVE(global_preferences_initialize)
OBSERVE(font_initialize)
OBSERVE(tag_files_open)
OBSERVE(animation_cache_new)
OBSERVE(game_state_initialize)
OBSERVE(rasterizer_initialize)
OBSERVE(game_state_dispose)
OBSERVE(sound_dispose)
OBSERVE(input_dispose)
OBSERVE(rasterizer_dispose)
OBSERVE(animation_cache_delete)
OBSERVE(tag_files_close)
OBSERVE(errors_dispose)
OBSERVE(font_dispose)
OBSERVE(async_dispose)
#undef OBSERVE

/* TU calls these at the end of real_math_initialize and from real_math_dispose. */
void periodic_functions_initialize(void)
{
	unsigned short control;
	__asm__ volatile("fnstcw %0" : "=m"(control));
#ifdef DEBUG
	CHECK((control & 0x1F3F) == 0x0232);
#else
	CHECK((control & 0x1F3F) == 0x023F);
#endif
	called("real_math_initialize");
}

void periodic_functions_dispose(void)
{
	called("real_math_dispose");
}
