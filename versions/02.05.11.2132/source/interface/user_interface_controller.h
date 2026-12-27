#ifndef __USER_INTERFACE_CONTROLLER_H__
#define __USER_INTERFACE_CONTROLLER_H__
#pragma once

/* ---------- headers */

#include "game/campaign.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "networking/online/online.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum e_event_type
{
	_event_type_none = 0,
	_event_type_tab_up,
	_event_type_tab_left,
	_event_type_tab_down,
	_event_type_tab_right,
	_event_type_button_press,
	_event_type_automation,
	k_number_of_event_types
};

enum e_controller_component
{
	_controller_component_button_a = 0,
	_controller_component_button_b,
	_controller_component_button_x,
	_controller_component_button_y,
	_controller_component_button_black,
	_controller_component_button_white,
	_controller_component_button_left_trigger,
	_controller_component_button_right_trigger,
	_controller_component_button_dpad_up,
	_controller_component_button_dpad_down,
	_controller_component_button_dpad_left,
	_controller_component_button_dpad_right,
	_controller_component_button_start,
	_controller_component_button_back,
	_controller_component_button_left_thumb,
	_controller_component_button_right_thumb,
	_controller_component_stick_left_thumb,
	_controller_component_stick_right_thumb,
	k_number_of_controller_components
};

/* ---------- forward declarations */

struct player_profile;
struct s_user_interface_controller;

/* ---------- types */

struct s_event_record
{
	e_event_type type;
	char controller;
	e_controller_component component;
	short event_value;
};

/* ---------- prototypes */

s_user_interface_controller *user_interface_controller_get(char controller_index);
void user_interface_controller_initialize(void);
void user_interface_controller_dispose(void);
void user_interface_controller_update(void);
void user_interface_controller_event_manager_suppress(bool suppress);
bool user_interface_controller_connected(char controller_index);
short user_interface_controller_get_signed_in_controller_count(void);
void user_interface_controller_set_player_profile(char controller_index, player_profile *profile);
void user_interface_controller_get_player_profile(char controller_index, player_profile *profile);
void user_interface_controller_set_xbox_live_account(char controller_index, s_online_user *account);
void user_interface_controller_get_xbox_live_account(char controller_index, s_online_user *account);
bool user_interface_controller_xbox_live_account_selected(char controller_index);
void user_interface_controller_verify_xbox_live_account_passcode(char controller_index, unsigned char *const passcode);
bool user_interface_controller_xbox_live_account_passcode_verified(char controller_index);
void user_interface_controller_set_xbox_live_account_signed_in(char controller_index, bool signed_in);
bool user_interface_controller_xbox_live_account_signed_in(char controller_index);
void user_interface_controller_reset(char controller_index);
char user_interface_controller_get_next_controller(char controller_index);
void user_interface_controller_set_campaign_player_index(char controller_index, long campaign_player_index);
char user_interface_controller_get_controller_for_campaign_player(long campaign_player_index);
bool user_interface_controller_is_player_profile_valid(char controller_index);
bool user_interface_controller_is_anyone_signed_into_xbox_live(void);
unsigned short user_interface_controller_get_last_single_player_level_played(char controller_index);
bool user_interface_controller_get_player_profile_directory(char controller_index, char *const directory);
bool user_interface_controller_get_rumble_enabled(char controller_index);
bool user_interface_controller_get_autolevel_enabled(char controller_index);
void user_interface_controller_begin_editing_player_profile(char controller_index, long profile_index);
bool user_interface_controller_edit_profile_name_is_dirty(char controller_index);
void user_interface_controller_finished_editing_player_profile(char controller_index, bool save_changes);
void user_interface_controller_unlock_all_single_player_levels(char controller_index);
void user_interface_controller_player_joined_multiplayer_game(char controller_index);
bool user_interface_controller_player_wants_to_play_multiplayer(char controller_index);
void user_interface_controller_clear_multiplayer_join(char controller_index);
void user_interface_controller_join_players_to_next_multiplayer_game(void);
void user_interface_controller_clear_all_multiplayer_joins(void);

#endif // __USER_INTERFACE_CONTROLLER_H__
