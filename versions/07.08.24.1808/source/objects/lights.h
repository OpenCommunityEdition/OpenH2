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

/* light_datum.flags */
enum
{
	_light_dynamic_bit = 0,
	_light_active_bit,
	_light_uses_ray_stepping_bit,
	_light_connected_to_map_bit,
	_light_has_duration_bit,
	_light_cinematic_only_bit,
	k_light_flag_count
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
	MAXIMUM_LIGHTS_PER_MAP = 350
};

/* ---------- macros */

#define light_get(index) (DATUM_GET(light_data, index, light_datum))

/* ---------- forward declarations */

enum string_id;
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
	real_vector2d gel_translation;
	real shadow_fade;
	real shadow_quality_fade;
	real illumination_fade;
	real specular_fade;
	real shadow_tap_fade;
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

struct light_datum
{
	short identifier;
	word flags;
	long definition_index;
	long scenario_light_index;
	long marker;
	long first_cluster_reference_index;
	long creation_time;
	real_point3d bounding_center;
	real bounding_radius;
	real_point3d lod_sphere_center;
	real lod_sphere_radius;
	real_point3d origin;
	location location;
	long attached_object_index;
	string_id object_function_reference;
	short object_attachment_index;
	short object_change_color_reference;
	long unattached_object_index;
	short object_node_index;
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
void lights_delete_all(void);
bool lights_enable(bool enable);
long light_new_attached(long definition_index, long object_index, short object_attachment_index, string_id object_function_reference, short object_change_color_reference);
long light_new_unattached(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale);
void light_delete(long light_index);
bool light_find_valid_point(real_point3d const *position, real_point3d const *target_position, real_point3d *out_valid_position, real *out_offset_distance);
bool light_update_from_scenario(long scenario_light_index);
void light_deleted_from_scenario(long scenario_light_index);
void lights_place(long game_mode);
real light_get_fade_distance_value(real_point3d const *center, real radius, long light_definition_fade_setting, real fade_range, real const *fade_distances);
void light_compute_animation(unsigned long seed, light_animation_parameters const *animation_parameters, real scale, real *animation_brightness, real_rgb_color *animation_color, real_vector2d *animation_gel_translation);
void lights_update(void);
void lights_prepare_for_window(void);
bool light_is_static_light(long light_index);
long lights_get_static_light_count(void);
void lights_handle_deleted_object(long object_index);
long lights_unattached_connect_to_object(long object_index, bool disconnect, bool reconnect);
bool game_can_use_flashlights(void);
real game_flashlight_magnitude(void);
void game_can_use_flashlights_set(bool state);
void light_get_geometry_from_definition(light_definition const *definition, light_geometry *geometry);
void light_get_geometry_from_scenario(light_definition const *definition, s_scenario_light const *scenario_light, light_geometry *geometry);
void light_get_geometry(long light_index, light_geometry *geometry);
bool light_geometry_is_valid(char const *light_name, light_definition const *light_definition, light_geometry const *geometry);
void light_build_intermediate_geometry(light_state const *state, light_definition const *definition, light_geometry *geometry);
void light_render_debug_projection(visibility_projection *projection, real_argb_color const *color);
void light_build_visibility_projections(light_state const *state, light_geometry const *geometry, visibility_projection *projections, short *projection_count);
void light_reconnect_to_map(long light_index);
bool light_is_connected_to_map(long light_index);
short light_get_first_cluster(light_cluster_iterator *iterator, long light_index);
short light_get_next_cluster(light_cluster_iterator *iterator, long light_index);
long lights_iterate_first_index(void);
long lights_iterate_next_index(long light_index);
void light_get_lod_sphere(long light_index, real_point3d *position, real *radius);
void light_disconnect_from_map(long light_index);
void lights_submit_lens_flares(void);
void render_debug_light(long debug_light_type, long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry);
long light_index_from_name_index(short name_index);
bool light_build_render_geometry(long light_index, light_geometry *geometry, bool respect_game_engine, bool *geometry_initialized);
long cluster_get_first_light(long *state, long cluster_index);
long cluster_get_next_light(long *state);
void light_marker_begin(void);
void light_marker_end(void);
bool light_mark(long light_index);
bool light_unmarked(long light_index);
bool light_potentially_visible(long light_index);
void light_get_bounding_sphere(long light_index, real_point3d *position, real *radius);
long lights_get_first_person_light_indices_for_window(long window_index, long *first_person_light_indices, long maximum_light_count);

/* ---------- globals */

extern s_data_array *light_data;
extern bool light_debug_local_light_basis;

#endif // __LIGHTS_H__
