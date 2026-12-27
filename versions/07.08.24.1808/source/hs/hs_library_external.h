#ifndef __HS_LIBRARY_EXTERNAL_H__
#define __HS_LIBRARY_EXTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- prototypes */

void hs_object_destroy(long object_index);
bool hs_not(bool value);
real hs_pin(real value, real min, real max);
void hs_print(char const *string);
long hs_players(void);
void hs_teleport_players_not_in_trigger_volume(short trigger_volume_index, short flag_index);
bool hs_trigger_volume_test_objects_any(short trigger_volume_index, long object_list_index);
bool hs_trigger_volume_test_objects_all(short trigger_volume_index, long object_list_index);
long hs_object_list_get_element(long object_list_index, short element_index);
void hs_effect_new(long definition_index, short flag_index);
void hs_effect_new_from_object_marker(long definition_index, long object_index, string_id marker_id);
void hs_damage_new(long definition_index, short flag_index);
void hs_damage_object(long definition_index, long object_index);
void hs_damage_object_list(long definition_index, long object_list_index);
void hs_damage_players(long definition_index);
void hs_object_create(short object_name_index);
void hs_object_create_clone(short object_name_index);
void hs_object_create_anew(short object_name_index);
void hs_object_create_containing(char const *name_string);
void hs_object_create_clone_containing(char const *name_string);
void hs_object_create_anew_containing(char const *name_string);
void hs_object_destroy_containing(char const *name_string);
void hs_object_destroy_all(void);
void hs_object_destroy_all_type_mask(long mask);
void hs_objects_delete_by_definition(long definition_index);
void hs_object_hide(long object_index, bool hide);
void hs_object_set_shadowless(long object_index, bool shadowless);
void hs_objects_predict_old(long object_list_index);
void hs_objects_predict_high(long object_list_index);
void hs_objects_predict_low(long object_list_index);
void hs_object_teleport(long object_index, short flag_index);
void hs_object_set_facing(long object_index, short flag_index);
void hs_object_set_shield(long object_index, real shield);
void hs_object_set_shield_stun(long object_index, real seconds);
void hs_object_set_shield_stun_infinite(long object_index);
void hs_object_set_permutation(long object_index, string_id region_name_id, string_id permutation_name_id);
void hs_object_set_region_state(long object_index, string_id region_name_id, short model_state);
bool hs_objects_can_see_object(long object_list_index, long object_index, real degrees);
bool hs_objects_can_see_flag(long object_list_index, short flag_index, real degrees);
real hs_objects_distance_to_object(long object_list_index, long target_object_index);
real hs_objects_distance_to_flag(long object_list_index, short flag_index);
void hs_map_info(void);
void hs_position_predict(real x, real y, real z);
void hs_shader_predict(long shader_index);
void hs_bitmap_predict(long bitmap_group_index);
long hs_user_interface_controller_get_last_level_played(short controller);
void hs_user_interface_set_automation_mode(char const *mode_string);

#endif // __HS_LIBRARY_EXTERNAL_H__
