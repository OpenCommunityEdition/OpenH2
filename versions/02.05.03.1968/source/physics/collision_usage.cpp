/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\collision_usage.cpp"

enum
{
	MAXIMUM_COLLISION_PERIOD_STACK_DEPTH = 8,
	MAXIMUM_COLLISION_USERS_TO_RENDER = 6
};

/* ---------- types */

struct collision_log
{
	long calls;
	__int64 elapsed_time;
};

struct collision_function
{
	collision_log total_all_users;
	collision_log usage_by_user[NUMBER_OF_COLLISION_USER_TYPES];
};

struct collision_period
{
	bool reset_upon_next_use;
	bool valid;
	long period_count;
	collision_function function[NUMBER_OF_COLLISION_FUNCTION_TYPES];
};

struct collision_overall_usage
{
	short user_type;
	word pad;
	collision_log total_all_periods;
	collision_log usage_by_period[NUMBER_OF_COLLISION_TIME_PERIODS];
};

/* ---------- prototypes */

static short collision_log_get_current_period(void);
static void collision_log_store_period(short collision_period);
static int __cdecl collision_log_compare_users(void const *p1, void const *p2);
static void collision_log_format_usage(collision_log const *usage, char *buffer);
static short collision_log_get_current_user(short collision_function);

/* ---------- globals */

char const *global_collision_function_names[NUMBER_OF_COLLISION_FUNCTION_TYPES + 1] =
{
	"vector-structure",
	"vector-objects",
	"features-in-sphere",
	"model-vector",
	"object-bsp-vector",
	"structure-bsp-vector",
	"object-bsp-sphere",
	"structure-bsp-sphere",
	NULL
};

/* an original bug: _collision_user_effects has no name, the log shows it as "debug", and _collision_user_debugging as the NULL behind it */
char const *global_collision_user_names[NUMBER_OF_COLLISION_USER_TYPES + 1] =
{
	"????",
	"ai-look",
	"ai-los",
	"ai-comm",
	"ai-fire",
	"ai-melee",
	"aim",
	"biped",
	"melee",
	"decal",
	"areadmg",
	"item",
	"obsrv",
	"pt-phys",
	"proj",
	"light",
	"sound",
	"veh",
	"limp",
	"object",
	"ui",
	"debug",
	NULL
};

bool global_collision_log_enable = true;

bool collision_log_render_enable = false;
bool collision_log_detailed = false;
bool collision_log_extended = false;
bool collision_log_totals_only = false;
bool collision_log_time = false;

short global_current_collision_user_depth = 0;
short global_current_collision_users[MAXIMUM_COLLISION_USER_STACK_DEPTH];

short global_collision_period_depth = 0;
short global_collision_periods[MAXIMUM_COLLISION_PERIOD_STACK_DEPTH];

collision_period collision_usage_buffer[NUMBER_OF_COLLISION_TIME_PERIODS];
collision_period collision_usage_current;

/* ---------- code */

void collision_log_initialize(void)
{
	csmemset(collision_usage_buffer, 0, sizeof(collision_usage_buffer));

	collision_log_begin_user(THIS_FILE, 154, _collision_user_unknown);
}

void collision_log_dispose(void)
{
}

void collision_log_enable(bool enable)
{
	global_collision_log_enable = enable;
}

void collision_log_begin_period(short time_period)
{
	short current_period = collision_log_get_current_period();

	if (current_period != time_period)
	{
		collision_log_store_period(current_period);

		match_assert(THIS_FILE, 183, (time_period >= 0) && (time_period < NUMBER_OF_COLLISION_TIME_PERIODS));
		match_assert(THIS_FILE, 184, global_collision_period_depth < MAXIMUM_COLLISION_PERIOD_STACK_DEPTH);

		global_collision_periods[global_collision_period_depth++] = time_period;
	}
}

void collision_log_end_period(void)
{
	short current_period = collision_log_get_current_period();

	match_assert(THIS_FILE, 197, (current_period >= 0) && (current_period < NUMBER_OF_COLLISION_TIME_PERIODS));

	collision_log_store_period(current_period);

	match_assert(THIS_FILE, 200, global_collision_period_depth>0);

	global_collision_period_depth--;
}

static short collision_log_get_current_period(void)
{
	short collision_period = NONE;

	if (global_collision_period_depth > 0)
	{
		collision_period = global_collision_periods[global_collision_period_depth - 1];
	}

	return collision_period;
}

static void collision_log_store_period(short collision_period)
{
	if (collision_period != NONE)
	{
		match_assert(THIS_FILE, 225, (collision_period >= 0) && (collision_period < NUMBER_OF_COLLISION_TIME_PERIODS));

		/* an original bug: the ! before valid is missing, so only the first store of a period is added up, later ones replace it */
		if (collision_usage_buffer[collision_period].valid || collision_usage_buffer[collision_period].reset_upon_next_use)
		{
			collision_usage_buffer[collision_period] = collision_usage_current;
		}
		else
		{
			short function_index;

			for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
			{
				collision_function const *current_function = &collision_usage_current.function[function_index];
				collision_function *total_function = &collision_usage_buffer[collision_period].function[function_index];
				long user_index;

				total_function->total_all_users.calls += current_function->total_all_users.calls;
				total_function->total_all_users.elapsed_time += current_function->total_all_users.elapsed_time;

				for (user_index = 0; user_index < NUMBER_OF_COLLISION_USER_TYPES; user_index++)
				{
					total_function->usage_by_user[user_index].calls += current_function->usage_by_user[user_index].calls;
					total_function->usage_by_user[user_index].elapsed_time += current_function->usage_by_user[user_index].elapsed_time;
				}
			}
		}

		collision_usage_buffer[collision_period].valid = true;
		collision_usage_buffer[collision_period].reset_upon_next_use = false;
	}

	csmemset(&collision_usage_current, 0, sizeof(collision_usage_current));
}

void collision_log_render(void)
{
	if (collision_log_render_enable)
	{
		char linebuf[2048];
		short function_index;
		rectangle2d screen_bounds;
		short debug_string_position;

		rasterizer_get_screen_bounds(&screen_bounds);
		debug_string_position = screen_bounds.y1 - 30;

		for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
		{
			bool recorded = false;
			short time_period_index;

			if (function_index >= _collision_function_model_vector && !collision_log_extended)
			{
				continue;
			}

			for (time_period_index = 0; time_period_index < NUMBER_OF_COLLISION_TIME_PERIODS; time_period_index++)
			{
				if (collision_usage_buffer[time_period_index].valid &&
					collision_usage_buffer[time_period_index].function[function_index].total_all_users.calls > 0)
				{
					recorded = true;
				}
			}

			if (recorded)
			{
				collision_overall_usage total_usage;
				collision_overall_usage overall_usage[NUMBER_OF_COLLISION_USER_TYPES];

				csmemset(&total_usage, 0, sizeof(total_usage));
				csmemset(overall_usage, 0, sizeof(overall_usage));

				for (short user_type_index = 0; user_type_index < NUMBER_OF_COLLISION_USER_TYPES; user_type_index++)
				{
					overall_usage[user_type_index].user_type = user_type_index;

					if (user_type_index == _collision_user_debugging && !collision_log_extended)
					{
						continue;
					}

					for (time_period_index = 0; time_period_index < NUMBER_OF_COLLISION_TIME_PERIODS; time_period_index++)
					{
						if (collision_usage_buffer[time_period_index].valid)
						{
							overall_usage[user_type_index].usage_by_period[time_period_index] = collision_usage_buffer[time_period_index].function[function_index].usage_by_user[user_type_index];
							total_usage.usage_by_period[time_period_index].calls += collision_usage_buffer[time_period_index].function[function_index].usage_by_user[user_type_index].calls;
							total_usage.usage_by_period[time_period_index].elapsed_time += collision_usage_buffer[time_period_index].function[function_index].usage_by_user[user_type_index].elapsed_time;
						}

						overall_usage[user_type_index].total_all_periods.calls += overall_usage[user_type_index].usage_by_period[time_period_index].calls;
						overall_usage[user_type_index].total_all_periods.elapsed_time += overall_usage[user_type_index].usage_by_period[time_period_index].elapsed_time;
						total_usage.total_all_periods.calls += overall_usage[user_type_index].usage_by_period[time_period_index].calls;
						total_usage.total_all_periods.elapsed_time += overall_usage[user_type_index].usage_by_period[time_period_index].elapsed_time;
					}
				}

				qsort(overall_usage, NUMBEROF(overall_usage), sizeof(collision_overall_usage), collision_log_compare_users);

				sprintf(linebuf, "%s:", global_collision_function_names[function_index]);

				if (collision_log_totals_only)
				{
					char tempstring[512];

					strcpy(tempstring, " ");

					if (collision_log_detailed)
					{
						for (time_period_index = 0; time_period_index < NUMBER_OF_COLLISION_TIME_PERIODS; time_period_index++)
						{
							char tempbuf[256];
							short length = strlen(tempstring);

							collision_log_format_usage(&total_usage.usage_by_period[time_period_index], tempbuf);
							_snprintf(tempstring + length, sizeof(tempstring) - length, "%c%s", time_period_index == 0 ? ' ' : '/', tempbuf);
						}
					}
					else
					{
						char tempbuf[256];
						short length = strlen(tempstring);

						collision_log_format_usage(&total_usage.total_all_periods, tempbuf);
						_snprintf(tempstring + length, sizeof(tempstring) - length, " %s", tempbuf);
					}

					strcat(linebuf, tempstring);
				}
				else
				{
					short index;

					for (index = 0; index < MAXIMUM_COLLISION_USERS_TO_RENDER; index++)
					{
						short user_index = overall_usage[index].user_type;

						match_assert(THIS_FILE, 402, (user_index >= 0) && (user_index < NUMBER_OF_COLLISION_USER_TYPES));

						if (overall_usage[index].total_all_periods.calls > 0)
						{
							char tempstring[512];

							_snprintf(tempstring, sizeof(tempstring), " %s", global_collision_user_names[user_index]);

							if (collision_log_detailed)
							{
								for (time_period_index = 0; time_period_index < NUMBER_OF_COLLISION_TIME_PERIODS; time_period_index++)
								{
									char tempbuf[256];
									short length = strlen(tempstring);

									collision_log_format_usage(&overall_usage[index].usage_by_period[time_period_index], tempbuf);
									_snprintf(tempstring + length, sizeof(tempstring) - length, "%c%s", time_period_index == 0 ? ' ' : '/', tempbuf);
								}
							}
							else
							{
								char tempbuf[256];
								short length = strlen(tempstring);

								collision_log_format_usage(&overall_usage[index].total_all_periods, tempbuf);
								_snprintf(tempstring + length, sizeof(tempstring) - length, " %s", tempbuf);
							}

							strcat(linebuf, tempstring);
						}
					}
				}

				{
					rectangle2d bounds;
					point2d cursor;

					bounds.x0 = screen_bounds.x0;
					bounds.y0 = debug_string_position;
					bounds.x1 = SHORT_MAX;
					bounds.y1 = SHORT_MAX;

					interface_set_bitmap_text_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, 5, 0);
					draw_string_set_color(global_real_argb_white);
					draw_string_set_tab_stops(NULL, 0);
					rasterizer_draw_string(&bounds, NULL, &cursor, 0, linebuf);

					debug_string_position -= cursor.y - bounds.y0;
				}
			}
		}
	}

	{
		short time_period_index;

		for (time_period_index = 0; time_period_index < NUMBER_OF_COLLISION_TIME_PERIODS; time_period_index++)
		{
			collision_usage_buffer[time_period_index].reset_upon_next_use = true;
		}
	}
}

static int __cdecl collision_log_compare_users(void const *p1, void const *p2)
{
	collision_overall_usage const *c1 = (collision_overall_usage const *)p1;
	collision_overall_usage const *c2 = (collision_overall_usage const *)p2;

	if (c1->total_all_periods.calls > c2->total_all_periods.calls)
	{
		return -1;
	}
	else if (c1->total_all_periods.calls < c2->total_all_periods.calls)
	{
		return 1;
	}

	return 0;
}

static void collision_log_format_usage(collision_log const *usage, char *buffer)
{
	if (collision_log_time)
	{
		__int64 frequency;
		real milliseconds;

		QueryPerformanceFrequency((LARGE_INTEGER *)&frequency);
		milliseconds = usage->elapsed_time * 1000.0f / frequency;

		sprintf(buffer, "%d/%.2f", usage->calls, milliseconds);
	}
	else
	{
		sprintf(buffer, "%d", usage->calls);
	}
}

void collision_log_start_time(__int64 *start_time)
{
	QueryPerformanceCounter((LARGE_INTEGER *)start_time);
}

void collision_log_end_time(short collision_function, __int64 start_time)
{
	__int64 end_time;
	short user;

	QueryPerformanceCounter((LARGE_INTEGER *)&end_time);

	user = collision_log_get_current_user(collision_function);
	if (user != NONE)
	{
		__int64 elapsed_time = end_time - start_time;

		collision_usage_current.function[collision_function].total_all_users.elapsed_time += elapsed_time;
		collision_usage_current.function[collision_function].usage_by_user[user].elapsed_time += elapsed_time;
	}
}

static short collision_log_get_current_user(short collision_function)
{
	short user;
	short period;

	match_assert(THIS_FILE, 474, global_current_collision_user_depth > 0);

	user = global_current_collision_users[global_current_collision_user_depth - 1];

	match_assert(THIS_FILE, 477, (user >= 0) && (user < NUMBER_OF_COLLISION_USER_TYPES));
	match_assert(THIS_FILE, 478, (collision_function >= 0) && (collision_function < NUMBER_OF_COLLISION_FUNCTION_TYPES));

	period = collision_log_get_current_period();

	if (!game_in_progress() || game_in_editor() || !global_collision_log_enable)
	{
		user = NONE;
	}
	else if (period == NONE)
	{
		user = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 497, (period >= 0) && (period < NUMBER_OF_COLLISION_TIME_PERIODS));
	}

	return user;
}

void collision_log_usage(short collision_function)
{
	short user = collision_log_get_current_user(collision_function);

	if (user != NONE)
	{
		collision_usage_current.function[collision_function].total_all_users.calls += 1;
		collision_usage_current.function[collision_function].usage_by_user[user].calls += 1;
	}
}

void collision_log_display(char *buffer)
{
	if (collision_usage_buffer[_collision_period_game_tick].valid)
	{
		sprintf(buffer + strlen(buffer), "sphere % 3df % 3db, str-vec % 3d/% 3d, obj-vec % 3d/% 3d|n",
			collision_usage_buffer[_collision_period_game_tick].function[_collision_function_features_in_sphere].total_all_users.calls,
			collision_usage_buffer[_collision_period_game_tick].function[_collision_function_structure_bsp_sphere].total_all_users.calls +
				collision_usage_buffer[_collision_period_game_tick].function[_collision_function_object_bsp_sphere].total_all_users.calls,
			collision_usage_buffer[_collision_period_game_tick].function[_collision_function_vector_structure].total_all_users.calls,
			collision_usage_buffer[_collision_period_game_tick].function[_collision_function_structure_bsp_vector].total_all_users.calls,
			collision_usage_buffer[_collision_period_game_tick].function[_collision_function_vector_objects].total_all_users.calls,
			collision_usage_buffer[_collision_period_game_tick].function[_collision_function_object_bsp_vector].total_all_users.calls);
	}
}
