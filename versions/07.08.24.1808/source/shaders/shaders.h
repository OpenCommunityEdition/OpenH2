#ifndef __SHADERS_H__
#define __SHADERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/shader_definitions.h"

/* ---------- forward declarations */

struct s_shader_light_response_definition;

/* ---------- prototypes */

long shader_postprocess_layer_to_render_layer(long postprocess_layer);
s_shader_light_response_definition const *shader_get_light_response_definition(long shader_template_index, long light_response_index);
s_shader_parameter const *shader_get_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name);
s_shader_template_parameter const *shader_template_get_default_parameter_by_name(long shader_template_index, long parameter_type, string_id parameter_name);
void const *shader_get_parameter_address_by_name(tag_block const *shader_parameter_block, long shader_template_index, long parameter_type, string_id parameter_name);
string_id shader_template_get_property_name(long shader_template_index, long property_type);
#ifdef TAG_BUILD
bool shader_transparency_from_template(long shader_template_index);
bool shader_transparency_from_path(char const *tag_path);
long shader_bitmap_type_from_texture_mode(long texture_mode);
#endif
void shader_get_bitmap_tag_indices(long shader_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices);
bool shader_get_bitmap_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, long *bitmap_group_index);
bool shader_get_value_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, real *result);
bool shader_get_color_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, real_rgb_color *result);
bool shader_get_value_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real *result);
bool shader_get_color_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real_rgb_color *result);
void shader_get_property(tag_block const *shader_parameter_block, long shader_template_index, long parameter_type, long property_type, void *result);
bool shader_get_bitmap_2D_animation_slope(long shader_index, e_shader_bitmap_property property, real *output_u, real *output_v);
unsigned long shader_evaluate_bitmap_animation(s_shader_parameter const *parameter, real bitmap_scale, long component_mask, real time, real_matrix4x3 *bitmap_xform, real_vector4d *result);
long shader_find_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name);
long shader_template_find_default_parameter_by_name(long shader_template_index, long parameter_type, string_id parameter_name, long *category_index);
long shader_pass_find_default_parameter_by_name(long shader_pass_index, long parameter_type, string_id parameter_name);
long shader_runtime_bitmap_type_from_texture_extern(long texture_extern);

#ifdef TAG_BUILD
bool shader_transparency_from_path(char const *tag_path);
#endif

#endif // __SHADERS_H__
