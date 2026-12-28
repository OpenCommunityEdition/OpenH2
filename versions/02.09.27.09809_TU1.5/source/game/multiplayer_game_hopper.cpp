/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_util.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "generated/matchmaking_dialog_text.inl"
#include "interface/screens/screen_error_dialog.h"
#include "main/levels.h"
#include "math/random_math.h"
#include "memory/crc.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "saved_games/game_variant.h"
#include "saved_games/playlist.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\multiplayer_game_hopper.cpp"

/* the maps of the default playlists */
enum
{
	_map_id_cyclotron = 10,
	_map_id_midship = 20,
	_map_id_zanzibar = 30,
	_map_id_waterworks = 40,
	_map_id_lockout = 50,
	_map_id_burial_mounds = 60,
	_map_id_colossus = 70,
	_map_id_ascension = 80,
	_map_id_battle_creek = 100,
	_map_id_coagulation = 110,
	_map_id_foundation = 120,
	_map_id_headlong = 800
};

/* ---------- types */

struct s_default_map_name
{
	long map_id;
	s_playlist_map_name name;
};

struct s_default_playlist_entry
{
	e_built_in_game_variant built_in_game_variant;
	long map_id;
	long preference;
};

/* ---------- prototypes */

unsigned long checksum_playlist(s_game_variant_playlist *playlist);
static void get_default_playlist(e_network_game_hopper hopper, s_game_variant_playlist *playlist);

/* ---------- globals */

char const *k_hopper_status_strings[k_hopper_status_count] =
{
	"none",
	"ok",
	"missing-content",
	"invalid"
};

static s_default_map_name const k_default_map_names[] =
{
	{ _map_id_lockout, { L"Lockout" } },
	{ _map_id_midship, { L"Midship" } },
	{ _map_id_cyclotron, { L"Cyclotron" } },
	{ _map_id_zanzibar, { L"Zanzibar" } },
	{ _map_id_waterworks, { L"Waterworks" } },
	{ _map_id_ascension, { L"Ascension" } },
	{ _map_id_colossus, { L"Colossus" } },
	{ _map_id_burial_mounds, { L"Burial Mounds" } },
	{ _map_id_coagulation, { L"Coagulation" } },
	{ _map_id_battle_creek, { L"Battle Creek" } },
	{ _map_id_headlong, { L"Headlong" } },
	{ _map_id_foundation, { L"Foundation" } }
};

static wchar_t const *k_local_missing_map_messages[k_language_count] = LOCAL_MISSING_MAP_MESSAGES;
static wchar_t const *k_remote_missing_map_messages[k_language_count] = REMOTE_MISSING_MAP_MESSAGES;

static s_default_playlist_entry const k_free_for_all_playlist_entries[] =
{
	{ _built_in_game_variant_rumble_slayer, _map_id_cyclotron, 16 },
	{ _built_in_game_variant_rumble_slayer, _map_id_lockout, 14 },
	{ _built_in_game_variant_rumble_slayer, _map_id_colossus, 12 },
	{ _built_in_game_variant_rumble_slayer, _map_id_ascension, 10 },
	{ _built_in_game_variant_rumble_slayer, _map_id_ascension, 3 },
	{ _built_in_game_variant_rumble_rockets, _map_id_lockout, 1 },
	{ _built_in_game_variant_rumble_shotguns, _map_id_lockout, 1 },
	{ _built_in_game_variant_rumble_shotguns, _map_id_midship, 1 },
	{ _built_in_game_variant_rumble_rockets, _map_id_cyclotron, 1 },
	{ _built_in_game_variant_rumble_rockets, _map_id_colossus, 1 },
	{ _built_in_game_variant_oddball, _map_id_lockout, 1 },
	{ _built_in_game_variant_oddball, _map_id_ascension, 1 },
	{ _built_in_game_variant_oddball, _map_id_ascension, 1 },
	{ _built_in_game_variant_crazy_king, _map_id_ascension, 1 }
};

static s_default_playlist_entry const k_team_playlist_entries[] =
{
	{ _built_in_game_variant_1_flag_ctf, _map_id_zanzibar, 10 },
	{ _built_in_game_variant_classic_ctf, _map_id_colossus, 6 },
	{ _built_in_game_variant_rapid_assault, _map_id_burial_mounds, 5 },
	{ _built_in_game_variant_team_crazy_king, _map_id_ascension, 5 },
	{ _built_in_game_variant_minor_assault, _map_id_coagulation, 4 },
	{ _built_in_game_variant_teamball, _map_id_lockout, 3 },
	{ _built_in_game_variant_teamball, _map_id_colossus, 3 },
	{ _built_in_game_variant_assault, _map_id_zanzibar, 3 },
	{ _built_in_game_variant_minor_assault, _map_id_midship, 3 },
	{ _built_in_game_variant_three_plots, _map_id_midship, 3 },
	{ _built_in_game_variant_three_plots, _map_id_lockout, 3 },
	{ _built_in_game_variant_team_slayer, _map_id_cyclotron, 2 },
	{ _built_in_game_variant_team_slayer, _map_id_lockout, 2 },
	{ _built_in_game_variant_1_flag_ctf_fast, _map_id_cyclotron, 2 },
	{ _built_in_game_variant_1_flag_ctf_fast, _map_id_burial_mounds, 2 },
	{ _built_in_game_variant_classic_ctf, _map_id_battle_creek, 2 },
	{ _built_in_game_variant_team_slayer, _map_id_colossus, 2 },
	{ _built_in_game_variant_classic_ctf, _map_id_midship, 1 },
	{ _built_in_game_variant_shotgun_ctf, _map_id_midship, 1 },
	{ _built_in_game_variant_1_flag_ctf_fast, _map_id_lockout, 1 },
	{ _built_in_game_variant_rapid_assault, _map_id_cyclotron, 1 },
	{ _built_in_game_variant_three_plots, _map_id_colossus, 1 },
	{ _built_in_game_variant_three_plots, _map_id_ascension, 1 },
	{ _built_in_game_variant_1_flag_ctf_fast, _map_id_ascension, 1 }
};

static s_default_playlist_entry const k_big_team_playlist_entries[] =
{
	{ _built_in_game_variant_1_flag_ctf, _map_id_headlong, 8 },
	{ _built_in_game_variant_assault, _map_id_headlong, 4 },
	{ _built_in_game_variant_1_flag_ctf, _map_id_zanzibar, 4 },
	{ _built_in_game_variant_1_flag_ctf, _map_id_waterworks, 3 },
	{ _built_in_game_variant_multi_flag_ctf, _map_id_waterworks, 3 },
	{ _built_in_game_variant_major_assault, _map_id_coagulation, 2 },
	{ _built_in_game_variant_land_grab, _map_id_zanzibar, 2 },
	{ _built_in_game_variant_land_grab, _map_id_headlong, 2 },
	{ _built_in_game_variant_multi_bomb, _map_id_waterworks, 1 },
	{ _built_in_game_variant_assault, _map_id_zanzibar, 1 },
	{ _built_in_game_variant_major_assault, _map_id_waterworks, 1 },
	{ _built_in_game_variant_land_grab, _map_id_colossus, 1 }
};

static s_default_playlist_entry const k_team_slayer_playlist_entries[] =
{
	{ _built_in_game_variant_team_slayer, _map_id_cyclotron, 8 },
	{ _built_in_game_variant_team_slayer, _map_id_waterworks, 4 },
	{ _built_in_game_variant_team_slayer, _map_id_lockout, 6 },
	{ _built_in_game_variant_team_slayer, _map_id_zanzibar, 1 },
	{ _built_in_game_variant_team_rockets, _map_id_cyclotron, 1 }
};

static s_default_playlist_entry const k_duel_playlist_entries[] =
{
	{ _built_in_game_variant_slayer_duel, _map_id_lockout, 16 },
	{ _built_in_game_variant_slayer_duel, _map_id_ascension, 12 },
	{ _built_in_game_variant_slayer_duel, _map_id_midship, 6 },
	{ _built_in_game_variant_rifle_duel, _map_id_lockout, 2 },
	{ _built_in_game_variant_sword_duel, _map_id_lockout, 1 },
	{ _built_in_game_variant_sword_duel, _map_id_midship, 1 }
};

/* ---------- public code */

bool multiplayer_game_hopper_is_valid(e_network_game_hopper hopper_identifier)
{
	bool is_valid = false;

	if (hopper_identifier >= 0 && hopper_identifier < k_network_game_hopper_count)
	{
		is_valid = multiplayer_game_hopper_file_hopper_is_valid(hopper_identifier);
	}

	return is_valid;
}

e_hopper_status multiplayer_game_hopper_get_status(e_network_game_hopper hopper)
{
	e_hopper_status status = _hopper_status_none;

	if (hopper != _network_game_hopper_none)
	{
		if (multiplayer_game_hopper_is_valid(hopper))
		{
			c_hopper_configuration const *hopper_configuration = multiplayer_game_hopper_file_get_cached_hopper_configuration(hopper);

			match_assert(THIS_FILE, 76, hopper_configuration!=NULL);
			match_assert(THIS_FILE, 77, hopper_configuration->is_valid());

			if (hopper_configuration->get_status() == _hopper_status_none)
			{
				multiplayer_game_hopper_file_calculate_hopper_status(hopper, NULL);
			}

			status = hopper_configuration->get_status();
		}
		else
		{
			status = _hopper_status_invalid;
		}
	}

	return status;
}

char const *multiplayer_game_hopper_get_status_string(e_hopper_status status)
{
	char const *status_string = NULL;

	if (status >= 0 && status < k_hopper_status_count)
	{
		status_string = k_hopper_status_strings[status];
	}
	else
	{
		status_string = "<unknown>";
	}

	return status_string;
}

c_hopper_configuration const *multiplayer_game_hoppers_get_hopper_configuration(e_network_game_hopper hopper)
{
	c_hopper_configuration const *hopper_configuration = NULL;

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		match_assert(THIS_FILE, 122, hopper>=0&&hopper<k_network_game_hopper_count);

		hopper_configuration = multiplayer_game_hopper_file_get_cached_hopper_configuration(hopper);
	}

	return hopper_configuration;
}

bool multiplayer_game_hopper_is_hopper_playable(e_network_game_hopper hopper, long squad_player_count, bool squad_is_clan_based, long squad_minimum_skill_level, long squad_maximum_skill_level)
{
	bool is_playable = true;
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

	match_assert(THIS_FILE, 140, squad_minimum_skill_level <= squad_maximum_skill_level);

	if (is_playable && hopper_configuration == NULL)
	{
		is_playable = false;
	}

	if (is_playable && (squad_player_count < hopper_configuration->get_minimum_squad_size() || squad_player_count > hopper_configuration->get_maximum_squad_size()))
	{
		is_playable = false;
	}

	if (is_playable && hopper_configuration->is_clan_based() && !squad_is_clan_based)
	{
		is_playable = false;
	}

	return is_playable;
}

long multiplayer_game_hopper_playable_hopper_count(long squad_player_count, bool squad_is_clan_based, long squad_minimum_skill_level, long squad_maximum_skill_level)
{
	long playable_hopper_count = 0;

	for (long hopper = 0; hopper < k_network_game_hopper_count; hopper++)
	{
		if (multiplayer_game_hopper_is_hopper_playable((e_network_game_hopper)hopper, squad_player_count, squad_is_clan_based, squad_minimum_skill_level, squad_maximum_skill_level))
		{
			playable_hopper_count++;
		}
	}

	return playable_hopper_count;
}

e_network_game_hopper multiplayer_game_hopper_pick_random_hopper(long squad_player_count, bool squad_is_clan_based, long squad_minimum_skill_level, long squad_maximum_skill_level)
{
	e_network_game_hopper hopper = _network_game_hopper_none;

	match_assert(THIS_FILE, 188, multiplayer_game_hopper_playable_hopper_count(squad_player_count, squad_is_clan_based, squad_minimum_skill_level, squad_maximum_skill_level)>0);

	do
	{
		hopper = (e_network_game_hopper)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 191, 0, k_network_game_hopper_count);
	}
	while (!multiplayer_game_hopper_is_hopper_playable(hopper, squad_player_count, squad_is_clan_based, squad_minimum_skill_level, squad_maximum_skill_level));

	return hopper;
}

long multiplayer_game_hopper_get_game_count(e_network_game_hopper hopper)
{
	long game_count = 0;
	s_game_variant_playlist playlist;

	if (multiplayer_game_hopper_get_status(hopper) == _hopper_status_ok && multiplayer_game_hopper_file_read_variant_playlist(hopper, &playlist))
	{
		game_count = playlist.number_of_entries;
	}

	return game_count;
}

bool multiplayer_game_hopper_retrieve_game(e_network_game_hopper hopper, long game_index, e_map_id *out_map_id, s_game_variant *out_game_variant, long *out_preference)
{
	bool success = false;
	s_game_variant_playlist playlist;

	match_assert(THIS_FILE, 222, out_map_id);
	match_assert(THIS_FILE, 223, out_game_variant);
	match_assert(THIS_FILE, 224, out_preference);

	if (multiplayer_game_hopper_get_status(hopper) == _hopper_status_ok && multiplayer_game_hopper_file_read_variant_playlist(hopper, &playlist))
	{
		match_assert(THIS_FILE, 229, playlist.number_of_entries<=NUMBEROF(playlist.entry));

		if (game_index >= 0 && game_index < playlist.number_of_entries)
		{
			*out_map_id = playlist.entry[game_index].map_id;
			*out_game_variant = playlist.entry[game_index].variant;
			*out_preference = playlist.entry[game_index].preference;
			success = true;
		}
	}

	return success;
}

bool multiplayer_game_hopper_pick_game(e_network_game_hopper hopper, e_map_id *out_map_id, s_game_variant *out_game_variant)
{
	bool success = false;
	s_game_variant_playlist playlist;

	match_assert(THIS_FILE, 252, multiplayer_game_hopper_get_status(hopper)==_hopper_status_ok);
	match_assert(THIS_FILE, 253, out_map_id);
	match_assert(THIS_FILE, 254, out_game_variant);

	if (multiplayer_game_hopper_file_read_variant_playlist(hopper, &playlist))
	{
		long playlist_index = NONE;
		long test_matchmaking_playlist_index = g_network_test_matchmaking_playlist_index;

		if (test_matchmaking_playlist_index != NONE && test_matchmaking_playlist_index >= 0 && test_matchmaking_playlist_index < playlist.number_of_entries && multiplayer_game_hopper_file_map_exists(playlist.entry[test_matchmaking_playlist_index].map_id))
		{
			playlist_index = test_matchmaking_playlist_index;
		}

		if (playlist_index == NONE)
		{
			long preference_total = 0;
			unsigned __int64 valid_entry_mask = 0;
			long playlist_preferences[NUMBEROF(playlist.entry)];

			for (long entry_index = 0; entry_index < playlist.number_of_entries; entry_index++)
			{
				long preference = 0;

				if (multiplayer_game_hopper_file_map_exists(playlist.entry[entry_index].map_id))
				{
					preference = PIN(playlist.entry[entry_index].preference, 1, 1000);
#ifdef OPENH2_NATIVE
					/* port: only the first 64 entries fit the diagnostic mask. All entries still participate. */
					if (entry_index < (long)SIZEOF_BITS(valid_entry_mask))
						valid_entry_mask |= 1ULL << entry_index;
#else
					SET_FLAG(valid_entry_mask, entry_index, true);
#endif
				}

				preference_total += preference;
				playlist_preferences[entry_index] = preference;
			}

			if (preference_total > 0)
			{
				long preference_pick = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 301, 1, preference_total + 1);
				long preference_sum = 0;

				for (long test_playlist_index = 0; test_playlist_index < playlist.number_of_entries && playlist_index == NONE; test_playlist_index++)
				{
					preference_sum += playlist_preferences[test_playlist_index];

					if (preference_sum >= preference_pick)
					{
						match_assert(THIS_FILE, 310, playlist_preferences[test_playlist_index]>0);
						match_assert(THIS_FILE, 311, multiplayer_game_hopper_file_map_exists(playlist.entry[test_playlist_index].map_id));

						playlist_index = test_playlist_index;

						NETWORK_EVENT(_network_event_level_message, ("matchmaking:hopper: playlist pick %d (preference total %d, preference pick %d, valid mask 0x%0I64x)", playlist_index, preference_total, preference_pick, valid_entry_mask));
					}
				}

				match_assert(THIS_FILE, 320, playlist_index!=NONE);
			}
		}

		if (playlist_index >= 0 && playlist_index < playlist.number_of_entries)
		{
			match_assert(THIS_FILE, 326, playlist.number_of_entries<=NUMBEROF(playlist.entry));

			*out_map_id = playlist.entry[playlist_index].map_id;
			*out_game_variant = playlist.entry[playlist_index].variant;
			success = true;
		}
	}

	return success;
}

unsigned long checksum_playlist(s_game_variant_playlist *playlist)
{
	unsigned long checksum;

	match_assert(THIS_FILE, 343, playlist!=NULL);

	crc_new(&checksum);
	/* only covers the first four bytes: this is the size of the pointer */
	crc_checksum_buffer(&checksum, playlist, sizeof(playlist));

	return checksum;
}

bool multiplayer_game_hopper_load_from_disk(e_network_game_hopper hopper, s_game_variant_playlist *playlist)
{
	return multiplayer_game_hopper_file_read_variant_playlist(hopper, playlist);
}

bool multiplayer_game_hopper_get_missing_map(e_network_game_hopper hopper, e_map_id *first_missing_map)
{
	match_assert(THIS_FILE, 605, first_missing_map!=NULL);

	if (multiplayer_game_hopper_file_calculate_hopper_status(hopper, first_missing_map) == _hopper_status_missing_content &&
		*first_missing_map != _map_id_none)
	{
		return true;
	}

	return false;
}

bool multiplayer_game_hopper_map_is_default(e_map_id map_id)
{
	bool found = false;
	for (long index = 0; index < NUMBEROF(k_default_map_names); index++)
	{
		if (map_id == k_default_map_names[index].map_id)
		{
			found = true;
			break;
		}
	}
	return found;
}

bool multiplayer_game_hopper_map_is_downloadable(e_map_id map_id)
{
	return !multiplayer_game_hopper_map_is_default(map_id);
}

wchar_t const *multiplayer_game_hopper_get_missing_map_message(bool missing_map_locally, bool downloadable)
{
	e_language language = get_current_language();
	long index = PIN(language, _language_english, k_language_count - 1);

	if (missing_map_locally)
	{
		if (downloadable)
		{
			wchar_t const *message = k_local_missing_map_messages[index];
			if (message[0] != 0)
			{
				return message;
			}
			return k_local_missing_map_messages[_language_english];
		}
		else
		{
			return user_interface_get_precaching_failed_message();
		}
	}

	wchar_t const *message = k_remote_missing_map_messages[index];
	if (message[0] != 0)
	{
		return message;
	}
	return k_remote_missing_map_messages[_language_english];
}

void multiplayer_game_hopper_adjust_variant(s_game_variant *in_out_variant)
{
	match_assert(THIS_FILE, 587, in_out_variant);

	in_out_variant->game_engine_flags.set(_game_engine_tie_resolution_bit, false);
	in_out_variant->game_engine_flags.set(_game_engine_observers_bit, false);
	in_out_variant->join_in_progress = false;
}

void multiplayer_game_build_default_playlist(e_network_game_hopper hopper, s_game_variant_playlist *playlist)
{
	match_assert(THIS_FILE, 361, playlist);

	get_default_playlist(hopper, playlist);
}

/* ---------- private code */

static void get_default_playlist(e_network_game_hopper hopper, s_game_variant_playlist *playlist)
{
	s_default_playlist_entry const *default_playlist = NULL;
	long default_playlist_count = 0;
	e_game_variant_type variant_type;

	match_assert(THIS_FILE, 499, playlist != NULL);

	csmemset(playlist, 0, sizeof(s_game_variant_playlist));

	if (hopper == 2)
	{
		default_playlist = k_duel_playlist_entries;
		default_playlist_count = NUMBEROF(k_duel_playlist_entries);
	}
	else if (hopper == 0 || hopper == 13)
	{
		default_playlist = k_free_for_all_playlist_entries;
		default_playlist_count = NUMBEROF(k_free_for_all_playlist_entries);
	}
	else if (hopper == 1 || hopper == 6 || hopper == 14 || hopper == 4)
	{
		default_playlist = k_team_playlist_entries;
		default_playlist_count = NUMBEROF(k_team_playlist_entries);
	}
	else if (hopper == 3 || hopper == 15 || hopper == 5)
	{
		default_playlist = k_big_team_playlist_entries;
		default_playlist_count = NUMBEROF(k_big_team_playlist_entries);
	}
	else if (hopper == 11 || hopper == 12)
	{
		default_playlist = k_team_slayer_playlist_entries;
		default_playlist_count = NUMBEROF(k_team_slayer_playlist_entries);
	}

	if (default_playlist_count > 0 && default_playlist_count <= NUMBEROF(playlist->entry))
	{
		playlist->number_of_entries = default_playlist_count;

		for (long entry_index = 0; entry_index < default_playlist_count; entry_index++)
		{
			s_game_variant_playlist_entry *entry = &playlist->entry[entry_index];
			s_playlist_map_name map_name;

			csmemset(&map_name, 0, sizeof(map_name));

			/* the map id is only set further down, so no name is ever found */
			for (long map_name_index = 0; map_name_index < NUMBEROF(k_default_map_names); map_name_index++)
			{
				if (k_default_map_names[map_name_index].map_id == entry->map_id)
				{
					map_name = k_default_map_names[map_name_index].name;
					break;
				}
			}

			for (long language = 0; language < k_language_count; language++)
			{
				entry->map_names[language] = map_name;
			}

			entry->map_id = (e_map_id)default_playlist[entry_index].map_id;
			entry->preference = default_playlist[entry_index].preference;
			build_built_in_game_variant_OLD_AND_BUSTED(default_playlist[entry_index].built_in_game_variant, &entry->variant);
			multiplayer_game_hopper_adjust_variant(&entry->variant);
		}
	}
	else
	{
		variant_type = _game_variant_type_ctf;
		playlist->entry[0].map_id = (e_map_id)30000;
		playlist->number_of_entries = 1;
		build_default_game_variant(&playlist->entry[0].variant, variant_type);
		playlist->entry[0].variant.score_to_win_round = 5;
		playlist->entry[0].variant.game_engine_flags.set(_game_engine_tie_resolution_bit, false);
	}
}
