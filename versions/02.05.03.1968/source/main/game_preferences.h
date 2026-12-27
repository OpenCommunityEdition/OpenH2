#ifndef __GAME_PREFERENCES_H__
#define __GAME_PREFERENCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_global_preferences_name_length = 128
};

/* ---------- types */

struct global_preferences
{
	long version;
	long last_language;
	char last_campaign_level[k_global_preferences_name_length];
	char last_used_player_profile_directory[k_global_preferences_name_length];
	char last_used_multiplayer_variant_directory[k_global_preferences_name_length];
	char last_used_multiplayer_map[k_global_preferences_name_length];
};

/* ---------- prototypes */

global_preferences *global_preferences_get(void);
void global_preferences_write(void);

#endif // __GAME_PREFERENCES_H__
