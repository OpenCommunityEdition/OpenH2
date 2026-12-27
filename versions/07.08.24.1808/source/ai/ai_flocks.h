#ifndef __AI_FLOCKS_H__
#define __AI_FLOCKS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_flock_volume_solid_bit = 0,
	_flock_initially_stopped_bit,
	k_flock_flags_count
};

enum
{
	k_max_sources_per_flock = 10,
	k_max_sinks_per_flock = 10,
	k_max_flock_definitions_per_map = 20
};

/* ---------- forward declarations */

struct s_data_array;

/* ---------- types */

struct flock_source
{
	real_point3d position;
	real_euler_angles2d angles;
	real radius;
	real weight;
};

struct flock_sink
{
	real_point3d position;
	real radius;
};

struct flock_definition
{
	short bsp_index;
	byte pad02[0x2];
	short bounding_volume_index;
	word flags;
	real ecology_margin;
	tag_block sources;                            /* flock_source */
	tag_block sinks;                              /* flock_sink */
	real production_frequency;
	real scale_min;
	real scale_max;
	tag_reference creature;
	short boid_count_min;
	short boid_count_max;
	real neighborhood_radius;
	real avoidance_radius;
	real forward_scale;
	real alignment_scale;
	real avoidance_scale;
	real leveling_force_scale;
	real sink_scale;
	real perception_angle;
	real ave_throttle;
	real max_throttle;
	real position_scale;
	real position_min_radius;
	real position_max_radius;
	real weight_movement_threshold;
	real danger_radius;
	real danger_scale;
	real random_offset_scale;
	real random_offset_period_min;
	real random_offset_period_max;
	string_id name;
};

struct flock_datum
{
	short identifier;
	short definition_index;
	long first_boid_index;
	short boid_count;
	short boid_creation_delay_ticks;
	bool active;
	byte unknown0D;
	bool emitting;
	short active_sources;
	short threatening_players;
	real_point3d danger_point;
	real danger_scale;
	short danger_ticks;
};

struct s_perlin_state
{
	short random_offset_total_ticks;
	short random_offset_ticks;
	real_point3d random_offset;
	real_point3d previous_random_offset;
};

/* ---------- prototypes */

void flocks_initialize(void);
void flocks_initialize_for_new_map(void);
void flocks_dispose_from_old_map(void);
void flocks_initialize_for_new_structure_bsp(void);
void flocks_dispose_from_old_structure_bsp(void);
void flocks_create_for_new_map(void);
void flocks_update(void);
void flock_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category);
void flock_handle_creature_delete(long creature_index);
void debug_render_flocks(void);
bool flock_place(long flock_definition_index);
void flock_delete(long flock_index);
void flocks_handle_weapon_detonation(real_point3d *position);
void perlin_state_reset(s_perlin_state *perlin);
void perlin_state_update(s_perlin_state *perlin, real offset_scale, real offset_period_min, real offset_period_max, bool ground_based, real_point3d *offset_ref);
short flock_definition_get_by_name(string_id flock_name);
long flock_get_by_name(string_id flock_name);

/* ---------- globals */

extern s_data_array *flocks_data;

#ifdef TAG_BUILD
extern tag_block_definition flock_definition_block;
#endif

#endif // __AI_FLOCKS_H__
