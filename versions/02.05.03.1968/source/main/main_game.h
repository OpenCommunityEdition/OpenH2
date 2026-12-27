#ifndef __MAIN_GAME_H__
#define __MAIN_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct game_options;
struct network_player;

/* ---------- prototypes */

void main_game_initialize(void);
void main_game_launch_default(void);
void main_game_unload(void);
void main_game_reset_map(void);
void main_game_reload_map(void);
void main_game_reload_map_by_name(char const *map_name);
void main_game_change(long game_connection, game_options const *options);
bool main_game_change_in_progress(void);
void main_game_change_update(void);
bool main_game_change_immediate(long game_connection, game_options const *options, unsigned short player_count, network_player *players);
void main_game_goto_next_level(void);
bool main_game_load_map(long game_connection, game_options const *options);
void main_game_unload_map(game_options const *options);
bool main_game_loaded(void);
char const *main_game_loaded_map_name(void);
void main_game_launch_set_map_name(char const *map_name);
void main_game_launch_set_difficulty(long difficulty);
void main_game_launch_set_coop_player_count(long coop_player_count);
void main_game_launch_set_multiplayer_splitscreen_count(long splitscreen_count);
void main_game_launch_set_multiplayer_variant(char const *variant_name);
void main_game_launch_legacy(char const *map_name);
void main_game_launch(char const *map_name);
void main_game_halt(void);
void main_menu_launch_pregame(void);
void main_game_load_from_core_name(char const *core_name);
void main_game_load_from_core(void);

#endif // __MAIN_GAME_H__
