#ifndef __GAME_ENGINE_SLAYER_H__
#define __GAME_ENGINE_SLAYER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_game_engine;

/* ---------- types */

struct s_slayer_globals
{
	byte unknown0[0x10];
};

/* ---------- globals */

extern c_game_engine *slayer_engine;

#endif // __GAME_ENGINE_SLAYER_H__
