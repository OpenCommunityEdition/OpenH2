#ifndef __FIRST_PERSON_WEAPONS_H__
#define __FIRST_PERSON_WEAPONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS = 4,
	MAXIMUM_NODES_PER_FIRST_PERSON_MODEL = 64
};

/* ---------- forward declarations */

enum string_id;
struct object_marker;
class c_model_animation;
enum e_unit_messages;
enum e_player_character_type;

/* ---------- types */

struct render_first_person_model
{
	long render_model_index;
	long object_index;
	unsigned long flags;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
};

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: check first-person resources before scenario fixup. */
struct cache_file_tag_instance;
bool first_person_weapon_nodes_valid(cache_file_tag_instance const *instance);
#endif

void first_person_weapon_apply_camera_effect(long user_index, real_matrix4x3 *camera_offset_matrix);
long first_person_weapon_get_user_index(long weapon_index);
short weapon_get_deterministic_first_person_animation_duration_ticks(long weapon_index, string_id animation_name, short mode);
string_id weapon_get_deterministic_first_person_animation_from_message(long weapon_index, short message_type);
short first_person_weapon_get_markers_by_string_id_render(long weapon_index, string_id name, object_marker *markers, short maximum_marker_count);
bool first_person_weapon_adjust_light(long object_index, string_id marker_name, real_point3d *position, real_vector3d *forward, real_vector3d *up);
void first_person_weapons_handle_deleted_object(long object_index);
bool first_person_weapon_validate_weapon_index(long user_index, long weapon_index);
short first_person_weapon_get_markers_by_string_id(long weapon_index, string_id name, object_marker *markers, short maximum_marker_count);
real_matrix4x3 const *first_person_weapon_get_camera_relative_node_matrix(long user_index, long weapon_index, short node_index);
void first_person_weapon_get_worldspace_node_matrix(long user_index, long weapon_index, short node_index, real_matrix4x3 *node_matrix);
c_model_animation const *weapon_get_deterministic_first_person_animation(long weapon_index, string_id animation_name, long *out_sound_definition_index);
void first_person_weapon_handle_message(long user_index, long weapon_index, e_unit_messages unit_message, long weapon_slot);
long first_person_weapon_build_models(long user_index, long first_person_object_index, long maximum_model_count, render_first_person_model *models);
void first_person_weapon_detach_unit(long user_index);
void first_person_weapon_new_unit(long user_index, long unit_index, e_player_character_type character_type);
void first_person_weapons_update(void);
void first_person_weapons_initialize(void);
void first_person_weapons_initialize_for_new_map(void);
void first_person_weapons_dispose_from_old_map(void);
void first_person_weapons_dispose(void);

/* ---------- globals */

extern bool debug_first_person_models;
extern bool debug_first_person_hide_ammo;
extern bool debug_first_person_hide_base;
extern bool debug_first_person_hide_jitter;
extern bool debug_first_person_hide_movement;
extern bool debug_first_person_hide_overlay;
extern bool debug_first_person_hide_pitch_turn;
extern bool debug_first_person_weapons;

#endif // __FIRST_PERSON_WEAPONS_H__
