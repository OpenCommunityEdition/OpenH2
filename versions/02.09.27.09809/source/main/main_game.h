#ifndef __MAIN_GAME_H__
#define __MAIN_GAME_H__
#pragma once

/* ---------- forward declarations */

struct game_options;

/* ---------- prototypes */

void main_game_initialize(void);
void main_game_launch_default(void);
void main_game_reset_map(void);
#ifdef TAG_BUILD
void main_game_reload_map(short structure_bsp_index);
void main_game_reload_map_by_name(char const *map_name, short structure_bsp_index);
#endif
bool main_game_reset_in_progress(void);
void main_game_change(game_options const *options);
void main_game_change_abort(void);
void main_game_change_update(void);
void main_game_goto_next_level(void);
bool main_game_load_map(game_options const *options);
void main_game_unload(game_options const *options);
bool main_game_loaded_pregame(void);
bool main_game_loaded_map(void);
char const *main_game_loaded_map_name(void);
void main_game_load_panic(void);
void main_game_launch_set_map_name(char const *map_name);
void main_game_launch_set_difficulty(long difficulty);
void main_game_launch_set_coop_player_count(long coop_player_count);
void main_game_launch_set_multiplayer_splitscreen_count(long splitscreen_count);
void main_game_launch_set_multiplayer_variant(char const *variant_name);
void main_game_launch_set_initial_structure_bsp_index(long structure_bsp_index);
void main_game_launch_set_tick_rate(long tick_rate);
void main_game_launch_legacy(char const *map_name);
void main_game_launch(char const *map_name);
void main_menu_launch_postgame(void);
void main_menu_launch_end_game(void);
void main_menu_launch_coop_lobby(void);
void main_game_load_from_core_name(char const *core_name);
void main_game_load_from_core(void);
bool main_game_change_immediate(game_options const *options);
bool main_game_change_in_progress(void);

/* ---------- globals */

extern bool debug_load_panic_to_main_menu;

#endif // __MAIN_GAME_H__
