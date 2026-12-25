#ifndef __GAME_ENGINE_JUGGERNAUT_H__
#define __GAME_ENGINE_JUGGERNAUT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_game_engine;

/* ---------- types */

struct s_juggernaut_globals
{
	word juggernaut_player_flags;
	word juggernaut_team_flags;
};

/* ---------- prototypes */

bool player_is_juggernaut(long player_index);

/* ---------- globals */

extern c_game_engine *juggernaut_engine;

#endif // __GAME_ENGINE_JUGGERNAUT_H__
