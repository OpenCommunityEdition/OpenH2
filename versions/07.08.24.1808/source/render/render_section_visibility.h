#ifndef __RENDER_SECTION_VISIBILITY_H__
#define __RENDER_SECTION_VISIBILITY_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

enum e_collection_type;
struct geometry_section;
struct geometry_section_info;

/* ---------- types */

struct render_part_info
{
	long shader_index;
	real_point3d position;
	real zsort_offset;
	bool sort_plane_valid;
	real_plane3d sort_plane;
	real lod_mipmap_magic_number;
};

/* ---------- prototypes */

void render_section_visibility_compute(void);
bool render_section_visibility_model_group_is_first_person(long model_group_index);
geometry_section_info *render_visible_geometry_get_geometry_section_info(short array_index, bool instanced_geometry);
void render_section_visibility_create_section_render_primitives(e_collection_type collection_type, long section_flags, long model_group_index);
void render_section_visibility_create_group_render_primitives(e_collection_type collection_type, long section_flags, long model_group_index, unsigned long layer_mask, unsigned long additional_layers, unsigned long camouflaged_layer_mask, unsigned long camouflaged_additional_layers, bool use_section_effect);
geometry_section *render_visible_geometry_get_geometry_section(short array_index, bool instanced_geometry, bool load);
bool render_visible_geometry_get_geometry_section_part_info(short array_index, short part_index, short region_index, render_part_info *part_info);
bool render_visible_geometry_part_is_visible(long array_index, long part_index, unsigned long *subpart_bitvector);

/* ---------- globals */

extern bool visibility_debug_allow_part_mopp;

#endif // __RENDER_SECTION_VISIBILITY_H__
