#ifndef __USER_INTERFACE_H__
#define __USER_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "game/multiplayer_game_hopper.h"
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

/* The controller (with the keyboard) and the mouse each have a focused widget. The names are guesses. */
enum e_user_interface_focus
{
	_user_interface_focus_controller = 0,
	_user_interface_focus_mouse,
	k_number_of_user_interface_focuses
};

enum e_user_interface_sound_effect
{
	_user_interface_sound_effect_cursor = 0,
	_user_interface_sound_effect_selection,
	_user_interface_sound_effect_error,
	_user_interface_sound_effect_advancing,
	_user_interface_sound_effect_retreating,
	_user_interface_sound_effect_initial_login,
	_user_interface_sound_effect_virtual_keyboard_cursor,
	_user_interface_sound_effect_virtual_keyboard_character_insertion,
	_user_interface_sound_effect_online_notification,
	_user_interface_sound_effect_tab_view_tabbing,
	_user_interface_sound_effect_pregame_countdown_timer,
	_user_interface_sound_effect_unused11,
	_user_interface_sound_effect_matchmaking_advance,
	k_number_of_user_interface_sound_effects
};

enum e_main_menu_entry_point
{
	_main_menu_entry_point_default = 0,
	_main_menu_entry_point_main_menu,
	_main_menu_entry_point_unused_postgame2,
	_main_menu_entry_point_new3, /* new in 2007, as is the last one; the names are ours */
	_main_menu_entry_point_coop_lobby,
	_main_menu_entry_point_unused_postgame4,
	_main_menu_entry_point_unused_postgame5,
	_main_menu_entry_point_postgame,
	_main_menu_entry_point_end_game,
	_main_menu_entry_point_startup,
#ifndef TAG_BUILD

	/* what the first two behind the default really are in 2007: 1 is new, 2 was main_menu in 2004. See user_interface_enter_game_shell */
	_main_menu_entry_point_demo_over = 1,
	_main_menu_entry_point_sign_out = 2
#endif
};

enum e_join_at_next_map_launch
{
	_join_at_next_map_launch_none = 0,
	_join_at_next_map_launch_ask,
	_join_at_next_map_launch_leave_squad,
	_join_at_next_map_launch_bring_squad
};

enum e_saved_game_dialog_result
{
	_saved_game_dialog_notdone = 0,
	_saved_game_dialog_done
};

enum e_ui_error
{
	_ui_error_none = NONE,

	_ui_error_unknown = 0,
	_ui_error_generic,
	_ui_error_generic_networking,
	_ui_error_system_link_generic_join_failure,
	_ui_error_system_link_no_network_connection,
	_ui_error_system_link_connection_lost,
	_ui_error_network_game_oos,
	_ui_error_xbox_live_sign_out_confirmation,
	_ui_error_confirm_revert_to_last_save,
	_ui_error_confirm_quit_without_save,
	_ui_error_confirm_delete_player_profile,
	_ui_error_confirm_delete_variant,
	_ui_error_player_profile_creation_failed,
	_ui_error_variant_profile_creation_failed,
	_ui_error_playlist_creation_failed,
	_ui_error_core_file_load_failed,
	_ui_error_mu_removed_during_player_profile_save,
	_ui_error_mu_removed_during_variant_save,
	_ui_error_mu_removed_during_playlist_save,
	_ui_error_message_saving_to_mu,
	_ui_error_message_saving_file,
	_ui_error_message_creating_player_profile,
	_ui_error_message_creating_variant_profile,
	_ui_error_message_saving_checkpoint,
	_ui_error_failed_to_load_player_profile,
	_ui_error_failed_to_load_variant,
	_ui_error_failed_to_load_playlist,
	_ui_error_failed_to_load_save_game,
	_ui_error_controller1_removed,
	_ui_error_controller2_removed,
	_ui_error_controller3_removed,
	_ui_error_controller4_removed,
	_ui_error_need_more_free_blocks_to_save,
	_ui_error_maximum_saved_game_files_already_exist,
	_ui_error_dirty_disk,
	_ui_error_xblive_cannot_access_service,
	_ui_error_xblive_title_update_required,
	_ui_error_xblive_servers_too_busy,
	_ui_error_xblive_duplicate_logon,
	_ui_error_xblive_account_management_required,
	_ui_error_warning_xblive_recommended_messages_available,
	_ui_error_xblive_invalid_match_session,
	_ui_error_warning_xblive_poor_network_performance,
	_ui_error_not_enough_open_slots_to_join_match_session,
	_ui_error_xblive_corrupt_download_content,
	_ui_error_confirm_xblive_corrupt_saved_game_file_removal,
	_ui_error_xblive_invalid_user_account,
	_ui_error_confirm_boot_clan_member,
	_ui_error_confirm_controller_sign_out,
	_ui_error_beta_xblive_service_qos_report,
	_ui_error_beta_feature_disabled,
	_ui_error_beta_network_connection_required,
	_ui_error_confirm_friend_removal,
	_ui_error_confirm_boot_to_dash,
	_ui_error_confirm_launch_xdemos,
	_ui_error_confirm_exit_game_session,
	_ui_error_xblive_connection_to_xbox_live_lost,
	_ui_error_xblive_message_send_failure,
	_ui_error_network_link_lost,
	_ui_error_network_link_required,
	_ui_error_xblive_invalid_passcode,
	_ui_error_join_aborted,
	_ui_error_join_session_not_found,
	_ui_error_join_qos_failure,
	_ui_error_join_data_decode_failure,
	_ui_error_join_game_full,
	_ui_error_join_game_closed,
	_ui_error_join_version_mismatch,
	_ui_error_join_failed_unknown_reason,
	_ui_error_join_failed_friend_in_matchmade_game,
	_ui_error_player_profile_name_must_be_unique,
	_ui_error_variant_name_must_be_unique,
	_ui_error_playlist_name_must_be_unique,
	_ui_error_saved_film_name_must_be_unique,
	_ui_error_no_free_slots_player_profile,
	_ui_error_no_free_slots_variant,
	_ui_error_no_free_slots_playlist,
	_ui_error_no_free_slots_saved_film,
	_ui_error_need_more_space_for_player_profile,
	_ui_error_need_more_space_for_variant,
	_ui_error_need_more_space_for_playlist,
	_ui_error_need_more_space_for_saved_film,
	_ui_error_cannot_set_privileges_on_member_whose_data_not_known,
	_ui_error_cant_delete_default_profile,
	_ui_error_cant_delete_default_variant,
	_ui_error_cant_delete_default_playlist,
	_ui_error_cant_delete_default_saved_film,
	_ui_error_cant_delete_profile_in_use,
	_ui_error_player_profile_name_must_have_alphanumeric_characters,
	_ui_error_variant_name_must_have_alphanumeric_characters,
	_ui_error_playlist_name_must_have_alphanumeric_characters,
	_ui_error_saved_film_name_must_have_alphanumeric_characters,
	_ui_error_teams_not_a_member,
	_ui_error_teams_insufficient_privileges,
	_ui_error_teams_server_busy,
	_ui_error_teams_team_full,
	_ui_error_teams_member_pending,
	_ui_error_teams_too_many_requests,
	_ui_error_teams_user_already_exists,
	_ui_error_teams_user_not_found,
	_ui_error_teams_user_teams_full,
	_ui_error_teams_no_task,
	_ui_error_teams_too_many_teams,
	_ui_error_teams_team_already_exists,
	_ui_error_teams_team_not_found,
	_ui_error_teams_name_contains_bad_words,
	_ui_error_teams_description_contains_bad_words,
	_ui_error_teams_motto_contains_bad_words,
	_ui_error_teams_url_contains_bad_words,
	_ui_error_teams_no_admin,
	_ui_error_teams_cannot_set_privileges_on_member_whose_data_not_known,
	_ui_error_live_unknown,
	_ui_error_confirm_delete_profile,
	_ui_error_confirm_delete_playlist,
	_ui_error_confirm_delete_saved_film,
	_ui_error_confirm_live_sign_out,
	_ui_error_confirm_confirm_friend_removal,
	_ui_error_confirm_promotion_to_superuser,
	_ui_error_warn_no_more_clan_superusers,
	_ui_error_confirm_corrupt_profile,
	_ui_error_confirm_xbox_live_sign_out,
	_ui_error_confirm_corrupt_game_variant,
	_ui_error_confirm_leave_clan,
	_ui_error_confirm_corrupt_playlist,
	_ui_error_cant_join_gameinvite_without_signon,
	_ui_confirm_proceed_to_crossgame_invite,
	_ui_confirm_decline_crossgame_invite,
	_ui_warn_insert_cd_for_crossgame_invite,
	_ui_error_need_more_space_for_saved_game,
	_ui_error_saved_game_cannot_be_loaded,
	_ui_error_confirm_controller_signout_with_guests,
	_ui_error_warning_party_closed,
	_ui_error_warning_party_required,
	_ui_error_warning_party_full,
	_ui_error_warning_player_in_mm_game,
	_ui_error_xblive_failed_to_sign_in,
	_ui_error_cant_sign_out_master_with_guests,
	_ui_error_this_dot_command_is_obsolete,
	_ui_error_this_has_not_been_unlocked,
	_ui_error_confirm_leave_lobby,
	_ui_error_confirm_party_leader_leave_matchmaking,
	_ui_error_confirm_single_box_leave_matchmaking,
	_ui_error_clan_name_not_valid,
	_ui_error_player_list_full,
	_ui_error_recipient_has_blocked_you,
	_ui_error_friend_pending,
	_ui_error_too_many_requests,
	_ui_error_player_already_in_list,
	_ui_error_gamertag_not_found,
	_ui_error_cannot_message_self,
	_ui_error_warning_last_overlord_cant_leave_clan,
	_ui_error_confirm_boot_player,
	_ui_error_confirm_party_member_leave_pcr,
	_ui_error_cannot_sign_in_during_countdown,
	_ui_error_xblive_invalid_user,
	_ui_error_xblive_user_not_authorized,
	_ui_error_OBSOLETE,
	_ui_error_OBSOLETE2,
	_ui_error_xblive_banned_xbox,
	_ui_error_xblive_banned_user,
	_ui_error_xblive_banned_title,
	_ui_error_confirm_exit_game_session_leader,
	_ui_error_message_objectionable_content,
	_ui_error_confirm_enter_downloader,
	_ui_error_confirm_block_user,
	_ui_error_confirm_negative_feedback,
	_ui_error_confirm_change_clan_member_level,
	_ui_error_blank_gamertag,
	_ui_error_confirm_save_and_exit_campaign,
	_ui_error_cant_join_during_matchmaking,
	_ui_error_confirm_restart_level,
	_ui_error_matchmaking_failure_generic,
	_ui_error_matchmaking_failure_missing_content,
	_ui_error_matchmaking_failure_aborted,
	_ui_error_matchmaking_failure_membership_changed,
	_ui_error_confirm_end_game_session,
	_ui_error_confirm_exit_game_session_only_player,
	_ui_error_confirm_exit_game_session_xbox_live_ranked_leader,
	_ui_error_confirm_exit_game_session_xbox_live_ranked,
	_ui_error_confirm_exit_game_session_xbox_live_leader,
	_ui_error_confirm_exit_game_session_xbox_live_only_player,
	_ui_error_confirm_exit_game_session_xbox_live,
	_ui_error_recipient_list_full,
	_ui_error_confirm_exit_campaign,
	_ui_error_xblive_connection_to_xbox_live_lost_save_and_quit,
	_ui_error_booted_from_session,
	_ui_error_confirm_exit_game_session_xbox_live_guest,
	_ui_error_confirm_exit_game_session_xbox_live_ranked_only_player,
	_ui_error_confirm_exit_game_session_xbox_live_unranked_only_player,
	_ui_error_confirm_exit_game_session_xbox_live_unranked_leader,
	_ui_error_confirm_exit_game_session_xbox_live_unranked,
	_ui_error_cant_join_friend_while_in_matchmade_game,
	_ui_error_map_load_failure,
	_ui_error_confirm_campaign_without_achievements,
	_ui_error_no_live_menu_branch_without_signin,
	_ui_error_map_out_of_hard_disk_space,
	_ui_error_device_not_supported,
	_ui_error_achievements_interrupted,
	_confirm_lose_progress,
	_ui_error_beta_achievements_disabled,
	_ui_error_cannot_connect_versions_wrong,
	_ui_error_confirm_booted_from_session,
	_ui_error_confirm_boot_player_from_squad,
	_ui_error_confirm_leave_system_link_lobby,
	_ui_error_confirm_party_member_leave_matchmaking,
	_ui_error_confirm_quit_single_player,
	_ui_error_controller_removed,
	_ui_error_download_in_progress,
	_ui_error_download_fail,
	_ui_error_failed_to_load_map,
	_ui_error_feature_requires_gold,
	_ui_error_keyboard_mapping,
	_ui_error_keyboard_removed,
	_ui_error_live_game_unavailable,
	_ui_error_map_missing,
	_ui_error_matchmaking_failed_generic,
	_ui_error_matchmaking_failed_missing_content,
	_ui_error_mouse_removed,
	_ui_error_party_not_all_on_live,
	_ui_error_party_subnet_not_shared,
	_ui_error_required_game_update,
	_ui_error_saved_game_cannot_be_saved,
	_ui_error_sound_microphone_not_supported,
	_ui_error_system_link_direct_IP,
	_ui_error_text_chat_muted,
	_ui_error_text_chat_parental_controls,
	_ui_error_update_start,
	_ui_error_update_fail,
	_ui_error_update_fail_blocks,
	_ui_error_update_exists,
	_ui_error_insert_original,
	_ui_error_update_fail_network_lost,
	_ui_error_update_mp_out_of_sync,
	_ui_error_update_must_upgrade,
	_ui_error_voice_gold_required,
	_ui_error_voice_parental_controls,
	_ui_error_warning_xblive_poor_network_perofrmance,
	_ui_error_you_missing_map,
	_ui_error_someone_missing_map,
	_ui_error_tnp_no_source,
	_ui_error_tnp_disk_read,
	_ui_error_tnp_no_engine_running,
	_ui_error_tnp_signature_verification,
	_ui_error_tnp_drive_removed,
	_ui_error_tnp_disk_full,
	_ui_error_tnp_permissions,
	_ui_error_tnp_unknown,
	_ui_error_continue_install,
	_ui_error_cancel_install,
	_ui_error_confirm_upsell_gold,
	_ui_error_add_to_favorites,
	_ui_error_remove_from_favorites,
	_ui_error_updating_favorites,
	_ui_error_choose_exisiting_checkpoint_location,
	_ui_error_choose_new_checkpoint_location_checkpoints_exist_on_live_and_locally,
	_ui_error_choose_new_checkpoint_location_checkpoints_exist_on_live,
	_ui_error_choose_new_checkpoint_location_checkpoints_exist_locally,
	_ui_error_download_map,
	_ui_error_want_to_download_map,
	_ui_error_ok_download_map,
	_ui_error_cancel_download_map,
	_ui_error_not_gold_no_map_download,
	_ui_error_map_download_connection_lost,
	_ui_error_map_download_collision,
	_ui_error_map_download_disk_write_error,
	_ui_error_matchmaking_failed_no_games,
	_ui_error_matchmaking_failed_timeout,
	_ui_error_live_checkpoint_connection_dropped,
	_ui_error_live_checkpoint_hash_mismatch,
	_ui_error_join_gold_game_not_allowed,
	_ui_error_join_locked_game_not_allowed,
	_ui_error_system_link_port_in_use,
	_ui_error_invite_requires_signin,
	_ui_error_overwrite_custom_keyboard_mappings,
	_ui_error_profile_version_mismatch,
	_ui_error_profane_map_name,
	_ui_error_profane_variant_name,
	_ui_error_demo_version_no_more_for_you,
	_ui_error_no_fullscreen_res,
	_ui_error_install_not_complete,
	_ui_error_lan_fail_download_map,
	_ui_error_locater_service_failed,
	_ui_error_double_mapping_actions,
	_ui_error_no_multiplayer_achievements_for_silver,
	_ui_error_map_download_in_game,
	_ui_error_locator_service_timed_out,
	_ui_error_connection_to_host_lost,
	_ui_error_map_download_profane_name,
	k_ui_error_count
};

/* What user_interface_set_target_player does about the clan of the player. */
enum e_clan_info_task
{
	_clan_info_task_search = 0,
	_clan_info_task_clear,
	_clan_info_task_keep
};

/* The screens a tag can describe. */
enum e_screen_id
{
	_screen_none = NONE,

#ifdef TAG_BUILD
	_screen_test = 1,
#endif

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
	_screen_custom_game_profile_select_editing,
	_screen_postgame_statistics,
	_screen_playlist_map_select,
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
	_screen_confirm_resolution = 293,

	_screen_mp_alpha_legal_warning = 203,
	_screen_squad_join_progress_dialog,

	_screen_custom_game_map_select = 206,
	_screen_game_engine_category_play,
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

	_screen_subtitle_display_setting = 242,
	_screen_keyboard_settings_menu,
	_screen_keyboard_settings_menu_in_game,
	_screen_invert_dual_wield_setting_menu,

	_screen_bungie_news = 247,
	_screen_filter_select,
	_screen_live_game_browser,

	_screen_game_details = 250,

	_screen_advanced_keyboard_settings_menu = 253,
	_screen_advanced_keyboard_settings_menu_in_game,

	_screen_variant_options = 255,
	_screen_video_settings,
	_screen_audio_settings,
	_screen_main_keyboard_settings_menu,
	_screen_pause_settings,
	_screen_multiplayer_keyboard_settings,
	_screen_multiplayer_video_settings,
	_screen_multiplayer_audio_settings,
	_screen_volume_menu,

	_screen_speaker_config_menu = 267,
	_screen_restore_audio_defaults_setting_menu,
	_screen_resolution_menu,

	_screen_display_mode_menu = 271,
	_screen_brightness_level_menu,
	_screen_gamma_menu,
	_screen_anti_aliasing_menu,

	_screen_restore_video_defaults_setting_menu = 276,
	_screen_search_option_maps_menu,
	_screen_search_option_gametype_menu,
	_screen_search_option_variant_menu,
	_screen_search_option_gold_only_menu,
	_screen_search_option_dedicated_server_menu,
	_screen_search_option_max_players_menu,
	_screen_search_option_favorites_menu,
	_screen_search_option_show_full_games_menu,
	_screen_safe_area_menu,
	_screen_find_game_menu,

	_screen_lod_menu = 290,
	_screen_refresh_menu,
	_screen_esrb_warning,

	_screen_mouse_invert_look_setting_menu = 294,

	_screen_network_adapter_menu = 296,
	_screen_about_dialog_menu
};

enum e_screen_widget_setup_flags
{
	_screen_widget_setup_going_backward_bit = 0,
	_screen_widget_setup_no_history_bit,
	_screen_widget_setup_clear_history_bit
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
#ifndef TAG_BUILD
	_button_key_x_save_a_edit_b_cancel,
	_button_key_a_select_b_back_y_refresh,
	_button_key_a_accept_b_cancel,
#endif
	k_number_of_button_keys
};

/* ---------- forward declarations */

enum e_controller_index;
enum e_online_logon_result;
enum e_scenario_type;
enum e_user_interface_channel;
enum e_virtual_keyboard_context;
class c_screen_widget;
class c_screen_xbox_live_task_progress_dialog;
class c_user_interface_widget;
struct _SYSTEMTIME;
struct _XONLINE_USER;
struct s_animation_keyframe_reference;
struct s_campaign_runtime_level_definition;
struct s_clan_member;
struct s_event_record;
struct s_game_variant;
struct s_game_variant_playlist;
struct s_list_item_skin_definition;
struct s_online_clan;
struct s_player_profile;
struct s_target_online_player;
struct s_user_interface_tag_globals;
struct s_xuid;

/* ---------- types */

/* What has to survive when a screen is reloaded. */
struct s_screen_widget_state
{
	long unknown0;
	long focused_widget_serialization_id;
	long focused_list_item_index;
};

struct c_screen_widget_setup_parameters
{
	c_screen_widget_setup_parameters();
	void initialize(short controller_mask, e_user_interface_channel channel, e_window_index window_index, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *));
	void initialize_with_flags(short flags, short controller_mask, e_user_interface_channel channel, e_window_index window_index, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *));
	void initialize_full(short flags, short controller_mask, e_user_interface_channel channel, e_window_index window_index, s_screen_widget_state *state, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *));
	c_screen_widget *load();

	short m_flags;
	short m_controller_mask;
	e_user_interface_channel m_channel;
	e_window_index m_window_index;
	long m_unknownC;
	s_screen_widget_state m_state;
	c_screen_widget *(*m_load_function)(c_screen_widget_setup_parameters *);
};

typedef e_saved_game_dialog_result (*t_saved_game_dialog_update_callback)(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error);

struct s_user_interface_shared_globals
{
	byte pad0[0x44];
	real overlayed_screen_alpha_mod;
	short incremental_text_update_period_milliseconds;
	short incremental_text_block_character;
	real callout_text_scale;
	real_argb_color progress_bar_color;
	real near_clip_plane_distance;
	real projection_plane_distance;
	real far_clip_plane_distance;
	real_argb_color overlayed_interface_color;
	byte pad7C[0xC];
	/* s_ui_error_category */
	tag_block error_categories;
	tag_reference sounds[16];
	tag_reference global_bitmaps;
	tag_reference global_text_strings;
	/* s_widget_animation_definition */
	tag_block screen_animations;
	/* s_shape_group_reference */
	tag_block shape_groups;
	/* s_persistant_animation_reference */
	tag_block background_animations;
	/* tag_reference */
	tag_block list_item_skins;
	tag_reference button_key_type_strings;
	tag_reference game_type_strings;
	tag_reference unused_strings;
	/* s_skill_level_rank_definition */
	tag_block skill_level_ranks;
	short full_screen_header_text_font;
	short large_dialog_header_text_font;
	short half_dialog_header_text_font;
	short quarter_dialog_header_text_font;
	real_argb_color default_text_color;
	rectangle2d full_screen_header_text_bounds;
	rectangle2d full_screen_button_key_text_bounds;
	rectangle2d large_dialog_header_text_bounds;
	rectangle2d large_dialog_button_key_text_bounds;
	rectangle2d half_dialog_header_text_bounds;
	rectangle2d half_dialog_button_key_text_bounds;
	rectangle2d quarter_dialog_header_text_bounds;
	rectangle2d quarter_dialog_button_key_text_bounds;
	tag_reference main_menu_music;
	long main_menu_music_fade_time_milliseconds;
};

/* ---------- prototypes */

void user_interface_initialize();
void user_interface_dispose();
void user_interface_initialize_for_new_map();
void user_interface_dispose_from_old_map();
void user_interface_update(real shell_seconds_elapsed);
void user_interface_render_begin();
void user_interface_render_end();
void user_interface_render(e_controller_index controller, e_window_index window_index, rectangle2d const *bounds);
void user_interface_render_quad_in_window(rectangle2d const *bounds, dword color);
void user_interface_render_quad_in_viewport(rectangle2d const *viewport_bounds, dword color);
bool user_interface_is_active();
bool user_interface_is_active_for_user(long user_index);
bool user_interface_process_one_event(s_event_record *event);
void unhandled_event(s_event_record *event);
void user_interface_reclaim_memory();
real user_interface_get_near_clip_plane_distance();
real user_interface_get_projection_plane_distance();
real user_interface_get_far_clip_plane_distance();
unsigned long user_interface_milliseconds();
short user_interface_get_loaded_scenario_type();
e_scenario_type user_interface_try_and_get_loaded_scenario_type(void);
e_screen_id user_interface_get_current_driving_screen();
void user_interface_set_newest_screen(e_screen_id screen_id);
e_window_index user_interface_get_current_rendered_window();
void user_interface_advance_to_screen(c_screen_widget *new_screen, c_screen_widget_setup_parameters *parameters);
/* the names are ours: main menu when the user is not signed in to LIVE */
void user_interface_go_back(e_user_interface_channel channel_type, e_window_index window_index);
void user_interface_go_back_multiple(e_user_interface_channel channel_type, e_window_index window_index, short count);
bool user_interface_go_back_to_screen(e_user_interface_channel channel_type, e_window_index window_index, e_screen_id screen_id);
bool user_interface_tag_exists(e_screen_id screen_id);
long user_interface_locate_tag(e_screen_id screen_id);
void user_interface_dispose_screen(c_screen_widget *screen);
void user_interface_dispose_screen_on_channel(e_user_interface_channel channel_type, e_window_index window_index, e_screen_id screen_id);
void user_interface_dispose_screen_internal(c_screen_widget *screen);
bool user_interface_is_screen_active_on_channel(e_user_interface_channel channel_type, e_window_index window_index, e_screen_id screen_id);
s_user_interface_tag_globals const *user_interface_tag_globals_try_and_get();
s_user_interface_shared_globals const *user_interface_shared_tag_globals_try_and_get();
s_list_item_skin_definition const *user_interface_get_list_item_skin(short skin_index);
void user_interface_enter_game_shell(e_main_menu_entry_point entry_point);
void user_interface_load_postgame_stats();
void user_interface_dispose_expanded_online_y_menu();
void user_interface_try_to_join_target_online_user_at_next_map_load(e_join_at_next_map_launch mode);
void user_interface_handle_online_logon_result(e_online_logon_result result, bool changing_logon_users);
void user_interface_display_task_progress_dialog(
	long task_index,
	e_controller_index controller_index,
	void (*update_function)(c_screen_xbox_live_task_progress_dialog *),
	void (*cancel_function)(c_screen_xbox_live_task_progress_dialog *),
	void *data);
void user_interface_disconnect();
void user_interface_get_target_player(s_target_online_player *out_player);
void user_interface_set_target_player(s_target_online_player const *player, e_clan_info_task clan_info_task);
void user_interface_set_target_player_joining_game(bool joining_game);
bool user_interface_get_target_player_joining_game();
s_xuid const *user_interface_get_target_player_xuid(s_target_online_player const *online_player);
char const *user_interface_get_target_player_gamertag(s_target_online_player const *online_player);
void user_interface_get_target_player_clan(s_online_clan *clan, s_clan_member *clan_member);
void user_interface_set_join_or_leave_clan_xuid(s_xuid const *xuid);
s_xuid const *user_interface_get_join_or_leave_clan_xuid();
void user_interface_set_driving_online_menu_player(_XONLINE_USER *player);
_XONLINE_USER const *user_interface_get_driving_online_menu_player();
void user_interface_create_new_variant(s_game_variant *out_variant, e_saved_game_file_type saved_game_file_type);
void user_interface_begin_variant_editing(long index, s_game_variant *variant);
long user_interface_get_edit_variant_index();
s_game_variant *user_interface_get_edit_variant();
void user_interface_delete_edit_variant();
void user_interface_end_variant_editing();
void user_interface_cancel_variant_editing();
long user_interface_get_variant_storage_block_size();
void user_interface_handle_variant_file_error(short controller_mask, e_saved_game_file_error error_code);
void user_interface_begin_player_profile_editing(e_controller_index controller_index, long index, s_player_profile *profile);
e_controller_index user_interface_get_edit_player_controller_index();
s_player_profile *user_interface_get_edit_player_profile();
long user_interface_get_edit_player_profile_index();
void user_interface_delete_edit_player_profile();
void user_interface_delete_saved_game_file(long index);
void user_interface_save_edit_player_profile_nonblocking();
void user_interface_end_player_profile_editing_nonblocking();
void user_interface_cancel_player_profile_editing();
bool user_interface_change_favorite(unsigned __int64 const *favorite);
bool user_interface_create_new_profile(e_controller_index controller_index, e_virtual_keyboard_context context);
long user_interface_get_player_profile_storage_block_size();
long user_interface_get_player_profile_progress_block_size();
void user_interface_handle_player_profile_file_error(short controller_mask, e_saved_game_file_error error_code);
void user_interface_set_playlist_to_live_hopper(s_game_variant_playlist const *playlist, e_network_game_hopper hopper);
void user_interface_clear_playlist();
long user_interface_get_total_minimal_storage_block_size();
bool user_interface_can_play_in_hopper(e_network_game_hopper hopper);
e_network_game_hopper user_interface_get_playlist_hopper();
void user_interface_set_selected_campaign_id(e_campaign_id campaign_id);
void user_interface_set_selected_campaign_map_id(e_map_id map_id);
void user_interface_set_selected_campaign_difficulty(long difficulty);
void user_interface_set_reload_from_persistent_storage(bool reload);
e_campaign_id user_interface_get_selected_campaign_id();
e_map_id user_interface_get_selected_campaign_map_id();
s_campaign_runtime_level_definition const *levels_get_selected_campaign_map();
long user_interface_get_selected_campaign_difficulty();
bool user_interface_get_reload_from_persistent_storage();
char const *user_interface_get_selected_campaign_path();
void debug_user_interface_load_main_menu();
void debug_enable_text_bounds(bool enable);
void debug_render_title_safe_bounds(bool enable);
void set_debug_frame_element_bounds(bool enable);
bool get_debug_frame_element_bounds();
void user_interface_debug_set_display_screen_tag_path(bool enable);
bool user_interface_debug_display_screen_tag_path();
void user_interface_debug_show_current_screen_tag(char const *channel_name);
bool user_interface_beta_version();
void user_interface_set_beta_version(bool beta_version);
void user_interface_test_screen(char const *screen_name);
void user_interface_test_transition_out_console_screen();
s_animation_keyframe_reference *user_interface_globals_get_gameshell_background_animation(short animation_index, long *period_milliseconds, short *direction, short *number_of_keyframes);
c_user_interface_widget *user_interface_globals_get_focused_widget(e_user_interface_focus focus, e_user_interface_channel channel_index, e_window_index window_index);
void user_interface_globals_set_focused_widget(e_user_interface_focus focus, e_user_interface_channel channel_index, e_window_index window_index, c_user_interface_widget *widget);
bool user_interface_being_driven_by_specific_controller_not_any_controller(e_controller_index controller_index);
bool user_interface_attached_to_controller(e_controller_index controller_index);
bool user_interface_active_on_channel_in_window(e_user_interface_channel channel_type, e_window_index window_index);
bool user_interface_active_on_channel_in_any_window(e_user_interface_channel channel_type);
bool user_interface_active_any_channel_any_window();
bool user_interface_dialog_any_error_active_any_window(e_user_interface_channel channel_type);
bool user_interface_dialog_error_active(e_user_interface_channel channel_type, e_window_index window_index, e_ui_error error_code);
bool user_interface_active_map_switch_preventing_dialog();
void user_interface_launching_single_player_campaign(bool launching);
void user_interface_set_newest_error(e_ui_error error_code);
void button_key_type_get_string(e_button_key key_type, c_static_wchar_string<512> *out_string);
string_id color_index_to_string_id(c_player_color_index color_index);
string_id emblem_index_to_string_id(byte emblem_index);
string_id foreground_emblem_index_to_string_id(byte foreground_emblem_index);
string_id background_emblem_index_to_string_id(byte background_emblem_index);
long player_skill_level_to_rank_index(long skill_level);
c_screen_widget *load_console_dialog(short controller_mask, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *));
c_screen_widget *load_console_screen(short controller_mask, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *));
void user_interface_set_time(_SYSTEMTIME const &time);
word user_interface_get_hour();
word user_interface_get_minute();
word user_interface_get_day();
word user_interface_get_month();
word user_interface_get_year();
void sign_out_all_controllers_to_play_non_live_game();
char const *user_interface_get_error_string(e_ui_error error_code);
void user_interface_save_pending_changes_blocking();
void user_interface_save_progress();
unsigned long user_interface_milliseconds_at_last_event();
long user_interface_get_main_menu_music_fade_time_milliseconds();
void user_interface_dispose_all_active_ui();
void user_interface_dispose_all_active_ui_except_gameshell_and_game_error();
void user_interface_set_xbox_live_lobby(bool xbox_live_lobby); /* new in 2007, in the place of the bad download flag; the name is ours */
bool user_interface_is_xbox_live_lobby();
bool user_interface_main_menu_music_done_fading_out();
real user_interface_main_menu_music_fade_out_progress();
bool user_interface_should_render_fancy();
bool user_interface_should_render_at_origin();
void user_interface_play_sound(e_user_interface_sound_effect sound_effect);

#ifndef TAG_BUILD
/* new in 2007; the names are ours unless the board has them from elsewhere */
class c_panorama_achievements;
class c_panorama_favorites;
class c_panorama_friends;
class c_panorama_user_history;
class c_panorama_user_profile;

c_panorama_friends *user_interface_friends_get(void);
c_panorama_favorites *user_interface_favorites_get(void);
c_panorama_user_history *user_interface_controller_get_user_history(void);
c_panorama_achievements *user_interface_controller_get_achievements(void);
c_panorama_user_profile *user_interface_user_profile_get(void);
unsigned __int64 const *user_interface_get_changed_favorite(void);
void unhandled_event(s_event_record *event);
void user_interface_get_mouse_focus_state(bool *has_focused_widget, bool *cursor_on_focused_widget);
bool user_interface_window_is_topmost(e_user_interface_channel channel_type, e_window_index window_index);
void user_interface_set_bungie_news_active(bool active);
bool user_interface_get_bungie_news_active(void);
void user_interface_clear_focused_widgets(void); /* the name is ours */
#endif

/* ---------- globals */

extern real g_ui_time_scale;

#endif // __USER_INTERFACE_H__
