#ifndef __MULTIPLAYER_GAME_HOPPER_CONFIGURATION_FILE_H__
#define __MULTIPLAYER_GAME_HOPPER_CONFIGURATION_FILE_H__
#pragma once

/* ---------- headers */

#include "game/multiplayer_game_hopper.h"
#include "saved_games/playlist.h"

/* ---------- constants */

enum
{
	k_multiplayer_hopper_storage_buffer_size = 0x20000
};

/* ---------- types */

struct s_multiplayer_game_config
{
	c_hopper_configuration hopper_configurations[k_maximum_hoppers];
	s_game_variant_playlist playlists[k_maximum_hoppers];
};

/* ---------- prototypes */

void multiplayer_game_hopper_file_build_default(s_multiplayer_game_config *config_file);

#endif // __MULTIPLAYER_GAME_HOPPER_CONFIGURATION_FILE_H__
