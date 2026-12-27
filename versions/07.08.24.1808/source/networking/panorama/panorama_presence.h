#ifndef __PANORAMA_PRESENCE_H__
#define __PANORAMA_PRESENCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels.h"

/* ---------- constants */

/* the values are those of the title's contexts; the names are ours */
enum e_panorama_presence
{
	_panorama_presence_settings = 1,
	_panorama_presence_campaign = 3,
	_panorama_presence_pre_game,
	_panorama_presence_post_game,
	_panorama_presence_in_game_online,
	_panorama_presence_in_game,
	_panorama_presence_in_private_game,
	_panorama_presence_server_post_game,
	_panorama_presence_server_in_game,
	_panorama_presence_server_in_private_game
};

/* ---------- forward declarations */

struct s_game_variant;

/* ---------- prototypes */

long panorama_presence_get_multiplayer_map(e_map_id map_id);
long panorama_presence_get_campaign_map(e_map_id map_id);
void panorama_presence_set_variant(s_game_variant const *variant);
void panorama_presence_set_map(e_map_id map_id);
void panorama_presence_set_custom_map(s_map_id const *custom_map_id);
void panorama_presence_set_campaign_map(e_map_id map_id);
void panorama_presence_set_campaign_difficulty(short difficulty);
void panorama_presence_set(long presence);

#endif // __PANORAMA_PRESENCE_H__
