#ifndef __SHADERS_H__
#define __SHADERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/shader_definitions.h"
#include "tag_files/string_ids.h"

/* ---------- forward declarations */

struct real_matrix4x3;
struct s_shader_runtime_constant;

/* ---------- prototypes */

s_shader_parameter const *shader_get_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name);
s_shader_template_parameter const *shader_template_get_default_parameter_by_name(long shader_template_index, long parameter_type, string_id parameter_name);
void const *shader_get_parameter_address_by_name(tag_block const *shader_parameters, long shader_template_index, long parameter_type, string_id parameter_name);
string_id shader_template_get_property_name(long shader_template_index, long property_type);
void shader_get_bitmap_tag_indices(long shader_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices);
bool shader_get_bitmap_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, long *bitmap_group_index);
bool shader_get_value_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, real *result);
bool shader_get_color_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, real_rgb_color *result);
bool shader_get_value_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real *result);
bool shader_get_color_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real_rgb_color *result);
void shader_get_property(tag_block const *shader_parameter_block, long shader_template_index, long parameter_type, long property_type, void *result);
long shader_find_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name);
long shader_template_find_default_parameter_by_name(long shader_template_index, long parameter_type, string_id parameter_name, long *category_index);
long shader_pass_find_default_parameter_by_name(long shader_pass_index, long parameter_type, string_id parameter_name);
bool shader_get_bitmap_animation_xform_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real_matrix4x3 *bitmap_xform);
long shader_build_runtime_constants(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, bool vs_ps, s_shader_runtime_constant *runtime_constants);
#ifdef TAG_BUILD
bool shader_transparency_from_path(char const *tag_path);
#endif

#ifdef TAG_BUILD
bool shader_transparency_from_template(long shader_template_index);
#endif

#endif // __SHADERS_H__
