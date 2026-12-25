#ifndef __USER_INTERFACE_AUTOMATION_H__
#define __USER_INTERFACE_AUTOMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum e_user_interface_automation_mode
{
	_automation_mode_none = 0,
	_automation_mode_campaign_single_player,
	_automation_mode_splitscreen_multiplayer,
	_automation_mode_system_link_auto,
	_automation_mode_system_link_auto_host,
	_automation_mode_system_link_auto_join,
	_automation_mode_system_link_manual,
	_automation_mode_xbox_live_auto,
	_automation_mode_xbox_live_auto_host,
	_automation_mode_xbox_live_auto_join,
	_automation_mode_xbox_live_manual,
	_automation_mode_matchmaking,
	k_automation_mode_count
};

/* ---------- prototypes */

long user_interface_get_automation_desired_network_game_length_seconds(void);
short user_interface_get_automation_mode(void);
void user_interface_set_automation_mode(e_user_interface_automation_mode mode);
void user_interface_set_automation_hopper_type(short hopper_type);
void user_interface_set_automation_variant_type_and_map(short variant_type, unsigned long map_id);
void user_interface_set_automation_desired_local_user_count(short count);
void user_interface_set_automation_desired_desired_network_game_player_count(short count);
void user_interface_set_automation_desired_network_game_length_seconds(long seconds);
void user_interface_set_automation_desired_network_session_name(char const *name);
void user_interface_set_automation_desired_controller_team(short controller, short team);
void user_interface_set_automation_desired_controller_player_profile(short controller, char const *profile_name, char const *gamertag, bool is_guest);
void user_interface_set_automation_desired_controller_guest_count(short controller, short count);
bool user_interface_automation_is_active(void);
short user_interface_get_automation_desired_local_user_count(void);
short user_interface_get_automation_desired_network_game_player_count(void);
wchar_t const *user_interface_get_automation_desired_network_session_name(void);
short user_interface_get_automation_desired_team_index_for_controller(e_controller_index controller);
e_network_game_hopper user_interface_get_automation_hopper_type(void);
e_map_id user_interface_get_automation_variant_map_id(void);
e_game_variant_type user_interface_get_automation_variant_type(void);
short user_interface_get_automation_desired_total_guest_count(void);
short user_interface_get_automation_desired_controller_guest_count(e_controller_index controller);
void user_interface_automation_initialize(void);
void user_interface_automation_update(void);

#endif // __USER_INTERFACE_AUTOMATION_H__
