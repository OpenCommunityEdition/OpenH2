#ifndef __OBJECT_LIGHTS_H__
#define __OBJECT_LIGHTS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "render/render.h"

/* ---------- constants */

enum
{
	_distant_lighting_raycast_sideways_bit = 0,
	_distant_lighting_block_on_textures_bit,
	_distant_lighting_artificially_bright_bit,
	NUMBER_OF_STATIC_LIGHTING_FLAGS
};

enum
{
	_distant_lighting_result_success = 0,
	_distant_lighting_result_temporary_failure,
	_distant_lighting_result_failure,
	k_distant_lighting_result_count
};

/* ---------- forward declarations */

struct bitmap_data;
struct structure_cluster;
struct structure_cluster_data;
struct structure_lightmap_section;
struct structure_lightmap_section_data;

/* ---------- prototypes */

real object_get_self_illumination(long object_index);
void lights_illumination_at_point(real_point3d const *point, location const *location, real_rgb_color *color);
inline bool sample_lightmap(structure_cluster const *cluster, structure_cluster_data const *cluster_data, structure_lightmap_section const *lightmap_section, structure_lightmap_section_data const *lightmap_section_data, bitmap_data const *bitmap, long triangle_index, real s, real t, real_rgb_color *lightmap_sample, real *fake_sun);
inline void shade_vector2d(real_vector2d const *v0, real_vector2d const *v1, real_vector2d const *v2, real s, real t, real_vector2d *result);
void light_particle(real_point3d const *point, real_rgb_color *light_color, real_rgb_color *diffuse_color, bool block);
bool lights_prepare_for_object_static(long object_index, render_radiosity *radiosity);
void lights_prepare_for_object_dynamic(long object_index, render_lighting *lighting);
long lights_distant_lighting_at_point(long flags, real_point3d const *position, render_radiosity *radiosity);
inline void sample_diffuse_texture(structure_cluster const *cluster, structure_cluster_data const *cluster_data, bitmap_data const *bitmap, long part_index, long strip_index, real s, real t, real_rgb_color *diffuse_sample);
void build_distant_lights(long flags, render_radiosity *radiosity, render_lighting *lighting);

/* ---------- globals */

extern render_lighting const default_object_lighting;

extern real object_light_ambient_base;
extern real object_light_distant_light_base;
extern real object_light_ambient_scale;
extern real object_light_secondary_scale;
extern real object_light_secondary_direction_lerp;
extern real object_light_accuracy_lower_bound;
extern real object_light_accuracy_upper_bound;
extern real object_light_accuracy_exponent;
extern bool object_light_interpolate;
extern real_rgb_color object_light_fake_sun_color;
extern bool debug_object_lights;
extern bool debug_lightmap_sampling;
extern bool object_light_debug_local_light_basis;

/* ---------- inline code */

inline void shade_vector2d(real_vector2d const *v0, real_vector2d const *v1, real_vector2d const *v2, real s, real t, real_vector2d *result)
{
	result->i = shade_scalar(v0->i, v1->i, v2->i, s, t);
	result->j = shade_scalar(v0->j, v1->j, v2->j, s, t);
}

#endif // __OBJECT_LIGHTS_H__
