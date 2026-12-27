#ifndef __USER_INTERFACE_NETWORKING_H__
#define __USER_INTERFACE_NETWORKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "networking/online/online_nat.h"

/* ---------- constants */

enum e_active_multiplayer_mode
{
	_active_multiplayer_mode_none = NONE,
	_active_multiplayer_mode_splitscreen_coop,
	_active_multiplayer_mode_splitscreen_custom,
	_active_multiplayer_mode_system_link_coop,
	_active_multiplayer_mode_system_link_custom,
	_active_multiplayer_mode_xbox_live_coop,
	_active_multiplayer_mode_xbox_live_custom,
	_active_multiplayer_mode_xbox_live_matchmaking,
	k_active_multiplayer_mode_count
};

enum e_squad_join_permission
{
	_permission_game_open = 0,
	_permission_game_gold_only, /* new in 2007; the name is ours */
	_permission_game_invite,
	_permission_game_closed,
	k_number_of_squad_join_permissions
};

enum e_desired_multiplayer_mode
{
	_desired_multiplayer_mode_none = NONE,
	_desired_multiplayer_mode_coop,
	_desired_multiplayer_mode_unused1,
	_desired_multiplayer_mode_custom,
	_desired_multiplayer_mode_matchmaking,
	k_number_of_desired_multiplayer_modes
};

enum e_session_game_mode
{
	_session_game_mode_none = 0,
	_session_game_mode_browsing,
	_session_game_mode_pregame,
	_session_game_mode_ingame,
	_session_game_mode_unused4,
	_session_game_mode_postgame,
	_session_game_mode_joining,
	_session_game_mode_matchmaking,
	k_number_of_session_game_modes
};

enum e_session_join_result
{
	_session_join_result_in_progress = 0,
	_session_join_result_unused1,
	_session_join_result_aborted,
	_session_join_result_success,
	_session_join_result_failed_to_find_session,
	_session_join_result_qos_failed,
	_session_join_result_qos_decode_failed,
	_session_join_result_not_enough_space,
	_session_join_result_game_not_open,
	_session_join_result_incompatible_build,
	_session_join_result_target_is_in_matchmaking,
	_session_join_result_generic_error,
	/* new in 2007; the names are after the messages that the interface shows for them */
	_session_join_result_live_game_unavailable,
	_session_join_result_member_content_disabled,
	k_number_of_session_join_results
};

/* the names are after the messages that the lobby shows for them */
enum e_squad_map_download_status
{
	_squad_map_download_status_available = 0,
	_squad_map_download_status_not_xbox_live,
	_squad_map_download_status_no_multiplayer_privilege,
	_squad_map_download_status_in_game,
	_squad_map_download_status_map_name_not_verified,
	_squad_map_download_status_map_name_rejected,
	_squad_map_download_status_no_custom_map,
	k_number_of_squad_map_download_statuses
};

/* ---------- forward declarations */

enum e_campaign_id;
enum e_map_id;
enum e_network_game_start_mode;
enum e_session_game_start_status;
enum string_id;
struct s_network_search_criteria;
struct s_available_session;
struct s_clan_identifier;
struct s_game_variant;
struct s_map_id;
struct s_network_squad_status_data;
struct s_player_configuration;
struct s_player_identifier;
struct s_transport_qos_result;
struct s_transport_secure_identifier;
struct s_xsession_info;

/* ---------- prototypes */

void user_interface_networking_initialize();
void user_interface_networking_dispose();
e_active_multiplayer_mode user_interface_get_active_multiplayer_mode();
bool user_interface_is_this_active_mode_custom(e_active_multiplayer_mode mode);
bool user_interface_is_active_mode_custom();
bool user_interface_is_this_active_mode_matchmaking(e_active_multiplayer_mode mode);
bool user_interface_is_active_mode_matchmaking();
bool user_interface_is_this_active_mode_coop(e_active_multiplayer_mode mode);
bool user_interface_is_active_mode_coop();
bool user_interface_is_this_active_mode_splitscreen(e_active_multiplayer_mode mode);
bool user_interface_is_active_mode_splitscreen();
bool user_interface_is_this_active_mode_system_link(e_active_multiplayer_mode mode);
bool user_interface_is_active_mode_system_link();
bool user_interface_is_this_active_mode_xbox_live(e_active_multiplayer_mode mode);
bool user_interface_is_active_mode_xbox_live();
void user_interface_set_desired_multiplayer_mode(e_desired_multiplayer_mode desired_mode);
void user_interface_reset_game_settings();
void user_interface_select_network_screen();
bool user_interface_available_squads_initialize(bool system_link, s_network_search_criteria const *criteria);
void user_interface_available_squads_dispose();
void user_interface_available_squads_set_active(bool active);
bool user_interface_available_squads_is_search_complete();
long user_interface_available_squads_iterate(long available_squad_index);
bool user_interface_available_squad_exists(long available_squad_index);
s_network_squad_status_data const *user_interface_available_squad_get_status(long available_squad_index);
bool user_interface_set_squad_name(wchar_t const *machine_name, wchar_t const *squad_name);
s_available_session *user_interface_available_squad_get(long available_squad_index);
long user_interface_available_squad_get_connection_quality(long available_squad_index);
bool user_interface_join_squad_active();
void user_interface_join_available_squad(long available_squad_index, e_controller_index controller_index);
void user_interface_join_squad_from_status(s_network_squad_status_data const *status, e_controller_index controller_index);
void user_interface_join_squad_by_xsession_info(s_xsession_info const *xsession_info, e_controller_index controller_index);
void user_interface_join_online_friend_squad(s_xsession_info const *xsession_info, e_controller_index controller_index, bool joining_via_invite);
void user_interface_try_to_join_squad(s_network_squad_status_data const *status, e_controller_index controller_index);
void user_interface_try_to_join_available_squad(long available_squad_index, e_controller_index controller_index);
e_session_join_result user_interface_join_squad_get_result();
void user_interface_join_squad_terminate();
bool user_interface_matchmaking_initiate();
long user_interface_matchmaking_get_status();
bool user_interface_matchmaking_in_progress();
bool user_interface_matchmaking_failed();
bool user_interface_matchmaking_aborted();
bool user_interface_matchmaking_succeeded();
void user_interface_matchmaking_abort();
void user_interface_join_squad_abort();
bool user_interface_create_new_squad(bool offline, bool xbox_live);
void user_interface_leave_squad(bool immediate);
void user_interface_leave_squad_and_show_progress(e_controller_index controller_index);
long user_interface_squad_get_player_at_local_controller(e_controller_index controller_index);
bool user_interface_squad_exists();
bool user_interface_squad_is_offline();
bool user_interface_squad_is_clan_based(s_clan_identifier *clan_identifier);
long user_interface_squad_get_maximum_player_count();
long user_interface_squad_get_best_host_estimated_maximum_player_count();
bool user_interface_squad_set_maximum_player_count(long maximum_player_count);
bool user_interface_squad_set_game_setup_changing(bool game_setup_changing);
bool user_interface_squad_get_game_setup_changing();
long user_interface_squad_get_player_count();
long user_interface_squad_get_machine_count();
long user_interface_squad_get_local_player_count();
bool user_interface_squad_is_leader();
bool user_interface_squad_is_dedicated();
bool user_interface_squad_is_hosted_by_server();
wchar_t const *user_interface_squad_get_server_name();
bool user_interface_squad_get_server_xuid(unsigned __int64 *server_xuid);
long user_interface_squad_get_open_player_slot_count();
bool user_interface_squad_is_joinable();
void user_interface_simulation_describe_status(string_id *status_string, real *progress);
bool user_interface_squad_can_set_game_settings();
void user_interface_squad_set_start_mode(e_network_game_start_mode start_mode);
e_network_game_start_mode user_interface_squad_get_start_mode();
void user_interface_squad_set_join_permission(e_squad_join_permission permission);
e_squad_join_permission user_interface_squad_get_join_permission();
bool user_interface_squad_delegate_leadership(long player_index);
bool user_interface_squad_end_game();
bool user_interface_squad_boot_player(long session_player_index);
bool user_interface_squad_is_booting_allowed();
bool user_interface_squad_is_joining_allowed();
e_session_game_mode user_interface_get_session_game_mode();
e_session_game_start_status user_interface_get_session_game_start_status(real *progress);
string_id get_game_start_status_string_id(e_session_game_start_status status);
bool user_interface_game_settings_set_map(e_campaign_id campaign_id, e_map_id map_id);
bool user_interface_game_settings_set_custom_map(s_map_id const *map_id);
bool user_interface_game_settings_set_default_map();
bool user_interface_game_settings_set_game_variant(s_game_variant const *variant);
bool user_interface_game_settings_set_campaign_difficulty(short difficulty);
bool user_interface_squad_start_countdown_timer(e_controller_index controller_index, long countdown_timer, long accelerate_countdown_timer);
bool user_interface_squad_stop_countdown_timer(e_controller_index controller_index, long countdown_timer);
bool user_interface_game_settings_get_map(e_campaign_id *campaign_id, e_map_id *map_id, s_map_id const **custom_map_id);
bool user_interface_game_settings_restore_preferred_map_and_game();
bool user_interface_game_settings_set_default_game_variant();
s_game_variant const *user_interface_game_settings_get_game_variant();
s_game_variant const *user_interface_game_settings_get_game_variant_for_display(s_game_variant *variant_buffer, bool *name_replaced);
wchar_t const *user_interface_squad_status_get_map_name(s_network_squad_status_data const *status, long game_index, wchar_t *name_buffer, long name_buffer_length, bool *name_replaced);
short user_interface_game_settings_get_campaign_difficulty();
long user_interface_squad_get_countdown_timer();
long user_interface_squad_get_countdown_delaying_player();
bool user_interface_squad_is_countdown_delayed_for_precaching();
bool user_interface_squad_in_or_after_countdown();
bool user_interface_squad_local_peer_failed_precaching(long *map_id); /* always false in 2007; the name is ours */
bool user_interface_squad_local_map_is_precached();
bool user_interface_squad_session_class_is_xbox_live();
bool user_interface_networking_player_in_current_session(s_player_identifier const *player);
void user_interface_reset_networking_to_pregame();
bool user_interface_squad_is_player_valid(long session_player_index);
long user_interface_squad_get_player_at_local_controller(e_controller_index controller_index);
s_player_configuration const *user_interface_squad_get_player_data(long player_index);
bool user_interface_squad_is_local_player(long player_index);
bool user_interface_squad_is_player_leader(long player_index);
short user_interface_squad_get_leader_absolute_index();
bool user_interface_squad_can_communicate_with_player(long player_index);
bool user_interface_network_player_is_in_squad(s_player_identifier const *identifier);
long user_interface_network_player_get_player_index(s_player_identifier const *identifier);
long user_interface_squad_get_player_index(s_player_identifier const *identifier);
long get_initial_countdown_timer();
void user_interface_network_update_live_service_qos(s_transport_qos_result const *qos_result, e_online_nat_type nat_type);
bool user_interface_network_get_live_connection_info(s_transport_qos_result *qos_result, e_online_nat_type *nat_type, long *estimated_bandwidth_bps, long *max_machine_count);
void user_interface_networking_set_xbox_booted_from_session(bool booted);
void user_interface_networking_set_xbox_voluntarily_left_session(bool left);
bool user_interface_squad_get_map_file_name(wchar_t *name, long maximum_character_count);
e_squad_map_download_status user_interface_squad_get_map_download_status();
bool user_interface_squad_is_player_downloading_map(long player_index);
void user_interface_squad_show_player_list();
void user_interface_squad_update_player_list();
void user_interface_networking_enumerate_network_adapters(void);
long user_interface_networking_get_network_adapter_count(void);
long user_interface_networking_get_network_adapter_index(void);
void user_interface_networking_select_network_adapter(long adapter_index);
void user_interface_networking_get_network_adapter_name(long adapter_index, wchar_t *string, unsigned long string_count);

/* These are gone in 2007: only code of 2004 that has not been brought to 2007 yet names them. */
enum e_life_cycle_matchmaking_result;
enum e_network_game_hopper;

enum e_matchmaking_progress
{
	_matchmaking_progress_none = 0,
	_matchmaking_progress_failed,
	_matchmaking_progress_aborted,
	_matchmaking_progress_searching_for_match,
	_matchmaking_progress_assembling_match,
	_matchmaking_progress_setting_up_match,
	_matchmaking_progress_configuring_match,
	_matchmaking_progress_post_match,
	_matchmaking_progress_succeeded,

	k_number_of_matchmaking_progress_states
};

void user_interface_networking_update();
e_life_cycle_matchmaking_result user_interface_matchmaking_get_result_for_display();
void user_interface_matchmaking_clear_result();
e_matchmaking_progress user_interface_matchmaking_get_progress();
bool user_interface_matchmaking_get_player_info(long *player_count, long *maximum_player_count, long *minimum_player_count);
bool user_interface_squad_can_play_in_hopper(e_network_game_hopper hopper);
long user_interface_group_get_player_count();
void user_interface_squad_set_hopper(e_network_game_hopper hopper);
e_network_game_hopper user_interface_squad_get_hopper();
bool user_interface_squad_current_session_is_ranked_hopper();
bool user_interface_squad_current_session_is_clan_based_hopper();
bool user_interface_squad_current_session_is_team_based_hopper();
bool user_interface_game_settings_get_map(e_campaign_id *campaign_id, e_map_id *map_id);
s_transport_secure_identifier const *user_interface_game_settings_get_session_gateway();
bool user_interface_group_is_player_valid(long session_player_index);
s_player_configuration const *user_interface_group_get_player_data(long player_index);
bool user_interface_available_squads_initialize(bool system_link);

#endif // __USER_INTERFACE_NETWORKING_H__
