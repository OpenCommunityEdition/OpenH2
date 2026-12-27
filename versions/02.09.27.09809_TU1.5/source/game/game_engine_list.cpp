/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_engine_king.h"
#include "game/game_engine_list.h"
#include "game/game_engine_oddball.h"
#include "game/game_engine_slayer.h"
#include "game/game_engine_territories.h"
#include "math/real_math.h"
#include "saved_games/game_variant.h"

/* ---------- globals */

char const *k_game_engine_type_names[k_number_of_game_engine_types] =
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king",
	"race",
	"headhunter",
	"juggernaut",
	"territories",
	"assault",
	"stub"
};

c_game_engine *game_engines[k_number_of_game_engine_types] =
{
	NULL,
	ctf_engine,
	slayer_engine,
	oddball_engine,
	king_engine,
	NULL,
	NULL,
	juggernaut_engine,
	territories_engine,
	ctf_engine
};

/* ---------- public code */

char const *game_engine_type_get_string(long game_engine_type)
{
	char const *string = "unknown";

	if (game_engine_type >= _game_engine_type_none && game_engine_type < k_number_of_game_engine_types)
	{
		string = k_game_engine_type_names[game_engine_type];
	}

	return string;
}
