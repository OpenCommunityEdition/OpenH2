/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"

/* ---------- globals */

game_engine *game_engines[NUMBER_OF_GAME_ENGINES] =
{
	NULL,
	&ctf_engine,
	&slayer_engine,
	&oddball_engine,
	&king_engine,
	&race_engine,
	&stub_engine,
	NULL
};
