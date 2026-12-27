#ifndef __RENDER_STRUCTURE_H__
#define __RENDER_STRUCTURE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/render.h"

/* ---------- constants */

enum
{
	k_maximum_render_structure_material_strips = 4096,
	k_maximum_render_structure_strip_indices = 128 * 1024
};

/* ---------- types */

struct geometry_part;
struct render_camera;
struct render_mirror;
struct render_projection;
struct structure_cluster;
struct structure_cluster_data;

/* The visible sections of the strip of a part, joined. */
struct s_render_structure_material_strip
{
	long cluster_index;
	long part_index;
	long strip_index_count;
	long first_strip_index_offset;
};

struct s_render_structure_built_geometry
{
	long material_strip_count;
	s_render_structure_material_strip material_strips[k_maximum_render_structure_material_strips];
	long strip_index_count;
	word strip_indices[k_maximum_render_structure_strip_indices];
	real diameter_in_pixels;
};

struct s_render_structure_globals
{
	s_render_structure_built_geometry geometry[NUMBER_OF_RENDER_SCENE_TYPES];
};

typedef void (*structure_material_strip_section_proc)(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long first_strip_index, long strip_index_count, long first_shadow_index, void *user_data);

/* ---------- prototypes */

s_render_structure_built_geometry *render_structure_get_built_geometry(long scene_type);
bool render_structure_find_mirror(render_camera const *camera, render_projection const *projection, long camera_cluster_index, render_mirror *mirror);
void render_structure_build_visible_geometry(long depth_range);
void render_structure_build_lit_geometry(void);
void render_structure(long scene_type, void (*begin_proc)(void), bool (*begin_cluster_proc)(structure_cluster const *, structure_cluster_data const *), bool (*begin_part_proc)(structure_cluster const *, structure_cluster_data const *, geometry_part const *), void (*render_strip_proc)(structure_cluster const *, structure_cluster_data const *, geometry_part const *, long, unsigned short const *, long), void (*end_part_proc)(structure_cluster const *, structure_cluster_data const *, geometry_part const *), void (*end_cluster_proc)(structure_cluster const *, structure_cluster_data const *), void (*end_proc)(void));
long render_structure_get_clusters(long scene_type, long maximum_cluster_count, long *out_cluster_count, long *out_cluster_first_subcluster_indices, unsigned long const **out_subcluster_rendered_bitvector, unsigned long const **out_subcluster_carmack_reverse_bitvector);
void structure_material_enumerate_strip_sections(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long const *section_bitvector, structure_material_strip_section_proc proc, void *user_data);

/* ---------- globals */

extern s_render_structure_globals render_structure_globals;

#endif // __RENDER_STRUCTURE_H__
