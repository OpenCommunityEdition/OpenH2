/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/cseries_errors.h"
#include "main/main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_preinitialize.h"
#include "shell/shell.h"
#include "xbox/shell.h"

#include <SDL3/SDL_init.h>
#include <stdio.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

static bool failed;
static bool entered;

/* ---------- code */

void error(e_error_priority priority, char const *format, ...)
{
	CHECK(!physical_memory_get_remaining() && !failed);
	CHECK(priority == _error_log && !strcmp(format, "### ERROR rasterizer_preinitialize failed"));
	failed = true;
}

void main_halt_and_catch_fire(void)
{
	CHECK(false);
}

void shell_platform_run(void (*run)(void), void (*halt)(void))
{
	CHECK(halt == main_halt_and_catch_fire);
	run();
}

/* Stop at the first shell call. Prove that the game actually pushed
   this stage by allocating through the original stage-checked path. */
bool shell_initialize(void)
{
	CHECK(!entered && !SDL_WasInit(0));
	entered = true;
	CHECK(code_page_is_protected((void const *)write_protect_code));
	CHECK(!code_page_is_protected(&entered));
	CHECK(!rasterizer_globals.pal && !rasterizer_globals.vblank_rate);
	CHECK(!rasterizer_globals.widescreen && !rasterizer_globals.letterbox);
	CHECK(!rasterizer_globals.progressive && !rasterizer_globals.hdtv);

	void *base = _physical_memory_malloc(_memory_stage_game_initialize, "entry", 1, 0, __FILE__, __LINE__);
	CHECK(base);
	physical_memory_free(base);
	return false;
}

void main_loop(void)
{
	CHECK(false);
}

void shell_dispose(void)
{
	CHECK(false);
}

/* COFF also resolves references from the unused platform and screenshot paths. */
char const *shell_platform_launch_title(void)
{
	abort();
}

char *csstrnzcat(char *, char const *, unsigned int)
{
	abort();
}

bool game_is_available(void)
{
	abort();
}

bool game_is_ui_shell(void)
{
	abort();
}

float screenshot_mipmap_lod_bias(void)
{
	abort();
}

void system_exit(int code)
{
	CHECK(entered && code == EXIT_SUCCESS && !physical_memory_get_remaining());
	rasterizer_determine_display_parameters(3, 0x01);
	CHECK(rasterizer_globals.pal && rasterizer_globals.vblank_rate == 50);
	CHECK(rasterizer_globals.widescreen && !rasterizer_globals.letterbox);
	CHECK(!rasterizer_globals.progressive && !rasterizer_globals.hdtv);
	rasterizer_determine_display_parameters(3, 0x58);
	CHECK(rasterizer_globals.pal && rasterizer_globals.vblank_rate == 60);
	CHECK(!rasterizer_globals.widescreen && rasterizer_globals.letterbox);
	CHECK(rasterizer_globals.progressive && rasterizer_globals.hdtv);

	/* Non-PAL leaves the previous rate alone. Repeat after teardown. */
	bool expect_failure = failed;
	failed = false;
	CHECK(rasterizer_preinitialize() == !expect_failure);
	CHECK(failed == expect_failure && !SDL_WasInit(0));
	CHECK(!rasterizer_globals.pal && rasterizer_globals.vblank_rate == 60);
	CHECK(!rasterizer_globals.widescreen && !rasterizer_globals.letterbox);
	CHECK(!rasterizer_globals.progressive && !rasterizer_globals.hdtv);
	puts(failed ? "Verified sep27 entry after device failure" : "Verified sep27 entry and Vulkan presentation");
}
