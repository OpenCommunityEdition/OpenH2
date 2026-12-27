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
	MAXIMUM_DECALS_PER_MAP = 1024
};

enum e_decal_flags
{
	_decal_locked_bit = 0,
	_decal_permanent_bit,
	k_decal_flags_count
};

/* The order of k_decal_layer_names. */
enum e_decal_layer
{
	_decal_layer_lit_alpha_blend_prelight = 0,
	_decal_layer_lit_alpha_blend,
	_decal_layer_double_multiply,
	_decal_layer_multiply,
	_decal_layer_max,
	_decal_layer_add,
	_decal_layer_error,
	k_decal_layer_count
};

/* ---------- macros */

#define decal_get(index) (DATUM_GET(global_decal_data, index, decal_datum))

/* ---------- forward declarations */

struct bitmap_group_sequence;
struct bitmap_group_sprite;
struct collision_result;

/* ---------- types */

/* A decal that touches several clusters has a master, which owns the vertices, and a slave in each of the other clusters.
   Each is in the list of its cluster and layer. */
struct decal_datum
{
	short identifier;
	byte flags;
	char layer;
	long cache_index;
	short last_rendered_frame_index;
	short base_cluster_index;
	real_point3d position;
	long creation_time;
	real lifetime;
	real decay_time;

	/* The alpha is what is left of the decal while it fades. */
	unsigned long color;
	byte unknown28[0x1];
	char bitmap_index;
	short quad_count;
	short triangle_count;
	long definition_index;
	long prev_decal_index;
	long next_decal_index;
	long master_decal_index;
	long next_slave_decal_index;
};

struct decal_editor_geometry
{
	real_point3d positions[4];
	real_point2d texcoords[4];
	bitmap_group_sequence const *sequence;
	bitmap_group_sprite const *sprite;
	short bitmap_index;
};

struct decal_vertex
{
	real_point3d position;
	word u;
	word v;
};

/* ---------- prototypes */

void decals_initialize(void);
void decals_dispose(void);
void decals_initialize_for_new_map(void);
void decals_dispose_from_old_map(void);
void decals_flush(void);
void decals_initialize_for_new_structure_bsp(void);
void decals_dispose_from_old_structure_bsp(void);
void decals_reset(void);
void decals_change_pvs(unsigned long const *old_pvs, unsigned long const *new_pvs, long cluster_count);
void decals_unlock(bool permanent);
void decals_update(void);
void decals_update_indices(long game_state_proc_flags);
void decals_delete_permanent_from_cluster(short cluster_index);

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry, collision_result const *collision);
void decal_delete(long decal_index);
void decal_delete_internal(long decal_index);
long decal_get_first_decal_index(short cluster_index, short layer);
unsigned long decal_compress_real_vector3d_to_int32_clamp(real_vector3d const *v);

void render_debug_decal_recent_instances(void);
void render_debug_decals(void);

/* ---------- globals */

extern s_data_array *global_decal_data;
extern bool debug_decals;
extern bool decals_enabled;

#endif // __DECALS_H__
