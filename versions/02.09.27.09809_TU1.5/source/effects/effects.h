#ifndef __EFFECTS_H__
#define __EFFECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage_owner.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_effect_creation_flags
{
	_effect_creation_create_attached_bit = 0,
	_effect_creation_create_looping_bit,
	_effect_creation_create_deterministic_bit,
	_effect_creation_lighting_sampled_bit,
	k_effect_creation_flag_count
};

enum e_effect_deterministic
{
	_effect_not_deterministic = 0,
	_effect_deterministic
};

/* What build_common_effect_vectors makes. */
enum
{
	_common_effect_vector_normal = 0,
	_common_effect_vector_forward,
	_common_effect_vector_backward,
	_common_effect_vector_reflection,
	_common_effect_vector_gravity,
	_common_effect_vector_up,
	k_common_effect_vector_count
};

/* What build_gravity_effect_vectors makes. */
enum
{
	_gravity_effect_vector_gravity = 0,
	_gravity_effect_vector_up,
	k_gravity_effect_vector_count
};

enum e_match_all_markers
{
	_match_normal_markers = 0,
	_match_all_markers
};

/* ---------- forward declarations */

enum string_id;
class c_particle_system;
class c_particle_system_definition;
struct collision_result;
struct real_matrix4x3;
struct s_damage_owner;
union real_point2d;
union real_point3d;
union real_vector3d;

/* ---------- types */

struct effects_information
{
	short effect_count;
	short location_count;
	short active_effect_count;
};

struct effect_vector_field
{
	void *identifier;
	void (*translational)(real_vector3d *, real_point3d const *, void *);
	void (*angular)(real_vector3d *, real_point3d const *, void *);
};

struct s_effect_vector
{
	real_point3d position;
	real_vector3d forward;
	string_id name;
};

struct s_effect_creation_data
{
	c_flags<e_effect_creation_flags, unsigned long, k_effect_creation_flag_count> flags;
	long definition_index;
	long object_index;
	s_damage_owner damage_owner;
	short node_index;
	s_effect_vector const *effect_vectors;
	long effect_vector_count;
	real_vector3d translational_velocity;
	string_id input_marker_name;
	string_id scale_a_function_reference;
	string_id scale_b_function_reference;
	short change_color_reference;
	real scale_a;
	real scale_b;
	real_rgb_color const *color;
	effect_vector_field const *impulse_field;
	real_point2d const *impact_size;
	unsigned long lightmap_color;
	unsigned long diffuse_texture_color;
	collision_result *collision;
};

/* ---------- prototypes */

void effects_initialize(void);
void effects_dispose(void);
void effects_initialize_for_new_map(void);
void effects_dispose_from_old_map(void);
void effects_reset(void);
void effects_initialize_for_new_structure_bsp(void);
c_particle_system *effect_get_system(long effect_index);
c_particle_system *effect_get_next_system(c_particle_system *particle_system);
void effects_dispose_from_old_structure_bsp(void);
void build_gravity_effect_vectors(real_point3d const *point, s_effect_vector *const effect_vectors);
long effect_new_from_point_vector(long definition_index, real_point3d const *point, real_vector3d const *forward, real_vector3d const *normal, e_match_all_markers match_all_markers, e_effect_deterministic deterministic);
long effect_new_attached_from_marker_name(long definition_index, s_damage_owner const *damage_owner, long object_index, short node_index, string_id marker_name, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field);
void effect_creation_data_initialize_from_markers(s_effect_creation_data *creation_data, long definition_index, long marker_count, s_effect_vector const *effect_vectors, e_effect_deterministic deterministic);
long effect_new_unattached_from_markers_ex(long definition_index, s_damage_owner const *damage_owner, string_id marker_name, real_vector3d const *translational_velocity, long marker_count, s_effect_vector const *effect_vectors, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field, e_effect_deterministic deterministic);
long effect_new_unattached_from_markers(long definition_index, s_damage_owner const *damage_owner, real_vector3d const *translational_velocity, long marker_count, s_effect_vector const *effect_vectors, real scale, e_effect_deterministic deterministic);
void effects_render(long user_index);
void effects_ui_render(long user_index);
void effects_update(void);
void effects_update_render(real dt);
void effects_notify_first_person(long user_index, long object_index, bool first_person);
bool dangerous_effects_near_player(void);
bool effect_particle_system_cache_free_space(long effect_index);
void effect_particle_system_cache_add(long effect_index, c_particle_system_definition const *particle_system_definition, long particle_system_index);
void effect_particle_system_cache_remove(long effect_index, long particle_system_index);
void effect_add_particle_system(long effect_index, long particle_system_index);
void effect_remove_particle_system(long effect_index, long particle_system_index);
bool effect_get_first_person(long location_datum_index);
long effect_get_first_person_user_index(long effect_index);
bool effect_attached_to_user(long effect_index, long user_index);
bool effect_get_visible(long effect_index);
bool effect_get_valid(long effect_index);
real effect_get_scale_a(long effect_index);
real effect_get_scale_b(long effect_index);
real_point2d const *effect_get_impact_size(long effect_index);
real_vector3d const *effect_get_velocity(long effect_index);
bool effect_ping_from_impact(long effect_index, real scale_a, real scale_b, real_matrix4x3 const *location_matrix, real_vector3d const *impact_velocity, real_point2d const *impact_size);
bool user_is_first_person(long user_index);
c_particle_system_definition const *effect_get_particle_system_definition(long effect_index, long event_index, long particle_system_index);
void effects_object_model_state_changed(long object_index);
bool effect_update_attached_sound(long effect_index, real_point3d *out_position, real_vector3d *out_direction, real *out_scale);
void effects_handle_deleted_object(long deleted_object_index);
void effects_handle_tag_changes(void);
void effects_information_get(effects_information *information);
void effect_creation_data_initialize(s_effect_creation_data *effect_creation_data);
long effect_new_from_creation_data(s_effect_creation_data *creation_data);
void build_common_effect_vectors(real_point3d const *point, real_vector3d const *forward, real_vector3d const *normal, s_effect_vector *effect_vectors);
void effect_stop(long effect_index, bool and_delete);
long effect_new_from_object(long definition_index, s_damage_owner const *damage_owner, long object_index, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field);
bool effect_delete(long effect_index);
bool effect_ping(long effect_index, long effect_definition_index);
long effect_new_looping(long definition_index, long object_index, string_id scale_a_function_reference, string_id scale_b_function_reference, short change_color_reference);
long effect_new_attached_from_markers(long definition_index, s_damage_owner const *damage_owner, long object_index, short node_index, short marker_count, s_effect_vector const *effect_vectors, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field, bool looping);
long effect_new_unattached_from_markers_lite(long definition_index, s_damage_owner const *damage_owner, long marker_count, s_effect_vector const *effect_vectors, e_effect_deterministic deterministic);

/* ---------- globals */

extern s_data_array *effect_data;
extern s_data_array *effect_location_data;
extern bool effects_enable;
extern bool effects_corpse_nonviolent;
extern bool debug_effects_play_distances;
extern bool debug_effects_nonviolent;
extern bool debug_effects_locations;
extern bool debug_effects_allocation;

#endif // __EFFECTS_H__
