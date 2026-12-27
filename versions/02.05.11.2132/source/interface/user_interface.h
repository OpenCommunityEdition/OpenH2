#ifndef __USER_INTERFACE_H__
#define __USER_INTERFACE_H__
#pragma once

#include "networking/online/online_task.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_window_index
{
	k_no_window = NONE,

	_window0 = 0,
	_window1,
	_window2,
	_window3,
	_console_window,
	k_number_of_render_windows
};

enum e_user_interface_sound_effect
{
	_user_interface_sound_effect_cursor = 0,
	_user_interface_sound_effect_selection,
	_user_interface_sound_effect_error,
	_user_interface_sound_effect_advancing,
	_user_interface_sound_effect_retreating,
	k_number_of_user_interface_sound_effects
};

enum e_main_menu_entry_point
{
	_main_menu_entry_point_default = 0,
	_main_menu_entry_point_splitscreen_pregame,
	_main_menu_entry_point_server_pregame,
	_main_menu_entry_point_client_pregame
};

/* The screens a tag can describe. */
enum e_screen_id
{
	_screen_none = NONE,

	_screen_gameshell_background_pane = 5,
	_screen_main_menu,
	_screen_error_dialog_ok_cancel,
	_screen_error_dialog_ok,
	_screen_press_start_introduction,
	_screen_single_player_profile_select,
	_screen_single_player_level_select,
	_screen_single_player_difficulty_select,
	_screen_network_squad_browser,
	_screen_multiplayer_pregame_lobby,
	_screen_custom_game_profile_select,
	_screen_postgame_statistics,
	_screen_custom_game_map_select,
	_screen_single_player_pause_game,
	_screen_settings,
	_screen_gamertag_select,
	_screen_gamertag_passcode_entry,

	_screen_squad_settings = 23,
	_screen_squad_game_settings,
	_screen_squad_privacy_settings,
	_screen_online_y_menu_gameshell,
	_screen_online_y_menu_gameshell_collapsed,
	_screen_online_y_menu_ingame,

	_screen_4way_signin = 30,
	_screen_online_player_selected_dialog,

	_screen_live_feedback_dialog = 34,

	_screen_voice_message_record = 36,

	_screen_player_profile_edit = 38,
	_screen_controller_settings_menu,
	_screen_button_settings_menu,
	_screen_thumbstick_settings_menu,
	_screen_look_sensitivity_menu,
	_screen_invert_look_setting_menu,
	_screen_auto_level_setting_menu,
	_screen_handicap_setting_menu,

	_screen_multiplayer_setting_menu = 47,

	_screen_choose_emblem_foreground = 49,
	_screen_choose_color,

	_screen_choose_model = 52,

	_screen_voice_mask = 54,
	_screen_voice_through_tv,

	_screen_xbox_live_appear_offline = 58,

	_screen_game_engine_category = 60,

	_screen_virtual_keyboard = 167,
	_screen_custom_game_menu,
	_screen_slayer_quick_options,
	_screen_king_of_the_hill_quick_options,

	_screen_oddball_quick_options = 172,
	_screen_juggernaut_quick_options,

	_screen_capture_the_flag_quick_options = 175,
	_screen_assault_quick_options,
	_screen_squad_leader_player_select,
	_screen_variant_editing_options,
	_screen_playlist_listing_edit,
	_screen_playlist_edit,

	_screen_xbox_live_task_progress_dialog = 182,
	_screen_vibration_setting_menu,

	_screen_pregame_statistics = 185,
	_screen_xbox_live_main_menu,

	_screen_territories_quick_options = 191,
	_screen_online_notification_beeper,
	_screen_single_player_profile_select_fancy,
	_screen_saved_game_file_actions,
	_screen_multiplayer_start_menu,
	_screen_multiplayer_player_settings,

	_screen_multiplayer_change_team = 198,

	_screen_multiplayer_controller_settings = 200,

	_screen_mp_alpha_legal_warning = 203,
	_screen_squad_join_progress_dialog,

	_screen_game_engine_category_play = 207,
	_screen_custom_game_profile_select_play,
	_screen_loading_progress,
	_screen_matchmaking_progress,
	_screen_live_message_display,
	_screen_fade_to_black,

	_screen_xbox_live_message_send = 215,
	_screen_friends_options,
	_screen_clan_options,
	_screen_campaign_options,
	_screen_playlist_listing_online,
	_screen_playlist_listing_offline,
	_screen_variant_options_editing,
	_screen_variant_options_quick,
	_screen_variant_parameter_setting,

	_screen_multiple_choice_dialog = 230,
	_screen_network_transition_progress,

	_screen_choose_emblem_background = 233,
	_screen_button_settings_menu_in_game,
	_screen_thumbstick_settings_menu_in_game,
	_screen_clan_member_privileges,
	_screen_playlist_listing_online_game_options,
	_screen_saved_game_dialog,

	_screen_error_dialog_ok_cancel_fullscreen = 240,

	_screen_subtitle_display_setting = 242
};

enum e_screen_widget_setup_flags
{
	_screen_widget_setup_going_backward_bit = 0,
	_screen_widget_setup_no_history_bit,
	_screen_widget_setup_clear_history_bit,
	k_screen_widget_setup_flags_count
};

/* The help text at the bottom of a screen. */
enum e_button_key
{
	_button_key_none = 0,
	_button_key_a_select_b_back,
	_button_key_a_select_b_cancel,
	_button_key_a_enter_b_cancel,
	_button_key_y_xbox_live_players,
	_button_key_x_friends_options,
	_button_key_x_clan_options,
	_button_key_x_recent_players_options,
	_button_key_x_options,
	_button_key_a_select,
	_button_key_x_settings_a_select_b_back,
	_button_key_x_delete_a_select_b_done,
	_button_key_a_accept,
	_button_key_b_cancel,
	_button_key_y_xbox_live_players_a_select_b_back,
	_button_key_y_xbox_live_players_a_select_b_cancel,
	_button_key_y_xbox_live_players_a_enter_b_cancel,
	_button_key_y_xbox_live_players_a_select,
	_button_key_y_xbox_live_players_a_select_b_done,
	_button_key_y_xbox_live_players_a_accept,
	_button_key_y_xbox_live_players_b_cancel,
	_button_key_x_delete_a_select_b_back,
	_button_key_a_ok,
	k_number_of_button_keys
};

/* ---------- forward declarations */

enum e_online_logon_result;
enum e_user_interface_channel;
class c_screen_widget;
class c_user_interface_process;
class c_user_interface_widget;
struct s_animation_keyframe_reference;
struct s_event_record;
struct s_list_item_skin_definition;
struct s_user_interface_tag_globals;

/* ---------- types */

union rectangle2d;

/* What has to survive when a screen is reloaded. */
struct s_screen_widget_state
{
	long unknown0;
	long focused_widget_serialization_id;
	long focused_list_item_index;
};

/* load_function makes the screen that the other parameters are for. */
struct s_screen_widget_setup_parameters
{
	short flags;
	short controller_mask;
	e_user_interface_channel channel;
	e_window_index window_index;
	s_screen_widget_state state;
	c_screen_widget *(*load_function)(s_screen_widget_setup_parameters *);
};

struct s_animated_model_reference
{
	tag_reference model;
	tag_reference animations;
};

struct s_shape_group_reference
{
	tag_block shapes;              /* s_shape_block_reference */
};

struct s_user_interface_tag_globals
{
	tag_block screen_widgets;      /* tag_reference */
	tag_block animated_models;     /* s_animated_model_reference */
	tag_reference sounds[16];
	tag_reference global_bitmaps;
	tag_reference global_text_strings;
	byte unknown138[0xC];
	tag_block screen_animations;   /* s_widget_animation_definition */
	tag_block shape_groups;        /* s_shape_group_reference */
	tag_block gameshell_background_animations; /* s_gameshell_background_animation_definition */
	tag_block list_item_skins;     /* tag_reference */
	byte unknown174[0x144];
	real overlayed_interface_alpha_modifier;
	short full_screen_header_text_font;
	short dialog_header_text_font;
	real_argb_color header_text_color;
	rectangle2d full_screen_header_text_bounds;
	rectangle2d dialog_header_text_bounds;
	byte unknown2E0[0x10];
	rectangle2d full_screen_button_key_text_bounds;
	rectangle2d dialog_button_key_text_bounds;
	short incremental_text_update_period_milliseconds;
	short incremental_text_block_character;
	short callout_text_font;
	real callout_text_scale;
	real_argb_color focused_text_color;
	real near_clip_plane_distance;
	real projection_plane_distance;
	real far_clip_plane_distance;
};

/* ---------- prototypes */

void user_interface_initialize();
void user_interface_dispose();
void user_interface_initialize_for_new_map();
void user_interface_dispose_from_old_map();
void user_interface_load_tags_for_scenario(long scenario_tag_index);
void user_interface_unload_tags(void);
void user_interface_update(real shell_seconds_elapsed);
unsigned long user_interface_milliseconds(void);
void user_interface_render_begin();
void user_interface_render_end();
void user_interface_render(e_window_index window, rectangle2d const *bounds);
bool user_interface_is_active();
void user_interface_process_one_event(s_event_record *event);
real user_interface_get_near_clip_plane_distance();
real user_interface_get_projection_plane_distance();
real user_interface_get_far_clip_plane_distance();
void user_interface_update_tag_globals(void);
short user_interface_get_loaded_scenario_type();
void user_interface_advance_to_screen(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters);
void user_interface_go_back(e_user_interface_channel channel_type, e_window_index window_index);
c_user_interface_process *user_interface_get_active_process(e_window_index window_index);
long user_interface_locate_tag(e_screen_id screen_id);
void user_interface_dispose_screen(c_screen_widget *screen);
void user_interface_sign_in_controller(char controller_index);
void user_interface_dispose_screen_internal(c_screen_widget *screen);
s_user_interface_tag_globals *user_interface_tag_globals_get();
s_user_interface_tag_globals *user_interface_tag_globals_try_and_get();
s_list_item_skin_definition *user_interface_get_list_item_skin(short skin_index);
void user_interface_enter_game_shell(long entry_point);
void user_interface_load_postgame_stats();
void user_interface_online_logon(void);
void user_interface_online_logout_one_controller(char controller_index);
void user_interface_online_logout_everyone(void);
bool user_interface_online_connection_active(void);
e_online_logon_result user_interface_get_online_logon_progress(void);
void debug_user_interface_load_main_menu();
void debug_enable_text_bounds(bool enable);
void user_interface_test_screen(char const *screen_name);
void user_interface_test_transition_out_console_screen();
s_animation_keyframe_reference *user_interface_globals_get_gameshell_background_animation(short animation_index, long *period_milliseconds, short *direction, short *number_of_keyframes);
c_user_interface_widget *user_interface_globals_get_focused_widget(e_user_interface_channel channel_index, e_window_index window_index);
void user_interface_globals_set_focused_widget(e_user_interface_channel channel_index, e_window_index window_index, c_user_interface_widget *widget);
void user_interface_dispose_all_active_ui();
bool user_interface_overlayed_elements_present(e_window_index window_index);
void user_interface_play_sound(e_user_interface_sound_effect sound_effect);

#endif // __USER_INTERFACE_H__
