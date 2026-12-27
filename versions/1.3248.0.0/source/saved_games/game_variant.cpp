#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "input/controllers.h"
#include "saved_games/game_variant.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_variant.cpp"

/* ---------- types */

class c_game_variant_block
{
public:
	c_game_variant_block(e_saved_game_file_type saved_game_file_type)
	{
		match_assert(THIS_FILE, 45, saved_game_file_type==_saved_game_file_type_game_variant_slayer || saved_game_file_type==_saved_game_file_type_game_variant_koth || saved_game_file_type==_saved_game_file_type_game_variant_medic || saved_game_file_type==_saved_game_file_type_game_variant_infection || saved_game_file_type==_saved_game_file_type_game_variant_vip || saved_game_file_type==_saved_game_file_type_game_variant_race || saved_game_file_type==_saved_game_file_type_game_variant_oddball || saved_game_file_type==_saved_game_file_type_game_variant_juggernaut || saved_game_file_type==_saved_game_file_type_game_variant_headhunter || saved_game_file_type==_saved_game_file_type_game_variant_ctf || saved_game_file_type==_saved_game_file_type_game_variant_assault || saved_game_file_type==_saved_game_file_type_game_variant_territories);
	}

	s_game_variant variant;
};

struct s_game_variant_globals
{
	long number_of_default_variants_on_disk;
	bool initialized;
};

struct s_built_in_game_variant
{
	wchar_t const *name;
	e_built_in_game_variant built_in_game_variant;
	e_game_variant_type variant_type;
};

/* ---------- prototypes */

static bool game_variant_write(long saved_game_file_index, s_game_variant *variant);

/* ---------- globals */

static s_game_variant_globals game_variant_globals;

static s_built_in_game_variant const built_in_game_variant_table[k_built_in_game_variant_count] =
{
	{ L"Slayer Duel", _built_in_game_variant_slayer_duel, _game_variant_type_slayer },
	{ L"Rumble Slayer", _built_in_game_variant_rumble_slayer, _game_variant_type_slayer },
	{ L"Team Slayer", _built_in_game_variant_team_slayer, _game_variant_type_slayer },
	{ L"Rumble Rockets", _built_in_game_variant_rumble_rockets, _game_variant_type_slayer },
	{ L"Team Rockets", _built_in_game_variant_team_rockets, _game_variant_type_slayer },
	{ L"Rumble Shotguns", _built_in_game_variant_rumble_shotguns, _game_variant_type_slayer },
	{ L"Pistols", _built_in_game_variant_pistols, _game_variant_type_slayer },
	{ L"Rifle Duel", _built_in_game_variant_rifle_duel, _game_variant_type_slayer },
	{ L"Brutes", _built_in_game_variant_brutes, _game_variant_type_slayer },
	{ L"Sword Duel", _built_in_game_variant_sword_duel, _game_variant_type_slayer },
	{ L"Snipers", _built_in_game_variant_snipers, _game_variant_type_slayer },
	{ L"Elimination", _built_in_game_variant_elimination, _game_variant_type_slayer },
	{ L"Multi Flag CTF", _built_in_game_variant_multi_flag_ctf, _game_variant_type_ctf },
	{ L"Classic CTF", _built_in_game_variant_classic_ctf, _game_variant_type_ctf },
	{ L"Shotgun CTF", _built_in_game_variant_shotgun_ctf, _game_variant_type_ctf },
	{ L"1 Flag CTF", _built_in_game_variant_1_flag_ctf, _game_variant_type_ctf },
	{ L"1 Flag CTF Fast", _built_in_game_variant_1_flag_ctf_fast, _game_variant_type_ctf },
	{ L"Multi Bomb", _built_in_game_variant_multi_bomb, _game_variant_type_assault },
	{ L"Assault", _built_in_game_variant_assault, _game_variant_type_assault },
	{ L"Rapid Assault", _built_in_game_variant_rapid_assault, _game_variant_type_assault },
	{ L"Major Assault", _built_in_game_variant_major_assault, _game_variant_type_assault },
	{ L"Minor Assault", _built_in_game_variant_minor_assault, _game_variant_type_assault },
	{ L"Crazy King", _built_in_game_variant_crazy_king, _game_variant_type_king },
	{ L"Team Crazy King", _built_in_game_variant_team_crazy_king, _game_variant_type_king },
	{ L"Oddball", _built_in_game_variant_oddball, _game_variant_type_oddball },
	{ L"Teamball", _built_in_game_variant_teamball, _game_variant_type_oddball },
	{ L"Three Plots", _built_in_game_variant_three_plots, _game_variant_type_territories },
	{ L"Land Grab", _built_in_game_variant_land_grab, _game_variant_type_territories },
	{ L"Medic", _built_in_game_variant_medic, _game_variant_type_medic },
	{ L"Vip", _built_in_game_variant_vip, _game_variant_type_vip },
	{ L"Infection", _built_in_game_variant_infection, _game_variant_type_infection }
};

/* ---------- public code */

void game_variants_initialize(void)
{
	game_variant_globals = {};
	game_variant_globals.initialized = true;
}

void game_variants_dispose(void)
{
	game_variant_globals = {};
}

void game_variants_enumerate_available_to_controller(e_controller_index controller_index, e_saved_game_file_type saved_game_file_type, word *count, long *const saved_game_file_indices)
{
	match_assert(THIS_FILE, 106, saved_game_file_type==_saved_game_file_type_game_variant_slayer || saved_game_file_type==_saved_game_file_type_game_variant_koth || saved_game_file_type==_saved_game_file_type_game_variant_race || saved_game_file_type==_saved_game_file_type_game_variant_oddball || saved_game_file_type==_saved_game_file_type_game_variant_juggernaut || saved_game_file_type==_saved_game_file_type_game_variant_headhunter || saved_game_file_type==_saved_game_file_type_game_variant_ctf || saved_game_file_type==_saved_game_file_type_game_variant_assault || saved_game_file_type==_saved_game_file_type_game_variant_territories || saved_game_file_type==_saved_game_file_type_game_variant_medic || saved_game_file_type==_saved_game_file_type_game_variant_infection || saved_game_file_type==_saved_game_file_type_game_variant_vip);

	saved_game_files_enumerate_available_to_controller(controller_index, saved_game_file_type, count, saved_game_file_indices, true);
}

long game_variant_new(e_controller_index controller_index, e_saved_game_file_type saved_game_file_type, wchar_t *name)
{
	long saved_game_file_index;
	s_game_variant variant;

	match_assert(THIS_FILE, 137, saved_game_file_type==_saved_game_file_type_game_variant_slayer || saved_game_file_type==_saved_game_file_type_game_variant_koth || saved_game_file_type==_saved_game_file_type_game_variant_medic || saved_game_file_type==_saved_game_file_type_game_variant_infection || saved_game_file_type==_saved_game_file_type_game_variant_vip || saved_game_file_type==_saved_game_file_type_game_variant_race || saved_game_file_type==_saved_game_file_type_game_variant_oddball || saved_game_file_type==_saved_game_file_type_game_variant_juggernaut || saved_game_file_type==_saved_game_file_type_game_variant_headhunter || saved_game_file_type==_saved_game_file_type_game_variant_ctf || saved_game_file_type==_saved_game_file_type_game_variant_assault || saved_game_file_type==_saved_game_file_type_game_variant_territories);

	saved_game_file_index = create_enumerated_saved_game_file(saved_game_file_type, controller_index, name);
	if (saved_game_file_index != NONE)
	{
		switch (saved_game_file_type)
		{
		case _saved_game_file_type_game_variant_slayer:
			build_default_game_variant(&variant, _game_variant_type_slayer);
			break;
		case _saved_game_file_type_game_variant_koth:
			build_default_game_variant(&variant, _game_variant_type_king);
			break;
		case _saved_game_file_type_game_variant_oddball:
			build_default_game_variant(&variant, _game_variant_type_oddball);
			break;
		case _saved_game_file_type_game_variant_juggernaut:
			build_default_game_variant(&variant, _game_variant_type_juggernaut);
			break;
		case _saved_game_file_type_game_variant_medic:
			build_default_game_variant(&variant, _game_variant_type_medic);
			break;
		case _saved_game_file_type_game_variant_headhunter:
			build_default_game_variant(&variant, _game_variant_type_headhunter);
			break;
		case _saved_game_file_type_game_variant_infection:
			build_default_game_variant(&variant, _game_variant_type_infection);
			break;
		case _saved_game_file_type_game_variant_vip:
			build_default_game_variant(&variant, _game_variant_type_vip);
			break;
		case _saved_game_file_type_game_variant_ctf:
			build_default_game_variant(&variant, _game_variant_type_ctf);
			break;
		case _saved_game_file_type_game_variant_assault:
			build_default_game_variant(&variant, _game_variant_type_assault);
			break;
		case _saved_game_file_type_game_variant_territories:
			build_default_game_variant(&variant, _game_variant_type_territories);
			break;
		default:
			match_unreachable(THIS_FILE, 159);
			break;
		}

		SET_FLAG(variant.flags, _game_variant_built_in_bit, false);

		if (!game_engine_variant_validate(&variant))
		{
			error(_error_silent, "failed to validate newly created variant");
		}

		ustrnzcpy(variant.name, name, NUMBEROF(variant.name));

		if (game_variant_save_blocking(saved_game_file_index, &variant))
		{
		}
		else
		{
			error(_error_silent, "failed to open newly created variant");
			delete_enumerated_saved_game_file(saved_game_file_index);
			saved_game_file_index = NONE;
		}
	}

	return saved_game_file_index;
}

bool game_variant_get_blocking(long saved_game_file_index, s_game_variant *variant)
{
	bool result = false;

	match_assert(THIS_FILE, 190, variant);

	if (saved_game_file_index != NONE)
	{
		if (saved_game_file_read_blocking(saved_game_file_index, variant, sizeof(*variant)))
		{
			result = game_engine_variant_is_valid(variant);
			if (result)
			{
				SET_FLAG(variant->flags, _game_variant_built_in_bit, game_variant_is_default(saved_game_file_index));
			}
		}
	}

	return result;
}

bool game_variant_get(long saved_game_file_index, s_game_variant *variant, s_saved_game_io_completion *in_out_completion)
{
	match_assert(THIS_FILE, 208, variant);
	match_assert(THIS_FILE, 209, in_out_completion);

	return saved_game_file_read_nonblocking(saved_game_file_index, variant, sizeof(*variant), in_out_completion);
}

bool game_variant_get_by_name(wchar_t const *saved_game_file_name, s_game_variant *variant, long *out_saved_game_file_index)
{
	bool result = false;

	match_assert(THIS_FILE, 214, saved_game_file_name!=NULL);

	if (out_saved_game_file_index)
	{
		*out_saved_game_file_index = NONE;
	}

	if (saved_game_file_name[0])
	{
		for (long file_type_index = k_first_game_variant_saved_game_file_type; file_type_index <= k_last_game_variant_saved_game_file_type && !result; file_type_index++)
		{
			e_saved_game_file_type saved_game_file_type = (e_saved_game_file_type)file_type_index;
			long profile_indices[k_maximum_enumerated_saved_game_files_any_type_per_memory_unit];
			word number_of_profiles = k_maximum_enumerated_saved_game_files_any_type_per_memory_unit;

			game_variants_enumerate_available_to_controller(k_any_controller, saved_game_file_type, &number_of_profiles, profile_indices);

			for (long i = 0; i < number_of_profiles; i++)
			{
				wchar_t name_buffer[k_saved_game_file_display_name_length];
				wchar_t const *name = saved_game_file_get_display_name(profile_indices[i], name_buffer);

				if (ustricmp(name, saved_game_file_name) == 0)
				{
					result = true;

					if (variant)
					{
						result = game_variant_get_blocking(profile_indices[i], variant);
					}

					if (result && out_saved_game_file_index)
					{
						*out_saved_game_file_index = profile_indices[i];
					}

					break;
				}
			}
		}
	}
	else if (variant)
	{
		build_default_game_variant(variant, _game_variant_type_slayer);
		result = true;
	}

	return result;
}

bool game_variant_is_default(long saved_game_file_index)
{
	return TEST_FLAG(saved_game_file_index, _saved_game_file_index_default_bit);
}

bool game_variant_save_blocking(long saved_game_file_index, s_game_variant *variant)
{
	bool result = true;

	match_assert(THIS_FILE, 283, variant);

	if (saved_game_file_index == NONE)
	{
	}
	else
	{
		game_engine_variant_validate(variant);
		result = game_variant_write(saved_game_file_index, variant);
	}

	return result;
}

// This call reads only the serialized size after the autosave storage.
struct s_game_variant_autosave_data
{
	byte m_storage[0x750];
	long m_storage_size;
};

bool saved_game_file_write_nonblocking(long saved_game_file_index, wchar_t const *new_display_name, void *buffer, long size, s_saved_game_io_completion *in_out_completion, bool autosave);

bool game_variant_save_nonblocking(long saved_game_file_index, s_game_variant *variant, s_saved_game_io_completion *in_out_completion, s_game_variant_autosave_data *game_variant_autosave_data)
{
	bool result = true;

	match_assert(THIS_FILE, 305, variant);

	if (saved_game_file_index == NONE)
	{
	}
	else
	{
#ifdef DEBUG
		e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);

		match_assert(THIS_FILE, 315, IN_RANGE(saved_game_file_type, k_first_game_variant_saved_game_file_type, k_last_game_variant_saved_game_file_type));
#endif

		game_engine_variant_validate(variant);
		if (game_variant_autosave_data)
		{
			match_assert(THIS_FILE, 321, game_variant_autosave_data->m_storage_size != 0);
			result = saved_game_file_write_nonblocking(saved_game_file_index, variant->name, game_variant_autosave_data, game_variant_autosave_data->m_storage_size, in_out_completion, true);
		}
		else
		{
			result = saved_game_file_write_nonblocking(saved_game_file_index, variant->name, variant, sizeof(*variant), in_out_completion, false);
		}
	}

	return result;
}

word game_variants_number_of_default_variants_on_disk(void)
{
	return (word)game_variant_globals.number_of_default_variants_on_disk;
}

void build_built_in_game_variant_OLD_AND_BUSTED(e_built_in_game_variant built_in_game_variant, s_game_variant *variant)
{
	match_assert(THIS_FILE, 398, built_in_game_variant >= 0);
	match_assert(THIS_FILE, 399, built_in_game_variant < k_built_in_game_variant_count);
	match_assert(THIS_FILE, 400, built_in_game_variant_table[built_in_game_variant].built_in_game_variant == built_in_game_variant);

	s_built_in_game_variant const *entry = &built_in_game_variant_table[built_in_game_variant];
	e_game_variant_type variant_type = entry->variant_type;
	wchar_t const *name = entry->name;

	build_default_game_variant(variant, variant_type);
	ustrnzcpy(variant->name, name, NUMBEROF(variant->name));
	variant->maximum_living_players = k_maximum_players;
	variant->maximum_players = k_maximum_players;

	switch (built_in_game_variant)
	{
	case _built_in_game_variant_slayer_duel:
		variant->score_to_win_round = 10;
		break;

	case _built_in_game_variant_rumble_slayer:
		variant->round_time_limit = 360;
		break;

	case _built_in_game_variant_team_slayer:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		break;

	case _built_in_game_variant_rifle_duel:
		variant->score_to_win_round = 10;
		variant->weapon_set = _game_variant_weapon_set_rifles;
		variant->starting_equipment_primary = _game_variant_starting_weapon_carbine;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_magnum;
		variant->primary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_flying_vehicle = _game_variant_flying_vehicle_none;
		variant->secondary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		break;

	case _built_in_game_variant_rumble_rockets:
	case _built_in_game_variant_team_rockets:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, built_in_game_variant == _built_in_game_variant_team_rockets);
		variant->round_time_limit = 360;
		variant->weapon_set = _game_variant_weapon_set_rockets;
		variant->game_engine_flags.set(_game_engine_motion_sensor_bit, false);
		variant->starting_equipment_primary = _game_variant_starting_weapon_rocket_launcher;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_none;
		variant->suicide_penalty = 0;
		break;

	case _built_in_game_variant_rumble_shotguns:
		variant->round_time_limit = 360;
		variant->weapon_set = _game_variant_weapon_set_shotguns;
		variant->starting_equipment_primary = _game_variant_starting_weapon_shotgun;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_none;
		variant->primary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_flying_vehicle = _game_variant_flying_vehicle_none;
		variant->secondary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_turret_vehicle = _game_variant_turret_vehicle_none;
		variant->secondary_turret_vehicle = _game_variant_turret_vehicle_none;
		break;

	case _built_in_game_variant_sword_duel:
		variant->score_to_win_round = 10;
		variant->weapon_set = _game_variant_weapon_set_swords;
		variant->starting_equipment_primary = _game_variant_starting_weapon_plasma_sword;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_none;
		variant->shield_setting = _game_variant_shield_setting_overshields;
		variant->primary_light_land_vehicle = _game_variant_light_land_vehicle_none;
		variant->secondary_light_land_vehicle = _game_variant_light_land_vehicle_none;
		variant->primary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_flying_vehicle = _game_variant_flying_vehicle_none;
		variant->secondary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_turret_vehicle = _game_variant_turret_vehicle_none;
		variant->secondary_turret_vehicle = _game_variant_turret_vehicle_none;
		break;

	case _built_in_game_variant_pistols:
		variant->weapon_set = _game_variant_weapon_set_pistols;
		variant->starting_equipment_primary = _game_variant_starting_weapon_magnum;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_none;
		break;

	case _built_in_game_variant_brutes:
		variant->weapon_set = _game_variant_weapon_set_brute_shots;
		variant->starting_equipment_primary = _game_variant_starting_weapon_brute_shot;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_none;
		break;

	case _built_in_game_variant_snipers:
		variant->weapon_set = _game_variant_weapon_set_sniping;
		variant->game_engine_flags.set(_game_engine_motion_sensor_bit, false);
		variant->starting_equipment_primary = _game_variant_starting_weapon_sniper_rifle;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_magnum;
		variant->primary_light_land_vehicle = _game_variant_light_land_vehicle_none;
		variant->secondary_light_land_vehicle = _game_variant_light_land_vehicle_none;
		variant->primary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_flying_vehicle = _game_variant_flying_vehicle_none;
		variant->secondary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->primary_turret_vehicle = _game_variant_turret_vehicle_none;
		variant->secondary_turret_vehicle = _game_variant_turret_vehicle_none;
		break;

	case _built_in_game_variant_elimination:
		variant->round_setting = _game_variant_round_setting_best_of_5;
		variant->score_to_win_round = 0;
		variant->lives_per_round = 1;
		break;

	case _built_in_game_variant_oddball:
		variant->round_time_limit = 360;
		break;

	case _built_in_game_variant_teamball:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		variant->respawn_time = 10;
		variant->team_respawn_setting = _game_variant_team_respawn_setting_inheritance;
		break;

	case _built_in_game_variant_crazy_king:
		variant->round_time_limit = 360;
		variant->team_respawn_setting = _game_variant_team_respawn_setting_inheritance;
		break;

	case _built_in_game_variant_team_crazy_king:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		variant->respawn_time = 10;
		SET_FLAG(variant->game_engine_variant.king.flags, _king_variant_uncontested_hill_bit, true);
		variant->score_to_win_round = 60;
		variant->team_respawn_setting = _game_variant_team_respawn_setting_inheritance;
		break;

	case _built_in_game_variant_multi_flag_ctf:
		variant->round_time_limit = 720;
		break;

	case _built_in_game_variant_classic_ctf:
		SET_FLAG(variant->game_engine_variant.ctf.flags, _ctf_variant_flag_at_home_to_score_bit, true);
		SET_FLAG(variant->game_engine_variant.ctf.flags, _ctf_variant_flag_may_be_returned_bit, true);
		break;

	case _built_in_game_variant_shotgun_ctf:
		variant->weapon_set = _game_variant_weapon_set_shotguns;
		variant->starting_equipment_primary = _game_variant_starting_weapon_shotgun;
		variant->starting_equipment_secondary = _game_variant_starting_weapon_none;
		SET_FLAG(variant->game_engine_variant.ctf.flags, _ctf_variant_flag_at_home_to_score_bit, true);
		SET_FLAG(variant->game_engine_variant.ctf.flags, _ctf_variant_flag_may_be_returned_bit, true);
		variant->primary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		variant->secondary_heavy_land_vehicle = _game_variant_heavy_land_vehicle_none;
		break;

	case _built_in_game_variant_1_flag_ctf:
		variant->round_setting = _game_variant_round_setting_4_rounds;
		variant->round_time_limit = 180;
		variant->score_to_win_round = 1;
		variant->game_engine_variant.ctf.game_type = _ctf_variant_game_type_single_flag;
		break;

	case _built_in_game_variant_1_flag_ctf_fast:
		variant->round_setting = _game_variant_round_setting_4_rounds;
		variant->round_time_limit = 120;
		variant->respawn_time = 5;
		variant->score_to_win_round = 1;
		variant->suicide_penalty = 5;
		variant->game_engine_variant.ctf.game_type = _ctf_variant_game_type_single_flag;
		variant->game_engine_variant.ctf.flag_reset_time = 15;
		break;

	case _built_in_game_variant_multi_bomb:
		variant->round_time_limit = 720;
		break;

	case _built_in_game_variant_assault:
		variant->round_setting = _game_variant_round_setting_4_rounds;
		variant->score_to_win_round = 1;
		variant->round_time_limit = 180;
		variant->game_engine_variant.ctf.game_type = _ctf_variant_game_type_single_flag;
		break;

	case _built_in_game_variant_rapid_assault:
		variant->round_setting = _game_variant_round_setting_4_rounds;
		variant->respawn_time = 5;
		variant->round_time_limit = 120;
		variant->score_to_win_round = 1;
		variant->suicide_penalty = 5;
		variant->game_engine_variant.ctf.game_type = _ctf_variant_game_type_single_flag;
		variant->game_engine_variant.ctf.flag_reset_time = 20;
		break;

	case _built_in_game_variant_minor_assault:
		variant->game_engine_variant.ctf.game_type = _ctf_variant_game_type_neutral_flag;
		variant->game_engine_variant.ctf.bomb_arming_time = 10;
		break;

	case _built_in_game_variant_major_assault:
		variant->game_engine_variant.ctf.game_type = _ctf_variant_game_type_neutral_flag;
		variant->game_engine_variant.ctf.bomb_arming_time = 10;
		variant->round_time_limit = 720;
		break;

	case _built_in_game_variant_medic:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		variant->round_setting = _game_variant_round_setting_best_of_5;
		variant->score_to_win_round = 1;
		break;

	case _built_in_game_variant_three_plots:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		variant->suicide_penalty = 5;
		variant->game_engine_variant.territories.territory_contest_time = 3;
		variant->score_to_win_round = 180;
		variant->team_respawn_setting = _game_variant_team_respawn_setting_inheritance;
		break;

	case _built_in_game_variant_land_grab:
		variant->game_engine_flags.set(_game_engine_teams_enabled_bit, true);
		variant->round_time_limit = 720;
		variant->game_engine_variant.territories.territory_count = 5;
		variant->team_respawn_setting = _game_variant_team_respawn_setting_inheritance;
		break;
	}
}

/* ---------- private code */

static bool game_variant_write(long saved_game_file_index, s_game_variant *variant)
{
	e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);
	c_game_variant_block block(saved_game_file_type);
	bool result;

	match_assert(THIS_FILE, 616, variant!=NULL);

	block.variant = *variant;
	result = saved_game_file_write_blocking(saved_game_file_index, variant->name, &block, sizeof(block));

	return result;
}
