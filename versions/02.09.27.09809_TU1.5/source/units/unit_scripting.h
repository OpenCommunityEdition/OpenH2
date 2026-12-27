#ifndef __UNIT_SCRIPTING_H__
#define __UNIT_SCRIPTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_vehicle_seat_desire
{
	_vehicle_seat_desire_any_non_driver = 0,
	_vehicle_seat_desire_gunner,
	_vehicle_seat_desire_passenger,
	_vehicle_seat_desire_driver,
	_vehicle_seat_desire_any,
	k_vehicle_seat_desire_types_count
};

/* The argument of the script function unit_exit_vehicle. */
enum
{
	_unit_exit_vehicle_normal = 0,
	_unit_exit_vehicle_ejection,
	_unit_exit_vehicle_ejection_and_kill,
	_unit_exit_vehicle_to_standing
};

/* ---------- forward declarations */

enum string_id;

/* ---------- prototypes */

void unit_scripting_set_maximum_vitality(long unit_index, real body_vitality, real shield_vitality);
void units_scripting_set_maximum_vitality(long object_list_index, real body_vitality, real shield_vitality);
void unit_scripting_set_current_vitality(long unit_index, real body_vitality, real shield_vitality);
void units_scripting_set_current_vitality(long object_list_index, real body_vitality, real shield_vitality);
real unit_scripting_get_health(long unit_index);
real unit_scripting_get_shield(long unit_index);
short unit_scripting_get_grenade_count(long unit_index);
bool unit_scripting_has_weapon(long unit_index, long weapon_definition_index);
bool unit_scripting_has_weapon_readied(long unit_index, long weapon_definition_index);
void unit_scripting_impervious(long object_list_index, bool impervious);
void unit_scripting_doesnt_drop_items(long object_list_index);
void unit_scripting_suspended(long unit_index, bool suspend);
void unit_scripting_can_blink(long unit_index, bool can_blink);
void unit_scripting_actively_controlled(long unit_index, bool actively_controlled);
void unit_scripting_set_active_camo(long unit_index, bool enable_active_camo, real transition_time);
void unit_scripting_open(long unit_index);
void unit_scripting_close(long unit_index);
bool unit_scripting_is_emitting(long unit_index);
bool unit_scripting_start_user_animation_list(long object_list_index, long animation_graph_index, string_id animation_name_id, bool interpolate);
void unit_scripting_stop_custom_animation(long unit_index);
void unit_scripting_set_emotion(long unit_index, short emotion);
void unit_scripting_set_emotion_animation(long unit_index, string_id emotion_name);
void unit_scripting_set_emotional_state(long unit_index, string_id emotion_name, real weight, short hs_ticks);
void unit_scripting_raise_weapon(long unit_index, short hs_ticks);
void unit_scripting_lower_weapon(long unit_index, short hs_ticks);
bool unit_scripting_in_vehicle(long unit_index);
bool unit_scripting_vehicle_test_seat(long unit_index, string_id seat_name_id, long child_index);
bool unit_scripting_vehicle_test_seat_list(long parent_unit_index, string_id seat_name_id, long object_list_index);
void unit_scripting_enter_vehicle(long unit_index, long parent_unit_index, string_id seat_name_id);
void unit_scripting_board_vehicle(long unit_index, string_id seat_name_id);
void unit_scripting_exit_vehicle(long unit_index);
void unit_scripting_exit_vehicle2(long unit_index, short type);
long unit_scripting_unit_driver(long unit_index);
long unit_scripting_unit_gunner(long unit_index);
long unit_scripting_unit_riders(long unit_index);
short vehicle_scripting_load_magic(long parent_object_index, long hs_unit_seat_designator, long object_list_index);
short vehicle_scripting_unload(long object_index, long hs_unit_seat_designator);
void unit_scripting_set_animation_mode(long unit_index, string_id animation_mode_id);
void unit_scripting_magic_melee_attack(void);
void unit_scripting_aim_without_turning(long unit_index, bool aim_without_turning);
void unit_scripting_set_enterable_by_player(long unit_index, bool enterable_by_player);
bool unit_scripting_get_enterable_by_player(long unit_index);
void unit_scripting_set_only_takes_damage_from_players_team_bit(long unit_index, bool only_takes_damage_from_players_team);
bool unit_custom_animation_at_frame(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, short frame_index);
bool unit_start_user_animation(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate);
bool unit_start_user_animation_loop(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate);
bool unit_start_user_animation_relative(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, long relative_object_index);
bool unit_start_user_animation_relative_loop(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, long relative_object_index);
real unit_get_custom_animation_time_remaining(long unit_index);
short unit_get_custom_animation_scripting_ticks_remaining(long unit_index);
void unit_stop_custom_animation(long unit_index, string_id seat_name);
bool unit_is_playing_custom_animation(long unit_index);

#endif // __UNIT_SCRIPTING_H__
