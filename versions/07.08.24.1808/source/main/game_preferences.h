#ifndef __GAME_PREFERENCES_H__
#define __GAME_PREFERENCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_controller_index;
enum e_language;
enum e_main_menu_item;
enum e_map_id;
enum e_network_game_hopper;
enum e_xbox_live_main_menu_item;
struct s_file_last_modification_date;
struct s_game_variant;
struct s_map_id;
struct s_network_bandwidth_persistent_data;

/* ---------- prototypes */

void global_preferences_initialize(void);
void global_preferences_dispose(void);
void global_preferences_update(void);
void global_preferences_flush(void);
void global_preferences_set_last_campaign_level(e_map_id map_id);
e_map_id global_preferences_get_last_campaign_level(void);
void global_preferences_set_last_used_player_profile(e_controller_index controller, wchar_t const *const profile_name);
void global_preferences_get_last_used_player_profile(e_controller_index controller, long *player_profile_index);
void global_preferences_set_last_used_custom_game_variant(wchar_t const *const variant_name);
long global_preferences_get_last_used_custom_game_variant(s_game_variant *variant);
void global_preferences_set_last_used_custom_game_map(e_map_id map_id);
e_map_id global_preferences_get_last_used_custom_game_map(void);
void global_preferences_set_last_used_custom_game_map_id(s_map_id const *map_id);
s_map_id const *global_preferences_get_last_used_custom_game_map_id(void);
void global_preferences_set_last_campaign_difficulty(long difficulty);
void global_preferences_get_last_campaign_difficulty(long *difficulty);
void global_preferences_set_last_campaign_difficulty_coop(long difficulty);
void global_preferences_get_last_campaign_difficulty_coop(long *difficulty);
void global_preferences_set_bandwidth_persistent_data(s_network_bandwidth_persistent_data const *persistent_data);
void global_preferences_get_bandwidth_persistent_data(s_network_bandwidth_persistent_data *persistent_data);
real global_preferences_get_betrayal_count(void);
void global_preferences_set_betrayal_count(real betrayal_count);
long global_preferences_get_eviction_count(void);
void global_preferences_set_eviction_count(long eviction_count);
e_main_menu_item global_preferences_get_last_main_menu_item(void);
void global_preferences_set_last_main_menu_item(e_main_menu_item item);
e_xbox_live_main_menu_item global_preferences_get_last_xbox_live_main_menu_item(void);
void global_preferences_set_last_xbox_live_main_menu_item(e_xbox_live_main_menu_item item);
e_language global_preferences_get_last_language(void);
void global_preferences_set_last_language(e_language language);
long global_preferences_get_build_number(void);
void global_preferences_set_build_number(long build_number);
void global_preferences_set_last_font_language(e_language language);
e_language global_preferences_get_last_font_language(void);
void global_preferences_set_last_fonts_modification_date(s_file_last_modification_date const *date);
void global_preferences_get_last_fonts_modification_date(s_file_last_modification_date *date);
void global_preferences_invalidate_maps(void);

#endif // __GAME_PREFERENCES_H__
