#ifndef __SECTOR_H__
#define __SECTOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_pathfinding_policy
{
	_pathfinding_policy_cut_out = 0,
	_pathfinding_policy_static,
	_pathfinding_policy_dynamic,
	_pathfinding_policy_none,
	k_pathfinding_policy_count
};

enum
{
	_pathfinding_object_mobile_bit = 0
};

enum
{
	_sector_walkable = 0,
	_sector_breakable,
	_sector_mobile,
	_sector_source_environment,
	_sector_floor,
	_sector_ceiling,
	_sector_wall_north,
	_sector_wall_south,
	_sector_wall_east,
	_sector_wall_west,
	_sector_crouchable,
	_sector_aligned,
	_sector_step,
	_sector_interior,
	NUMBER_OF_SECTOR_FLAGS
};

enum
{
	_sector_wall_mask = FLAG(_sector_wall_north) | FLAG(_sector_wall_south) | FLAG(_sector_wall_east) | FLAG(_sector_wall_west)
};

enum
{
	_sector_link_environment_edge = 0,
	_sector_link_intersection_edge,
	_sector_link_bsp2d_creation_error,
	_sector_link_topology_error,
	_sector_link_chain_error,
	_sector_link_both_sectors_walkable,
	_sector_link_magic_hanging_link,
	_sector_link_threshold,
	_sector_link_crouchable,
	_sector_link_wall_base,
	_sector_link_ledge,
	_sector_link_leanable_wall,
	_sector_link_leanable_start_corner,
	_sector_link_leanable_end_corner,
	NUMBER_OF_SECTOR_LINK_FLAGS
};

/* ---------- macros */

#define LINK_NULL(link_index) ((long)(link_index) == NONE || (long)(link_index) == UNSIGNED_SHORT_MAX)

/* ---------- forward declarations */

union real_argb_color;

/* ---------- types */

struct sector
{
	short flags;
	short hint_index;
	long first_link_index;
};

struct sector_link
{
	word index;
	word index2;
	short flags;
	short hint_index;
	word links[2];
	word sectors[2];
};

struct sector_vertex
{
	real_point3d point;
};

struct environment_object_node_reference
{
	short reference_frame_index;
	char projection_axis;
	bool projection_sign;
};

struct environment_object_bsp_reference
{
	dword bsp_reference;
	long first_sector_index;
	long last_sector_index;
	short node_index;
	short pad;
};

struct pathfinding_object_reference
{
	short flags;
	short pad;
	long first_sector_index;
	long last_sector_index;
	tag_block bsps;                                /* environment_object_bsp_reference */
	tag_block nodes;                               /* environment_object_node_reference */
};

struct instanced_geometry_reference
{
	short environment_object_index;
	short pad;
};

struct pathfinding_data
{
	tag_block sectors;                             /* sector */
	tag_block sector_links;                        /* sector_link */
	tag_block bsp2d_refs;                          /* bsp2d_ref */
	tag_block bsp2d_nodes;                         /* sector_bsp2d_node */
	tag_block surface_flags;
	tag_block sector_vertices;                     /* sector_vertex */
	tag_block object_refs;                         /* pathfinding_object_reference */
	tag_block hints;                               /* pathfinding_hint_data */
	tag_block instanced_geometry_refs;             /* instanced_geometry_reference */
	long structure_checksum;
	byte unknown4C[0x20];
	tag_block user_hints;                          /* user_hint_data */
};

struct path_collision_result
{
	bool collision;
	real_point3d point;
	long sector_index;
	long link_index;
	real t;
	bool step_collision;
	real step_t;
};

struct pathfinding_test_pill2d_result
{
	real distance;
	long sector_index;
	long link_index;
	short disc_index;
	short obstacle_index;
};

struct runtime_link_iterator
{
	word link_index;
	word first_link_index;
	word next_link_index;
	long sector_index;
	long vertex_index;
	long hint_index;
	long next_hint_index;
	bool reversed;
	pathfinding_data const *pf_data;
	short iteration_count;
};

/* ---------- prototypes */

pathfinding_data *global_pathfinding_data_get(void);
void sector_debug_object_pathfinding(long object_index);
long collision_surface_get_sector(long surface_index, long instanced_geometry_index, long object_index, unsigned long bsp_reference, real_point3d const *point);
void get_sector_normal(sector *sector, real_vector3d *normal);
bool pathfinding_data_valid(long scenario_index, short test_structure_index);
void sector_bsps_debug(void);
void sector_link_render_debug(long link_index, pathfinding_data const *pf_data, real_argb_color const *color);
void sector_link_render_debug_full(long link_index, pathfinding_data const *pf_data);
void sector_render_links(pathfinding_data const *pf_data);
bool pathfinding_data_all_valid(long scenario_index);
bool pathfinding_data_generate(long scenario_index, short structure_index);
bool pathfinding_data_generate_all(void);
void get_sector_flags_normal(long flags, real_vector3d *normal);
bool sector_broken(pathfinding_data const *pf_data, sector *sector);
void sector_render_debug(long sector_index, pathfinding_data const *pf_data);
void sector_render_debug(long sector_index, pathfinding_data const *pf_data, real_argb_color const *color);
void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, long first_link_index, bool include_hints);
void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, bool include_hints);
sector_link *runtime_link_iterator_next(runtime_link_iterator *iterator);

#endif // __SECTOR_H__
