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
	MAXIMUM_PLAYER_NAME_LENGTH = 12,
	MAXIMUM_MULTIPLAYER_PLAYERS = 16,
	k_maximum_campaign_players = 2,
	k_maximum_players = 16,
	MAXIMUM_PLAYERS_PER_GAME = k_maximum_players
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
	NUMBER_OF_CAMPAIGN_TEAMS = 10,
	k_campaign_team_count = NUMBER_OF_CAMPAIGN_TEAMS,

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

/* ---------- forward declarations */

struct game_options;
struct network_player;

/* ---------- types */

struct s_player_configuration
{
	wchar_t name[MAXIMUM_PLAYER_NAME_LENGTH];
	char primary_color_index;
	short team_index;
};

/* ---------- prototypes */

bool game_is_networked(void);
bool game_in_progress(void);
game_options const *game_options_get(void);
void game_dispose_from_old_structure_bsp(void);
void game_initialize_for_new_structure_bsp(void);
long game_mode_get(void);
bool game_is_campaign(void);
bool game_is_multiplayer(void);
bool game_is_cooperative(void);
bool game_is_ui_shell(void);
bool game_options_verify(game_options const *options);
bool game_options_match(game_options const *options1, game_options const *options2);
void game_options_new(game_options *options);
void game_initialize_for_new_map(game_options const *options);
void game_dispose_from_old_map(void);
void game_create_objects(void);
void game_create_players(word local_machine_index, network_player *network_players);
void game_initialize(void);
void game_dispose(void);
void game_frame(real dt);
bool game_is_lost(void);
short game_difficulty_level_get(void);
bool game_coop_allow_respawn(void);
short game_difficulty_level_get_ignore_easy(void);
void game_lost(void);
void game_tick(void);
void telnet_console_initialize(void);
void telnet_console_dispose(void);
void remove_quitting_players_from_game(void);
void game_initial_pulse(void);
void game_set_players_are_double_speed(bool players_are_double_speed);
bool game_players_are_double_speed(void);
long game_coop_player_count(void);

/* ---------- globals */

extern char const *global_campaign_difficulty_level_names[];

#endif // __GAME_H__
