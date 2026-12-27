#ifndef __OBJECTS_H__
#define __OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_navigator.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define OBJECTS_H "..\\..\\source\\objects\\objects.h"

enum
{
	MAXIMUM_OBJECTS_PER_MAP = 2048,
	k_maximum_objects_per_map = MAXIMUM_OBJECTS_PER_MAP
};

enum
{
	_object_header_active_bit = 0,
	_object_header_collideable_bit,
	_object_header_being_created_bit,
	_object_header_being_deleted_bit,
	_object_header_do_not_update_bit,
	_object_header_connected_to_map_bit,
	_object_header_automatically_deactivate_bit,
	_object_header_child_bit,
	NUMBER_OF_OBJECT_HEADER_FLAGS
};

enum
{
	_object_mask_biped = FLAG(_object_type_biped),
	_object_mask_vehicle = FLAG(_object_type_vehicle),
	_object_mask_weapon = FLAG(_object_type_weapon),
	_object_mask_equipment = FLAG(_object_type_equipment),
	_object_mask_garbage = FLAG(_object_type_garbage),
	_object_mask_scenery = FLAG(_object_type_scenery),
	_object_mask_machine = FLAG(_object_type_machine),
	_object_mask_control = FLAG(_object_type_control),
	_object_mask_light_fixture = FLAG(_object_type_light_fixture),
	_object_mask_sound_scenery = FLAG(_object_type_sound_scenery),
	_object_mask_projectile = FLAG(_object_type_projectile),

	_object_mask_unit = _object_mask_biped | _object_mask_vehicle,
	_object_mask_item = _object_mask_weapon | _object_mask_equipment | _object_mask_garbage,
	_object_mask_device = _object_mask_machine | _object_mask_control | _object_mask_light_fixture,
	_object_mask_cannot_interpolate = _object_mask_projectile | _object_mask_scenery | _object_mask_device | _object_mask_sound_scenery,
	_object_mask_all = NONE
};

/* _object_datum.flags */
enum
{
	_object_hidden_bit = 0,
	_object_on_ground_bit,
	_object_on_media_bit,
	_object_partially_under_media_bit,
	_object_wholly_under_media_bit,
	_object_at_rest_bit,
	_object_child_locations_invalid_bit,
	_object_animates_automatically_bit,
	_object_has_attached_lights_bit,
	_object_has_attached_shader_bit,
	_object_has_attached_looping_sounds_bit,
	_object_in_limbo_bit,
	_object_connected_to_map_bit,
	_object_mirrored_bit,
	_object_dynamic_lighting_recompute_bit,
	_object_static_lighting_recompute_bit,
	_object_static_lighting_raycast_sideways_bit,
	_object_garbage_bit,
	_object_cannot_be_garbage_bit,
	_object_shadowless_bit,
	_object_deleted_when_deactivated_bit,
	_object_cannot_be_activated_bit,
	_object_outside_of_map_bit,
	_object_cinematic_lod_bit,
	_object_cinematic_collision_bit,
	_object_do_not_recompute_node_matrices_bit,
	_object_no_collisions_bit,
	_object_static_pathfinding_bit,
	_object_reconnect_when_moved_bit,
	NUMBER_OF_OBJECT_DATA_FLAGS
};

/* _object_datum.damage_flags */
enum
{
	_object_passed_body_damage_threshold_bit = 0,
	_object_passed_shield_damage_threshold_bit,
	_object_dead_bit,
	_object_shield_depleted_bit,
	_object_shield_over_charging_bit,
	_object_die_act_of_god_bit,
	_object_die_act_of_god_silent_bit,
	_object_melee_attack_inhibited_bit,
	_object_ranged_attack_inhibited_bit,
	_object_walking_inhibited_bit,
	_object_cannot_hold_weapon_bit,
	_object_cannot_take_damage_bit,
	_object_shield_charging_bit,
	_object_die_act_of_god_no_statistics_bit,
	_object_shield_damage_scripted_bit,
	NUMBER_OF_OBJECT_DAMAGE_FLAGS
};

/* object_placement_data.flags */
enum
{
	_new_object_mirrored_bit = 0,
	_new_object_never_automatically_delete_bit,
	NUMBER_OF_NEW_OBJECT_DATA_FLAGS
};

/* s_object_attachment.attachment_type */
enum
{
	_object_attachment_type_light = 0,
	_object_attachment_type_looping_sound,
	_object_attachment_type_effect,
	_object_attachment_type_contrail,
	_object_attachment_type_particle_system,
	NUMBER_OF_OBJECT_ATTACHMENT_TYPES
};

enum
{
	MAXIMUM_MARKERS_PER_OBJECT = 64
};

/* For objects_in_sphere. */
enum
{
	_object_class_collideable = 0,
	_object_class_noncollideable = 1
};

/* ---------- forward declarations */

enum string_id;
class hkRigidBody;
struct cluster_partition;
struct object_marker;
struct real_matrix4x3;
struct s_scenario_object;
struct s_scenario_object_permutation;
struct tag_block;
union real_vector3d;

/* ---------- types */

struct objects_information
{
	short object_count;
	short active_object_count;
	real used_memory;
};

struct object_header_block_reference
{
	short size;
	short offset;
};

struct s_rendered_model_storage
{
	/* the group in the upper bits, the rendered model in the lower ones; one for each player window */
	long rendered_model_identifiers[4];
};

/* What follows the definition index in every object. */
struct _object_datum
{
	unsigned long flags;
	long magic_number;
	real_point3d position;
	real_vector3d translational_velocity;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d angular_velocity;
	location location;
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	real scale;
	long scenario_datum_index;
	short type;
	word render_flags;
	short owner_team_index;
	short name_index;
	short idle_ticks;
	short variant_number;
	long owner_player_index;
	long owner_object_index;
	long owner_object_definition_index;
	c_animation2_graph_navigator animation;
	real maximum_body_vitality;
	real maximum_shield_vitality;
	real body_vitality;
	real shield_vitality;
	real current_shield_damage;
	real current_body_damage;
	real recent_shield_damage;
	real recent_body_damage;
	long shield_damage_decay_timer;
	long body_damage_decay_timer;
	short shield_stun_ticks;
	short body_stun_ticks;
	short unknown_e4;
	word damage_flags;
	s_rendered_model_storage rendered_model_storage;
	long first_cluster_reference_index;
	long next_garbage_object_index;
	long next_object_index;
	long first_child_object_index;
	long parent_object_index;
	char parent_node_index;
	byte pad;
	bool force_shield_update;
	byte functions_active_flags;
	real incoming_function_values[NUMBER_OF_INCOMING_OBJECT_FUNCTIONS];
	real outgoing_function_values[NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS];
	char attachment_types[MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT];
	long attachment_indices[MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT];
	long first_widget_index;
	long cached_render_state_index;
	long model_variant_index;
	char region_permutations[MAXIMUM_REGIONS_PER_OBJECT];
	word regions_destroyed_flags;
	short forced_shader_permutation_index;
	byte region_damage[MAXIMUM_REGIONS_PER_OBJECT];
	char region_states[MAXIMUM_REGIONS_PER_OBJECT];
	byte damage_section_responses[MAXIMUM_REGIONS_PER_OBJECT];
	byte damage_section_damage[MAXIMUM_REGIONS_PER_OBJECT];
	real_rgb_color base_change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];
	real_rgb_color outgoing_change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];
	object_header_block_reference original_node_orientations;
	object_header_block_reference node_orientations;
	object_header_block_reference node_matrices;
	real_rectangle3d bounds;
	long unknown_23c;
	hkRigidBody *havok_entity;
};

struct object_datum
{
	long definition_index;
	_object_datum object;
};

struct object_header_datum
{
	short identifier;
	byte flags;
	byte type;
	short cluster_index;
	short data_size;
	object_datum *datum;
};

struct object_placement_data
{
	long definition_index;
	string_id variant_name;
	unsigned long flags;
	long owner_player_index;
	long owner_object_index;
	long owner_object_definition_index;
	long owner_team_index;
	real_point3d position;
	real height;
	real_vector3d translational_velocity;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d angular_velocity;
	real scale;
	real_rgb_color change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];
};

struct object_cluster_iterator
{
	cluster_partition *cluster_partition;
	long reference_index;
};

struct s_object_iterator
{
	unsigned long type_mask;
	unsigned char header_mask;
	short absolute_index;
	long index;
	unsigned long signature;
};

/* ---------- macros */

#ifndef DEBUG
#define object_get_and_verify_type(object_index, valid_type_flags) (DATUM_GET(object_header_data, object_index, object_header_datum)->datum)
#define object_header_block_get(object_index, reference) ((void *)((byte *)object_get(object_index) + (reference)->offset))
#endif

#define object_get(index) ((object_datum *)object_get_and_verify_type(index, _object_mask_all))

#define object_try_and_get(index) ((object_datum *)object_try_and_get_and_verify_type(index, _object_mask_all))

#define object_header_get(index) (DATUM_GET(object_header_data, index, object_header_datum))

/* ---------- prototypes/OBJECTS.CPP */

void objects_initialize(void);
void objects_dispose(void);
void objects_initialize_for_new_map(void);
void objects_dispose_from_old_map(void);
void objects_initialize_for_new_structure_bsp(void);
void objects_dispose_from_old_structure_bsp(void);
void objects_update(void);
void object_activate(long object_index);
void object_deactivate(long object_index);
void object_reset(long object_index);
void object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up);
void object_set_scale(long object_index, real scale, short interpolation_time);
void object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);
void object_translate(long object_index, real_point3d const *new_position, location const *new_location);
void object_placement_data_new(object_placement_data *data, long definition_index, long owner_object_index);
bool object_placement_data_valid(object_placement_data const *data);
long object_new(object_placement_data *data);
void object_delete(long object_index);
void object_delete_immediately(long object_index);
void object_reconnect_to_map(long object_index, location const *location);
void object_disconnect_from_map(long object_index);
bool objects_can_connect_to_map(void);
long cluster_get_first_noncollideable_object(long *reference_index, long cluster_reference);
long cluster_get_next_noncollideable_object(long *reference_index);
long cluster_get_first_collideable_object(long *reference_index, long cluster_reference);
long cluster_get_next_collideable_object(long *reference_index);
short object_get_first_cluster(object_cluster_iterator *iterator, long object_index);
short object_get_next_cluster(object_cluster_iterator *iterator, long object_index);
real_matrix4x3 *object_get_node_matrix(long object_index, short node_index);
real_matrix4x3 *object_get_node_matrices(long object_index);
string_id object_get_attachment_marker_name(long object_index, short attachment_index);
short object_get_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count);
short object_get_markers_by_name(long object_index, char const *name, object_marker *markers, short maximum_marker_count);
void object_attach_to_marker(long parent_object_index, string_id parent_marker_name, long child_object_index, string_id child_marker_name);
void object_align_marker_to_matrix(object_datum *object, object_marker const *child_marker, real_matrix4x3 const *destination_matrix);
void object_attach_to_node(long parent_object_index, long child_object_index, short parent_node_index);
void object_detach(long child_object_index);
bool object_has_node(long object_index, short node_index);
void object_set_automatic_deactivation(long object_index, bool automatic_deactivation);
void object_set_hidden(long object_index, bool hidden);
real_point3d *object_get_origin(long object_index, real_point3d *origin);
void object_get_orientation(long object_index, real_vector3d *forward, real_vector3d *up);
real_matrix4x3 *object_get_world_matrix(long object_index, real_matrix4x3 *matrix);
void object_get_velocities(long object_index, real_vector3d *translational_velocity, real_vector3d *angular_velocity);
location *object_get_location(long object_index, location *location);
void object_start_interpolation(long object_index, short frame_count);
void object_reset_interpolation(long object_index);
void object_offset_interpolation(long object_index, real_vector3d *offset);
void object_set_region_permutation_direct(long object_index, string_id region_name, string_id permutation_name);
long object_get_variant_index(long object_index);
long object_lookup_variant_index_from_name(long object_index, string_id variant_name);
void object_set_model_state(long object_index, long region_index, long model_state);
void object_inverse_kinematics(long hand_object_index, string_id hand_marker_name, long grip_object_index, string_id grip_marker_name, real_matrix4x3 *node_matrices);
bool object_get_function_value(long object_index, short function_index, real *value_reference);
void *object_try_and_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void object_iterator_begin(s_object_iterator *iterator, unsigned long type_mask, unsigned char header_mask);
object_datum *object_iterator_next(s_object_iterator *iterator);
long object_count(long object_type_flags, long object_header_flags);
long object_get_ultimate_parent(long object_index);
bool object_owns_object(long potential_owner_object_index, long potential_owned_object_index);
short objects_in_sphere(unsigned long class_flags, unsigned long type_flags, location const *location, real_point3d const *center, real radius, long *object_indices, short maximum_count);
short objects_in_clusters_by_indices(unsigned long class_flags, short cluster_count, short const *cluster_indices, short maximum_object_count, long *object_indices);
void object_add_scenario_permutation(long object_index, s_scenario_object_permutation *permutation);
long object_new_by_name(short name_index, bool displace_previous_object);
long object_index_from_name_index(short name_index);
void object_set_object_index_for_name_index(short name_index, long object_index);
void objects_fix_for_deleted_object(long deleted_object_index);
void object_set_garbage(long object_index, bool garbage);
void object_set_in_limbo(long object_index, bool in_limbo);
bool object_visible_to_any_player(long object_index);
void garbage_collect_now(void);
void garbage_collect_unsafe(void);
void objects_information_get(objects_information *information);
void object_pvs_activate(long object_index);
void object_pvs_set_object(long object_index);
void object_pvs_set_camera_point(short camera_point_index);
void object_pvs_clear(void);
short objects_get_activating_cluster_index(void);
void object_definition_predict(long definition_index);
void object_predict(long object_index);
void object_cinematic_lod(long object_index, bool beautiful);
void object_cinematic_collision(long object_index, bool beautiful);
void objects_paparazzi(void);
bool object_force_inside_bsp(long object_index, real_point3d const *known_good_point);
bool object_header_block_allocate(long object_index, short block_reference_offset, short size);
void object_export_function_values(long object_index);
void object_compute_node_matrices_recursive(long object_index);
void object_compute_node_matrices(long object_index);
void object_scripting_set_collideable(long object_index, bool collideable);
void object_scripting_set_shield_effect(long object_index, real shield_value, real shield_time);
void objects_scripting_set_scale(long object_index, real scale, short interpolation_frame_count);
void objects_scripting_attach(long parent_object_index, char const *parent_marker_name, long child_object_index, char const *child_marker_name);
void objects_scripting_detach(long parent_object_index, long child_object_index);
void object_scripting_set_velocity(long object_index, real i);
void object_scripting_set_velocity2(long object_index, real i, real j, real k);
bool object_is_or_contains_player(long object_index);
void object_marker_begin(void);
void object_marker_end(void);
bool object_unmarked_function_secondary(long object_index);
bool object_mark_function_secondary(long object_index);
bool object_unmarked_function(long object_index);
bool object_mark_function(long object_index);
void object_render_debug(long object_index);
long object_new_from_scenario(short object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette);
void objects_memory_compact(void);
void objects_garbage_collection(void);
long find_objects_from_point_vector(real_point3d const *position, real_vector3d const *direction, bool (*add_object_function)(long, void *), void *custom_data, long maximum_object_count, long *object_indices);
void objects_dump_memory(void);

inline short object_get_type(long object_index);
inline void object_get_bounding_sphere(long object_index, real_point3d *center, real *radius);

#ifdef DEBUG
void *object_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void *object_header_block_get(long object_index, object_header_block_reference *reference);
#endif

/* ---------- prototypes of other files */

void object_destroy(long object_index);
long object_impulse_sound_new(long object_index, long definition_index, short node_index, real_point3d const *position, real_vector3d const *forward, real scale);

/* ---------- classes */

template<typename t_type>
class c_object_iterator
{
public:
	void begin(unsigned long type_mask, unsigned char header_mask)
	{
		object_iterator_begin(&m_iterator, type_mask, header_mask);
	}

	bool next()
	{
		m_datum = (t_type *)object_iterator_next(&m_iterator);
		return m_datum != NULL;
	}

	long get_index()
	{
		return m_iterator.index;
	}

	t_type *get_datum()
	{
		return m_datum;
	}

private:
	t_type *m_datum;
	s_object_iterator m_iterator;
};

/* ---------- globals */

extern s_data_array *object_header_data;
extern bool debug_objects_names;
extern bool debug_objects_functions;
extern bool debug_objects_position_velocity;
extern bool debug_objects_root_node;
extern bool debug_objects_bounding_spheres;
extern bool debug_objects_collision_models;
extern bool debug_objects_physics_models;
extern bool debug_object_garbage_collection;
extern bool debug_objects_render_models;
extern cluster_partition noncollideable_object_cluster_partition;
extern cluster_partition collideable_object_cluster_partition;
extern bool debug_objects_physics;
extern bool debug_objects_pathfinding_spheres;
extern long global_object_marker_combined;
extern long global_object_marker_primary;
extern long global_object_marker_secondary;
extern bool object_memory_non_gamestate;

/* ---------- inline code */

inline short object_get_type(long object_index)
{
	return object_header_get(object_index)->type;
}

inline void object_get_bounding_sphere(long object_index, real_point3d *center, real *radius)
{
	object_datum const *object = object_get(object_index);

	match_assert(OBJECTS_H, 561, center);
	match_assert(OBJECTS_H, 562, radius);

	*center = object->object.bounding_sphere_center;
	*radius = object->object.bounding_sphere_radius;
}

inline bool object_mark(long object_index)
{
	object_datum *object = object_get(object_index);

	if ((object->object.magic_number & 0x0000FFFF) != global_object_marker_primary)
	{
		object->object.magic_number = (object->object.magic_number & 0xFFFF0000) | global_object_marker_primary;
		return true;
	}
	return false;
}

#endif // __OBJECTS_H__
