#ifndef __FIRST_PERSON_WEAPONS_H__
#define __FIRST_PERSON_WEAPONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"

/* ---------- constants */

/* message_type of first_person_weapon_message_from_unit */
enum
{
	_first_person_weapon_message_primary_fire = 0,
	_first_person_weapon_message_secondary_fire,
	_first_person_weapon_message_primary_misfire,
	_first_person_weapon_message_secondary_misfire,
	_first_person_weapon_message_melee,
	_first_person_weapon_message_light_on,
	_first_person_weapon_message_light_off,
	_first_person_weapon_message_shotgun_enter_reload,
	_first_person_weapon_message_shotgun_exit_reload,
	_first_person_weapon_message_reload_while_empty,
	_first_person_weapon_message_reload_while_full,
	_first_person_weapon_message_put_away,
	_first_person_weapon_message_ready,
	_first_person_weapon_message_drop,
	_first_person_weapon_message_charged,
	_first_person_weapon_message_overheating,
	_first_person_weapon_message_overheating_super_recoil,
	_first_person_weapon_message_throw_grenade,
	_first_person_weapon_message_melee_1sthit,
	_first_person_weapon_message_melee_1sthit2idle,
	_first_person_weapon_message_melee_2ndhit,
	_first_person_weapon_message_melee_2ndhit2idle,
	_first_person_weapon_message_melee_3rdhit,
	_first_person_weapon_message_idle,
	NUMBER_OF_FIRST_PERSON_WEAPON_MESSAGES
};

enum
{
	MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS = 2
};

/* ---------- forward declarations */

struct animation;

/* ---------- types */

struct render_first_person_model
{
	long render_model_index;
	long object_index;
	s_rendered_model_storage rendered_model_storage;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
};

/* ---------- prototypes */

void first_person_weapons_initialize(void);
void first_person_weapons_dispose(void);
void first_person_weapons_initialize_for_new_map(void);
void first_person_weapons_dispose_from_old_map(void);
void first_person_weapons_update(void);
long first_person_weapon_build_models(long user_index, long first_person_object_index, long maximum_model_count, render_first_person_model *models);
long first_person_weapon_get_user_index(long weapon_index);
long first_person_weapon_get_weapon_index(long user_index);
bool first_person_weapon_is_visible(long user_index);
void first_person_weapon_message_from_unit(long unit_index, short message_type);
void first_person_weapon_message_from_weapon(long weapon_index, short message_type);
short first_person_weapon_get_markers_by_string_id_render(long weapon_index, string_id name, object_marker *markers, short maximum_marker_count);
short first_person_weapon_get_markers_by_string_id(long weapon_index, string_id name, object_marker *markers, short maximum_marker_count);
void first_person_weapon_center_flashlight(long unit_index, real_point3d *position, real_vector3d *forward, real_vector3d *up);
bool first_person_weapon_adjust_light(long weapon_index, string_id marker_name, real_point3d *position, real_vector3d *forward, real_vector3d *up);
real_matrix4x3 *first_person_weapon_get_node_matrix(long user_index, short node_index);
bool first_person_weapon_has_melee_combo(long user_index);
bool weapon_has_first_person_melee_combo(long weapon_index);
animation const *weapon_get_first_person_animation(long weapon_index, long state, long *sound_index);
short weapon_get_first_person_animation_time(long weapon_index, long state, short time_type, short shotgun_reload_type);

#endif // __FIRST_PERSON_WEAPONS_H__
