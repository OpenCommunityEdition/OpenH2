#ifndef __PROPS_H__
#define __PROPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/zone.h"
#include "math/real_math.h"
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
	_prop_track_status_only,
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
	_pursuit_failure_none = 0,
	_pursuit_failure_time,
	_pursuit_failure_space,
	_pursuit_failure_restricted,
	k_pursuit_failure_count
};

enum
{
	k_maximum_discarded_pursuit_areas = 5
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
#define PROP_TRY_AND_GET(index) ((prop_datum *)datum_try_and_get(prop_data, (index)))
#define PROP_REF_GET(index) (DATUM_GET(prop_ref_data, (index), prop_ref_datum))
#define PROP_REF_TRY_AND_GET(index) ((prop_ref_datum *)datum_try_and_get(prop_ref_data, (index)))
#define TRACKING_GET(index) (DATUM_GET(tracking_data, (index), tracking_datum))

#define tracking_prop_ref(pref) ((pref)->tracking_index != NONE)
#define prop_acknowledged(pref) ((pref)->status >= _prop_status_acknowledged)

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
	long last_update_time;
	real_point3d body_position;
	real_point3d center_of_mass;
	real_vector3d velocity;
	location body_location;
	real_point3d head_position;
	long vehicle_index;
	long parent_object_index;
	long pathfinding_sector_index;
	ai_point3d pathfinding_point;
	bool pathfinding_data_valid;
	short lighting;
	short dead_ticks;
	bool dead;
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
	bool underwater;
};

struct pursuit_location
{
	short type;
	short cluster_index;
	long sector_index;
	ai_point3d position;
};

struct prop_view
{
	short prop_class;
	short audibility;
	short ineffability;
	short line_of_sight;
	short visible_ticks;
	long last_perceived_time;
	long last_visible_time;
	long first_sighted_time;
	ai_point3d last_visible_position;
	short ticks_since_damage;
	bool currently_damaging_me;
	real_vector3d actor_to_prop;
	char quantized_distance;
	char quantized_facing;
	char quantized_speed;
	char quantized_closing_speed;
	real target_weight;
	real look_interest;
	real last_idle_look_interest;
	long last_idle_look_time;
	bool abandoned_search_restricted;
	long last_unreachable_time;
	real awareness_of_me;
	real damage_inflicted_on_me;
	real damage_inflicted_by_me;
	real scariness;
	bool advancing;
	short advancing_ticks;
	bool tried_to_presearch;
	bool abandoned_search;
	byte unknown6A[0x2];
	bool initiate_search;
	bool initiate_presearch;
	pursuit_location pursuit_location;
	bool orphan_inspected;
	short orphan_visibility;
	short orphan_los;
	short orphan_lifespan_ticks;
	short orphan_inspection_ticks;
	real_vector3d orphan_hint_vector;
	short ticks_until_orphan;
	bool last_new_position_valid;
	real_point3d last_new_position;
	long orphaned_time;
};

struct prop_datum
{
	short identifier;
	short type;
	short status;
	long object_index;
	short importance;
	long forced_retention_time;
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
	bool sighted;
	bool greeted;
	bool vocalized_investigate;
	bool vocalized_pursuit;
	bool vocalized_pursuit_failure;
	bool vocalized_remind;
	bool resurrecting;
	long last_fight_vocalize_time;
	bool ally_status_changed;
	zone_area_ref discarded_pursuit_areas[k_maximum_discarded_pursuit_areas];
	char current_pursuit_index;
	char num_discarded_areas;
	zone_area_ref pursuit_area;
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
	char perception;
	char visibility;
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

struct tracking_datum_iterator
{
	c_data_iterator<tracking_datum> iterator;
	long index;
};

/* ---------- prototypes */

bool uninspected_orphan(prop_ref_datum *pref);
bool allow_orphanhood(prop_ref_datum *pref);
real pref_target_weight(prop_ref_datum *pref);
bool pref_unreachable(long pref_index);
bool prop_acknowledge(long actor_index, long prop_index, short importance);
bool prop_acknowledged_once(prop_ref_datum *pref);
bool prop_allow_state_update(prop_datum *prop);
short prop_get_audibility(long actor_index, long object_index, short stimulus, actor_position_data *sense_position, real_point3d *body_position, location *body_location, short line_of_sight);
short prop_get_ineffability(long actor_index, long pref_index);
short prop_get_visibility(long actor_index, long pref_index, bool player, short line_of_sight, actor_position_data *sense_position, actor_position_data *target_data, bool *out_of_range);
void prop_initialize_state(prop_state *state);
void prop_initialize_view(prop_view *view);
void prop_orphan(long actor_index, long orphan_prop_index);
bool prop_perceive(long actor_index, long object_index, short modality, long current_prop_index, long friend_actor_index, long friend_prop_index);
long prop_ref_get_acknowledged_by_object_index(long actor_index, long object_index);
long prop_ref_get_by_object_index(long actor_index, long object_index, bool acquire);
void prop_remove_tracking(long actor_index, long prop_index);
bool prop_should_refresh_status(prop_ref_datum *pref);
bool prop_state_refresh(prop_state *state, long object_index, short stimulus, actor_position_data *target_data);
prop_state *prop_state_get(long prop_ref_index);
prop_state *prop_state_get(prop_ref_datum *pref);
prop_view *prop_view_get(long prop_ref_index);
prop_view *prop_view_get(prop_ref_datum *pref);
bool track_prop_ref(prop_ref_datum *pref);
long track_prop_ref(long actor_index, long prop_index, short importance);
void prop_unacknowledge(long actor_index, long prop_index);
bool tracking_data_cleanup(void);
void prop_ref_delete(long actor_index, long clump_index, long prop_ref_index);
void prop_view_reset_search(prop_view *view);
void actor_unacknowledge_orphans(long actor_index);
void actor_disregard_orphans(long actor_index);
void props_initialize(void);
void props_dispose(void);
void props_initialize_for_new_map(void);
void props_dispose_from_old_map(void);
void actor_prop_abandon_search(long actor_index, long pref_index, short reason);
bool pref_inspected_orphan(prop_ref_datum *pref);
bool prop_types_compatible(short type0, short type1);
void tracking_datum_iterator_new(tracking_datum_iterator *iterator);
tracking_datum *tracking_datum_iterator_next(tracking_datum_iterator *iterator);

/* ---------- globals */

extern prop_type global_prop_types[k_prop_type_count];
extern s_data_array *prop_data;
extern s_data_array *prop_ref_data;
extern s_data_array *tracking_data;

#endif // __PROPS_H__
