#ifndef __DECALS_H__
#define __DECALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	MAXIMUM_DECALS_PER_MAP = 2048,
	MAXIMUM_TOTAL_VERTICES_PER_DECAL = 1024,
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024
};

enum
{
	DECAL_UNLOCK_PROBABILITY = 41,
	DECAL_LOCK_PROBABILITY = 10,
	DECAL_LOCK_LOWER_LIMIT = 256,
	DECAL_LOCK_UPPER_LIMIT = 512
};

enum
{
	_decal_locked_bit = 0,
	_decal_permanent_bit,
	NUMBER_OF_DECAL_FLAGS
};

enum
{
	_decal_layer_primary = 0,
	_decal_layer_secondary,
	_decal_layer_light,
	_decal_layer_alpha_tested,
	_decal_layer_water,
	NUMBER_OF_DECAL_LAYERS
};

/* ---------- macros */

#define decal_get(index) (DATUM_GET(global_decal_data, index, decal_datum))

/* ---------- forward declarations */

struct bitmap_group_sequence;
struct bitmap_group_sprite;
struct collision_result;

/* ---------- types */

struct decal_vertex
{
	real_point3d position;
	short texcoord_u;
	short texcoord_v;
};

struct decal_datum
{
	short identifier;
	word flags;
	short cluster_index;
	short layer;
	real_point3d position;
	long creation_time;
	char sequence_index;
	char pad0;
	char sprite_index;
	char bitmap_index;
	real lifetime;
	real decay_time;
	unsigned long color;
	byte intensity;
	byte pad1;
	short quad_count;
	long definition_index;
	long prev_decal_index;
	long next_decal_index;
};

struct decal_wrap_parameters
{
	real minimum_wrap_angle;
	real minimum_skip_angle;
	real radius_exclusion_multiplier;
	bool wrap;
};

/* How the editor draws a decal that is not placed yet. */
struct decal_editor_geometry
{
	real_point3d positions[4];
	real_point2d texcoords[4];
	bitmap_group_sequence const *sequence;
	bitmap_group_sprite const *sprite;
	short bitmap_index;
};

/* ---------- prototypes */

void decals_initialize(void);
void decals_dispose(void);
void decals_initialize_for_new_map(void);
void decals_dispose_from_old_map(void);
void decals_initialize_for_new_structure_bsp(void);
void decals_dispose_from_old_structure_bsp(void);
void decals_unlock(bool permanent);
void decals_update(void);
void decals_delete_permanent_from_cluster(short cluster_index);
void decal_delete(long decal_index);
long decal_get_first_decal_index(short cluster_index, short layer);
void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry);
void decal_new_from_media_collision(long decal_definition_index, collision_result const *collision, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry);
void decal_new_from_collision(long decal_definition_index, collision_result const *collision, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry);
void render_debug_decals(void);

/* ---------- globals */

extern s_data_array *global_decal_data;
extern bool debug_decals;
extern bool decals_enabled;

#endif // __DECALS_H__
