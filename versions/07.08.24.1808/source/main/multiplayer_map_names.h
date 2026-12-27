#ifndef __MULTIPLAYER_MAP_NAMES_H__
#define __MULTIPLAYER_MAP_NAMES_H__
#pragma once

/* The original has this in a file whose name no assertion shows; the names are ours. */

/* ---------- headers */

#include "main/levels.h"

/* ---------- prototypes */

/* the twelve multiplayer maps that the game came with on the Xbox */
bool multiplayer_map_is_original(e_map_id map_id);
bool multiplayer_map_is_new(e_map_id map_id);

/* what the lobby shows when a map of the playlist is missing: for the player at this machine or for another member of the party */
wchar_t const *multiplayer_map_get_missing_map_text(bool local_player, bool new_map);

#endif // __MULTIPLAYER_MAP_NAMES_H__
