#ifndef __COLLISION_USAGE_H__
#define __COLLISION_USAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_collision_function_vector = 0,
	_collision_function_vector_early_out,
	_collision_function_vector_structure,
	_collision_function_vector_media,
	_collision_function_vector_instanced_geometry,
	_collision_function_vector_objects,
	_collision_function_vector_bounds_object,
	_collision_function_vector_bounds_instance,
	_collision_function_vector_intersect_model,
	_collision_function_vector_intersect_bsp_object,
	_collision_function_vector_intersect_bsp_instance,
	_collision_function_vector_intersect_bsp_structure,
	NUMBER_OF_COLLISION_FUNCTION_TYPES
};

enum
{
	_collision_period_game_tick = 0,
	_collision_period_render_frame,
	_collision_period_sound_frame,
	_collision_period_network_receive,
	_collision_period_network_send,
	_collision_period_player_input,
	_collision_period_camera,
	NUMBER_OF_COLLISION_TIME_PERIODS
};

enum
{
	_collision_user_unknown = 0,
	_collision_user_ai_look,
	_collision_user_ai_lineofsight,
	_collision_user_ai_comms,
	_collision_user_ai_lineoffire,
	_collision_user_ai_melee,
	_collision_user_ai_move,
	_collision_user_ai_path,
	_collision_user_aim_assist,
	_collision_user_bipeds,
	_collision_user_melee,
	_collision_user_decals,
	_collision_user_area_damage,
	_collision_user_items,
	_collision_user_observer,
	_collision_user_particles,
	_collision_user_point_physics,
	_collision_user_projectiles,
	_collision_user_structure_lighting,
	_collision_user_sounds,
	_collision_user_vehicles,
	_collision_user_ragdoll,
	_collision_user_objects,
	_collision_user_ui,
	_collision_user_effects,
	_collision_user_debugging,
	_collision_user_units,
	_collision_user_creature_lightmap_shadows,
	NUMBER_OF_COLLISION_USER_TYPES
};

enum
{
	MAXIMUM_COLLISION_USER_STACK_DEPTH = 32
};

/* ---------- macros */

#ifdef OPENH2_NATIVE
/* port: retain the original scope boundaries even if a query stops early. */
#define collision_log_begin_user(file, line, user) c_collision_log_user collision_user(user)
#define collision_log_end_user(file, line) collision_user.finish()
#else
#define collision_log_begin_user(file, line, user) \
	if (global_collision_log_enable) \
	{ \
		match_assert(file, line, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH); \
		global_current_collision_users[global_current_collision_user_depth++] = (user); \
	}
#define collision_log_end_user(file, line) \
	if (global_collision_log_enable) \
	{ \
		match_assert(file, line, global_current_collision_user_depth > 1); \
		global_current_collision_user_depth--; \
	}

#endif

#define collision_log_begin_function(function) \
	do \
	{ \
		if (global_collision_log_enable) \
		{ \
			collision_log_usage(function); \
		} \
	} while (0); \
	{ \
		static __int64 collision_start_time; \
		if (global_collision_log_enable) \
		{ \
			collision_log_start_time(&collision_start_time); \
		}
#define collision_log_end_function(function) \
		if (global_collision_log_enable) \
		{ \
			collision_log_end_time(function, collision_start_time); \
		} \
	}

/* ---------- forward declarations */

struct collision_bsp;

/* ---------- prototypes */

void collision_log_initialize(void);
void collision_log_dispose(void);
bool collision_log_is_enabled(void);
void collision_log_enable(bool enable);
void collision_log_begin_frame(void);
void collision_log_end_frame(void);
void collision_log_render(void);
bool collision_log_query_functions(char const ***out_names, real *out_times_msec, long *out_calls);
bool collision_log_query_users(long function_index, char const ***out_names, real *out_times_msec, long *out_calls);
void collision_log_display(char *buffer, long buffer_size);
void collision_log_begin_period(short time_period);
void collision_log_end_period(void);
void collision_log_start_time(__int64 *start_time);
void collision_log_end_time(short collision_function, __int64 start_time);
void collision_log_usage(short collision_function);
short collision_log_function_from_bsp(collision_bsp const *bsp);

/* ---------- globals */

extern bool global_collision_log_enable;
extern short global_current_collision_user_depth;
extern short global_current_collision_users[MAXIMUM_COLLISION_USER_STACK_DEPTH];
extern bool collision_log_detailed;
extern bool collision_log_extended;
extern bool collision_log_render_enable;
extern bool collision_log_time;
extern bool collision_log_totals_only;

#ifdef OPENH2_NATIVE
/* port: an untracked query must not remove the caller's entry. */
class c_collision_log_user
{
public:
	explicit c_collision_log_user(short user) : m_depth(NONE)
	{
		if (global_collision_log_enable && VALID_INDEX(user, NUMBER_OF_COLLISION_USER_TYPES) &&
			global_current_collision_user_depth > 0 && global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH)
		{
			m_depth = global_current_collision_user_depth;
			global_current_collision_users[global_current_collision_user_depth++] = user;
		}
	}

	void finish()
	{
		if (m_depth != NONE)
		{
			global_current_collision_user_depth = m_depth;
			m_depth = NONE;
		}
	}

	~c_collision_log_user()
	{
		finish();
	}

private:
	short m_depth;
};
#endif

#endif // __COLLISION_USAGE_H__
