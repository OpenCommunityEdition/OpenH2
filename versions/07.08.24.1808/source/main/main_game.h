#ifndef __MAIN_GAME_H__
#define __MAIN_GAME_H__
#pragma once

/* ---------- headers */

#include "cache/physical_memory_map.h"
#include "game/game_options.h"

/* ---------- constants */

enum e_game_loaded_status
{
	_game_loaded_status_none = 0,
	_game_loaded_status_map_loading,
	_game_loaded_status_map_loaded,
	_game_loaded_status_map_unloading,
	_game_loaded_status_map_reloading,
	_game_loaded_status_pregame
};

/* ---------- types */

struct s_main_game_globals
{
	e_map_memory_configuration map_memory_configuration;
	e_game_loaded_status game_loaded_status;
	wchar_t game_loaded_scenario_path[260];

	bool map_reset_in_progress;
	bool map_change_pending;
	bool map_change_pending_unload;
	unsigned long map_change_initiate_time;
	long map_change_timer;

	/* the names of these three are guesses */
	bool multiplayer_load_in_progress;
	bool show_loading_screen;
	bool loading_screen_fade_to_white;
	game_options pending_game_options;

	bool load_core_on_game_launch;
	char core_name[255];

	long launch_player_count;
	game_options launch_game_options;
};

/* ---------- prototypes */

void main_game_initialize(void);
void main_game_launch_default(void);
void main_game_reset_map(void);
#ifdef TAG_BUILD
void main_game_reload_map(short structure_bsp_index);
void main_game_reload_map_by_name(wchar_t const *map_name, short structure_bsp_index);
#endif
bool main_game_reset_in_progress(void);
void main_game_change(game_options const *options);
void main_game_change_abort(void);
bool main_game_change_update(void);
void main_game_goto_next_level(void);
bool main_game_load_map(game_options const *options);
void main_game_unload(game_options const *options);
bool main_game_loaded_pregame(void);
bool main_game_loaded_map(void);
wchar_t const *main_game_loaded_map_name(void);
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
void main_menu_launch_from_startup(void);
void main_menu_launch_postgame(void);
void main_menu_launch_end_game(void);
void main_menu_launch_coop_lobby(void);
void main_game_load_from_core_name(char const *core_name);
void main_game_load_from_core(void);
bool main_game_change_immediate(game_options const *options);
bool main_game_change_in_progress(void);
bool main_game_options_build_from_map_file(char const *map_string, game_options *options);
void main_slow_loading_callback(void);
void loading_screen_fade_to_white(void);

/* ---------- globals */

extern s_main_game_globals main_game_globals;
extern bool debug_load_panic_to_main_menu;

#endif // __MAIN_GAME_H__
