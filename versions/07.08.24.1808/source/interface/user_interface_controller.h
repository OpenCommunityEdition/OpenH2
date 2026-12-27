#ifndef __USER_INTERFACE_CONTROLLER_H__
#define __USER_INTERFACE_CONTROLLER_H__
#pragma once

/* ---------- headers */

#include "game/campaign.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "main/levels.h"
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
	_event_type_mouse_click,                      /* the names of the six new ones are ours */
	_event_type_character,                        /* component is the key, event_value the character */
	_event_type_key_captured,                     /* these two only while the keyboard settings wait for a key or mouse button */
	_event_type_mouse_captured,
	_event_type_scroll_up,
	_event_type_scroll_down,
	_event_type_automation,
	k_number_of_event_types,

	/* agents 24 and 27 call them so */
	_event_type_mouse_button_press = _event_type_mouse_click,
	_event_type_key_press = _event_type_character,
	_event_type_bind_key = _event_type_key_captured,
	_event_type_bind_mouse = _event_type_mouse_captured,
	_event_type_unknown10 = _event_type_scroll_up,
	_event_type_unknown11 = _event_type_scroll_down
};

enum e_controller_component
{
	_controller_component_button_a = 0,
	_controller_component_button_b,
	_controller_component_button_x,
	_controller_component_button_y,
	_controller_component_button_black,           /* the left shoulder button of the gamepads of 2007 */
	_controller_component_button_white,           /* the right one */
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
	k_number_of_controller_components,

	/* the mouse uses the numbers of the sticks: the first for its buttons, its wheel and movement to the sides, the second for movement up and down; the names are ours */
	_controller_component_mouse = _controller_component_stick_left_thumb,
	_controller_component_mouse_vertical = _controller_component_stick_right_thumb
};

/* s_event_record::event_value of _event_type_mouse_captured, behind the buttons of the mouse; the names are ours */
enum
{
	_mouse_event_move_left = 8,
	_mouse_event_move_right,
	_mouse_event_move_up,
	_mouse_event_move_down,
	_mouse_event_wheel_up,
	_mouse_event_wheel_down
};

/* what other players get to know about the achievements of one; no other name but the count is known */
enum
{
	k_replicated_achievement_count = 2
};

enum e_signed_in_controller_option
{
	_signed_in_controller_option_any = 0,
	_signed_in_controller_option_non_guest
};

enum user_interface_controller_handicap
{
	_user_interface_controller_handicap_none = 0,
	_user_interface_controller_handicap_minor,
	_user_interface_controller_handicap_moderate,
	_user_interface_controller_handicap_severe,

	k_user_interface_controller_handicap_count
};

/* ---------- forward declarations */

enum e_bungienet_user;
enum e_game_state;
enum e_mgs_player_state;
enum e_party_state;
enum e_window_index;
class c_controller_sign_in_setup;
class c_user_interface_storage_work_pool;
struct _XONLINE_USER;
struct s_clan_member;
struct s_online_clan;
struct s_player_configuration;
struct s_player_identifier;
struct s_player_profile;

/* ---------- types */

struct s_event_record
{
	e_event_type type;
	e_controller_index controller;
	e_controller_component component;
	short event_value;
};

class c_panorama_friends;
/* ---------- prototypes */

void user_interface_controller_request_exit(void);
long user_interface_controller_get_user_index(e_controller_index controller_index);
e_controller_index user_interface_controller_get_next_controller(e_controller_index controller_index);
bool user_interface_controller_is_player_profile_valid(e_controller_index controller_index);
class c_panorama_favorites *user_interface_favorites_get(void);
void user_interface_controller_get_player_profile(e_controller_index controller_index, s_player_profile *profile, long *profile_index);
bool user_interface_controller_get_rumble_enabled(e_controller_index controller_index);
e_controller_index user_interface_get_solo_campaign_player_controller_index(void);
long user_interface_get_solo_campaign_player_profile_index(void);
void user_interface_controller_set_saved_a_solo_level(e_controller_index controller_index);
e_map_id user_interface_get_last_campaign_level(void);
void user_interface_set_last_campaign_level(e_map_id map_id);
char const *user_interface_get_last_campaign_level_path(void);
void user_interface_controller_set_user_index(e_controller_index controller_index, long user_index);
void user_interface_controller_update_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index);
bool user_interface_controller_get_autolevel_enabled(e_controller_index controller_index);
short user_interface_controller_get_signed_in_live_account_count(void);
void user_interface_controller_set_level_completed(e_controller_index controller_index, e_map_id map_id, e_campaign_difficulty_level difficulty);
void user_interface_controller_set_handicap(e_controller_index controller_index, user_interface_controller_handicap handicap);
user_interface_controller_handicap user_interface_controller_get_handicap(e_controller_index controller_index);
void user_interface_controller_set_griefer(e_controller_index controller_index, bool griefer);
void user_interface_controller_update_network_properties(e_controller_index controller_index);
void user_interface_controller_update_and_save_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index);
void user_interface_controller_hack_invert_look_all_controllers(void);
void user_interface_controller_hack_look_speed_all_controllers(short look_speed);
void user_interface_controller_unlock_all_single_player_levels(short controller);
e_map_id user_interface_controller_get_last_campaign_level(e_controller_index controller_index);
short user_interface_controller_get_live_account_controllers_mask(void);
bool user_interface_controller_xbox_live_account_signed_in(e_controller_index controller_index);
void user_interface_controller_get_xbox_live_account(e_controller_index controller_index, _XONLINE_USER *account);
bool user_interface_controller_connected(e_controller_index controller_index);
short user_interface_controller_get_signed_in_controller_count(void);
void user_interface_controller_sign_in(e_controller_index controller_index, bool offer_gamertag_signin);
bool user_interface_controller_get_saved_a_solo_level(e_controller_index controller_index);
void user_interface_controller_get_highest_completed_solo_level(e_controller_index controller_index, e_map_id *out_map_id, e_campaign_difficulty_level *out_difficulty);
e_map_id user_interface_get_highest_completed_solo_level(void);
bool user_interface_controller_is_anyone_signed_into_xbox_live(void);
short user_interface_controller_get_signed_in_controllers_mask(void);
void user_interface_controller_sign_out_all(void);
void user_interface_controller_set_desired_team_index(e_controller_index controller_index, long desired_team_index);
long user_interface_controller_get_desired_team_index(e_controller_index controller_index);
short user_interface_controller_get_signed_in_non_guest_controller_count(void);
short user_interface_controller_get_signed_in_master_live_account_count(void);
void user_interface_controller_get_player_configuration(e_controller_index controller_index, s_player_identifier *player_identifier, s_player_configuration *player_data);
void user_interface_controller_set_bungienet_user(e_controller_index controller_index, e_bungienet_user bungienet_user);
e_bungienet_user user_interface_controller_get_bungienet_user(e_controller_index controller_index);
void user_interface_controller_set_last_used_gamertag(e_controller_index controller_index, char const gamertag[]);
bool user_interface_controller_player_profile_in_use(long profile_index);
void user_interface_controller_initialize(void);
void user_interface_controller_dispose(void);
void user_interface_controller_update(void);
void user_interface_controller_synchronize_profile_indices(void);
e_controller_index user_interface_controller_get_controller_for_user(long user_index);
void user_interface_controller_save_pending_player_profile_changes_blocking(void);
void user_interface_controller_save_pending_player_profile_changes_nonblocking(c_user_interface_storage_work_pool *work_pool);
char const *user_interface_controller_get_player_gamertag(e_controller_index controller_index);
void user_interface_queue_event(s_event_record *event);
void user_interface_controller_reset(e_controller_index controller_index);
void user_interface_controller_switch_to_offline(e_controller_index controller_index);
void user_interface_controller_xbox_live_account_set_signed_in(e_controller_index controller_index, bool signed_in);
void user_interface_controller_clear_profile(e_controller_index controller_index);
void user_interface_controller_set_xbox_live_account(e_controller_index controller_index, _XONLINE_USER *account);
wchar_t const *user_interface_controller_get_player_profile_name(e_controller_index controller_index);
e_controller_index user_interface_controller_get_primary_xbox_live_controller_signed_in(_XONLINE_USER *logged_on_users);
e_window_index user_interface_controller_get_player_specific_render_window(e_controller_index controller_index);
e_controller_index user_interface_controller_get_first_signed_in_controller(void);
bool user_interface_controller_set_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index, bool caller_handles_failures);
bool user_interface_controller_sign_in_profile(e_controller_index controller_index, long profile_index, bool caller_handles_failures);
long user_interface_controller_get_replicated_achievements(e_controller_index controller_index);
void user_interface_controller_set_replicated_achievements(e_controller_index controller_index, long replicated_achievements);
void user_interface_controller_request_exit(void);
void user_interface_controller_set_virtual_keyboard_active(bool active);

/* Functions of 2004 that do not exist in 2007, or not with these parameters. They stand here until the last caller is converted. */
e_controller_index user_interface_controller_get_first_signed_in_controller(e_signed_in_controller_option option);
void user_interface_controller_set_player_profile(e_controller_index controller_index, s_player_profile *profile, long profile_index);
void user_interface_controller_sign_in_profile(e_controller_index controller_index, long profile_index);
short user_interface_controller_get_signed_in_guest_count(e_controller_index controller_index);
c_controller_sign_in_setup *user_interface_controller_get_sign_in_setup(e_controller_index controller_index);
bool user_interface_controller_xbox_live_is_guest_account(e_controller_index controller_index);
bool user_interface_controller_get_xbox_live_clan(e_controller_index controller_index, s_online_clan *clan);
void user_interface_controller_update_current_player_state(e_controller_index controller_index, e_mgs_player_state player_state, e_game_state game_state, e_party_state party_state, short elapsed_time, short remaining_time);
bool user_interface_controller_get_notification_pending(e_controller_index controller_index);
void user_interface_controller_set_notification_pending(e_controller_index controller_index, bool notification_pending);
long user_interface_controller_get_replicated_achievements(e_controller_index controller_index);
void user_interface_controller_set_replicated_achievements(e_controller_index controller_index, long replicated_achievements);

#endif // __USER_INTERFACE_CONTROLLER_H__
