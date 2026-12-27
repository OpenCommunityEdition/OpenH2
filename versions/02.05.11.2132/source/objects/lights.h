#ifndef __LIGHTS_H__
#define __LIGHTS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/light_definitions.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* point_light.flags */
enum
{
	_point_light_dynamic_bit = 0,
	_point_light_connects_to_map_bit,
	_point_light_uses_ray_stepping_bit,
	_point_light_connected_to_map_bit,
	_point_light_attached_to_first_person_weapon_bit,
	_point_light_has_duration_bit,
	NUMBER_OF_POINT_LIGHT_FLAGS
};

enum
{
	_debug_light_normal = 0,
	_debug_light_simple,
	_debug_light_outside_map,
	NUMBER_OF_DEBUG_LIGHT_TYPES
};

enum
{
	MAXIMUM_LIGHTS_PER_MAP = 896
};

/* ---------- macros */

#define light_get(index) (DATUM_GET(light_data, index, point_light))

/* ---------- forward declarations */

struct cluster_partition;
struct s_data_array;
struct s_scenario_light;
struct visibility_projection;

/* ---------- types */

struct light_state
{
	real_point3d position;
	real_point3d target_position;
	real offset_origin_distance;
	real_point3d offset_origin;
	real_vector3d forward;
	real_vector3d up;
	real size_modifier;
	real fade;
	real maximum_scale;
	real current_scale;
	real_rgb_color diffuse_color;
	real_rgb_color specular_color;
	real brightness;
	real bloom;
	real shadow_fade;
	real illumination_fade;
};

struct light_intermediate_spherical_geometry
{
	bool valid;
	real diffuse_radius;
	real specular_radius;
	real maximum_radius;
};

struct light_intermediate_frustum_geometry
{
	bool valid;
	real_vector3d skew;
	real length;
	real_vector2d projection;
	real inverse_aspect;
	real_vector2d size;
	real falloff_distance;
	real cutoff_distance;
	real_vector2d cutoff_size;
	real_point3d cutoff_position;
};

struct light_intermediate_geometry
{
	bool valid;
	real_vector3d basis_right;
	real origin_offset;
	real_point3d origin;

	union
	{
		light_intermediate_frustum_geometry frustum;
		light_intermediate_spherical_geometry spherical;
	};
};

struct light_geometry
{
	long geometry_type;

	union
	{
		light_geometry_spherical_parameters spherical;
		light_geometry_frustum_parameters frustum;
	};

	light_intermediate_geometry intermediate;
};

struct point_light
{
	short identifier;
	word flags;
	long definition_index;
	long scenario_light_index;
	long rasterizer_light_index;
	long marker;
	long first_cluster_reference_index;
	long creation_time;
	real_point3d bounding_center;
	real bounding_radius;
	real_point3d origin;
	location location;
	long object_index;
	short object_attachment_index;
	short object_function_index;
	short object_change_color_index;
	short node_index;
	real_point3d node_relative_position;
	real_vector3d node_relative_forward;
	real_vector3d node_relative_up;
	light_state state;
	long precomputed_structure_visibility_block_index;
};

struct light_cluster_iterator
{
	cluster_partition const *cluster_partition;
	long reference_index;
};

/* ---------- prototypes */

void lights_initialize(void);
void lights_dispose(void);
void lights_initialize_for_new_map(void);
void lights_dispose_from_old_map(void);
s_data_array *lights_get_data_array(void);
void lights_initialize_for_new_structure_bsp(void);
void lights_dispose_from_old_structure_bsp(void);
bool lights_enable(bool enable);
long light_new_attached(long definition_index, long object_index, short object_attachment_index, short object_function_index, short object_change_color_index);
long light_new_unattached(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale);
void light_delete(long light_index);
bool light_update_from_scenario(long scenario_light_index);
void light_deleted_from_scenario(long scenario_light_index);
void lights_place(long game_mode);
real light_get_fade_distance_value(real_point3d const *center, real radius, long light_definition_fade_setting, real fade_range, real const *fade_distances);
void lights_update(void);
bool light_is_static_light(long object_type);
long lights_get_static_light_count(void);
void light_get_geometry_from_definition(light_definition const *definition, light_geometry *geometry);
void light_get_geometry_from_scenario(light_definition const *definition, s_scenario_light const *scenario_light, light_geometry *geometry);
void light_get_geometry(long light_index, light_geometry *geometry);
bool light_geometry_is_valid(char const *light_name, light_definition const *light_definition, light_geometry const *geometry);
void light_build_intermediate_geometry(light_state const *state, light_definition const *definition, light_geometry *geometry);
void light_render_debug_projection(visibility_projection *projection, real_argb_color const *color);
void light_build_visibility_projections(light_state const *state, light_geometry const *geometry, visibility_projection *projections, long *projection_count);
void light_reconnect_to_map(long light_index);
short light_get_first_cluster(light_cluster_iterator *iterator, long light_index);
short light_get_next_cluster(light_cluster_iterator *iterator, long light_index);
long lights_iterate_first_index(void);
long lights_iterate_next_index(long light_index);
void light_disconnect_from_map(long light_index);
void lights_submit_lens_flares(void);
void render_debug_light(long debug_light_type, long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry);
bool light_build_render_geometry(long light_index, light_geometry *geometry, bool respect_game_engine);
long cluster_get_first_light(long *state, long cluster_index);
long cluster_get_next_light(long *state);
void light_marker_begin(void);
void light_marker_end(void);
bool light_mark(long light_index);
bool light_unmarked(long light_index);
void light_get_bounding_sphere(long light_index, real_point3d *position, real *radius);

/* ---------- globals */

extern s_data_array *light_data;

#endif // __LIGHTS_H__
