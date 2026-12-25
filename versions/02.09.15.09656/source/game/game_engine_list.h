#ifndef __GAME_ENGINE_LIST_H__
#define __GAME_ENGINE_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"

/* ---------- forward declarations */

class c_game_engine;

/* ---------- prototypes */

char const *game_engine_type_get_string(long game_engine_type);

/* ---------- globals */

extern c_game_engine *game_engines[k_number_of_game_engine_types];

#endif // __GAME_ENGINE_LIST_H__
