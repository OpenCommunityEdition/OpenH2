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
	_distant_lighting_use_input_vector_bit,
	NUMBER_OF_STATIC_LIGHTING_FLAGS
};

enum
{
	_distant_lighting_result_success = 0,
	_distant_lighting_result_temporary_failure,
	_distant_lighting_result_failure,
	_distant_lighting_result_hit_but_failure,
	k_distant_lighting_result_count
};

/* ---------- types */

/* Precomputed lighting of an object that asks for it, in the structure bsp. */
struct s_object_fake_lightprobe
{
	c_object_identifier object_identifier;
	render_lighting lighting;
};

/* ---------- forward declarations */

struct collision_result;
struct geometry_lightmap_lookup;
struct s_global_lighting_variables;

/* ---------- prototypes */

real object_get_self_illumination(long object_index);
void light_particle(real_point3d const *point, real_rgb_color *light_color, real_rgb_color *diffuse_color, bool block);
bool lights_prepare_for_object_static(long object_index, bool ignore_non_prt_objects, render_radiosity *radiosity);
void object_lights_setup_fake_lightprobe(long object_index, s_object_fake_lightprobe *fake_lightprobe);
long lights_distant_lighting_from_geometry(geometry_lightmap_lookup &geometry, render_radiosity *radiosity, unsigned long flags, bool ignore_transparent_surfaces);
long lights_distant_lighting_at_point(long flags, long object_index, bool ignore_non_prt_objects, real_point3d const *position, render_radiosity *radiosity, real_vector3d *override_direction);
long lights_distant_lighting_from_collision(collision_result const *collision, render_radiosity *radiosity);
long sample_lightmap_color(long flags, long bitmap_index, long palette_index, real u, real v, real_rgb_color *lightmap_color, real *accuracy);
bool get_chocolate_mountain_lighting(long flags, long object_type, render_radiosity *radiosity, render_lighting *lighting, real_rgb_color *diffuse_color, real_rgb_color *lightmap_color, s_global_lighting_variables *global_lighting);
void build_distant_lights(long flags, long object_type, render_radiosity *radiosity, render_lighting *lighting);
void find_lights_for_object_in_cluster(long object_index, long cluster_index, real_point3d const *point, real radius, long *light_indices, real *light_brightnesses, real *light_attenuations, long *light_count, long maximum_count);
void object_lights_debug_render(void);
void lightmap_sample_debug_spray_proc(collision_result *collision, void *userdata);
bool lightmap_sample_at_collision(collision_result const *collision, real_rgb_color *lightmap_color);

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
extern bool object_light_new;
extern real object_light_ambient_brightness;
extern real object_light_primary_brightness;
extern real object_light_secondary_brightness;
extern real object_light_primary_exclusion_cone_lower_bound;
extern real object_light_primary_exclusion_cone_upper_bound;
extern real object_light_secondary_exclusion_cone_lower_bound;
extern real object_light_secondary_exclusion_cone_upper_bound;
extern real object_light_secondary_rotation;
extern bool debug_lightmap_sampling;
extern bool debug_object_lights;

#endif // __OBJECT_LIGHTS_H__
