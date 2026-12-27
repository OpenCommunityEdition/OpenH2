#ifndef __RASTERIZER_XBOX_VISIBLE_SECTION_H__
#define __RASTERIZER_XBOX_VISIBLE_SECTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"

/* ---------- forward declarations */

struct s_rendered_geometry;

/* ---------- prototypes */

inline bool rasterizer_vertex_shader_classification_exists(long vertex_shader_index, unsigned long classification_index);
bool rasterizer_visible_section_part_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *rendered_geometry);
void rasterizer_visible_section_part_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);

/* ---------- inline functions */

inline bool rasterizer_vertex_shader_classification_exists(
	long vertex_shader_index,
	unsigned long classification_index)
{
	return vertex_shader_index != NONE && c_vertex_shader_definition::get(vertex_shader_index)->get_classification_exists(classification_index);
}

#endif // __RASTERIZER_XBOX_VISIBLE_SECTION_H__
