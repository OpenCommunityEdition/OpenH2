#ifndef __LEVELS_H__
#define __LEVELS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	NUMBER_OF_CAMPAIGN_LEVELS = 16,
	NUMBER_OF_MULTIPLAYER_LEVELS = 8
};

/* ---------- prototypes */

char const *campaign_level_number_to_path(long level_number);
long campaign_level_name_to_level_number(char const *map_name);
long campaign_levels_get_next_level(char const *map_name, bool *game_completed);
char const *multiplayer_level_number_to_path(long level_number);
long multiplayer_level_name_to_level_number(char const *map_name);

#endif // __LEVELS_H__
