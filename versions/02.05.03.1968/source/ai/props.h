#ifndef __PROPS_H__
#define __PROPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/firing_positions.h"
#include "ai/zone.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_prop_type
{
	_prop_type_unused = 0,
	_prop_type_enemy,
	_prop_type_friend,
	_prop_type_danger_zone,
	_prop_type_vehicle,
	_prop_type_unknown5,
	_prop_type_neutral_body,
	_prop_type_enemy_body,
	_prop_type_friend_body,
	_prop_type_interesting_object,
	k_prop_type_count
};

enum
{
	_prop_acknowledge_always = 0,
	_prop_acknowledge_once,
	_prop_acknowledge_never
};

enum
{
	_prop_update_always = 0,
	_prop_update_on_observation,
	_prop_update_never
};

enum
{
	_prop_track_never = 0,
	_prop_track_always
};

enum
{
	_prop_lighting_darkness = 0,
	_prop_lighting_dim,
	_prop_lighting_bright,
	NUMBER_OF_PROP_LIGHTING_STATES
};

enum e_prop_distance
{
	_prop_distance_melee = 0,
	_prop_distance_near,
	_prop_distance_middle,
	_prop_distance_far,
	_prop_distance_distant,
	NUMBER_OF_PROP_DISTANCES
};

enum e_prop_speed
{
	_prop_speed_stopped = 0,
	_prop_speed_walking,
	_prop_speed_running,
	_prop_speed_driving,
	NUMBER_OF_PROP_SPEEDS
};

enum e_prop_facing
{
	_prop_facing_direct = 0,
	_prop_facing_nearby,
	_prop_facing_central,
	_prop_facing_peripheral,
	_prop_facing_behind,
	NUMBER_OF_PROP_FACINGS
};

enum
{
	_prop_class_none = 0,
	_prop_class_dead_enemy,
	_prop_class_partial_enemy,
	_prop_class_disregarded_orphan,
	_prop_class_inspected_orphan,
	_prop_class_uninspected_orphan,
	_prop_class_certain_orphan,
	_prop_class_visible_enemy,
	_prop_class_nearby_enemy,
	_prop_class_potentially_dangerous_enemy,
	_prop_class_dangerous_enemy,
	_prop_class_attacking_enemy,
	_prop_class_very_close_enemy,
	_prop_class_damaging_enemy,
	NUMBER_OF_PROP_CLASSES
};

enum e_prop_status
{
	_prop_status_unacknowledged = 0,
	_prop_status_acknowledged,
	_prop_status_becoming_orphaned,
	_prop_status_orphan,
	_prop_status_becoming_acknowledged,
	NUMBER_OF_PROP_STATES
};

enum e_pursuit_location_type
{
	_pursuit_location_target = 0,
	_pursuit_location_position
};

enum
{
	_prop_stimulus_none = -1,
	_prop_stimulus_bump = 0,
	_prop_stimulus_shooting = 1,
	_prop_stimulus_magic_sight = 3
};

/* ---------- macros */

#define PROP_GET(index) (DATUM_GET(prop_data, (index), prop_datum))
#define PROP_REF_GET(index) (DATUM_GET(prop_ref_data, (index), prop_ref_datum))
#define PROP_REF_TRY_AND_GET(index) ((prop_ref_datum *)datum_try_and_get(prop_ref_data, (index)))
#define TRACKING_GET(index) (DATUM_GET(tracking_data, (index), tracking_datum))

#define tracking_prop_ref(pref) ((pref)->tracking_index != NONE)
#define prop_unacknowledged(pref) ((pref)->status <= _prop_status_unacknowledged)
#define prop_acknowledged(pref) ((pref)->status >= _prop_status_acknowledged)
#define prop_orphaned(pref) ((pref)->status >= _prop_status_orphan)
#define pref_enemy(pref) (prop_get((pref)->prop_index)->enemy)
#define pref_dead(pref) (prop_state_get(pref)->dead)

#define prop_ref_get(index) (DATUM_GET(prop_ref_data, index, prop_ref_datum))

#define prop_get(index) (DATUM_GET(prop_data, index, prop_datum))

/* ---------- forward declarations */

struct actor_optional_prop;
struct actor_position_data;
struct actor_prop_environment;

/* ---------- types */

struct prop_type
{
	short type;
	short refresh_weight;
	short acknowledgement_policy;
	short update_policy;
	short track_policy;
	actor_optional_prop *(*desire_prop)(long, short, actor_prop_environment *);
};

struct prop_state
{
	bool ally_status_changed;
	long last_update_time;
	real_point3d body_position;
	real_point3d center_of_mass;
	real_vector3d velocity;
	location body_location;
	real_point3d head_position;
	long vehicle_index;
	long parent_object_index;
	bool underwater;
	long pathfinding_surface_index;
	long pathfinding_sector_index;
	real_point3d pathfinding_point;
	char attached_unit_count;
	short lighting;
	bool dead;
	short dead_ticks;
	bool just_died;
	bool noncombat;
	bool in_combat;
	bool fighting;
	bool shooting;
	bool flying;
	bool vehicle_gunner;
	bool dangerous_vehicle_driver;
	bool preferred_target;
	bool needs_update;
};

struct prop_view
{
	short prop_class;
	short visibility;
	short audibility;
	short ineffability;
	short line_of_sight;
	short visible_ticks;
	long last_perceived_time;
	long last_visible_time;
	short ticks_since_damage;
	bool currently_damaging_me;
	bool just_became_visible;
	bool definitely_located;
	bool tried_to_uncover;
	bool tried_to_search;
	bool abandoned_search;
	real_vector3d actor_to_prop;
	char quantized_distance;
	char quantized_facing;
	char quantized_speed;
	char quantized_closing_speed;
	real target_weight;
	real look_interest;
	real last_idle_look_interest;
	long last_idle_look_time;
	long unknown_3C;
	long swarm_unit_selected_time;
	short unreachable_ticks;
	long last_unreachable_time;
	real awareness_of_me;
	real damage_inflicted_on_me;
	real damage_inflicted_by_me;
	real scariness;
	bool unopposable_enemy;
	short unopposable_casualties_inflicted;
	short unopposable_casualty_decay_timer;
	short unopposable_trigger_hysteresis;
	short unopposable_trigger_timer;
	short unopposable_trigger_threshold;
	bool orphan_inspected;
	short orphan_visibility;
	short orphan_lifespan_ticks;
	short orphan_inspection_ticks;
	real_vector3d orphan_hint_vector;
	short ticks_until_orphan;
	bool orphan_corpse_cheated;
	bool last_new_position_valid;
	real_point3d last_new_position;
};

struct prop_datum
{
	short identifier;
	short type;
	short status;
	long object_index;
	short importance;
	long next_prop_index;
	long first_prop_ref_index;
	long actor_index;
	short team_index;
	bool swarm;
	bool enemy;
	bool ally;
	bool player;
	bool ignore;
	real damage_sustained;
	real damage_inflicted;
	prop_state state;
};

struct prop_ref_datum
{
	short identifier;
	long actor_index;
	long prop_index;
	short refresh_weight;
	real awareness;
	long tracking_index;
	short type;
	short salience;
	short stimulus;
	short stimulus_decay_ticks;
	long object_index;
	short status;
	short perception;
	real distance;
	long actor_next_prop_ref_index;
	long actor_prev_prop_ref_index;
	long clump_next_prop_ref_index;
	long clump_prev_prop_ref_index;
};

struct tracking_datum
{
	short identifier;
	prop_state state;
	prop_view view;
};

/* ---------- prototypes */

bool uninspected_orphan(prop_ref_datum *pref);
real pref_target_weight(prop_ref_datum *pref);
bool prop_acknowledge(long actor_index, long prop_index, short importance, bool *orphan_reference);
bool prop_allow_state_update(prop_datum *prop);
short prop_get_audibility(long actor_index, long object_index, short stimulus, actor_position_data *sense_position, real_point3d *body_position, location *body_location, short line_of_sight);
short prop_get_ineffability(long actor_index, long pref_index);
short prop_get_visibility(long actor_index, long pref_index, bool player, short line_of_sight, actor_position_data *sense_position, actor_position_data *target_data);
void prop_orphan(long actor_index, long orphan_prop_index);
void prop_remove_tracking(long prop_index);
bool prop_state_refresh(prop_state *state, long object_index, short stimulus, actor_position_data *target_data);
prop_state *prop_state_get(long prop_ref_index);
prop_state *prop_state_get(prop_ref_datum *pref);
prop_view *prop_view_get(long prop_ref_index);
prop_view *prop_view_get(prop_ref_datum *pref);
bool track_prop_ref(prop_ref_datum *pref);
long track_prop_ref(long actor_index, long prop_index, short importance);
void prop_unacknowledge(long actor_index, long prop_index);
void prop_ref_delete(long actor_index, long clump_index, long prop_ref_index);
void actor_unacknowledge_orphans(long actor_index);
void actor_disregard_orphans(long actor_index);
void props_initialize(void);
void props_dispose(void);
void props_initialize_for_new_map(void);
void props_dispose_from_old_map(void);
bool pref_inspected_orphan(prop_ref_datum *pref);
bool prop_types_compatible(short type0, short type1);
long prop_new_tracking_datum(long actor_index, long prop_index, short importance);
void prop_setup_orphan(long actor_index, long orphan_prop_index, long acknowledged_prop_index);
void prop_orphan_from_friend(long actor_index, long unacknowledged_prop_index, long friend_acknowledged_prop_index);
void prop_find_pathfinding_location(long pref_index);
bool prop_ref_in_use(long actor_index, long pref_index);
bool prop_track_status(prop_ref_datum *pref);
bool prop_represent_individually(prop_datum *prop);
long prop_ref_get_active_by_unit_index(long actor_index, long unit_index);
long prop_ref_get_base_by_unit_index(long actor_index, long unit_index, bool acquire, bool refresh_upon_acquisition);

/* ---------- globals */

extern prop_type global_prop_types[k_prop_type_count];
extern s_data_array *prop_data;
extern s_data_array *prop_ref_data;
extern s_data_array *tracking_data;

#endif // __PROPS_H__
