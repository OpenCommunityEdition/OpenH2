#ifndef __HAVOK_H__
#define __HAVOK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_havok_debug_mode_none = 0,
	_havok_debug_mode_movie,
	_havok_debug_mode_network,

	k_havok_debug_mode_count
};

enum e_havok_reclaim_memory_level
{
	_havok_reclaim_memory_level_garbage = 0,
	_havok_reclaim_memory_level_crates,
	_havok_reclaim_memory_level_units,

	k_havok_reclaim_memory_level_count
};

/* ---------- macros */

#ifndef DEBUG
#define get_havok_constants() (&g_havok_constants)
#define havok_can_modify_state() true
#endif

/* ---------- forward declarations */

class hkCdBody;
class hkConstraint;
class hkEntity;
class hkMoppBvTreeShape;
class hkPhantom;
class hkRigidBody;
class hkShape;
class hkWorld;
enum e_havok_group;
struct real_matrix4x3;
union real_point3d;
union real_rectangle3d;
union real_vector3d;

/* ---------- types */

struct s_havok_constants
{
	s_havok_constants();

	real havok_collision_tolerance;
	long havok_environment_type;
	long havok_debug_mode;
	real havok_shape_radius;
	bool havok_jumping_beans;
	bool havok_weld_environment;
	bool havok_enable_back_stepping;
	bool havok_enable_sweep_shapes;
	bool havok_display_stats;
	real havok_back_step_penetration_depth;
	bool havok_render_impacts;
	bool havok_render_collision_damage;
	bool havok_play_impact_effects;
	bool havok_play_biped_impact_effects;
	bool havok_render_shape_properties;
	bool havok_cleanup_inactive_agents;
};

/* ---------- prototypes */

bool havok_must_rebuild_environtment_when_tag_of_this_group_changes(unsigned long group_tag);
void havok_initialize();
void havok_dispose();
void havok_initialize_for_new_map();
void havok_dispose_from_old_map();
void havok_initialize_for_new_structure_bsp();
void havok_dispose_from_old_structure_bsp();
void havok_save_to_game_state(long game_state_proc_flags);
void havok_load_from_game_state(long game_state_proc_flags);
void havok_object_new(long object_index);
void havok_object_new_recursive(long object_index);
void havok_object_rebuild(long object_index);
void havok_object_rebuild(long object_index, long flags);
void havok_object_delete(long object_index);
void havok_object_activate(long object_index);
void havok_object_deactivate(long object_index);
bool havok_can_allocate_space_for_instance_of_object_definition(long object_definition_index);
void havok_notify_havok_component_created(long object_index);
void havok_notify_havok_component_deleted(long object_index);
void havok_world_add_entity(hkEntity *entity, bool add_inactive);
void havok_world_remove_entity(hkEntity *entity);
void havok_world_add_phantom(hkPhantom *phantom);
void havok_world_remove_phantom(hkPhantom *phantom);
void havok_world_add_constraint(hkConstraint *constraint);
void havok_world_remove_constraint(hkConstraint *constraint);
void havok_update();
void havok_debug_render();
void havok_profile_start();
void havok_profile_end();
bool havok_cull_objects(e_havok_reclaim_memory_level havok_reclaim_memory_level, bool active_rigid_bodies, bool clean_active_halo_object, bool cull_predicted_objects, long havok_component_to_ignore_index);
void havok_display_stats(bool error_output);
void havok_object_set_position(long object_index, bool rotation_only, bool is_editor_update);
void havok_object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active);
bool havok_object_apply_acceleration(long object_index, long node_index, real_point3d const *location, real_vector3d const *acceleration, real_vector3d const *angular_acceleration, long *out_accelerated_object_index, real_vector3d *out_translational_velocity, real_vector3d *out_angular_velocity);
void havok_component_notify_havok_object_activated(long havok_component_index);
void havok_component_notify_havok_object_deactivated(long havok_component_index);
bool havok_world_shape_collides(hkShape const *shape, long havok_component_to_ignore_index, real_matrix4x3 const *transform, e_havok_group havok_group);
void havok_prepare_fpu_for_update();
void havok_restore_fpu_from_update();
void havok_notify_static_geometry_deleted();
void havok_notify_mopp_object_deleted(long object_index, long mopp_object_index);
void havok_notify_mopp_object_created(long object_index, long mopp_object_index);
bool object_is_in_mopp_objects_list(long object_index);
bool calculate_conveyor_surface_velocity(long material_index, real_vector3d *surface_velocity);
void havok_notify_object_changing_region_permutation(long object_index);
void havok_notify_object_changed_region_permutation(long object_index, long old_region_count, char const *old_region_permutation_indices);
bool is_havok_environment_rigid_body(hkRigidBody const *rigid_body);
unsigned int havok_get_environment_shape_key_from_cd_body(hkCdBody const *body);
bool havok_garbage_collection_locked();
void havok_garbage_collection_lock(bool lock);
bool havok_rigid_bodies_are_active();
void havok_notify_environment_changed_shape_in_rectangle(real_rectangle3d const *rectangle);
void havok_reset_allocated_state();
void havok_dispose_all_allocated_state();
void havok_initialize_all_allocated_state();
bool havok_collision_damage_is_disabled();

#ifdef DEBUG
s_havok_constants const *get_havok_constants();
bool havok_can_modify_state();
#endif

/* ---------- globals */

extern s_havok_constants g_havok_constants;
extern hkMoppBvTreeShape *g_breakable_surface_mopp_bv_tree;
extern hkWorld *g_havok_world;

#endif // __HAVOK_H__
