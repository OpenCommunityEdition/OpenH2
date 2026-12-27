#include "mcc/vista.h"
#include <string.h>

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "interface/interface.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "structures/structure_bsp_definitions.h"
#include "text/draw_string.h"
#include "text/font_cache.h"
#include "text/font_group.h"

#include <stdlib.h>

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\collision_usage.cpp"

enum
{
	k_collision_period_total = NUMBER_OF_COLLISION_TIME_PERIODS,
	MAXIMUM_COLLISION_PERIOD_STACK_DEPTH = 8,
	MAXIMUM_COLLISION_USERS_TO_RENDER = 6
};

enum
{
	k_collision_function_interesting_mask =
		FLAG(_collision_function_vector) |
		FLAG(_collision_function_vector_instanced_geometry) |
		FLAG(_collision_function_vector_objects) |
		FLAG(_collision_function_vector_bounds_object) |
		FLAG(_collision_function_vector_bounds_instance) |
		FLAG(_collision_function_vector_intersect_bsp_object) |
		FLAG(_collision_function_vector_intersect_bsp_instance)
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
void collision_log_store_period(short collision_period);
int __cdecl collision_log_compare_users(void const *p1, void const *p2);
static short collision_log_get_current_user(short collision_function);

/* ---------- globals */

char const *global_collision_function_names[NUMBER_OF_COLLISION_FUNCTION_TYPES] =
{
	"vector",
	"vector-early-out",
	"vector-structure",
	"vector-media",
	"vector-instances",
	"vector-objects",
	"vector-bounds-object",
	"vector-bounds-instance",
	"vector-intersect-model",
	"vector-intersect-bsp-object",
	"vector-intersect-bsp-instance",
	"vector-intersect-bsp-structure"
};

char const *global_collision_user_names[NUMBER_OF_COLLISION_USER_TYPES] =
{
	"????",
	"ai-look",
	"ai-los",
	"ai-comm",
	"ai-fire",
	"ai-melee",
	/* an original bug: these two are swapped, _collision_user_ai_move comes first: the log shows the one as the other */
	"ai-path",
	"ai-move",
	"aim",
	"biped",
	"melee",
	"decal",
	"areadmg",
	"item",
	"obsrv",
	"particle",
	"pt-phys",
	"proj",
	"light",
	"sound",
	"veh",
	"ragdoll",
	"object",
	"ui",
	"effct",
	"debug",
	"unit",
	"creat-shad"
};

bool collision_log_render_enable = false;
bool collision_log_detailed = false;
bool collision_log_extended = false;
bool collision_log_totals_only = false;
bool collision_log_time = false;
bool global_collision_log_enable = false;
bool global_collision_log_switch_pending = false;
bool global_collision_log_switch_pending_value = false;
short global_current_collision_user_depth = 0;
short global_current_collision_users[MAXIMUM_COLLISION_USER_STACK_DEPTH];
short global_collision_period_depth = 0;

short global_collision_periods[MAXIMUM_COLLISION_PERIOD_STACK_DEPTH];
collision_period collision_usage_current;
collision_period collision_usage_this_frame_buffer[k_collision_period_total + 1];
collision_period collision_usage_last_frame_buffer[k_collision_period_total + 1];

/* ---------- code */

void collision_log_begin_frame(void)
{
	if (global_collision_log_switch_pending)
	{
		global_collision_log_enable = global_collision_log_switch_pending_value;
		global_collision_log_switch_pending = false;
	}
}

void collision_log_begin_period(short time_period)
{
	short current_period = collision_log_get_current_period();

	if (current_period != time_period)
	{
		collision_log_store_period(current_period);

		match_assert(THIS_FILE, 255, (time_period >= 0) && (time_period < NUMBER_OF_COLLISION_TIME_PERIODS));
		match_assert(THIS_FILE, 256, global_collision_period_depth < MAXIMUM_COLLISION_PERIOD_STACK_DEPTH);

		global_collision_periods[global_collision_period_depth++] = time_period;
	}
}

void collision_log_end_period(void)
{
	short current_period = collision_log_get_current_period();

	match_assert(THIS_FILE, 269, (current_period >= 0) && (current_period < NUMBER_OF_COLLISION_TIME_PERIODS));

	collision_log_store_period(current_period);

	match_assert(THIS_FILE, 272, global_collision_period_depth>0);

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

void collision_log_store_period(short collision_period)
{
	if (global_collision_log_enable)
	{
		if (collision_period != NONE)
		{
			bool first_period[2];

			match_assert(THIS_FILE, 302, (collision_period >= 0) && (collision_period < NUMBER_OF_COLLISION_TIME_PERIODS));

			for (long pass_index = 0; pass_index < (long)NUMBEROF(first_period); pass_index++)
			{
				struct collision_period *period = pass_index == 0 ? &collision_usage_this_frame_buffer[collision_period] : &collision_usage_this_frame_buffer[k_collision_period_total];

				if (collision_period == _collision_period_game_tick && pass_index == 1 && !first_period[0])
				{
					continue;
				}

				first_period[pass_index] = !period->valid || period->reset_upon_next_use;
				if (first_period[pass_index])
				{
					*period = collision_usage_current;
					period->period_count = 1;
				}
				else
				{
					short function_index;

					for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
					{
						collision_function const *current_function = &collision_usage_current.function[function_index];
						collision_function *total_function = &period->function[function_index];
						long user_index;

						total_function->total_all_users.calls += current_function->total_all_users.calls;
						total_function->total_all_users.elapsed_time += current_function->total_all_users.elapsed_time;

						for (user_index = 0; user_index < NUMBER_OF_COLLISION_USER_TYPES; user_index++)
						{
							total_function->usage_by_user[user_index].calls += current_function->usage_by_user[user_index].calls;
							total_function->usage_by_user[user_index].elapsed_time += current_function->usage_by_user[user_index].elapsed_time;
						}
					}

					period->period_count++;
				}

				period->valid = true;
				period->reset_upon_next_use = false;
			}
		}

		memset(&collision_usage_current, 0, sizeof(collision_usage_current));
	}
}

int __cdecl collision_log_compare_users(void const *p1, void const *p2)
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
	else
	{
		return 0;
	}
}

void collision_log_start_time(__int64 *start_time)
{
	*start_time = profile_get_time();
}

void collision_log_end_time(short collision_function, __int64 start_time)
{
	__int64 end_time = profile_get_time();
	short user = collision_log_get_current_user(collision_function);

	if (user != NONE)
	{
		__int64 elapsed_time = end_time - start_time;

		collision_usage_current.function[collision_function].total_all_users.elapsed_time += elapsed_time;
		collision_usage_current.function[collision_function].usage_by_user[user].elapsed_time += elapsed_time;
	}
}

static short collision_log_get_current_user(short collision_function)
{
	short period;
	short user;

	match_assert(THIS_FILE, 553, global_current_collision_user_depth > 0);

	user = global_current_collision_users[global_current_collision_user_depth - 1];

	match_assert(THIS_FILE, 556, (user >= 0) && (user < NUMBER_OF_COLLISION_USER_TYPES));
	match_assert(THIS_FILE, 557, (collision_function >= 0) && (collision_function < NUMBER_OF_COLLISION_FUNCTION_TYPES));

	period = collision_log_get_current_period();

	if (!game_in_progress() || main_time_halted() || game_in_editor() || !global_collision_log_enable)
	{
		user = NONE;
	}
	else if (period == NONE)
	{
		error(_error_silent, "collision_log_usage: %s calling %s outside a tracked time period!", global_collision_user_names[user], global_collision_function_names[collision_function]);
		user = NONE;
	}
	else
	{
		static bool warn_about_unknown_user = true;

		match_assert(THIS_FILE, 577, (period >= 0) && (period < NUMBER_OF_COLLISION_TIME_PERIODS));

		if (user == _collision_user_unknown && warn_about_unknown_user)
		{
			error(_error_silent, "collision_log_usage: %s called from an unknown source!", global_collision_function_names[collision_function]);
			warn_about_unknown_user = false;
		}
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

void collision_log_display(char *buffer, long buffer_size)
{
	if (global_collision_log_enable && collision_usage_last_frame_buffer[k_collision_period_total].valid)
	{
		collision_function const *functions = collision_usage_last_frame_buffer[k_collision_period_total].function;

		csnzappendf(buffer, buffer_size, "vec% 3d/%4.1f|nstr%4.1fms inst% 3d/%4.1fms/% 3d/% 3d obj% 3d/%4.1fms/% 3d/% 3d/% 3d|n",
			functions[_collision_function_vector].total_all_users.calls,
			profile_time_to_msec(0, functions[_collision_function_vector].total_all_users.elapsed_time),
			profile_time_to_msec(0, functions[_collision_function_vector_structure].total_all_users.elapsed_time),
			functions[_collision_function_vector_instanced_geometry].total_all_users.calls,
			profile_time_to_msec(0, functions[_collision_function_vector_instanced_geometry].total_all_users.elapsed_time),
			functions[_collision_function_vector_bounds_instance].total_all_users.calls,
			functions[_collision_function_vector_intersect_bsp_instance].total_all_users.calls,
			functions[_collision_function_vector_objects].total_all_users.calls,
			profile_time_to_msec(0, functions[_collision_function_vector_objects].total_all_users.elapsed_time),
			functions[_collision_function_vector_bounds_object].total_all_users.calls,
			functions[_collision_function_vector_intersect_model].total_all_users.calls,
			functions[_collision_function_vector_intersect_bsp_object].total_all_users.calls);
	}
}

bool collision_log_query_functions(char const ***out_names, real *out_times_msec, long *out_calls)
{
	bool result = false;

	match_assert(THIS_FILE, 700, out_names);
	match_assert(THIS_FILE, 701, out_times_msec);
	match_assert(THIS_FILE, 702, out_calls);

	if (global_collision_log_enable && collision_usage_last_frame_buffer[k_collision_period_total].valid)
	{
		long function_index;

		*out_names = global_collision_function_names;

		for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
		{
			collision_log const *log = &collision_usage_last_frame_buffer[k_collision_period_total].function[function_index].total_all_users;

			out_times_msec[function_index] = profile_time_to_msec(0, log->elapsed_time);
			out_calls[function_index] = log->calls;
		}

		result = true;
	}

	return result;
}

bool collision_log_query_users(long function_index, char const ***out_names, real *out_times_msec, long *out_calls)
{
	bool result = false;

	match_assert(THIS_FILE, 733, function_index>=0 && function_index<NUMBER_OF_COLLISION_FUNCTION_TYPES);
	match_assert(THIS_FILE, 734, out_names);
	match_assert(THIS_FILE, 735, out_times_msec);
	match_assert(THIS_FILE, 736, out_calls);

	if (global_collision_log_enable && collision_usage_last_frame_buffer[k_collision_period_total].valid)
	{
		long user_index;

		*out_names = global_collision_user_names;

		for (user_index = 0; user_index < NUMBER_OF_COLLISION_USER_TYPES; user_index++)
		{
			collision_log const *log = &collision_usage_last_frame_buffer[k_collision_period_total].function[function_index].usage_by_user[user_index];

			out_times_msec[user_index] = profile_time_to_msec(0, log->elapsed_time);
			out_calls[user_index] = log->calls;
		}

		result = true;
	}

	return result;
}

bool collision_log_is_enabled(void)
{
	return global_collision_log_enable;
}

void collision_log_enable(bool enable)
{
	global_collision_log_switch_pending = true;
	global_collision_log_switch_pending_value = enable;
}

short collision_log_function_from_bsp(collision_bsp const *bsp)
{
	short collision_function;

	if (bsp == global_collision_bsp)
	{
		collision_function = _collision_function_vector_intersect_bsp_structure;
	}
	else if (address_from_pointer(bsp) >= address_from_pointer(tag_block_get_address(&global_structure_bsp->instanced_geometry_definitions)) &&
		address_from_pointer(bsp) < address_from_pointer(tag_block_get_address(&global_structure_bsp->instanced_geometry_definitions)) + global_structure_bsp->instanced_geometry_definitions.count * sizeof(structure_instanced_geometry_definition))
	{
		collision_function = _collision_function_vector_intersect_bsp_instance;
	}
	else
	{
		collision_function = _collision_function_vector_intersect_bsp_object;
	}

	return collision_function;
}

void collision_log_initialize(void)
{
	memset(collision_usage_this_frame_buffer, 0, sizeof(collision_usage_this_frame_buffer));
	memset(collision_usage_last_frame_buffer, 0, sizeof(collision_usage_last_frame_buffer));

	match_assert(THIS_FILE, 184, global_current_collision_user_depth==0);

	global_current_collision_users[global_current_collision_user_depth++] = _collision_user_unknown;
}

void collision_log_dispose(void)
{
}
