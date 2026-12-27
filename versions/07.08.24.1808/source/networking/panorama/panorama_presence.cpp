/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/panorama_presence.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\panorama\\panorama_presence.cpp"

/* the contexts of the title: the values are Live's, the names are ours */
enum
{
	_presence_context_game_type = 2,
	_presence_context_campaign_difficulty,
	_presence_context_campaign_map,
	_presence_context_multiplayer_map,
	_presence_context_presence = 0x8001
};

enum
{
	_presence_game_type_ctf = 0,
	_presence_game_type_slayer,
	_presence_game_type_oddball,
	_presence_game_type_king,
	_presence_game_type_juggernaut,
	_presence_game_type_territories,
	_presence_game_type_assault
};

/* ---------- prototypes */

extern "C"
{
	unsigned long __stdcall XUserSetContext(unsigned long user_index, unsigned long context_id, unsigned long context_value);
}

/* ---------- public code */

/* the value of the map's context, 0 for an unknown map; the ids are those of the scenarios */
long panorama_presence_get_multiplayer_map(e_map_id map_id)
{
	long map = 0;

	switch (map_id)
	{
	case 50:
		map = 1;
		break;
	case 80:
		map = 2;
		break;
	case 20:
		map = 3;
		break;
	case 10:
		map = 4;
		break;
	case 100:
		map = 5;
		break;
	case 60:
		map = 6;
		break;
	case 70:
		map = 7;
		break;
	case 30:
		map = 8;
		break;
	case 110:
		map = 9;
		break;
	case 800:
		map = 10;
		break;
	case 40:
		map = 11;
		break;
	case 120:
		map = 12;
		break;
	case 1300:
		map = 13;
		break;
	case 1109:
		map = 14;
		break;
	case 1302:
		map = 15;
		break;
	case 1000:
		map = 16;
		break;
	case 1201:
		map = 17;
		break;
	case 1001:
		map = 18;
		break;
	case 1002:
		map = 19;
		break;
	case 1200:
		map = 20;
		break;
	case 1101:
		map = 21;
		break;
	case 444678:
		map = 22;
		break;
	case 91101:
		map = 23;
		break;
	}

	return map;
}

/* the same for a level of the campaign, NONE for an unknown one */
long panorama_presence_get_campaign_map(e_map_id map_id)
{
	long map = NONE;

	switch (map_id)
	{
	case 1:
		map = 0;
		break;
	case 101:
		map = 1;
		break;
	case 105:
		map = 2;
		break;
	case 301:
		map = 3;
		break;
	case 305:
		map = 4;
		break;
	case 401:
		map = 5;
		break;
	case 405:
		map = 6;
		break;
	case 501:
		map = 7;
		break;
	case 505:
		map = 8;
		break;
	case 601:
		map = 9;
		break;
	case 605:
		map = 10;
		break;
	case 701:
		map = 11;
		break;
	case 705:
		map = 12;
		break;
	case 801:
		map = 13;
		break;
	case 805:
		map = 14;
		break;
	}

	return map;
}

void panorama_presence_set_variant(s_game_variant const *variant)
{
	long game_type = NONE;

	match_assert(THIS_FILE, 150, variant!=NULL);

	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
		game_type = _presence_game_type_ctf;
		break;
	case _game_engine_type_slayer:
		game_type = _presence_game_type_slayer;
		break;
	case _game_engine_type_oddball:
		game_type = _presence_game_type_oddball;
		break;
	case _game_engine_type_king:
		game_type = _presence_game_type_king;
		break;
	case _game_engine_type_juggernaut:
		game_type = _presence_game_type_juggernaut;
		break;
	case _game_engine_type_territories:
		game_type = _presence_game_type_territories;
		break;
	case _game_engine_type_assault:
		game_type = _presence_game_type_assault;
		break;
	}

	if (game_type != NONE)
	{
		XUserSetContext(0, _presence_context_game_type, game_type);
	}
	else
	{
		match_vassert(THIS_FILE, 176, false, "Presence: Game type unknown!");
	}
}

void panorama_presence_set_map(e_map_id map_id)
{
	long map = panorama_presence_get_multiplayer_map(map_id);

	if (map != 0)
	{
		XUserSetContext(0, _presence_context_multiplayer_map, map);
	}
	else
	{
		match_vassert(THIS_FILE, 196, false, "Presence: Multiplayer map unknown!");
	}
}

void panorama_presence_set_custom_map(s_map_id const *custom_map_id)
{
	XUserSetContext(0, _presence_context_multiplayer_map, 0);
}

void panorama_presence_set_campaign_map(e_map_id map_id)
{
	long map = panorama_presence_get_campaign_map(map_id);

	if (map != NONE)
	{
		XUserSetContext(0, _presence_context_campaign_map, map);
	}
	else
	{
		match_vassert(THIS_FILE, 215, false, "Presence: Campaign map unknown!");
	}
}

void panorama_presence_set_campaign_difficulty(short difficulty)
{
	long campaign_difficulty = NONE;

	switch (difficulty)
	{
	case 0:
		campaign_difficulty = 0;
		break;
	case 1:
		campaign_difficulty = 1;
		break;
	case 2:
		campaign_difficulty = 2;
		break;
	case 3:
		campaign_difficulty = 3;
		break;
	}

	if (campaign_difficulty != NONE)
	{
		XUserSetContext(0, _presence_context_campaign_difficulty, campaign_difficulty);
	}
	else
	{
		match_vassert(THIS_FILE, 238, false, "Presence: Campaign difficulty unknown!");
	}
}

void panorama_presence_set(long presence)
{
	XUserSetContext(0, _presence_context_presence, presence);
}
