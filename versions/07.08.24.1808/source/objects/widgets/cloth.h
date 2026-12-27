#ifndef __CLOTH_H__
#define __CLOTH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_cloths = 8,
	k_maximum_vertices_per_cloth = 128,
#ifdef TAG_BUILD
	k_maximum_indices_per_cloth = 768,
	k_maximum_links_per_cloth = 640,
#endif
	k_maximum_attachments_per_cloth = 6
};

/* cloth_definition.flags */
enum
{
	_cloth_doesnt_use_wind_bit = 0,
	_cloth_uses_grid_attach_top_bit,
	k_number_of_cloth_flags
};

/* ---------- forward declarations */

struct s_data_array;
struct s_rendered_geometry;

/* ---------- types */

struct cloth_properties
{
	short integration_type;
	short number_iterations;
	real gravity_multiplier;
	real drag;
	real wind_scale;
	real wind_flappiness_scale;
	real longest_relative_rod;
	real pad[6];
};

struct cloth_vertex_definition
{
	real_point3d initial_position;
	real_point2d uvs;
};

struct cloth_index_definition
{
	short index;
};

struct cloth_link_definition
{
	unsigned long attachment_bits;
	short indices[2];
	real default_distance;
	real damping_multiplier;
};

struct cloth_definition
{
	unsigned long flags;
	string_id marker_attach_name;
	tag_reference shader;
	short grid[2];
	real grid_spacing[2];
	cloth_properties properties;
	tag_block vertices;
	tag_block indices;
	tag_block strip_indices;
	tag_block links;
};

/* ---------- prototypes */

void cloth_update(real dt);
long cloth_new(long cloth_definition_index, long object_index);
void cloth_delete(long cloth_datum_index);
void cloth_initialize(void);
void cloth_initialize_for_new_map(void);
void cloth_dispose_from_old_map(void);
void cloth_dispose(void);
long cloth_get_shader_index(long cloth_datum_index);
void cloth_render_submit(short list_index, long cloth_datum_index);
void cloth_render_opaque(long shader_index, short list_index, long level_of_detail, long render_layer, long pass_index, long cloth_datum_index, s_rendered_geometry const *rendered_geometry);
void cloth_render_transparent(byte *user_data);
void cloth_render(long object_index, long cloth_datum_index);

/* ---------- globals */

extern s_data_array *cloth_data;
extern bool render_debug_cloth;

#endif // __CLOTH_H__
