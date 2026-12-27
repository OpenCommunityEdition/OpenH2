/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "tag_files/tag_files.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include <stdio.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\main_time.cpp"

enum
{
	k_main_time_vblank_rate = 60,
	k_main_time_vblanks_per_tick = k_main_time_vblank_rate / TICKS_PER_SECOND,
	k_main_time_maximum_vblank_interval = 5,
	k_main_time_failures_before_faildown = 4,
	k_main_time_vblanks_before_restore = 15,
	k_main_time_frame_delta_history_count = 15,
	k_main_time_gpu_crash_timeout_milliseconds = 5000,
	k_main_time_vblank_timeout_milliseconds = 1000,
	k_main_time_profile_string_length = 512
};

/* ---------- macros */

#define main_time_profile_string_append main_time_globals.profile_string + strlen(main_time_globals.profile_string), \
	k_main_time_profile_string_length - strlen(main_time_globals.profile_string)

/* ---------- types */

/* Vblank intervals are the number of vertical blanks that a frame stays on the screen. */
struct s_main_time_globals
{
	bool temporary_throttle_control;
	bool temporary_throttle;
	unsigned long last_milliseconds;
	__int64 last_vblank_index;
	__int64 last_initial_vblank_index;
	__int64 last_achieved_vblank_index;
	__int64 last_present_vblank_index;
#ifdef _XBOX
	short vblank_interval;
	short minimum_vblank_interval;
	bool frame_rate_locked;
	short vblank_interval_failure_counts[k_main_time_maximum_vblank_interval + 1];
	__int64 vblank_interval_failure_indices[k_main_time_maximum_vblank_interval + 1];
	short next_frame_delta_index;
	short frame_deltas[k_main_time_frame_delta_history_count];
	char profile_string[k_main_time_profile_string_length];
#endif
};

/* ---------- prototypes */

#ifdef _XBOX
static void __cdecl main_time_vertical_blank_interrupt_handler(void const *vblank_data);
static void __cdecl main_time_rasterizer_wait_handler(unsigned long fence);
#endif

/* ---------- globals */

real last_framerate_time;

static s_main_time_globals main_time_globals;

bool debug_frame_rate = false;
bool display_framerate = false;
bool display_frame_deltas = false;
bool debug_force_frame_rate_update = false;
bool debug_disable_frame_rate_throttle = false;
bool debug_frame_rate_based_on_system_time = false;
bool debug_frame_rate_stabilization = false;

/* ---------- code */

void main_time_initialize(void)
{
	main_time_globals.last_vblank_index = 0;
#ifdef _XBOX
	rasterizer_set_vblank_callback(main_time_vertical_blank_interrupt_handler);
	rasterizer_set_wait_callback(main_time_rasterizer_wait_handler);
	main_time_globals.next_frame_delta_index = 0;
	csmemset(main_time_globals.frame_deltas, 0, sizeof(main_time_globals.frame_deltas));
#endif
}

void main_time_reset(void)
{
#ifdef _XBOX
	main_time_globals.last_vblank_index = rasterizer_globals.vblank_index;
#endif
}

real main_time_update(void)
{
	unsigned long current_milliseconds = system_milliseconds();
#ifdef _XBOX
	__int64 current_vblank_index = MAX(main_time_globals.last_vblank_index, main_time_globals.last_present_vblank_index);
	real game_speed = 1.0f;
	__int64 target_vblank_index = current_vblank_index;
	bool frame_rate_based_on_vblank = true;
	real seconds_elapsed;

	if (debug_frame_rate_based_on_system_time)
	{
		frame_rate_based_on_vblank = false;
	}

	if (frame_rate_based_on_vblank)
	{
		strcpy(main_time_globals.profile_string, "");

		if (rasterizer_globals.device_parameters.vblank_interval > 0 && main_time_is_throttled())
		{
			bool stabilize_frame_rate = false;

			stabilize_frame_rate = debug_frame_rate_stabilization;
			main_time_globals.minimum_vblank_interval = rasterizer_globals.device_parameters.vblank_interval;

			if (stabilize_frame_rate)
			{
				short game_time_elapsed = game_time_get_elapsed();
				short desired_vblank_interval;
				short vblank_interval;

				_snprintf(
					main_time_profile_string_append,
					"last%6I64d init%6I64d achv%6I64d pres%6I64d g%d cur%d... ",
					main_time_globals.last_vblank_index,
					main_time_globals.last_initial_vblank_index,
					main_time_globals.last_achieved_vblank_index,
					main_time_globals.last_present_vblank_index,
					game_time_elapsed,
					main_time_globals.vblank_interval);

				desired_vblank_interval = k_main_time_maximum_vblank_interval;
				for (vblank_interval = k_main_time_maximum_vblank_interval; vblank_interval > 0; vblank_interval--)
				{
					bool ignore = false;
					short failure_count = MIN(99, main_time_globals.vblank_interval_failure_counts[vblank_interval]);
					short elapsed_vblanks = MIN(99, (short)current_vblank_index - main_time_globals.vblank_interval_failure_indices[vblank_interval]);
					short tick_divisor = k_main_time_vblanks_per_tick;
					short minimum_ticks = main_time_globals.vblank_interval / tick_divisor;
					short maximum_ticks = (main_time_globals.vblank_interval + tick_divisor - 1) / tick_divisor;
					short expected_ticks = (vblank_interval + tick_divisor - 1) / tick_divisor;

					if (maximum_ticks > expected_ticks &&
						minimum_ticks <= expected_ticks &&
						game_time_elapsed > expected_ticks)
					{
						ignore = true;
					}

					if (main_time_globals.last_achieved_vblank_index > main_time_globals.last_initial_vblank_index + vblank_interval)
					{
						if (ignore)
						{
						}
						else
						{
							main_time_globals.vblank_interval_failure_counts[vblank_interval] = main_time_globals.vblank_interval_failure_counts[vblank_interval] + 1;
							main_time_globals.vblank_interval_failure_indices[vblank_interval] = current_vblank_index;
						}

						_snprintf(main_time_profile_string_append, "(%s%2d) ", ignore ? "ignor" : "fail ", failure_count);
					}
					else if (current_vblank_index >= main_time_globals.vblank_interval_failure_indices[vblank_interval] + k_main_time_vblanks_before_restore)
					{
						main_time_globals.vblank_interval_failure_counts[vblank_interval] = 0;

						_snprintf(main_time_profile_string_append, "(ok   %2d) ", elapsed_vblanks);
					}
					else
					{
						_snprintf(
							main_time_profile_string_append,
							"(%s%2d/%2d) ",
							main_time_globals.vblank_interval_failure_counts[vblank_interval] >= k_main_time_failures_before_faildown ? "dn" : "wt",
							failure_count,
							elapsed_vblanks);
					}

					if (vblank_interval >= main_time_globals.minimum_vblank_interval &&
						main_time_globals.vblank_interval_failure_counts[vblank_interval] < k_main_time_failures_before_faildown)
					{
						desired_vblank_interval = vblank_interval;
					}
				}

				{
					short frame_rate = desired_vblank_interval == 0 ? 999 : k_main_time_vblank_rate / desired_vblank_interval;

					if (desired_vblank_interval > main_time_globals.vblank_interval)
					{
						_snprintf(main_time_profile_string_append, " FAILDOWN %d", frame_rate);
					}
					else if (desired_vblank_interval < main_time_globals.vblank_interval)
					{
						_snprintf(main_time_profile_string_append, " RESTORE  %d", frame_rate);
					}
					else
					{
						_snprintf(main_time_profile_string_append, " MAINTAIN %d", frame_rate);
					}

					_snprintf(main_time_profile_string_append, " des %d targ%6I64d", desired_vblank_interval, current_vblank_index + desired_vblank_interval);
				}

				main_time_globals.vblank_interval = desired_vblank_interval;
			}
			else
			{
				main_time_globals.vblank_interval = main_time_globals.minimum_vblank_interval;
			}

			target_vblank_index = current_vblank_index + main_time_globals.vblank_interval;
		}
	}
	else
	{
		long frame_delta_ms = 33.0f / game_speed;
		long milliseconds_elapsed = current_milliseconds - main_time_globals.last_milliseconds;

		milliseconds_elapsed *= game_speed;
		main_time_globals.frame_rate_locked = false;

		if (frame_delta_ms > milliseconds_elapsed && main_time_is_throttled())
		{
			Sleep(frame_delta_ms - milliseconds_elapsed);
		}
	}

	current_milliseconds = system_milliseconds();
	current_vblank_index = MAX(rasterizer_globals.vblank_index, target_vblank_index);

	if (frame_rate_based_on_vblank)
	{
		seconds_elapsed = (real)(current_vblank_index - main_time_globals.last_vblank_index) / (real)k_main_time_vblank_rate;
	}
	else
	{
		seconds_elapsed = (current_milliseconds - main_time_globals.last_milliseconds) / 1000.0f;
	}

#else
	real game_speed = 1.0f;
	__int64 current_vblank_index;
	real seconds_elapsed;

	do
	{
		shell_idle();
		current_milliseconds = system_milliseconds();
		seconds_elapsed = (current_milliseconds - main_time_globals.last_milliseconds) * 0.001f;
	} while (seconds_elapsed < 1.0f / TICKS_PER_SECOND && main_time_is_throttled());

	current_vblank_index = rasterizer_globals.vblank_index;
#endif

	seconds_elapsed *= game_speed;

	if (movie_recording())
	{
		seconds_elapsed = movie_recording_timestep();
	}
	else
	{
		seconds_elapsed = PIN(seconds_elapsed, 0.0f, 1.0f);

		if (!game_is_networked() && !cinematic_in_progress())
		{
			if (debug_force_frame_rate_update)
			{
				seconds_elapsed = MIN(seconds_elapsed, 1.0f / TICKS_PER_SECOND);
			}
			else
			{
				seconds_elapsed = MIN(seconds_elapsed, 2.0f / TICKS_PER_SECOND);
			}
		}
	}

	last_framerate_time = seconds_elapsed;
	main_time_globals.last_milliseconds = current_milliseconds;
	main_time_globals.last_vblank_index = current_vblank_index;
	main_time_globals.last_initial_vblank_index = rasterizer_globals.vblank_index;

	return seconds_elapsed;
}

#ifdef _XBOX
static void __cdecl main_time_vertical_blank_interrupt_handler(void const *vblank_data)
{
	long frame_delta = rasterizer_vblank_callback(vblank_data);

	if (frame_delta > 0)
	{
		main_time_globals.frame_deltas[main_time_globals.next_frame_delta_index] = frame_delta;
		main_time_globals.next_frame_delta_index = (main_time_globals.next_frame_delta_index + 1) % k_main_time_frame_delta_history_count;
	}
}

static void __cdecl main_time_rasterizer_wait_handler(unsigned long fence)
{
	static profile_section profile_section_rasterizer_wait = { "rasterizer_wait", NONE, true };

	unsigned long start_milliseconds = system_milliseconds();

	profile_enter(profile_section_rasterizer_wait);
	rasterizer_profile_wait_begin(fence);

	while (!rasterizer_wait_complete())
	{
		if (system_milliseconds() - start_milliseconds > k_main_time_gpu_crash_timeout_milliseconds)
		{
			match_vassert(THIS_FILE, 413, false, "### FATAL ERROR d3d is blocking indefinitely!");
			return;
		}
	}

	rasterizer_profile_wait_end();
	profile_exit(profile_section_rasterizer_wait);
}
#endif

void main_time_throttle(void)
{
#ifdef _XBOX
	__int64 initial_vblank_index = rasterizer_globals.vblank_index;
	bool throttled = false;
	bool frame_rate_based_on_vblank = true;

	profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_throttle);

	if (debug_frame_rate_based_on_system_time)
	{
		frame_rate_based_on_vblank = false;
	}

	main_time_globals.last_achieved_vblank_index = rasterizer_globals.vblank_index + 1;

	if (frame_rate_based_on_vblank)
	{
		__int64 vblank_to_begin_present = main_time_globals.last_vblank_index - 1;

		if (rasterizer_globals.vblank_index < vblank_to_begin_present)
		{
			unsigned long start_milliseconds = system_milliseconds();

			throttled = true;
			while (rasterizer_globals.vblank_index < vblank_to_begin_present)
			{
				if (system_milliseconds() > start_milliseconds + k_main_time_vblank_timeout_milliseconds)
				{
					console_warning("stuck waiting for VBLANK callback! disabling rasterizer framerate control");
					debug_frame_rate_based_on_system_time = true;
					break;
				}
			}
		}
	}

	main_time_globals.last_present_vblank_index = rasterizer_globals.vblank_index + 1;

	{
		short lapsed_vblanks = PIN(main_time_globals.last_present_vblank_index - main_time_globals.last_vblank_index, 0, SHORT_MAX);

		_snprintf(
			main_time_profile_string_append,
			"%6I64d(targ%6I64d %s%2d)",
			initial_vblank_index,
			main_time_globals.last_vblank_index,
			throttled ? "THROTTLE" : (lapsed_vblanks == 0 ? "SYNCED  " : "LAPSED  "),
			throttled ? rasterizer_globals.vblank_index - initial_vblank_index : lapsed_vblanks);

		main_time_globals.frame_rate_locked = main_time_globals.vblank_interval > 0 && lapsed_vblanks == 0;
	}

	profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_throttle);
#else
	profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_throttle);
#endif
}

bool main_time_is_throttled(void)
{
	bool throttle = true;

	if (rasterizer_globals.device_parameters.vblank_interval == 0)
	{
		throttle = false;
	}

	if (debug_disable_frame_rate_throttle)
	{
		throttle = false;
	}

	if (main_time_globals.temporary_throttle_control)
	{
		throttle = main_time_globals.temporary_throttle;
	}

	return throttle;
}

void main_time_set_temporary_throttle(bool throttle)
{
	main_time_globals.temporary_throttle_control = true;
	main_time_globals.temporary_throttle = throttle;
}

void main_time_remove_temporary_throttle(void)
{
	main_time_globals.temporary_throttle_control = false;
}

void main_time_frame_rate_display(void)
{
	if (display_framerate)
	{
		char str[64];
		rectangle2d bounds;
		long frame_rate = real_to_long_round(1.0f / MAX(last_framerate_time, 0.01f));
		real frame_rate_average = (real)frame_rate;
#ifdef _XBOX

		if (main_time_globals.frame_rate_locked)
		{
			frame_rate = k_main_time_vblank_rate / main_time_globals.vblank_interval;
		}

		{
			real average_frame_delta = 0.0f;
			real count = 0.0f;
			short index = (main_time_globals.next_frame_delta_index + k_main_time_frame_delta_history_count - 1) % k_main_time_frame_delta_history_count;

			while (index != main_time_globals.next_frame_delta_index)
			{
				average_frame_delta += main_time_globals.frame_deltas[index];
				count += 1.0f;
				index = (index + k_main_time_frame_delta_history_count - 1) % k_main_time_frame_delta_history_count;
			}

			average_frame_delta /= count;
			frame_rate_average = average_frame_delta > 0.0f ? k_main_time_vblank_rate / average_frame_delta : 0.0f;
		}
#endif

		_snprintf(str, NUMBEROF(str), "[%2.1f] %d", frame_rate_average, frame_rate);
		str[NUMBEROF(str) - 1] = '\0';

		rasterizer_get_screen_bounds(&bounds);
		bounds.x0 = bounds.x1 - 150;
		bounds.y0 = bounds.y1 - 50;

		draw_string_set_format(_text_style_plain, _text_justification_left, 0);
		draw_string_set_color(frame_rate >= TICKS_PER_SECOND ? global_real_argb_green : global_real_argb_red);
		draw_string_set_font(_large_body_text_font);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, str);
	}

#ifdef _XBOX
	if (display_frame_deltas)
	{
		rectangle2d bounds;
		short index;

		rasterizer_get_frame_bounds(&bounds);
		bounds.x0 = bounds.x1 - 50;
		bounds.y0 = bounds.y1 - 50;

		index = (main_time_globals.next_frame_delta_index + k_main_time_frame_delta_history_count - 1) % k_main_time_frame_delta_history_count;
		while (index != main_time_globals.next_frame_delta_index)
		{
			char str[4];

			bounds.y0 -= 20;
			bounds.y1 -= 20;

			_snprintf(str, NUMBEROF(str) - 1, "%d", main_time_globals.frame_deltas[index]);
			str[NUMBEROF(str) - 1] = '\0';
			draw_string_set_format(_text_style_plain, _text_justification_right, 0);
			draw_string_set_font(_large_body_text_font);
			draw_string_set_color(main_time_globals.frame_deltas[index] <= 2 ? global_real_argb_green : global_real_argb_red);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, str);

			index = (index + k_main_time_frame_delta_history_count - 1) % k_main_time_frame_delta_history_count;
		}
	}
#endif
}

void main_time_frame_rate_debug(void)
{
#ifdef _XBOX
	enum
	{
		NUMBER_OF_FRAME_SAMPLES = 8,
		RUNS_BEFORE_RESET = 60
	};

	static bool need_to_initialize = false;
	static real last_spf[NUMBER_OF_FRAME_SAMPLES] = { 0.0f };
	static unsigned short bad_frame_flags = 0;
	static char current_spf_index = 0;
	static bool wait_for_good_framerate = false;
	static char good_framerate_count = 0;

	if (need_to_initialize && !debug_frame_rate)
	{
		need_to_initialize = false;
		csmemset(last_spf, 0, sizeof(last_spf));
		bad_frame_flags = 0;
		current_spf_index = 0;
		wait_for_good_framerate = false;
		good_framerate_count = 0;
		need_to_initialize = false;
	}

	if (debug_frame_rate)
	{
		last_spf[current_spf_index] = last_framerate_time;
		SET_FLAG(bad_frame_flags, current_spf_index, last_spf[current_spf_index] > 1.08 / TICKS_PER_SECOND);
		current_spf_index++;
		current_spf_index %= NUMBER_OF_FRAME_SAMPLES;
		need_to_initialize = true;

		if (wait_for_good_framerate)
		{
			if (current_spf_index == 0)
			{
				if (bad_frame_flags == 0)
				{
					good_framerate_count++;
					if (good_framerate_count >= RUNS_BEFORE_RESET)
					{
						good_framerate_count = 0;
						wait_for_good_framerate = false;
					}
				}
				else
				{
					good_framerate_count = 0;
				}
			}
		}
		else if (bad_frame_flags == MASK(NUMBER_OF_FRAME_SAMPLES))
		{
			char const *map_name = tag_name_strip_path(tag_get_name(global_scenario_index));
			char core_name[256];
			SYSTEMTIME time;

			GetSystemTime(&time);
			sprintf(core_name, "%s_slow_%d_%d_%d_%d_%d_%d", map_name, time.wMonth, time.wDay, time.wYear, time.wHour, time.wMinute, time.wSecond);
			game_state_save_core(core_name);

			{
				FILE *f = NULL;
				char file_name[260];

				sprintf(file_name, "d:\\%s_init.txt", map_name);

				f = fopen(file_name, "r");
				if (f == NULL)
				{
					f = fopen(file_name, "wt");
					fprintf(f, "map_name %s\n", map_name);
				}
				else
				{
					fclose(f);
					f = fopen(file_name, "a+t");
				}

				fprintf(f, ";core_load_name_at_startup %s\n", core_name);
				fflush(f);
				fclose(f);
			}

			wait_for_good_framerate = true;
		}
	}
#endif
}
