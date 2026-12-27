#ifndef __SECTOR_H__
#define __SECTOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MAXIMUM_PATHFINDING_HINTS 20000

enum
{
	MINIMUM_PATHFINDING_CONSTRUCTOR_COUNT = 5000
};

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

/* how a link clips a line */
enum
{
	_clip_line_none = 0,
	_clip_line_start,
	_clip_line_end,
	_clip_line_touches_start,
	_clip_line_touches_end,
	_clip_line_outside
};

/* ---------- macros */

#define sector_constructor_get(index) ((sector_constructor *)dynamic_array_get_element(&g_sector_array, index, sizeof(sector_constructor)))
#define link_constructor_get(index) ((link_constructor *)dynamic_array_get_element(&g_link_array, index, sizeof(link_constructor)))
#define vertex_constructor_get(index) ((sector_vertex *)dynamic_array_get_element(&g_vertex_array, index, sizeof(sector_vertex)))

#define global_pathfinding_data_get() TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data)

/* ---------- forward declarations */

struct collision_bsp;
struct collision_result;
struct dynamic_array;
struct small_collision_edge;
union real_argb_color;
union real_point3d;
struct pathfinding_hint_data;
struct scenario;

/* ---------- types */

struct bsp2d_ref
{
	long index;
};

struct sector
{
	short flags;
	short hint_index;
	word first_link_index;
	word pad;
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

/* a sector, while pathfinding data are generated; index is NONE when it was removed */
struct sector_constructor
{
	short flags;
	short hint_index;
	long index;
	long first_link_index;
};

/* a link, while pathfinding data are generated; index is NONE when it was removed */
struct link_constructor
{
	long index;
	long index2;
	short flags;
	short hint_index;
	long links[2];
	long sectors[2];
};

struct environment_object_bsp_reference
{
	unsigned long bsp_reference;
	byte unknown4[0x38];
	tag_block bsp2d_refs;                          /* bsp2d_ref */
};

struct environment_object_reference
{
	short scenery_index;
	byte unknown2[0x3A];
	tag_block bsps;                                /* environment_object_bsp_reference */
	byte unknown48[0x3C];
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
	tag_block object_refs;                         /* environment_object_reference */
	tag_block hints;                               /* pathfinding_hint_data */
	tag_block instanced_geometry_refs;             /* instanced_geometry_reference */
	long structure_checksum;
	byte pad4c[0x20];
};

struct path_collision_result
{
	bool collision;
	real_point3d point;
	long sector_index;
	long link_index;
	real t;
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
	long sector_index;
	long link_index;
	long next_link_index;
	long vertex_index;
	long hint_index;
	long next_hint_index;
	long first_link_index;
	bool reversed;
	pathfinding_data const *pf_data;
};

struct sector_link_iterator
{
	long sector_index;
	long first_link_index;
	long link_index;
	long vertex_index;
	bool reversed;
	bool done;
};

struct collision_surface_edge_iterator
{
	small_collision_edge *edge;
	small_collision_edge *first_edge;
	long edge_index;
	long surface_index;
	long vertex_index;
	bool reversed;
};

/* ---------- prototypes */

bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, unsigned long bsp_reference);
long collision_surface_get_sector(long surface_index, long object_index, unsigned long bsp_reference, real_point3d const *point);
void get_sector_normal(sector *sector, real_vector3d *normal);
void get_sector_normal(sector_constructor *sector, real_vector3d *normal);
bool pathfinding_data_valid(long scenario_index, short test_structure_index);
void sector_bsps_debug_spray_proc(collision_result *collision, void *context);
void sector_bsps_debug(void);
void sector_link_render_debug(long link_index, pathfinding_data const *pf_data);
void sector_render_links(pathfinding_data const *pf_data);
bool pathfinding_data_all_valid(long scenario_index);
bool pathfinding_data_generate(long scenario_index, short structure_bsp_index);
bool pathfinding_data_generate_all(void);
void get_sector_flags_normal(long flags, real_vector3d *normal);
void sector_render_debug(long sector_index, pathfinding_data const *pf_data);
void sector_render_debug(long sector_index, pathfinding_data const *pf_data, real_argb_color const *color);
void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, long first_link_index, bool include_hints);
void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, bool include_hints);
sector_link *runtime_link_iterator_next(runtime_link_iterator *iterator);
long sector_link_between(long sector_index0, long sector_index1);
#ifdef TAG_BUILD
bool characterize_sector_constructor(sector_constructor *sector, real_vector3d *normal);
void initialize_sector_constructor_from_surface(sector_constructor *sect, collision_bsp *bsp, long index);
long create_link(long index);
long create_sector(long index);
long create_vertex(void);
long create_hint(void);
bool vector_plane_intersection(real_point3d const *point, real_vector3d const *vector, real_plane3d const *plane, real *t);
short clip_line_against_link(real_point3d const *point, real_vector3d const *vector, sector_constructor const *sector, link_constructor const *link, real_vector3d const *normal, real *t0, real *t1, bool *collinear);
bool plane_line_segment_intersection(real_plane3d const *plane, real_point3d const *p0, real_point3d const *p1, real_point3d *intersection);
bool plane_line_segment_intersection2d(real_plane2d const *plane, real_point2d const *p0, real_point2d const *p1, real_point2d *intersection);
bool quick_intersection(long sector_index0, long sector_index1);
bool intersect_sectors(long sector_index0, long sector_index1, real_vector3d const *normal0, real_vector3d const *normal1, real_point3d *p0, real_point3d *p1, bool *sector0_bounds_p0, bool *sector0_bounds_p1, bool *sector1_bounds_p0, bool *sector1_bounds_p1, long *collinear_link_index0, short *collinear_link_count0, long *collinear_link_index1, short *collinear_link_count1);
bool intersect_coplanar_sectors(long sector_index0, long sector_index1, real_point3d *point, real_vector3d *vector);
void sector_link_iterator_new(sector_link_iterator *iterator, long sector_index, long first_link_index);
link_constructor *sector_link_iterator_next(sector_link_iterator *iterator);
void collision_surface_edge_iterator_new(collision_surface_edge_iterator *iterator, long surface_index);
small_collision_edge *collision_surface_edge_iterator_next(collision_surface_edge_iterator *iterator);
void verify_sector(long sector_index);
long opposite_surface(link_constructor *link, sector_constructor *sector);
bool replace_sector_ref(link_constructor *link, sector_constructor *sector, long sector_index);
long get_ccw_vertex(long link_index, sector_constructor *sector);
long get_cw_vertex(long link_index, sector_constructor *sector);
void set_cw_vertex(long link_index, sector_constructor *sector, long vertex_index);
void set_ccw_link(long link_index, sector_constructor *sector, long new_link_index);
long get_ccw_link(long link_index, long sector_index);
long cw_link(long link_index, long sector_index);
long runtime_ccw_link(pathfinding_data const *pf_data, long link_index, long sector_index);
long runtime_cw_link(pathfinding_data const *pf_data, long link_index, long sector_index);
long break_link(long link_index, real_point3d *point);
void sector_centroid(long sector_index, real_point3d *centroid);

/* ---------- globals */

extern tag_block_definition pathfinding_data_block;
extern dynamic_array g_sector_array;
extern dynamic_array g_link_array;
extern dynamic_array g_vertex_array;
extern pathfinding_data *global_pathfinding_data;
extern pathfinding_hint_data *global_hints;
extern collision_bsp *global_sector_bsp;
extern long global_num_sectors;
extern long global_num_links;
extern long global_num_vertices;
extern long global_num_hints;
extern long global_max_sectors;
extern long global_max_links;
extern long global_max_vertices;
#endif

#endif // __SECTOR_H__
