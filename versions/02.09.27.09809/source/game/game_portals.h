#ifndef __GAME_PORTALS_H__
#define __GAME_PORTALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

short game_get_machine_door_portal_index(word machine_door_portal_index);
word game_get_machine_door_portal_indices_count(void);

#ifdef TAG_BUILD
void game_portals_reset(void);
bool game_portals_add_machine_door_portal(short portal_index, word *out_game_portal_index);
#endif

#endif // __GAME_PORTALS_H__
