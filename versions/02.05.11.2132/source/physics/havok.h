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

enum
{
	_havok_environment_type_list = 0,
	_havok_environment_type_surface_mopp,
	_havok_environment_type_bsp,

	k_havok_environment_type_count
};

/* ---------- forward declarations */

class hkRigidBody;
struct collision_model;
struct physics_definition;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

void havok_initialize();
void havok_dispose();
void havok_initialize_for_new_map();
void havok_dispose_from_old_map();
void havok_initialize_for_new_structure_bsp();
void havok_dispose_from_old_structure_bsp();
void havok_save_to_game_state();
void havok_load_from_game_state();
void havok_update(real dt);
void havok_debug_render();
void havok_physics_definition_new(physics_definition *physics);
void havok_physics_definition_delete(physics_definition *physics);
void havok_collision_model_new(collision_model *model);
void havok_collision_model_delete(collision_model *model);
void havok_object_new(long object_index);
void havok_object_update(long object_index);
void havok_object_delete(long object_index);
hkRigidBody *havok_object_get_entity(long object_index);
void havok_object_connect_entity(long object_index, hkRigidBody *entity);
hkRigidBody *havok_object_disconnect_entity(long object_index);
void havok_object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up);
void havok_object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);

/* ---------- globals */

extern real g_havok_collision_tolerance;
extern long g_havok_debug_mode;
extern long g_havok_environment_type;
extern bool g_havok_memory_statistics;
extern bool g_havok_jumping_beans;

#endif // __HAVOK_H__
