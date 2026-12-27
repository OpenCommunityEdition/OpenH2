#ifndef __MULTIPLAYER_GAME_HOPPER_FILE_H__
#define __MULTIPLAYER_GAME_HOPPER_FILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "main/levels.h"

/* ---------- forward declarations */

struct s_game_variant_playlist;

/* ---------- prototypes */

bool multiplayer_game_hopper_file_hopper_is_valid(e_network_game_hopper hopper_index);
c_hopper_configuration const *multiplayer_game_hopper_file_get_cached_hopper_configuration(e_network_game_hopper hopper);
bool multiplayer_game_hopper_file_read_variant_playlist(e_network_game_hopper hopper_index, s_game_variant_playlist *game_variant_playlist);
bool multiplayer_game_hopper_file_map_exists(e_map_id map_id);
bool multiplayer_game_hopper_file_start_download(e_controller_index controller_index);
bool multiplayer_game_hopper_file_ready(void);
void multiplayer_game_hopper_file_clear_ready_flag(void);
bool multiplayer_game_hopper_file_downloading(real *progress);
void multiplayer_game_hopper_file_set_simulation_type(long simulation_type);
bool multiplayer_game_hopper_get_name(e_network_game_hopper hopper, wchar_t (&name)[k_hopper_maximum_name_length]);
bool multiplayer_game_hopper_get_description(e_network_game_hopper hopper, wchar_t (&description)[k_hopper_description_length]);
e_bungienet_user multiplayer_game_hopper_get_bungienet_user_restriction_level(e_network_game_hopper hopper);
e_hopper_status multiplayer_game_hopper_file_calculate_hopper_status(e_network_game_hopper hopper, e_map_id *out_missing_map_id);
bool multiplayer_game_hopper_get_hopper_visible_for_non_bungienet_users(e_network_game_hopper hopper);

/* ---------- globals */

extern bool disable_network_hopper_download;

#endif // __MULTIPLAYER_GAME_HOPPER_FILE_H__
