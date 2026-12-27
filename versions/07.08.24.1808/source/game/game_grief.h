#ifndef __GAME_GRIEF_H__
#define __GAME_GRIEF_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void game_grief_record_ejection(long ejecting_player_index);
bool game_grief_can_eject(long player_index);
void game_grief_initialize(void);
void game_grief_dispose(void);
void game_grief_update(void);
void game_grief_record_betrayal(long betraying_player_index);
void game_grief_record_betrayal_assist(long player_index);

#endif // __GAME_GRIEF_H__
