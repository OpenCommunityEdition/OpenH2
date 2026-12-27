#ifndef __GAME_ENGINE_LIST_H__
#define __GAME_ENGINE_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct game_engine;

/* ---------- globals */

extern game_engine *game_engines[];
extern game_engine ctf_engine;
extern game_engine slayer_engine;
extern game_engine oddball_engine;
extern game_engine king_engine;
extern game_engine race_engine;
extern game_engine stub_engine;

#endif // __GAME_ENGINE_LIST_H__
