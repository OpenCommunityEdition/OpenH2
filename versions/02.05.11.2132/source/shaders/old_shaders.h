#ifndef __OLD_SHADERS_H__
#define __OLD_SHADERS_H__
#pragma once

/* ---------- types */

union real_rgb_color;
union real_vector4d;
struct render_animation;
struct shader;
struct shader_texture_animation;

/* ---------- prototypes */

bool shader_is_mirror(shader *shader);
bool shader_is_destructable(shader *shader);
bool shader_is_double_sided(shader *shader);
bool shader_is_decal(shader const *shader);
bool shader_is_water_decal(shader const *shader);
bool shader_ignores_effect(shader const *shader);
short shader_type_from_tag(unsigned long group_tag);
char const *shader_name_from_type(short shader_type);
bool shader_type_is_transparent(short shader_type);
bool shader_type_is_lightmapped(short shader_type);
bool shader_type_is_vertex_lit(short shader_type);
bool shader_type_is_valid_for_environment(short shader_type);
bool shader_type_is_valid_for_model(short shader_type);
bool shader_type_is_valid_for_modifier(short shader_type);
void shader_texture_animation_evaluate(shader_texture_animation const *texture_animation, render_animation const *render_animation, real u_scale, real v_scale, real u_offset, real v_offset, real r_offset, real time_value, real_vector4d *u_transform_reference, real_vector4d *v_transform_reference);
void shader_environment_texture_animation_evaluate(shader const *shader, real time_value, real *u_offset, real *v_offset);
bool shader_stencilshadow_get_environment_map_properties(long shader_index, long *out_environment_map_index, real_rgb_color *out_perpendicular_color, real *out_perpendicular_brightness, real_rgb_color *out_parallel_color, real *out_parallel_brightness);
void numeric_countdown_timer_set(long milliseconds, bool auto_start);
short numeric_countdown_timer_get(short digit_index);
void numeric_countdown_timer_stop(void);
void numeric_countdown_timer_restart(void);
void numeric_countdown_timer_update(void);

#ifdef TAG_BUILD
short shader_type_from_tag(unsigned long group_tag);
short shader_get_permutation_from_name(char const *name, char *base_name);
char const *shader_name_from_type(short shader_type);
#endif

#endif // __OLD_SHADERS_H__
