#ifndef __OBJECTS_H__
#define __OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage_owner.h"
#include "objects/object_types.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define OBJECTS_H "..\\..\\source\\objects\\objects.h"

enum
{
	k_maximum_objects_per_map = 2048,
	NUMBER_OF_OBJECT_CHANGE_COLORS = 4
};

enum
{
	_object_header_active_bit = 0,
	_object_header_awake_bit,
	_object_header_requires_motion_bit,
	_object_header_post_update_bit,
	_object_header_being_deleted_bit,
	_object_header_do_not_update_bit,
	_object_header_connected_to_map_bit,
	_object_header_child_bit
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
	_object_mask_crate = FLAG(_object_type_crate),
	_object_mask_creature = FLAG(_object_type_creature),
	_object_mask_projectile = FLAG(_object_type_projectile),

	_object_mask_unit = _object_mask_biped | _object_mask_vehicle,
	_object_mask_item = _object_mask_weapon | _object_mask_equipment | _object_mask_garbage,
	_object_mask_device = _object_mask_machine | _object_mask_control | _object_mask_light_fixture,
	_object_mask_physically_simulated = _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature,
	_object_mask_cannot_interpolate = _object_mask_projectile | _object_mask_scenery | _object_mask_device | _object_mask_sound_scenery,
	_object_mask_all = NONE
};

enum e_object_data_flags
{
	_object_hidden_bit = 0,
	_object_always_active_bit,
	_object_partially_under_media_bit,
	_object_wholly_under_media_bit,
	_object_has_attached_lights_bit,
	_object_has_attached_looping_sounds_bit,
	_object_has_unattached_lights_bit,
	_object_in_limbo_bit,
	_object_connected_to_map_bit,
	_object_uses_collidable_list_bit,
	_object_mirrored_bit,
	_object_dynamic_lighting_recompute_bit,
	_object_static_lighting_recompute_bit,
	_object_static_lighting_raycast_sideways_bit,
	_object_garbage_bit,
	_object_cannot_be_garbage_bit,
	_object_shadowless_bit,
	_object_deleted_when_deactivated_bit,
	_object_outside_of_map_bit,
	_object_cinematic_lod_bit,
	_object_cinematic_collision_bit,
	_object_cinematic_visibility_bit,
	_object_static_pathfinding_bit,
	_object_dynamic_pathfinding_disabled_bit,
	_object_uses_cinematic_lighting_bit,
	_object_has_override_bit,
	_object_created_with_parent_bit,
	_object_reconnect_to_map_bit,
	_object_ever_referenced_by_hs_bit = 28,
	_object_orientations_frozen_bit = 29,
	_object_render_only_orientations_needed_bit,
	_object_is_prt_and_lightmapped_bit,
	k_object_data_flags_count
};

enum e_object_physics_flags
{
	_object_allocated_havok_component_bit = 0,
	_object_was_in_local_physics_bit,
	_object_in_local_physics_bit,
	_object_is_early_mover_bit,
	_object_dynamic_simulation_disabled_bit = 5,
	_object_connected_to_physics_bit,
	_object_disable_physics_bit,
	_object_at_rest_bit,
	_object_has_scripted_function_variables_bit,
	_object_physics_phantom_power_on_bit,
	_object_collision_damage_pending_bit,
	_object_has_havok_shape_phantoms_bit,
	k_object_physics_flags_count
};

enum e_object_damage_flags
{
	_object_passed_body_damage_threshold_bit = 0,
	_object_passed_shield_damage_threshold_bit,
	_object_dead_bit,
	_object_shield_depleted_bit,
	_object_shield_over_charging_bit,
	_object_die_act_of_god_bit,
	_object_die_act_of_god_silent_bit,
	_object_cannot_take_damage_bit,
	_object_body_charging_bit,
	_object_shield_charging_bit,
	_object_die_act_of_god_no_statistics_bit,
	_object_shield_damage_scripted_bit,
	_object_hanging_on_to_life_bit,
	_object_die_from_no_riders_bit,
	_object_cannot_die_from_damage_bit,
	k_object_damage_flags_count
};

enum e_object_inhibited_flags
{
	_object_melee_attack_inhibited_bit = 0,
	_object_ranged_attack_inhibited_bit,
	_object_walking_inhibited_bit,
	_object_hold_weapon_inhibited_bit,
	k_object_inhibited_flags_count
};

enum e_object_ai_flags
{
	_object_ai_investigated_bit = 0,
	_object_ai_perceived_bit,
	k_object_ai_flags_count
};

enum e_object_simulation_flags
{
	_object_simulation_requires_interpolation_bit = 0,
	k_object_simulation_flags_count
};

enum e_object_bsp_placement_policy
{
	_object_bsp_placement_policy_always = 0,
	_object_bsp_placement_policy_only_on_origin_bsp,
	_object_bsp_placement_policy_manual_bsp_flags,
	k_number_of_object_bsp_placement_policies,
	_object_bsp_placement_policy_never = NONE
};
typedef c_enum<e_object_bsp_placement_policy, char, _object_bsp_placement_policy_never, k_number_of_object_bsp_placement_policies> c_object_bsp_placement_policy;

/* object_placement_data.flags */
enum
{
	_new_object_mirrored_bit = 0,
	_new_object_disable_automatic_deletion_bit,
	_new_object_disable_automatic_deletion_outside_map_bit,
	_new_object_at_rest_bit,
	_new_object_exact_placement_bit,
	_new_object_in_local_physics_bit
};

/* s_object_attachment.attachment_type */
enum
{
	_object_attachment_type_light = 0,
	_object_attachment_type_looping_sound,
	_object_attachment_type_effect,
	_object_attachment_type_contrail,
	_object_attachment_type_render_simple = 5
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

enum e_object_source
{
	_object_source_none = -1,
	_object_source_structure_object = 0,
	_object_source_editor,
	_object_source_dynamic,
	_object_source_legacy
};

/* ---------- forward declarations */

enum e_ai_sound_volume;
enum e_sound_type;
enum string_id;
class c_animation_manager;
struct cluster_partition;
struct object_marker;
struct object_region_information;
struct real_matrix4x3;
struct real_orientation;
struct render_lighting;
struct render_model_definition;
struct s_animation_key_event;
struct s_scenario_object;
struct s_scenario_object_permutation;
struct tag_block;

/* ---------- types */

struct objects_information
{
	short object_count;
	short free_object_count;
	short active_object_count;
	short active_garbage_count;
	real used_memory;
	real contiguous_free_memory;
};

class c_object_identifier
{
public:
	c_object_identifier()
	{
	}

	~c_object_identifier()
	{
	}

	void create_dynamic(e_object_type type);
	void create_from_scenario(e_object_type type, long unique_id);
	void create_from_structure(e_object_type type, short origin_bsp_index, long unique_id);
#ifdef TAG_BUILD
	void create_legacy(e_object_type type, long unique_id);
	long get_unique_id() const;
	long get_legacy_unique_id() const;
	long get_structure_object_unique_id() const;
	long get_editor_unique_id() const;
	void set_origin_bsp(short origin_bsp_index);
#endif
	void clear();
	void clear_for_deletion();
	bool is_equal(c_object_identifier const *other) const;
	s_scenario_object *find_scenario_object(long *out_scenario_object_index) const;
	long find_object_index() const;

	bool is_scenario_object() const
	{
		return TEST_MASK(FLAG(get_source()), FLAG(_object_source_structure_object) | FLAG(_object_source_editor));
	}

	e_object_type get_type() const
	{
		return (e_object_type)m_type;
	}

	e_object_source get_source() const
	{
		return (e_object_source)m_source;
	}

	short get_origin_bsp() const
	{
		return m_origin_bsp_index;
	}

private:
	long m_unique_id;
	short m_origin_bsp_index;
	char m_type;
	char m_source;
};

struct object_header_block_reference
{
	short size;
	short offset;
};

/* An element of _object_datum.attachments. */
struct s_object_attachment
{
	char attachment_type;
	long attachment_index;
};

/* What follows the definition index in every object. */
struct _object_datum
{
	c_flags_no_init<e_object_data_flags, unsigned long, k_object_data_flags_count> flags;
	long magic_number;
	long next_object_index;
	long first_child_object_index;
	long parent_object_index;
	char parent_node_index;
	c_flags_no_init<e_object_inhibited_flags, byte, k_object_inhibited_flags_count> inhibited_flags;
	short scenario_datum_index;
	long next_garbage_object_index;
	long recycling_time;
	s_emblem_info emblem_info;
	location location;
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	real_point3d attached_bounds_center;
	real attached_bounds_radius;
	real_point3d dynamic_light_bounding_sphere_center;
	real dynamic_light_bounding_sphere_radius;
	long first_cluster_reference_index;
	real_point3d relative_position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;
	real scale;
	c_object_identifier object_identifier;
	short name_index;
	char structure_bsp_index;
	char multiplayer_spawn_monitor_index;
	c_object_bsp_placement_policy bsp_placement_policy;
	char model_variant_index;
	c_flags_no_init<e_object_ai_flags, byte, k_object_ai_flags_count> ai_flags;
	byte prevent_animation_cache_access_ticks;
	long havok_component_index;
	long local_physics_space_object_index;
	long last_motion_time;
	c_flags_no_init<e_object_physics_flags, word, k_object_physics_flags_count> physics_flags;
	short owner_team_index;
	long owner_player_index;
	long owner_object_index;
	long cached_render_state_index;
	short structure_bsp_fake_lightprobe_block_index;
	long simulation_entity_index;
	c_flags_no_init<e_object_simulation_flags, byte, k_object_simulation_flags_count> simulation_flags;
	long first_widget_index;
	word destroyed_constraints;
	word loosened_constraints;
	real maximum_body_vitality;
	real maximum_shield_vitality;
	real body_vitality;
	real shield_vitality;
	real current_shield_damage;
	real current_body_damage;
	real recent_shield_damage;
	real recent_body_damage;
	short shield_stun_ticks;
	short body_stun_ticks;
	char shield_damage_decay_timer;
	char body_damage_decay_timer;
	c_flags_no_init<e_object_damage_flags, word, k_object_damage_flags_count> damage_flags;
	object_header_block_reference original_node_orientations;
	object_header_block_reference node_orientations;
	object_header_block_reference node_matrices;
	object_header_block_reference region_information;
	object_header_block_reference attachments;
	object_header_block_reference damage_sections;
	object_header_block_reference change_colors;
	object_header_block_reference animation_manager;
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
	c_object_identifier object_identifier;
	string_id variant_name;
	long scenario_datum_index;
	c_object_bsp_placement_policy bsp_placement_policy;
	char pad1[3]; /* a character array: it gives the functions that place objects their security cookie */
	unsigned long flags;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;
	real scale;
	long creator_player_index;
	long creator_object_index;
	long creator_team_index;
	s_damage_owner damage_owner;
	unsigned long change_color_override_mask;
	real_rgb_color change_color_overrides[NUMBER_OF_OBJECT_CHANGE_COLORS];
	s_emblem_info emblem_info;
	long disabled_regions;
	word destroyed_constraints;
	word loosened_constraints;
	short ai_state_type;
	short ai_state_size;
	bool location_valid;
	location location;
};

/* What the cluster partitions store of each object. */
struct s_object_cluster_payload
{
	short object_type;
	word object_collision_cull_flags;
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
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

struct object_damage_section
{
	word response_flags;
	byte current_damage;
	word timed_response_index : 3;
	word timed_response_timer : 13;
	short damage_section_recharge_ticks;
};

/* ---------- macros */

#ifndef DEBUG
#define object_get_and_verify_type(object_index, valid_type_flags) (DATUM_GET(object_header_data, object_index, object_header_datum)->datum)
#define object_header_block_get(object_index, reference) ((void *)((byte *)object_get(object_index) + (reference)->offset))
#define OBJECT_HEADER_BLOCK_GET(object_index, object, reference) ((void *)((byte *)(object) + (reference)->offset))
#define OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, reference, element_size, element_count) (*(element_count) = (reference)->size / (element_size), OBJECT_HEADER_BLOCK_GET(object_index, object, reference))
#else
#define OBJECT_HEADER_BLOCK_GET(object_index, object, reference) object_header_block_get(object_index, reference)
#define OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, reference, element_size, element_count) object_header_block_get_with_count(object_index, reference, element_size, element_count)
#endif

#define object_get(index) ((object_datum *)object_get_and_verify_type(index, _object_mask_all))

#define object_try_and_get(index) ((object_datum *)object_try_and_get_and_verify_type(index, _object_mask_all))

#define object_header_get(index) (DATUM_GET(object_header_data, index, object_header_datum))

/* ---------- prototypes */

void objects_initialize(void);
void objects_dispose(void);
void objects_initialize_for_new_map(void);
void objects_dispose_from_old_map(void);
void objects_initialize_for_new_structure_bsp(void);
void objects_dispose_from_old_structure_bsp(void);
void objects_activation(unsigned long const *old_cluster_activation, unsigned long const *new_cluster_activation, long cluster_bitvector_size);
void objects_update(void);
void objects_move(void);
void objects_post_update(void);
void object_deactivate(long object_index);
void object_set_always_active(long object_index, bool always_active);
void object_reset(long object_index);
void object_set_position_in_editor(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location);
void object_move_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location);
void object_apply_acceleration(long object_index, long node_index, real_point3d const *location, real_vector3d const *acceleration, real_vector3d const *angular_acceleration);
void object_placement_data_set_location(object_placement_data *data, location *location);
void object_reinitialize_from_placement(long object_index, object_placement_data *data);
void object_delete_immediately(long object_index);
bool objects_can_connect_to_map(void);
void object_disconnect_from_physics(long object_index);
void object_reconnect_to_physics(long object_index);
void object_notify_in_local_physics_object(long object_index, long local_physics_space_object_index);
long cluster_get_first_collideable_object_and_payload(long *reference_index, long cluster_reference, s_object_cluster_payload const **payload);
long cluster_get_next_collideable_object_and_payload(long *reference_index, s_object_cluster_payload const **payload);
long cluster_get_first_noncollideable_object_and_payload(long *reference_index, long cluster_reference, s_object_cluster_payload const **payload);
long cluster_get_next_noncollideable_object_and_payload(long *reference_index, s_object_cluster_payload const **payload);
short object_get_first_cluster(object_cluster_iterator *iterator, long object_index);
short object_get_next_cluster(object_cluster_iterator *iterator, long object_index);
string_id object_get_attachment_marker_name(long object_index, short attachment_index);
short internal_object_get_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count, bool local_markers_only);
short object_get_local_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count);
void object_detach_from_node(long object_index, real_matrix4x3 const *parent_node_matrix);
void object_stop_having_parent(long object_index);
bool object_is_at_rest(long object_index);
bool object_is_hidden(long object_index);
bool object_is_connected_to_map(long object_index);
void object_set_shadowless(long object_index, bool shadowless);
real_point3d *object_get_center_of_mass(long object_index, real_point3d *center_of_mass);
real_matrix4x3 *object_get_world_matrix(long object_index, real_matrix4x3 *matrix);
void object_reset_interpolation(long object_index);
void object_offset_interpolation(long object_index, real_vector3d *offset);
void object_set_region_permutation_direct(long object_index, string_id region_name, string_id permutation_name);
long object_get_variant_index(long object_index);
long object_lookup_variant_index_from_name(long object_index, string_id variant_name);
void object_set_model_state(long object_index, long region_index, long model_state, bool force_new_state);
void object_set_model_state_property_per_region(long object_index, long region_index, long property_flag_index, short region_property_flag_value_bit_vector);
void scripted_object_function_set(long function_index, real value);
bool object_get_function_value(long object_index, string_id function_name, real *out_function_magnitude);
bool object_get_base_change_color_by_index(long object_index, long change_color_index, real_rgb_color *color);
bool object_set_base_change_color_by_index(long object_index, long change_color_index, real_rgb_color const *color);
bool object_get_change_color(long object_index, long change_color_reference, real_rgb_color *color);
bool object_owns_object(long potential_owner_object_index, long potential_owned_object_index);
void object_get_closest_point_and_normal(long object_index, real_point3d const *input_point, real_point3d *closest_point, real_vector3d *closest_normal);
short objects_in_clusters_by_indices(unsigned long class_flags, short cluster_count, short const *cluster_indices, short maximum_object_count, long *object_indices);
void object_set_scenario_permutation(long object_index, s_scenario_object_permutation *permutation);
long object_new_by_name(short name_index, bool displace_previous_object);
void object_set_object_index_for_name_index(short name_index, long object_index);
void object_attach_simulation_entity(long object_index, long simulation_entity_index);
void object_rotate_simulation_entity(long object_index, long simulation_entity_index);
void object_detach_simulation_entity(long object_index, long simulation_entity_index);
void objects_detach_from_simulation(void);
void objects_handle_deleted_object(long deleted_object_index);
void objects_handle_deleted_player(long deleted_player_index);
bool object_visible_to_any_player(long object_index);
void garbage_collect_now(void);
void garbage_collect_unsafe(void);
bool object_definition_predict(long definition_index, bool predict_low);
bool object_definition_predict_all(long definition_index);
void hs_object_definition_predict_low(long definition_index);
void hs_object_definition_predict_all(long definition_index);
bool object_predict_all(long object_index);
bool object_predict_low(long object_index);
void object_cinematic_lod(long object_index, bool beautiful);
void object_uses_cinematic_lighting(long object_index, bool uses_cinematic_lighting);
void cinematic_lighting_set_primary_light(real pitch, real yaw, real red, real green, real blue);
void cinematic_lighting_set_secondary_light(real pitch, real yaw, real red, real green, real blue);
void cinematic_lighting_set_ambient_light(real red, real green, real blue);
render_lighting *objects_get_cinematic_lighting(void);
void object_cinematic_collision(long object_index, bool beautiful);
void object_cinematic_visibility(long object_index, bool visible);
void object_set_damage_owner(long object_index, s_damage_owner const *damage_owner);
bool object_compute_function_value(long object_index, string_id function, real *value, bool *active);
void object_set_initial_change_colors(long object_index, unsigned long change_color_override_mask, real_rgb_color const *change_color_overrides);
real attachment_get_primary_scale(long object_index, long attachment_index);
real attachment_get_secondary_scale(long object_index, long attachment_index);
void object_create_children(long object_index);
real object_get_function_value_simple(long object_index, string_id function_name);
bool object_is_or_contains_player(long object_index);
void object_marker_reopen(void);
void object_render_debug(long object_index);
void object_erase_nondeterministic_state(object_header_datum *object_header);
long object_new_from_scenario(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool force_physically_simulated_objects_at_rest);
long object_new_from_scenario_bypass_simulation_object_placement_test(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette);
void objects_memory_compact(void);
bool garbage_collection_can_run(void);
void objects_garbage_collection(void);
long find_objects_from_point_vector(real_point3d const *position, real_vector3d const *direction, bool (*add_object_function)(long, void *), void *custom_data, long maximum_object_count, long *object_indices);
void objects_dump_memory(void);
char const *object_get_description(long object_index, char *buffer, long buffer_size);
void objects_handle_tag_changes(void);
void object_override_set_shader(long object_index, long shader_index);
long object_override_get_shader(long object_index);
void object_set_body_vitality(long object_index, real vitality, short stun_ticks);
void object_set_shield_stun(long object_index, long stun_ticks);
void object_set_infinite_shield_stun(long object_index);
void object_set_shield_vitality(long object_index, real vitality, short stun_ticks);
void object_set_region_state(long object_index, long object_region_count, byte const *object_region_state);
void object_resurrect(long object_index);
long object_list_children_by_definition(long parent_object_index, long object_definition_index);
void object_reverse_compute_node_orientations_from_matrices(long object_index, unsigned long *nodes_bit_vector);
void object_precache_animation_goal(long object_index, string_id mode, string_id weapon_class, string_id weapon_type);
void object_precache_animation_by_name(long object_index, string_id name);
void game_state_after_load_objects_setup_structure_bsp_fake_lightprobes(long flags);
bool object_custom_animations_prevent_lipsync_head_movement(void);
bool object_custom_animations_hold_on_last_frame(void);
void objects_information_get(objects_information *information);
long object_count(long object_type_flags, unsigned char object_header_flags);
real_matrix4x3 const *object_compute_render_time_node_matrices(long object_index, long render_model_index, byte const *region_mesh_indices, real_matrix4x3 const *input_node_matrices);
long object_index_from_name_index(short name_index);
real_matrix4x3 *object_get_node_matrix(long object_index, short node_index);
short objects_in_sphere(unsigned long class_flags, unsigned long type_flags, location const *location, real_point3d const *center, real radius, long *object_indices, short maximum_count);
void object_get_region_information(long object_index, long *region_count, char **region_permutation_indices, char **region_render_permutation_indices, object_region_information **region_information);
real_matrix4x3 *object_get_node_matrices(long object_index, long *out_node_count);
bool object_is_prt_and_lightmapped(long object_index, long *render_model_index, long *collision_model_index);
bool object_header_block_allocate(long object_index, short block_reference_offset, short size, short alignment_bits);
bool object_has_animation_manager(long object_index);
void objects_enable_warthog_chaingun_light(bool enable);
bool objects_is_warthog_chaingun_light_enabled(void);
long object_get_ultimate_parent(long object_index);
real_point3d *object_get_origin(long object_index, real_point3d *origin);
void object_get_orientation(long object_index, real_vector3d *forward, real_vector3d *up);
void object_get_velocities(long object_index, real_vector3d *translational_velocity, real_vector3d *angular_velocity);
void object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);
void object_set_desired_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active);
void object_set_at_rest(long object_index, bool at_rest);
void object_set_requires_motion(long object_index);
void object_destroy(long object_index);
short object_get_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count);
void object_animation_callback(long user_param, real frame, s_animation_key_event const *key_event);
void object_start_interpolation(long object_index, real interpolation_time);
void object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location);
void object_attach_to_node(long parent_object_index, long child_object_index, short parent_node_index);
char const *object_describe(long object_index);
inline e_object_type object_get_type(long object_index);
void *object_try_and_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void object_compute_node_matrices(long object_index);
void object_wake(long object_index);
void object_iterator_begin(s_object_iterator *iterator, unsigned long type_mask, unsigned char header_mask);
object_datum *object_iterator_next(s_object_iterator *iterator);
bool object_prevent_animation_cache_access(long object_index);
bool object_can_interpolate(long object_index);
void object_get_damage_owner(long object_index, s_damage_owner *damage_owner);
long object_impulse_sound_new(long object_index, long definition_index, short node_index, real_point3d const *position, real_vector3d const *forward, real scale);
void object_update_collision_culling(long object_index);
void object_placement_data_new(object_placement_data *data, long definition_index, long creator_object_index, s_damage_owner const *damage_owner);
long object_new(object_placement_data *data);
void object_attach_to_marker(long parent_object_index, string_id parent_marker_name, long child_object_index, string_id child_marker_name);
void object_detach(long object_index);
void object_set_scale(long object_index, real scale, real interpolation_time);
void object_marker_begin(void);
bool object_mark(long object_index);
void object_marker_end(void);
void object_set_custom_animations_prevent_lipsync_head_movement(bool setting);
void object_set_custom_animations_hold_on_last_frame(bool setting);
void objects_enable_warthog_chaingun_light(bool enable);
bool objects_is_warthog_chaingun_light_enabled(void);
void object_set_model_state_property(long object_index, long region_index, long property_flag_index, bool property_flag_value);
void object_set_hidden(long object_index, bool hidden);
void object_set_in_limbo(long object_index, bool in_limbo);
void object_activate(long object_index);
bool object_definition_predict_low(long definition_index);
bool object_node_orientations_frozen(long object_index);
void object_freeze_node_orientations(long object_index, bool freeze);
void object_set_garbage(long object_index, bool garbage, long garbage_timer);
void object_align_marker_to_matrix(long object_index, object_marker const *child_marker, real_matrix4x3 const *destination_matrix);
location *object_get_location(long object_index, location *location);
void object_delete(long object_index);
void object_set_velocities_direct(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);
bool object_force_inside_bsp(long object_index, real_point3d const *known_good_point, long ignore_object_index);
bool object_is_hidden_non_recursive(long object_index);
void object_make_noise(long object_index, e_sound_type effect_type, e_ai_sound_volume volume);
long object_get_root_object(long object_index);
void *object_try_and_get_unsafe_and_verify_type(long object_index, unsigned long valid_type_flags);
bool object_unmarked(long object_index);
inline void object_get_bounding_sphere(long object_index, real_point3d *center, real *radius);
void object_get_dynamic_rendering_bounding_sphere(long object_index, real_point3d *center, real *radius);
long cluster_get_first_collideable_object(long *reference_index, long cluster_reference);
long cluster_get_next_collideable_object(long *reference_index);
long cluster_get_first_noncollideable_object(long *reference_index, long cluster_reference);
long cluster_get_next_noncollideable_object(long *reference_index);
bool object_is_hidden_internal(object_header_datum const *object_header, object_datum const *object);
void object_apply_function_overlay_node_orientations(long function_object_index, render_model_definition const *render_model, c_animation_manager *animation_manager, c_static_flags<255> const *node_mask, long node_orientations_count, real_orientation *node_orientations);

#ifdef DEBUG
void *object_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void *object_header_block_get(long object_index, object_header_block_reference const *reference);
void *object_header_block_get_with_count(long object_index, object_header_block_reference const *reference, unsigned int element_size, long *element_count);
#endif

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

extern bool debug_objects_ground_plane;
extern bool debug_objects_movement_mode;
extern s_data_array *object_header_data;
extern bool debug_objects_animation_times;
extern bool debug_objects_profile_times;
extern bool debug_objects_disable_node_animation;
extern bool debug_objects_sound_spheres;
extern bool debug_objects_names;
extern bool debug_objects_full_names;
extern bool debug_objects_functions;
extern bool debug_objects_position_velocity;
extern bool debug_objects_origin;
extern bool debug_objects_root_node;
extern bool debug_objects_bounding_spheres;
extern bool debug_objects_dynamic_render_bounding_spheres;
extern bool debug_objects_model_targets;
extern bool debug_objects_collision_models;
extern bool debug_objects_early_movers;
extern bool debug_objects_physics_models;
extern bool debug_objects_contact_points;
extern bool debug_objects_constraints;
extern bool debug_objects_vehicle_physics;
extern bool debug_objects_mass;
extern bool debug_objects_pathfinding;
extern bool debug_objects_node_bounds;
extern bool debug_objects_indices;
extern bool debug_objects_garbage;
extern bool debug_objects_active_nodes;
extern bool debug_object_dump_log;
extern s_damage_owner const *global_damage_owner_unknown;
extern bool allow_all_sounds_on_player;
extern bool debug_object_garbage_collection;
extern bool debug_objects_render_models;
extern bool debug_objects_sentinel_physics_ignore_lag;
extern bool debug_objects_force_awake;
extern bool debug_objects_force_render_time_node_processing;
extern bool debug_objects_ignore_node_masks;

/* ---------- inline code */

inline e_object_type object_get_type(long object_index)
{
	return (e_object_type)object_header_get(object_index)->type;
}

inline void object_get_bounding_sphere(long object_index, real_point3d *center, real *radius)
{
	object_datum const *object = object_get(object_index);

#ifdef TAG_BUILD
	match_assert(OBJECTS_H, 770, center);
	match_assert(OBJECTS_H, 771, radius);
#else
	match_assert(OBJECTS_H, 768, center);
	match_assert(OBJECTS_H, 769, radius);
#endif

	*center = object->object.bounding_sphere_center;
	*radius = object->object.bounding_sphere_radius;
}

#endif // __OBJECTS_H__
