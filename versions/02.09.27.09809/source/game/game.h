#ifndef __GAME_H__
#define __GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_maximum_players = 16,
	k_maximum_machines = 16
};

enum e_game_mode
{
	_game_mode_none = 0,
	_game_mode_campaign,
	_game_mode_multiplayer,
	_game_mode_ui_shell,
	_game_mode_editor,
	_game_mode_tool,
	k_game_mode_count
};

enum e_game_simulation_type
{
	_game_simulation_none = 0,
	_game_simulation_local,
	_game_simulation_synchronous_client,
	_game_simulation_synchronous_server,
	_game_simulation_distributed_client,
	_game_simulation_distributed_server,
	k_game_simulation_count
};

enum e_game_network_type
{
	_game_network_type_none = 0,
	_game_network_type_offline,
	_game_network_type_system_link,
	_game_network_type_xbox_live,
	k_game_network_type_count
};

enum e_game_playback_type
{
	_game_playback_none = 0
};

enum e_game_team
{
	_game_team_none = NONE,

	_campaign_team_default = 0,
	_campaign_team_player,
	_campaign_team_human,
	_campaign_team_covenant,
	_campaign_team_flood,
	_campaign_team_sentinel,
	_campaign_team_heretic,
	_campaign_team_prophet,
	k_campaign_team_count = 16,

	/* the colors of the code: the tags show teams 2, 3 and 7 as yellow, green and pink */
	_multiplayer_team_red = 0,
	_multiplayer_team_blue,
	_multiplayer_team_green,
	_multiplayer_team_yellow,
	_multiplayer_team_purple,
	_multiplayer_team_orange,
	_multiplayer_team_brown,
	_multiplayer_team_grey,
	k_multiplayer_team_count,

	k_maximum_teams = 16
};

enum e_game_time_holiday
{
	_game_time_holiday_none = 0,
	_game_time_holiday_christmas,
	_game_time_holiday_new_years,
	_game_time_holiday_american_halloween,
	_game_time_holiday_bungie_day,
	_game_time_holiday_american_independence,
	_game_time_holiday_kenyan_independence,
	k_game_time_holiday_count
};

enum e_ragdoll_source
{
	_ragdoll_source_head_shot = 0,
	_ragdoll_source_default,
	k_ragdoll_source_count
};

enum e_cluster_activation_reason
{
	_cluster_activation_reason_none = 0,
	_cluster_activation_reason_player_pvs,
	_cluster_activation_reason_ai,
	_cluster_activation_reason_scripted_object,
	_cluster_activation_reason_scripted_camera,
	_cluster_activation_reason_player_pvs_inactive,
	k_cluster_activation_reason_count
};

enum
{
	k_maximum_player_skill_level = 127,
	k_maximum_player_experience = 0x3FFFFFFF
};

/* ---------- forward declarations */

struct game_options;

/* ---------- types */

struct s_machine_identifier
{
	byte identifier[6];
};

struct s_player_identifier
{
	byte identifier[12];
};

struct s_clan_identifier
{
	byte identifier[12];
};

struct s_player_configuration
{
	wchar_t name[k_maximum_player_profile_name_length];
	s_player_appearance appearance;
	wchar_t clan_name[16];
	s_clan_identifier clan;
	char team_index;
	char handicap_level;
	char displayed_skill;
	char overall_skill;
	char is_griefer;
	char bungienet_user_role;
	long hopper;
	short hopper_adjusted_skill_level;
	short hopper_skill_level;
	long hopper_experience;
};

struct s_date_and_time
{
	long year;
	long month;
	long day;
	long hour;
	long minute;
	long second;
};

/* ---------- prototypes */

bool game_is_networked(void);
bool game_is_distributed(void);
bool game_in_progress(void);
game_options const *game_options_get(void);
unsigned long const *game_get_cluster_pvs(void);
short game_get_active_structure_bsp_index(void);
unsigned long const *game_get_cluster_pvs_local(void);
void game_prepare_to_switch_structure_bsp(short structure_bsp_index);
void game_dispose_from_old_structure_bsp(void);
void game_initialize_for_new_structure_bsp(void);
long game_mode_get(void);
bool game_is_predicted(void);
bool game_is_campaign(void);
void game_pvs_enable_scripted_camera_pvs(void);
void game_pvs_clear_scripted_camera_pvs(void);
bool game_is_multiplayer(void);
bool game_is_authoritative(void);
bool game_is_server(void);
bool game_is_cooperative(void);
bool game_is_ui_shell(void);
bool game_options_verify(game_options const *options);
bool game_options_match(game_options const *options1, game_options const *options2);
void game_options_new(game_options *options);
bool game_options_get_launch_settings(game_options *options, bool map_change_already_pending);
#ifdef TAG_BUILD
bool game_launch_file_write(char const *map_name, unsigned long launch_option_flags, char const *initial_script, char const *output_name);
#endif
void game_options_setup_default_players(long player_count, game_options *options);
void game_initialize_for_new_map(game_options const *options);
void game_dispose_from_old_map(void);
void game_create_objects(void);
void game_create_players(void);
void game_create_ai(void);
void game_start(void);
bool game_is_language_neutral(void);
unsigned long const *game_get_cluster_activation(void);
void game_initialize(void);
void game_dispose(void);
void game_update(long tick_count, real *game_seconds_elapsed);
void game_frame(real dt);
bool game_is_playback(void);
void game_time_get_date_and_time(s_date_and_time *date_and_time);
e_game_time_holiday game_time_get_holiday(void);
bool game_is_lost(void);
bool game_can_create_additonal_ragdoll(e_ragdoll_source ragdoll_source);
void game_notify_ragdoll_created(void);
void game_notify_ragdoll_destroyed(void);
short game_difficulty_level_get(void);
void game_pvs_debug_render(void);
bool game_coop_allow_respawn(void);
bool game_in_startup_phase(void);
short game_difficulty_level_get_ignore_easy(void);
bool game_is_playtest(void);
long game_simulation_get(void);
void game_simulation_set(long game_simulation);
void game_won(void);
void game_lost(bool lost);
void game_finish(void);
bool game_is_finished(void);
bool game_is_finished_immediate(void);
bool game_is_available(void);
void game_pvs_scripted_set_object(long object_index);
void game_pvs_scripted_set_camera_point(short camera_point_index);
void game_pvs_scripted_clear(void);
void game_create_missing_objects(void);
void game_tick(void);
long game_playback_get(void);
bool game_is_synchronous_networking(void);
bool game_is_in_progress_on_live(void);
long game_tick_rate_get(void);

/* ---------- globals */

extern char const *global_campaign_difficulty_level_names[];
extern bool global_playtest_mode;

#endif // __GAME_H__
