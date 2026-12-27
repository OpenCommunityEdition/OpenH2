#ifndef __AI_PROFILE_H__
#define __AI_PROFILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	AI_METER_HISTORY_TICKS = 60
};

enum
{
	_ai_meter_encounter_active = 0,
	_ai_meter_actor,
	_ai_meter_actor_active,
	_ai_meter_actor_non_dormant,
	_ai_meter_unit,
	_ai_meter_unit_active,
	_ai_meter_unit_non_dormant,
	_ai_meter_prop,
	_ai_meter_prop_acknowledged_body,
	_ai_meter_prop_orphaned_body,
	_ai_meter_prop_unacknowledged_body,
	_ai_meter_prop_acknowledged_enemy,
	_ai_meter_prop_orphaned_enemy,
	_ai_meter_prop_unacknowledged_enemy,
	_ai_meter_prop_acknowledged_friend,
	_ai_meter_prop_orphaned_friend,
	_ai_meter_prop_unacknowledged_friend,
	_ai_meter_swarm_actor,
	_ai_meter_swarm_cache,
	_ai_meter_swarm_component,
	_ai_meter_collision_vector,
	_ai_meter_line_of_sight,
	_ai_meter_line_of_fire,
	_ai_meter_path_flood,
	_ai_meter_path_find,
	_ai_meter_action_change,
	_ai_meter_firing_point_eval,
	NUMBER_OF_AI_METERS
};

enum
{
	_ai_profile_render_spray_none = 0,
	_ai_profile_render_spray_actions,
	_ai_profile_render_spray_activation,
	NUMBER_OF_AI_PROFILE_RENDER_SPRAY_MODES
};

/* ---------- types */

struct ai_meter
{
	short current_count;
	short last_count;
	real average_count;
	long average_total;
	short history_next_index;
	short history_max_index;
	short history_count[AI_METER_HISTORY_TICKS];
};

struct ai_profile_state
{
	bool disable_ai;
	bool move_randomly;
	short render_spray_mode;
	bool show;
	bool show_stats;
	bool show_actors;
	bool show_swarms;
	bool show_paths;
	bool show_line_of_sight;
	bool show_prop_types;
	bool show_sound_distance;
	ai_meter meters[NUMBER_OF_AI_METERS];
};

/* ---------- prototypes/AI_PROFILE.CPP */

void ai_profile_initialize(void);
void ai_profile_dispose(void);
void ai_profile_initialize_for_new_map(void);
void ai_profile_dispose_from_old_map(void);
void ai_profile_update(void);
void ai_profile_render(void);
void ai_profile_display(char *string);
short ai_profile_change_render_spray(void);

/* ---------- globals */

extern ai_profile_state ai_profile;

#endif // __AI_PROFILE_H__
