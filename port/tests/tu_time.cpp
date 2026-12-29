/* ---------- headers */

#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "simulation/simulation_update.h"
#include "text/draw_string.h"
#include "xbox/tu_system.h"
#include "tu_memset.inc"
#undef THIS_FILE
#undef strcmp

#include <xmmintrin.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#define READ_VALUES scanf_s
#else
#define READ_VALUES scanf
#endif

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

char temporary[256];
bool g_catch_exceptions = true;
static game_options options;
static unsigned long seed;
s_rasterizer_globals rasterizer_globals;
static bool testing_frame_clock;
static unsigned long milliseconds;
static unsigned long slept;
static long wait_reads;
static long warnings;
static bool cinematic;
static long available;
static bool match_remote;

static_assert(offsetof(s_rasterizer_globals, vblank_index) == 0x28);
static_assert(offsetof(s_rasterizer_globals, vblank_rate) == 0x38);
static_assert(offsetof(s_rasterizer_globals, device_parameters) == 0x40);
#include "tu_time.inc"

static game_time_globals_definition clock_state;
static_assert(sizeof(clock_state) == 36);
static_assert(sizeof(player_action) == 0x5C);
static_assert(offsetof(simulation_update, valid_player_mask) == 8);
static_assert(offsetof(simulation_update, player_actions) == 12);
static_assert(offsetof(player_action, desired_facing_angles) == 4);
static_assert(offsetof(game_time_globals_definition, time) == 8);
static_assert(offsetof(game_time_globals_definition, leftover_ticks) == 16);

/* ---------- test services */

void *game_state_malloc(char const *, char const *, long size)
{
	CHECK(size == sizeof(clock_state));
	return &clock_state;
}

game_options const *game_options_get(void) { return &options; }
bool game_in_progress(void) { return true; }
bool game_is_networked(void) { return available >= 0; }
bool game_is_playback(void) { return false; }
bool simulation_in_progress(void) { return true; }
bool cinematic_in_progress(void) { return cinematic; }
bool movie_recording(void) { return false; }

long simulation_time_get_maximum_available(bool *match_remote_time)
{
	CHECK(available >= 0);
	*match_remote_time = match_remote;
	return available;
}

unsigned long *get_random_seed_address(void) { return &seed; }
void random_seed_debug(unsigned long *, char const *, char const *, char const *, unsigned long) {}

#ifdef DEBUG
bool is_debugger_present(void) { return false; }
#endif
void display_assert(char const *, char const *, long, bool) { CHECK(false); }
void system_exit(int) { CHECK(false); }
unsigned long system_milliseconds(void)
{
	CHECK(testing_frame_clock);
	if (wait_reads)
	{
		CHECK(wait_reads <= 3);
		if (wait_reads == 2)
			milliseconds += 1000;
		if (wait_reads == 3)
			milliseconds++;
		wait_reads++;
	}
	return milliseconds;
}

void system_sleep(unsigned long delay)
{
	CHECK(testing_frame_clock);
	slept += delay;
	milliseconds += delay;
}

bool game_is_ui_shell(void) { return false; }
bool user_interface_should_render_fancy(void) { abort(); }
real movie_recording_timestep(void) { abort(); }
long rasterizer_get_vblank_rate(void) { return rasterizer_globals.vblank_rate; }
void rasterizer_set_vblank_callback(rasterizer_vblank_proc proc) { CHECK(proc); }
void rasterizer_set_wait_callback(rasterizer_wait_proc proc) { CHECK(proc); }

/* Device callbacks are registered but no device runs in this test. */
long rasterizer_vblank_callback(void const *) { abort(); }
bool rasterizer_wait_complete(void) { abort(); }
void rasterizer_profile_wait_begin(unsigned long) { abort(); }
void rasterizer_profile_wait_end(void) { abort(); }
void error(e_error_priority, char const *, ...) { abort(); }
void main_halt_and_catch_fire(void) { abort(); }
bool profile_global_enable;
void profile_enter_private(profile_section *) { abort(); }
void profile_exit_private(profile_section *) { abort(); }
void profile_attribute_enter_private(long, long) {}
void profile_attribute_exit_private(long, long) {}
char *csstrnzcpy(char *, char const *, unsigned int) { abort(); }
char *csnzappendf(char *, unsigned int, char const *, ...) { abort(); }
char *csnzprintf(char *, unsigned int, char const *, ...) { abort(); }
real_argb_color const *global_real_argb_green;
real_argb_color const *global_real_argb_red;
void rasterizer_get_screen_bounds(rectangle2d *) { abort(); }
void rasterizer_get_frame_bounds(rectangle2d *) { abort(); }
void rasterizer_draw_string(rectangle2d const *, rectangle2d const *, point2d *, short, char const *) { abort(); }
void draw_string_set_format(e_text_style, e_text_justification, unsigned long) { abort(); }
void draw_string_set_color(real_argb_color const *) { abort(); }
void draw_string_set_font(e_font_id) { abort(); }
void system_get_date_and_time(char *, short, bool) { CHECK(false); }
char const *tag_name_strip_path(char const *) { CHECK(false); return NULL; }

/* ---------- checkpoint observers */

static long save_step;
static short written_slot;
static bool const debug_game_save = false;

void console_printf(char const *, ...) { CHECK(false); }
void console_warning(char const *, ...)
{
	CHECK(wait_reads || debug_frame_rate);
	warnings++;
}
void game_state_call_before_save_procs(long flags) { CHECK(!flags && save_step++ == 0); }
void game_state_write_to_file(short index)
{
	CHECK(save_step++ == 1);
	written_slot = index;
}
void game_state_call_after_save_procs(long flags)
{
	CHECK(!flags && save_step++ == 2);
	rasterizer_globals.vblank_index++;
}

#include "tu_checkpoints.inc"
static_assert(sizeof(game_state_header) == 0x1288);
static_assert(offsetof(s_game_state_globals, saved_game_valid) == 2);
static_assert(offsetof(s_game_state_globals, fallback_valid) == 3);
static_assert(offsetof(s_game_state_globals, current_saved_game_index) == 4);
static_assert(offsetof(s_game_state_globals, saved_game_headers) == 8);
static_assert(offsetof(s_game_state_globals, game_time_at_last_save) == 0x2518);
static_assert(offsetof(s_game_state_globals, number_of_bad_reverts) == 0x251C);
static_assert(offsetof(s_game_state_globals, header) == 0x2534);

static void check_checkpoints(short rate)
{
	game_state_header header = {};
	s_game_state_globals &state = game_state_globals;
	state.header = &header;
	options.game_tick_rate = rate;
	game_time_initialize_for_new_map();
	long tick, fill;
	while (READ_VALUES("%ld %ld", &tick, &fill) == 2)
	{
		clock_state.time = tick;
		save_step = 0;
		if (fill)
		{
			memset(&header, (int)fill, sizeof(header));
			game_state_save();
			CHECK(save_step == 3 && written_slot == state.current_saved_game_index);
			CHECK(main_time_get_absolute() == rasterizer_globals.vblank_index);
		}
		else
		{
			game_state_prepare_for_revert();
			CHECK(!save_step);
		}
		printf("%d %d %d %d %lu", state.saved_game_valid, state.current_saved_game_index,
			state.fallback_valid, state.number_of_bad_reverts, state.game_time_at_last_save);
		for (game_state_header const &saved : state.saved_game_headers)
		{
			byte const *data = (byte const *)&saved;
			for (unsigned int i = 1; i < sizeof(saved); i++)
				CHECK(data[i] == data[0]);
			printf(" %d", data[0]);
		}
		printf("\n");
	}
	CHECK(feof(stdin));
	game_time_dispose_from_old_map();
	state.header = NULL;
}

/* ---------- code */

static unsigned int bits(real value)
{
	unsigned int result;
	memcpy(&result, &value, sizeof(result));
	return result;
}

static void check_precision(void)
{
	/* Begin with independent rounding modes and a pending SSE precision flag. */
	unsigned short control = 0x077F;
	__asm__ volatile("fldcw %0" : : "m"(control));
	_mm_setcsr(0x5FA0);
	real_math_initialize();
	__asm__ volatile("fnstcw %0" : "=m"(control));
#ifdef DEBUG
	CHECK((control & 0x1F3F) == 0x0232 && _mm_getcsr() == 0x5900);
#else
	CHECK((control & 0x1F3F) == 0x023F && _mm_getcsr() == 0x5FA0);
#endif
	_mm_setcsr(0x1F80);
	real_math_reset_precision();
}

static void check_frame_clock(void)
{
	testing_frame_clock = true;
	milliseconds = 0xFFFFFFF0;
	main_time_initialize();
	available = -1;
	rasterizer_globals.device_parameters.vblank_interval = 1;
	static short const rates[] = { 60, 50, 0 };
	for (short rate : rates)
	{
		rasterizer_globals.vblank_rate = rate;
		long hz = rate ? rate : 60;
		CHECK(main_time_get_absolute_rate() == hz);
		options.game_tick_rate = (short)main_time_get_native_tick_rate();
		game_time_initialize_for_new_map();

		static long const advances[] = { 0, 1, 2, 3, 5, 720 };
		for (long advance : advances)
		{
			rasterizer_globals.vblank_index = 100;
			main_time_reset();
			rasterizer_globals.vblank_index += advance;
			real dt = main_time_update();
			long blanks = MAX(advance, 2);
			CHECK(main_time_get_absolute() == 100 + blanks);
			CHECK(dt == MIN((real)blanks / hz, 10.0f));
			if (!advance)
			{
				real seconds;
				long ticks;
				game_time_update(dt, &seconds, &ticks);
				CHECK(ticks == 1 && seconds == dt);
			}
		}
		game_time_dispose_from_old_map();
	}

	game_time_initialize_for_new_map();
	rasterizer_globals.vblank_index = 100;
	main_time_reset();
	main_time_set_temporary_throttle(false);
	CHECK(main_time_update() == 0.0f && main_time_get_absolute() == 100);
	main_time_remove_temporary_throttle();
	CHECK(main_time_update() == 2.0f / 60 && main_time_get_absolute() == 102);

	/* No blank arrives. The wait crosses the wrapping millisecond counter. */
	wait_reads = 1;
	main_time_throttle();
	CHECK(wait_reads == 4 && warnings == 1 && debug_frame_rate_based_on_system_time);
	wait_reads = 0;
	milliseconds = 0x410;
	CHECK(main_time_update() == 1.056f && !slept);
	CHECK(main_time_update() == 0.033f && slept == 33);

	debug_frame_rate = true;
	for (int frame = 0; frame < 8; frame++)
	{
		milliseconds += 50;
		CHECK(main_time_update() == 0.05f);
		main_time_frame_rate_debug();
		CHECK(warnings == (frame < 7 ? 1 : 2));
	}
	debug_frame_rate = false;
	main_time_frame_rate_debug();
	game_time_dispose_from_old_map();
	testing_frame_clock = false;
}

static void check_ticks(void)
{
	long rate;
	while (READ_VALUES("%ld", &rate) == 1)
	{
		if (rate >= 0)
		{
			game_time_dispose_from_old_map();
			rasterizer_globals.vblank_rate = (short)rate;
			options.game_tick_rate = (short)main_time_get_native_tick_rate();
			seed = 42;
			game_time_initialize_for_new_map();
			CHECK(!game_time_get() && !game_time_get_paused() && clock_state.leftover_ticks == 0.0f);
		}

		simulation_update update = {};
		update.simulation_in_progress = true;
		unsigned int delta;
		long movie, paused, remote, limit, yaw, pitch;
		CHECK(READ_VALUES("%u %ld %ld %ld %ld %ld %ld %lu %ld %ld", &delta, &movie, &paused, &available,
			&remote, &limit, &options.game_mode, &update.valid_player_mask, &yaw, &pitch) == 10);
		cinematic = movie != 0;
		match_remote = remote != 0;
		update.player_actions[0].desired_facing_angles.yaw = (real)yaw;
		update.player_actions[0].desired_facing_angles.pitch = (real)pitch;
		game_time_set_paused(paused != 0);
		real world_dt, game_dt;
		long elapsed;
		memcpy(&world_dt, &delta, sizeof(delta));
		game_time_update(world_dt, &game_dt, &elapsed);
		CHECK(elapsed >= 0 && elapsed <= 10);
		long actual = limit < 0 || elapsed < limit ? elapsed : limit;
		for (long i = 0; i < actual; i++)
		{
			game_tick_pulse_random_seed_deterministic(&update);
			game_time_advance();
			printf("%ld %lu\n", game_time_get(), seed);
		}
		if (actual < elapsed)
			game_time_discard(elapsed, actual, &game_dt);
		printf("%ld %ld %u %u %ld %lu\n", game_tick_rate(), elapsed, bits(game_dt),
			bits(clock_state.leftover_ticks), game_time_get(), seed);
	}
	CHECK(feof(stdin));
	game_time_dispose_from_old_map();
	CHECK(!clock_state.initialized);
}

int main(int argc, char **argv)
{
	check_precision();
	game_time_initialize();
	if (argc == 1)
		check_ticks();
	else if (!strcmp(argv[1], "frame"))
		check_frame_clock();
	else
	{
		short rate = (short)atoi(argv[1]);
		CHECK(rate == 25 || rate == 30);
		check_checkpoints(rate);
	}
	game_time_dispose();
	real_math_dispose();
	return 0;
}
