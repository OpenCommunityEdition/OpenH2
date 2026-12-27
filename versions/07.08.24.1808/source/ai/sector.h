#ifndef __SECTOR_H__
#define __SECTOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "ai/ai_hint_definitions.h"
#endif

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

/* used in the assertions of sector_analysis.cpp */
#define sector_floor(sector) TEST_BIT((sector)->flags, _sector_floor)
#define sector_walkable(sector) TEST_BIT((sector)->flags, _sector_walkable)
#define sector_breakable(sector) TEST_BIT((sector)->flags, _sector_breakable)
#define ENVIRONMENT_OBJECT_IS_POOP(scenario, environment_object_index) (environment_object_get_type(scenario, environment_object_index) == NONE)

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

#ifdef TAG_BUILD
#define MAXIMUM_PATHFINDING_HINTS SHORT_MAX

enum
{
	MINIMUM_PATHFINDING_CONSTRUCTOR_COUNT = 5000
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
#endif

/* ---------- macros */

#define LINK_NULL(link_index) ((long)(link_index) == NONE || (long)(link_index) == UNSIGNED_SHORT_MAX)

#ifdef TAG_BUILD
#define sector_constructor_get(index) ((sector_constructor *)dynamic_array_get_element(&g_sector_array, index, sizeof(sector_constructor)))
#define link_constructor_get(index) ((link_constructor *)dynamic_array_get_element(&g_link_array, index, sizeof(link_constructor)))
#define vertex_constructor_get(index) ((sector_vertex *)dynamic_array_get_element(&g_vertex_array, index, sizeof(sector_vertex)))
#define hint_constructor_get(index) ((hint_constructor *)dynamic_array_get_element(&g_hint_array, index, sizeof(hint_constructor)))
#endif

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct collision_bsp;
struct dynamic_array;
struct pathfinding_hint_data;
struct collision_edge;
#endif
union real_argb_color;

/* ---------- types */

#ifdef TAG_BUILD
struct bsp2d_ref
{
	long bsp2d_node_index;
};

struct sector_bsp2d_node
{
	real_plane2d plane;
	long front_child;
	long back_child;
};
#endif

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

struct environment_object_reference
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
	tag_block object_refs;                         /* environment_object_reference */
	tag_block hints;                               /* pathfinding_hint_data */
	tag_block instanced_geometry_refs;             /* instanced_geometry_reference */
	long structure_checksum;
	byte pad4c[0x20];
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

#ifdef TAG_BUILD
/* a sector, while pathfinding data are generated */
struct sector_constructor
{
	short flags;
	long hint_index;
	long surface_index;
	long first_link_index;
	short source_object;                            /* the environment object it belongs to */
	short interior_object_index;                   /* the environment object it lies in */
	real_vector3d normal;
	bool unknown20;
	bool two_sided_ceiling;
	bool deleted;
	bool perch;
};

/* a link, while pathfinding data are generated */
struct link_constructor
{
	long index;
	long index2;
	short flags;
	long hint_index;
	long links[2];
	long sectors[2];
	short intersection_object_index;
	real intersection_dot;
	bool unknown28;
	bool deleted;
	long intersection_sector_index;
};

/* a hint, while pathfinding data are generated */
struct hint_constructor
{
	short type;
	union
	{
		long data[7];
		struct
		{
			hint_intersection_data links;
			real_vector3d link_vector;
		} intersection;
	};
	long next_hint_index;
	bool deleted;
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

/* the links around one vertex */
struct sector_vertex_link_iterator
{
	long first_link_index;
	long next_link_index;
	long vertex_index;
	long link_index;
	long other_vertex_index;
	bool reversed;
	long sector_index;
	long other_sector_index;
};

struct collision_surface_edge_iterator
{
	collision_edge *edge;
	collision_edge *first_edge;
	long edge_index;
	long surface_index;
	long vertex_index;
	bool reversed;
};
#endif

/* ---------- prototypes */

pathfinding_data *global_pathfinding_data_get(void);
void sector_debug_object_pathfinding(long object_index);
#ifdef TAG_BUILD
bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference);
#endif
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

#ifdef TAG_BUILD
void get_sector_normal(sector_constructor *sector, real_vector3d *normal);
bool characterize_sector_constructor(sector_constructor *sector, real_vector3d *normal);
long create_link(long index);
long create_sector(long index);
long create_vertex(void);
long create_runtime_vertex(void);
long create_hint(void);
long create_hint(pathfinding_data *pf_data);
short clip_line_against_link(real_point3d const *point, real_vector3d const *vector, sector_constructor const *sector, link_constructor const *link, real_vector3d const *normal, real *t0, real *t1, bool *collinear);
bool plane_line_segment_intersection(real_plane3d const *plane, real_point3d const *p0, real_point3d const *p1, real_point3d *intersection);
bool plane_line_segment_intersection2d(real_plane2d const *plane, real_point2d const *p0, real_point2d const *p1, real_point2d *intersection);
bool quick_intersection(long sector_index0, long sector_index1);
bool intersect_sectors(long sector_index0, long sector_index1, real_vector3d const *normal0, real_vector3d const *normal1, real_point3d *p0, real_point3d *p1, bool *sector0_bounds_p0, bool *sector0_bounds_p1, bool *sector1_bounds_p0, bool *sector1_bounds_p1, long *collinear_link_index0, short *collinear_link_count0, long *collinear_link_index1, short *collinear_link_count1);
bool intersect_coplanar_sectors(long sector_index0, long sector_index1, real_vector3d const *normal0, real_vector3d const *normal1, real_point3d *point, real_vector3d *vector);
void sector_link_iterator_new(sector_link_iterator *iterator, long sector_index, long first_link_index);
link_constructor *sector_link_iterator_next(sector_link_iterator *iterator);
void sector_vertex_link_iterator_new(sector_vertex_link_iterator *iterator, long vertex_index, long link_index);
link_constructor *sector_vertex_link_iterator_next(sector_vertex_link_iterator *iterator);
void collision_surface_edge_iterator_new(collision_surface_edge_iterator *iterator, long surface_index);
collision_edge *collision_surface_edge_iterator_next(collision_surface_edge_iterator *iterator);
void verify_sector(long sector_index);
long opposite_surface(link_constructor *link, sector_constructor *sector);
bool replace_sector_ref(link_constructor *link, sector_constructor *sector, long sector_index);
long get_ccw_vertex(long link_index, sector_constructor *sector);
long get_cw_vertex(long link_index, sector_constructor *sector);
void set_cw_vertex(long link_index, sector_constructor *sector, long vertex_index);
void set_ccw_link(long link_index, sector_constructor *sector, long new_link_index);
long get_ccw_link(long link_index, long sector_index);
long cw_link(long link_index, long sector_index);
word runtime_ccw_link(pathfinding_data const *pf_data, long link_index, long sector_index);
word runtime_cw_link(pathfinding_data const *pf_data, long link_index, long sector_index);
long break_link(long link_index, real_point3d *point, long *new_link_index_ref);
void reverse_link(link_constructor *link);
void sector_centroid(long sector_index, real_point3d *centroid);

/* ---------- globals */

extern dynamic_array g_sector_array;
extern dynamic_array g_link_array;
extern dynamic_array g_vertex_array;
extern dynamic_array g_hint_array;
extern pathfinding_data *global_pathfinding_data;
extern collision_bsp *global_sector_bsp;
extern long global_num_sectors;
extern long global_num_links;
extern long global_num_vertices;
extern long global_num_hints;
#endif

#endif // __SECTOR_H__
