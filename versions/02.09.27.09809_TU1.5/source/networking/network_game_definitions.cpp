/*
NETWORK_GAME_DEFINITIONS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_util.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "interface/user_interface_controller.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_team_picker.h"
#include "networking/network_utilities.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "text/unicode.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\network_game_definitions.cpp"

/* ---------- prototypes */

long bit_count_from_max_count(long max_count);

/* ---------- public code */

bool squad_status_verify(s_network_squad_status_data const *status_data)
{
	bool valid = true;

	valid = valid && status_data != NULL;
	valid = valid && status_data->platform >= 0 && status_data->platform < k_transport_platform_count;
	valid = valid && status_data->executable_type >= 0 && status_data->executable_type < k_network_executable_type_count;
	valid = valid && (status_data->executable_version == NONE || (status_data->executable_version > 0 && status_data->executable_version <= 65534));
	/* an original bug: the upper limit is tested on executable_version again, so compatible_version has none */
	valid = valid && (status_data->compatible_version == NONE || (status_data->compatible_version > 0 && status_data->executable_version <= 65534));
	valid = valid && status_data->session_class >= 0 && status_data->session_class < k_network_session_class_count;
	valid = valid && status_data->session_type >= 0 && status_data->session_type < k_network_session_type_count;
	valid = valid && status_data->session_privacy_mode >= 0 && status_data->session_privacy_mode < k_network_game_privacy_count;
	valid = valid && status_data->open_public_slot_count >= 0 && status_data->open_public_slot_count <= k_network_maximum_players_per_session;
	valid = valid && status_data->open_private_slot_count >= 0 && status_data->open_private_slot_count <= k_network_maximum_players_per_session;
	valid = valid && status_data->current_public_players >= 0 && status_data->current_public_players <= k_network_maximum_players_per_session;
	valid = valid && status_data->current_private_players >= 0 && status_data->current_private_players <= k_network_maximum_players_per_session;
	valid = valid && status_data->network_game_type >= 0 && status_data->network_game_type < k_network_game_type_count;
	valid = valid && status_data->life_cycle_state >= 0 && status_data->life_cycle_state < k_life_cycle_state_count;
	valid = valid && status_data->game_timer_type >= 0 && status_data->game_timer_type < k_game_engine_timer_count;
	valid = valid && status_data->game_timer_seconds >= 0;
	valid = valid && status_data->player_count >= 0 && status_data->player_count <= k_network_maximum_players_per_session;
	valid = valid && VALID_BITS(status_data->valid_team_mask, k_multiplayer_team_count);
	valid = valid && (status_data->campaign_difficulty_level == NONE || (status_data->campaign_difficulty_level >= 0 && status_data->campaign_difficulty_level < k_campaign_difficulty_levels_count));

	return valid;
}

void squad_status_encode(c_bitstream *packet, s_network_squad_status_data const *status_data)
{
	match_assert(THIS_FILE, 91, packet);
	match_assert(THIS_FILE, 92, status_data);
	match_assert(THIS_FILE, 93, squad_status_verify(status_data));

	utf8 session_name[32];
	wchar_string_to_utf8_string(status_data->session_name, session_name, NUMBEROF(session_name));

	packet->write_integer("protocol", status_data->protocol, 8);
	packet->write_integer("platform", status_data->platform, 2);
	packet->write_integer("executable-type", status_data->executable_type, 3);
	packet->write_integer("executable-version", status_data->executable_version + 1, 16);
	packet->write_integer("compatible-version", status_data->compatible_version + 1, 16);
	packet->write_integer("session-class", status_data->session_class, 2);
	packet->write_integer("session-type", status_data->session_type, 2);
	packet->write_integer("privacy-mode", status_data->session_privacy_mode, 2);
	packet->write_raw_data("session-name", session_name, SIZEOF_BITS(session_name));
	packet->write_raw_data("session-id", &status_data->session_id, SIZEOF_BITS(status_data->session_id));
	packet->write_raw_data("session-key", &status_data->session_key, SIZEOF_BITS(status_data->session_key));
	packet->write_secure_address("host-address", &status_data->host_address);
	packet->write_integer("public-slots", status_data->open_public_slot_count, 5);
	packet->write_integer("private-slots", status_data->open_private_slot_count, 5);
	packet->write_integer("public-players", status_data->current_public_players, 5);
	packet->write_integer("private-players", status_data->current_private_players, 5);
	packet->write_integer("network-game-type", status_data->network_game_type, 3);
	packet->write_integer("life-cycle-state", status_data->life_cycle_state, 4);
	packet->write_integer("game-engine-type", status_data->game_engine_type, 4);
	packet->write_integer("campaign-id", status_data->campaign_id, 32);
	packet->write_integer("campaign-difficulty-level", status_data->campaign_difficulty_level + 1, 3);
	packet->write_integer("map-id", status_data->map_id, 32);
	packet->write_bool("game-has-teams", status_data->game_has_teams);
	packet->write_integer("game-timer-type", status_data->game_timer_type, 2);
	packet->write_integer("game-timer-seconds", status_data->game_timer_seconds, 32);
	packet->write_integer("player-count", status_data->player_count, 5);

	long player_encoded_count = status_data->player_count;
#ifdef DEBUG
	player_encoded_count = k_network_maximum_players_per_session;
#endif
	packet->write_integer("player-encoded-count", player_encoded_count, 5);

	long player_index;
	long team_index;

	for (player_index = 0; player_index < player_encoded_count; player_index++)
	{
		long score = 0;
		short player_team_index = NONE;
		s_player_identifier identifier;
		utf8 name[32];
		s_player_appearance appearance;

		if (player_index < status_data->player_count)
		{
			identifier = status_data->player_identifiers[player_index];
			csmemcpy(name, status_data->player_names[player_index], sizeof(name));
			wchar_string_to_utf8_string(status_data->player_names[player_index], name, NUMBEROF(name));
			score = status_data->player_scores[player_index];
			player_team_index = status_data->player_teams[player_index];
			appearance = status_data->player_appearances[player_index];
		}
		else
		{
			csmemset(&identifier, 0, sizeof(identifier));
			csmemset(name, 0, sizeof(name));
			csmemset(&appearance, 0, sizeof(appearance));
		}

		packet->write_raw_data("identifer", &identifier, SIZEOF_BITS(identifier));
		packet->write_raw_data("name", name, SIZEOF_BITS(name));
		packet->write_integer("score", score, 32);
		packet->write_integer("team-index", player_team_index + 1, 5);
		player_appearance_encode(packet, &appearance);
	}

	packet->write_integer("team-mask", status_data->valid_team_mask, 8);

	unsigned long team_encoded_mask = status_data->valid_team_mask;
#ifdef DEBUG
	team_encoded_mask = 0xFF;
#endif
	packet->write_integer("team-encoded-mask", team_encoded_mask, 8);

	for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		long team_score = 0;
		if (TEST_BIT(status_data->valid_team_mask, team_index))
		{
			team_score = status_data->team_scores[team_index];
		}
		if (TEST_BIT(team_encoded_mask, team_index))
		{
			packet->write_integer("score", team_score, 32);
		}
	}

	packet->write_bool("clan-based", status_data->clan_based);
	if (status_data->clan_based)
	{
		packet->write_raw_data("clan-identifier", &status_data->clan_identifier, SIZEOF_BITS(status_data->clan_identifier));
	}
}

bool squad_status_decode(c_bitstream *packet, s_network_squad_status_data *status_data)
{
	bool success = true;

	match_assert(THIS_FILE, 222, packet);
	match_assert(THIS_FILE, 223, status_data);

	status_data->protocol = (short)packet->read_integer("protocol", 8);
	status_data->platform = (short)packet->read_integer("platform", 2);
	status_data->executable_type = (long)packet->read_integer("executable-type", 3);
	status_data->executable_version = (long)packet->read_integer("executable-version", 16) - 1;
	status_data->compatible_version = (long)packet->read_integer("compatible-version", 16) - 1;
	status_data->session_class = (short)packet->read_integer("session-class", 2);
	status_data->session_type = (short)packet->read_integer("session-type", 2);
	status_data->session_privacy_mode = (short)packet->read_integer("privacy-mode", 2);

	utf8 session_name[32];
	packet->read_raw_data("session-name", session_name, SIZEOF_BITS(session_name));
	utf8_string_to_wchar_string(session_name, status_data->session_name, NUMBEROF(status_data->session_name));

	packet->read_raw_data("session-id", &status_data->session_id, SIZEOF_BITS(status_data->session_id));
	packet->read_raw_data("session-key", &status_data->session_key, SIZEOF_BITS(status_data->session_key));
	packet->read_secure_address("host-address", &status_data->host_address);
	status_data->open_public_slot_count = (short)packet->read_integer("public-slots", 5);
	status_data->open_private_slot_count = (short)packet->read_integer("private-slots", 5);
	status_data->current_public_players = (short)packet->read_integer("public-players", 5);
	status_data->current_private_players = (short)packet->read_integer("private-players", 5);
	status_data->network_game_type = (short)packet->read_integer("network-game-type", 3);
	status_data->life_cycle_state = (short)packet->read_integer("life-cycle-state", 4);
	status_data->game_engine_type = (e_game_engine_type)packet->read_integer("game-engine-type", 4);
	status_data->campaign_id = (e_campaign_id)packet->read_integer("campaign-id", 32);
	status_data->campaign_difficulty_level = (e_campaign_difficulty_level)(packet->read_integer("campaign-difficulty-level", 3) - 1);
	status_data->map_id = (e_map_id)packet->read_integer("map-id", 32);
	status_data->game_has_teams = packet->read_bool("game-has-teams");
	status_data->game_timer_type = (long)packet->read_integer("game-timer-type", 2);
	status_data->game_timer_seconds = (long)packet->read_integer("game-timer-seconds", 32);
	status_data->player_count = (short)packet->read_integer("player-count", 5);

	success = success && status_data->player_count >= 0 && status_data->player_count <= k_network_maximum_players_per_session;

	long player_encoded_count = (long)packet->read_integer("player-encoded-count", 5);
	success = success && player_encoded_count >= status_data->player_count && player_encoded_count <= k_network_maximum_players_per_session;

	player_encoded_count = PIN(player_encoded_count, status_data->player_count, k_network_maximum_players_per_session);

	long player_index;
	long team_index;

	for (player_index = 0; success && player_index < player_encoded_count; player_index++)
	{
		short player_team_index;
		s_player_identifier identifier;
		utf8 name[32];
		long score;
		s_player_appearance appearance;

		packet->read_raw_data("identifer", &identifier, SIZEOF_BITS(identifier));
		packet->read_raw_data("name", name, SIZEOF_BITS(name));
		score = (long)packet->read_integer("score", 32);
		player_team_index = (short)(packet->read_integer("team-index", 5) - 1);
		player_appearance_decode(packet, &appearance);

		if (player_index < status_data->player_count)
		{
			status_data->player_identifiers[player_index] = identifier;
			utf8_string_to_wchar_string(name, status_data->player_names[player_index], NUMBEROF(status_data->player_names[player_index]));
			status_data->player_scores[player_index] = score;
			status_data->player_teams[player_index] = player_team_index;
			status_data->player_appearances[player_index] = appearance;
		}
	}

	status_data->valid_team_mask = packet->read_integer("team-mask", 8);
	unsigned long team_encoded_mask = packet->read_integer("team-encoded-mask", 8);

	for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (TEST_BIT(team_encoded_mask, team_index))
		{
			long team_score = (long)packet->read_integer("score", 32);
			if (TEST_BIT(status_data->valid_team_mask, team_index))
			{
				status_data->team_scores[team_index] = team_score;
			}
		}
	}

	status_data->clan_based = packet->read_bool("clan-based");
	if (status_data->clan_based)
	{
		packet->read_raw_data("clan-identifier", &status_data->clan_identifier, SIZEOF_BITS(status_data->clan_identifier));
	}
	else
	{
		csmemset(&status_data->clan_identifier, 0, sizeof(status_data->clan_identifier));
	}

	success = success && !packet->error_occurred();
	success = success && squad_status_verify(status_data);

	return success;
}

bool squad_status_decode_from_block(long block_size, void const *block_data, s_network_squad_status_data *status_data)
{
	bool success = false;

	match_assert(THIS_FILE, 337, status_data!=NULL);

	if (block_size > 0)
	{
		if (block_data != NULL)
		{
			c_bitstream stream((byte *)block_data, block_size);
			stream.begin_reading();
			success = squad_status_decode(&stream, status_data);
			if (!success)
			{
				NETWORK_EVENT(_network_event_level_error, ("session:squad: squad_status_decode_from_block() failed, squad_status_decode failed"));
			}
			if (success && stream.overflowed())
			{
				NETWORK_EVENT(_network_event_level_error, ("session:squad: squad_status_decode_from_block() failed, stream overflowed"));
				success = false;
			}
			if (success && stream.error_occurred())
			{
				NETWORK_EVENT(_network_event_level_error, ("session:squad: squad_status_decode_from_block() failed, stream error occured"));
				success = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("session:squad: squad_status_decode_from_block() failed, block data is NULL"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("session:squad: squad_status_decode_from_block() failed, bad block size of %d", block_size));
	}

	return success;
}

void player_configuration_encode(c_bitstream *packet, s_player_configuration const *player)
{
	match_assert(THIS_FILE, 386, packet);
	match_assert(THIS_FILE, 387, player);

	match_assert(THIS_FILE, 389, ustrlen(player->name)<NUMBEROF(player->name));
	match_assert(THIS_FILE, 390, player_appearance_valid(&player->appearance));
	match_assert(THIS_FILE, 391, player->team_index==NONE || (player->team_index>=0 && player->team_index<k_maximum_teams));

	packet->write_string_wchar("player-name", player->name, NUMBEROF(player->name));
	player_appearance_encode(packet, &player->appearance);

	bool clan_valid = clan_identifier_is_valid(&player->clan);
	packet->write_bool("clan-identifier-valid", clan_valid);
	if (clan_valid)
	{
		packet->write_raw_data("clan-identifier", &player->clan, SIZEOF_BITS(player->clan));
		packet->write_string_wchar("clan-identifier-name", player->clan_name, NUMBEROF(player->clan_name));
	}

	packet->write_bool("player-team-valid", player->team_index != NONE);
	if (player->team_index != NONE)
	{
		packet->write_integer("player-team", player->team_index, 4);
	}

	packet->write_bool("player-displayed-skill-valid", player->displayed_skill != NONE);
	if (player->displayed_skill != NONE)
	{
		packet->write_integer("player-displayed-skill", player->displayed_skill, 7);
	}

	packet->write_bool("player-overall-skill-valid", player->overall_skill != NONE);
	if (player->overall_skill != NONE)
	{
		packet->write_integer("player-overall-skill", player->overall_skill, 7);
	}

	packet->write_bool("hopper-valid", player->hopper != NONE);
	if (player->hopper != NONE)
	{
		packet->write_integer("hopper", player->hopper, 4);

		packet->write_bool("hopper-adjusted-skill-level-valid", player->hopper_adjusted_skill_level != NONE);
		if (player->hopper_adjusted_skill_level != NONE)
		{
			packet->write_integer("hopper-adjusted-skill-level", player->hopper_adjusted_skill_level, 7);
		}

		packet->write_bool("hopper-skill-level-valid", player->hopper_skill_level != NONE);
		if (player->hopper_skill_level != NONE)
		{
			packet->write_integer("hopper-skill-level", player->hopper_skill_level, 7);
		}

		packet->write_bool("hopper-experience-valid", player->hopper_experience != NONE);
		if (player->hopper_experience != NONE)
		{
			packet->write_integer("hopper-experience", player->hopper_experience, 30);
		}
	}

	match_assert(THIS_FILE, 459, player->handicap_level>=0 && player->handicap_level<k_user_interface_controller_handicap_count);
	packet->write_integer("player-handicap-level", player->handicap_level, 2);
	packet->write_bool("player-is-griefer", player->is_griefer > 0);
	packet->write_integer("bungienet-user-role", player->bungienet_user_role, 3);
}

bool player_configuration_decode(c_bitstream *packet, s_player_configuration *player)
{
	bool success = true;

	match_assert(THIS_FILE, 478, packet);
	match_assert(THIS_FILE, 479, player);

	packet->read_string_wchar("player-name", player->name, NUMBEROF(player->name));
	bool appearance_decoded = player_appearance_decode(packet, &player->appearance);

	if (packet->read_bool("clan-identifier-valid"))
	{
		packet->read_raw_data("clan-identifier", &player->clan, SIZEOF_BITS(player->clan));
		packet->read_string_wchar("clan-identifier-name", player->clan_name, NUMBEROF(player->clan_name));
	}
	else
	{
		clan_identifier_invalidate(&player->clan);
		csmemset(player->clan_name, 0, sizeof(player->clan_name));
	}

	if (packet->read_bool("player-team-valid"))
	{
		player->team_index = (char)packet->read_integer("player-team", 4);
	}
	else
	{
		player->team_index = NONE;
	}

	if (packet->read_bool("player-displayed-skill-valid"))
	{
		player->displayed_skill = (char)packet->read_integer("player-displayed-skill", 7);
	}
	else
	{
		player->displayed_skill = NONE;
	}

	if (packet->read_bool("player-overall-skill-valid"))
	{
		player->overall_skill = (char)packet->read_integer("player-overall-skill", 7);
	}
	else
	{
		player->overall_skill = NONE;
	}

	if (packet->read_bool("hopper-valid"))
	{
		player->hopper = (long)packet->read_integer("hopper", 4);

		if (packet->read_bool("hopper-adjusted-skill-level-valid"))
		{
			player->hopper_adjusted_skill_level = (short)packet->read_integer("hopper-adjusted-skill-level", 7);
		}
		else
		{
			player->hopper_adjusted_skill_level = NONE;
		}

		if (packet->read_bool("hopper-skill-level-valid"))
		{
			player->hopper_skill_level = (short)packet->read_integer("hopper-skill-level", 7);
		}
		else
		{
			player->hopper_skill_level = NONE;
		}

		if (packet->read_bool("hopper-experience-valid"))
		{
			player->hopper_experience = (long)packet->read_integer("hopper-experience", 30);
		}
		else
		{
			player->hopper_experience = NONE;
		}
	}
	else
	{
		player->hopper = NONE;
		player->hopper_skill_level = NONE;
		player->hopper_adjusted_skill_level = NONE;
		player->hopper_experience = NONE;
	}

	player->handicap_level = (char)packet->read_integer("player-handicap-level", 2);
	player->is_griefer = packet->read_bool("player-is-griefer") ? 1 : 0;
	player->bungienet_user_role = (char)packet->read_integer("bungienet-user-role", 3);

	success = success && ustrlen(player->name) < NUMBEROF(player->name);
	success = success && appearance_decoded;
	success = success && (player->team_index == NONE || (player->team_index >= 0 && player->team_index < k_maximum_teams));
	success = success && (player->bungienet_user_role >= 0 && player->bungienet_user_role < 8);

	return success;
}

long bit_count_from_max_count(long max_count)
{
	long bit_count = 0;

	while ((1 << bit_count) - 1 < max_count)
	{
		bit_count++;
	}

	return bit_count;
}

void game_variant_encode(c_bitstream *packet, s_game_variant const *variant)
{
	match_assert(THIS_FILE, 609, packet);
	match_assert(THIS_FILE, 610, variant);

	packet->write_integer("variant-game-engine-index", variant->game_engine_index, 4);

	if (variant->game_engine_index != _game_engine_type_none)
	{
		match_assert(THIS_FILE, 616, game_engine_variant_is_valid(variant));

		packet->write_integer("variant-flags", variant->flags, 1);
		packet->write_string_wchar("variant-desc", variant->name, NUMBEROF(variant->name));
		packet->write_integer("description-index", variant->description_index + 1, 7);
		packet->write_integer("flags", variant->game_engine_flags.get_unsafe(), k_game_engine_flag_count);
		packet->write_integer("round-setting", variant->round_setting, bit_count_from_max_count(6));
		packet->write_integer("score-to-win-round", variant->score_to_win_round, 16);
		packet->write_integer("round-time-limit", variant->round_time_limit, 16);
		packet->write_integer("join-in-progress", variant->join_in_progress, bit_count_from_max_count(3));
		packet->write_integer("max-players", variant->maximum_players, bit_count_from_max_count(16));
		packet->write_integer("max-living-players", variant->maximum_living_players, bit_count_from_max_count(16));
		packet->write_integer("lives-per-round", variant->lives_per_round, 16);
		packet->write_integer("respawn-time", variant->respawn_time, 16);
		packet->write_integer("suicide-penalty", variant->suicide_penalty, 16);
		packet->write_integer("shield-setting", variant->shield_setting, bit_count_from_max_count(2));
		packet->write_integer("team-score-setting", variant->team_score_setting, bit_count_from_max_count(2));
		packet->write_integer("team-respawn-setting", variant->team_respawn_setting, bit_count_from_max_count(2));
		packet->write_integer("betrayal-penalty", variant->betrayal_penalty, 16);
		packet->write_integer("maximum-allowable-teams", variant->maximum_allowable_teams, bit_count_from_max_count(8));
		packet->write_integer("vehicle-respawn-setting", variant->vehicle_respawn_setting, bit_count_from_max_count(3));
		packet->write_integer("primary-light-land-vehicle", variant->primary_light_land_vehicle, bit_count_from_max_count(7));
		packet->write_integer("secondary-light-land-vehicle", variant->secondary_light_land_vehicle, bit_count_from_max_count(7));
		packet->write_integer("primary-heavy-land-vehicle", variant->primary_heavy_land_vehicle, bit_count_from_max_count(4));
		packet->write_integer("primary-flying-vehicle", variant->primary_flying_vehicle, bit_count_from_max_count(4));
		packet->write_integer("secondary-heavy-land-vehicle", variant->secondary_heavy_land_vehicle, bit_count_from_max_count(4));
		packet->write_integer("primary-turret-vehicle", variant->primary_turret_vehicle, bit_count_from_max_count(6));
		packet->write_integer("secondary-turret-vehicle", variant->secondary_turret_vehicle, bit_count_from_max_count(6));
		packet->write_integer("weapon-set", variant->weapon_set, bit_count_from_max_count(19));
		packet->write_integer("weapon-respawn-setting", variant->weapon_respawn_setting, bit_count_from_max_count(3));
		packet->write_integer("starting-equipment-primary", variant->starting_equipment_primary, bit_count_from_max_count(20));
		packet->write_integer("starting-equipment-secondary", variant->starting_equipment_secondary, bit_count_from_max_count(20));

		switch (variant->game_engine_index)
		{
		case _game_engine_type_assault:
			packet->write_integer("bomb-arming-time", variant->game_engine_variant.ctf.bomb_arming_time, 16);
			packet->write_integer("bomb-fuse-time", variant->game_engine_variant.ctf.bomb_fuse_time, 16);
		case _game_engine_type_ctf:
			packet->write_integer("flags", variant->game_engine_variant.ctf.flags, 8);
			packet->write_integer("flag-reset-time", variant->game_engine_variant.ctf.flag_reset_time, 16);
			packet->write_integer("speed-with-flag", variant->game_engine_variant.ctf.speed_with_flag, bit_count_from_max_count(2));
			packet->write_integer("flag-hit-damage", variant->game_engine_variant.ctf.flag_hit_damage, bit_count_from_max_count(1));
			packet->write_integer("waypoint-to-home-flag-type", variant->game_engine_variant.ctf.waypoint_to_own_flag, bit_count_from_max_count(3));
			packet->write_integer("game-type", variant->game_engine_variant.ctf.game_type, bit_count_from_max_count(2));
			break;
		case _game_engine_type_slayer:
			packet->write_integer("flags", variant->game_engine_variant.slayer.flags, 3);
			break;
		case _game_engine_type_oddball:
			packet->write_integer("flags", variant->game_engine_variant.oddball.flags, 3);
			packet->write_integer("ball-count", variant->game_engine_variant.oddball.ball_count, bit_count_from_max_count(3));
			packet->write_integer("ball-hit-damage", variant->game_engine_variant.oddball.ball_hit_damage, bit_count_from_max_count(1));
			packet->write_integer("speed-with-ball", variant->game_engine_variant.oddball.speed_with_ball, bit_count_from_max_count(2));
			packet->write_integer("waypoint-to-ball", variant->game_engine_variant.oddball.waypoint_to_ball, bit_count_from_max_count(3));
			break;
		case _game_engine_type_king:
			packet->write_integer("flags", variant->game_engine_variant.king.flags, 5);
			packet->write_integer("hill-move-time", variant->game_engine_variant.king.hill_move_time, 16);
			break;
		case _game_engine_type_juggernaut:
			packet->write_integer("flags", variant->game_engine_variant.juggernaut.flags, 7);
			packet->write_integer("juggernaut-movement-speed", variant->game_engine_variant.juggernaut.juggernaut_movement_speed, bit_count_from_max_count(2));
			break;
		case _game_engine_type_territories:
			packet->write_integer("territory-count", variant->game_engine_variant.territories.territory_count, bit_count_from_max_count(8));
			packet->write_integer("territory-contest-time", variant->game_engine_variant.territories.territory_contest_time, 16);
			packet->write_integer("territory-capture-time", variant->game_engine_variant.territories.territory_capture_time, 16);
			break;
		default:
			match_unreachable(THIS_FILE, 708);
			break;
		}
	}
}

bool game_variant_decode(c_bitstream *packet, s_game_variant *variant)
{
	bool success = true;

	match_assert(THIS_FILE, 731, packet);
	match_assert(THIS_FILE, 732, variant);

	variant->game_engine_index = (long)packet->read_integer("variant-game-engine-index", 4);

	if (variant->game_engine_index != _game_engine_type_none)
	{
		variant->flags = (word)packet->read_integer("variant-flags", 1);
		packet->read_string_wchar("variant-desc", variant->name, NUMBEROF(variant->name));
		variant->description_index = (char)(packet->read_integer("description-index", 7) - 1);
		variant->game_engine_flags.set_unsafe(packet->read_integer("flags", k_game_engine_flag_count));
		variant->round_setting = (long)packet->read_integer("round-setting", bit_count_from_max_count(6));
		variant->score_to_win_round = (long)packet->read_integer("score-to-win-round", 16);
		variant->round_time_limit = (long)packet->read_integer("round-time-limit", 16);
		variant->join_in_progress = (long)packet->read_integer("join-in-progress", bit_count_from_max_count(3));
		variant->maximum_players = (long)packet->read_integer("max-players", bit_count_from_max_count(16));
		variant->maximum_living_players = (long)packet->read_integer("max-living-players", bit_count_from_max_count(16));
		variant->lives_per_round = (long)packet->read_integer("lives-per-round", 16);
		variant->respawn_time = (long)packet->read_integer("respawn-time", 16);
		variant->suicide_penalty = (long)packet->read_integer("suicide-penalty", 16);
		variant->shield_setting = (long)packet->read_integer("shield-setting", bit_count_from_max_count(2));
		variant->team_score_setting = (long)packet->read_integer("team-score-setting", bit_count_from_max_count(2));
		variant->team_respawn_setting = (long)packet->read_integer("team-respawn-setting", bit_count_from_max_count(2));
		variant->betrayal_penalty = (long)packet->read_integer("betrayal-penalty", 16);
		variant->maximum_allowable_teams = (long)packet->read_integer("maximum-allowable-teams", bit_count_from_max_count(8));
		variant->vehicle_respawn_setting = (char)packet->read_integer("vehicle-respawn-setting", bit_count_from_max_count(3));
		variant->primary_light_land_vehicle = (char)packet->read_integer("primary-light-land-vehicle", bit_count_from_max_count(7));
		variant->secondary_light_land_vehicle = (char)packet->read_integer("secondary-light-land-vehicle", bit_count_from_max_count(7));
		variant->primary_heavy_land_vehicle = (char)packet->read_integer("primary-heavy-land-vehicle", bit_count_from_max_count(4));
		variant->primary_flying_vehicle = (char)packet->read_integer("primary-flying-vehicle", bit_count_from_max_count(4));
		variant->secondary_heavy_land_vehicle = (char)packet->read_integer("secondary-heavy-land-vehicle", bit_count_from_max_count(4));
		variant->primary_turret_vehicle = (char)packet->read_integer("primary-turret-vehicle", bit_count_from_max_count(6));
		variant->secondary_turret_vehicle = (char)packet->read_integer("secondary-turret-vehicle", bit_count_from_max_count(6));
		variant->weapon_set = (char)packet->read_integer("weapon-set", bit_count_from_max_count(19));
		variant->weapon_respawn_setting = (char)packet->read_integer("weapon-respawn-setting", bit_count_from_max_count(3));
		variant->starting_equipment_primary = (char)packet->read_integer("starting-equipment-primary", bit_count_from_max_count(20));
		variant->starting_equipment_secondary = (char)packet->read_integer("starting-equipment-secondary", bit_count_from_max_count(20));

		switch (variant->game_engine_index)
		{
		case _game_engine_type_assault:
			variant->game_engine_variant.ctf.bomb_arming_time = (short)packet->read_integer("bomb-arming-time", 16);
			variant->game_engine_variant.ctf.bomb_fuse_time = (short)packet->read_integer("bomb-fuse-time", 16);
		case _game_engine_type_ctf:
			variant->game_engine_variant.ctf.flags = (long)packet->read_integer("flags", 8);
			variant->game_engine_variant.ctf.flag_reset_time = (long)packet->read_integer("flag-reset-time", 16);
			variant->game_engine_variant.ctf.speed_with_flag = (long)packet->read_integer("speed-with-flag", bit_count_from_max_count(2));
			variant->game_engine_variant.ctf.flag_hit_damage = (long)packet->read_integer("flag-hit-damage", bit_count_from_max_count(1));
			variant->game_engine_variant.ctf.waypoint_to_own_flag = (long)packet->read_integer("waypoint-to-home-flag-type", bit_count_from_max_count(3));
			variant->game_engine_variant.ctf.game_type = (long)packet->read_integer("game-type", bit_count_from_max_count(2));
			break;
		case _game_engine_type_slayer:
			variant->game_engine_variant.slayer.flags = (long)packet->read_integer("flags", 3);
			break;
		case _game_engine_type_oddball:
			variant->game_engine_variant.oddball.flags = (long)packet->read_integer("flags", 3);
			variant->game_engine_variant.oddball.ball_count = (short)packet->read_integer("ball-count", bit_count_from_max_count(3));
			variant->game_engine_variant.oddball.ball_hit_damage = (short)packet->read_integer("ball-hit-damage", bit_count_from_max_count(1));
			variant->game_engine_variant.oddball.speed_with_ball = (short)packet->read_integer("speed-with-ball", bit_count_from_max_count(2));
			variant->game_engine_variant.oddball.waypoint_to_ball = (short)packet->read_integer("waypoint-to-ball", bit_count_from_max_count(3));
			break;
		case _game_engine_type_king:
			variant->game_engine_variant.king.flags = (long)packet->read_integer("flags", 5);
			variant->game_engine_variant.king.hill_move_time = (short)packet->read_integer("hill-move-time", 16);
			break;
		case _game_engine_type_juggernaut:
			variant->game_engine_variant.juggernaut.flags = (long)packet->read_integer("flags", 7);
			variant->game_engine_variant.juggernaut.juggernaut_movement_speed = (short)packet->read_integer("juggernaut-movement-speed", bit_count_from_max_count(2));
			break;
		case _game_engine_type_territories:
			variant->game_engine_variant.territories.territory_count = (short)packet->read_integer("territory-count", bit_count_from_max_count(8));
			variant->game_engine_variant.territories.territory_contest_time = (short)packet->read_integer("territory-contest-time", 16);
			variant->game_engine_variant.territories.territory_capture_time = (short)packet->read_integer("territory-capture-time", 16);
			break;
		default:
			success = false;
			break;
		}

		if (success)
		{
			success = game_engine_variant_is_valid(variant);
		}
	}
	else
	{
		csmemset(variant, 0, sizeof(*variant));
		match_assert(THIS_FILE, 840, variant->game_engine_index==_game_engine_type_none);
	}

	return success;
}

bool matchmaking_status_verify(s_network_matchmaking_status_data const *status_data)
{
	bool valid = true;

	valid = valid && status_data != NULL;
	valid = valid && status_data->platform >= 0 && status_data->platform < k_transport_platform_count;
	valid = valid && status_data->executable_type >= 0 && status_data->executable_type < k_network_executable_type_count;
	valid = valid && (status_data->executable_version == NONE || (status_data->executable_version > 0 && status_data->executable_version <= 65534));
	valid = valid && (status_data->compatible_version == NONE || (status_data->compatible_version > 0 && status_data->compatible_version <= 65534));
	valid = valid && status_data->player_space_in_use >= 0 && status_data->player_space_in_use <= k_network_maximum_players_per_session;
	valid = valid && status_data->player_space_reserved >= 0 && status_data->player_space_reserved <= k_network_maximum_players_per_session;
	valid = valid && status_data->player_space_available >= 0 && status_data->player_space_available <= k_network_maximum_players_per_session;
	valid = valid && status_data->player_space_needed >= 0 && status_data->player_space_needed <= k_network_maximum_players_per_session;
	valid = valid && status_data->squad_can_join_mask >= 0 && status_data->squad_can_join_mask < FLAG(k_hopper_maximum_squad_size);
	valid = valid && status_data->squad_needed_mask >= 0 && status_data->squad_needed_mask < FLAG(k_hopper_maximum_squad_size);
	valid = valid && status_data->hopper >= 0 && status_data->hopper < k_network_game_hopper_count;
	valid = valid && status_data->region >= 0 && status_data->region < k_network_connectivity_model_region_count;
	valid = valid && status_data->connection >= 0 && status_data->connection < k_network_connectivity_model_connection_count;

	return valid;
}

void matchmaking_status_encode(c_bitstream *packet, s_network_matchmaking_status_data const *status_data)
{
	match_assert(THIS_FILE, 880, packet);
	match_assert(THIS_FILE, 881, status_data);
	match_assert(THIS_FILE, 882, matchmaking_status_verify(status_data));

	packet->write_integer("protocol", status_data->protocol, 8);
	packet->write_integer("platform", status_data->platform, 2);
	packet->write_integer("executable-type", status_data->executable_type, 3);
	packet->write_integer("executable-version", status_data->executable_version + 1, 16);
	packet->write_integer("compatible-version", status_data->compatible_version + 1, 16);
	packet->write_integer("language", status_data->language, 4);
	packet->write_raw_data("session-id", &status_data->session_id, SIZEOF_BITS(status_data->session_id));
	packet->write_raw_data("session-key", &status_data->session_key, SIZEOF_BITS(status_data->session_key));
	packet->write_secure_address("host-address", &status_data->host_address);
	packet->write_raw_data("best-host-estimated-downstream-bandwidth", &status_data->best_host_estimated_downstream_bandwidth, SIZEOF_BITS(status_data->best_host_estimated_downstream_bandwidth));
	packet->write_raw_data("best-host-estimated-upstream-bandwidth", &status_data->best_host_estimated_upstream_bandwidth, SIZEOF_BITS(status_data->best_host_estimated_upstream_bandwidth));
	packet->write_integer("player-space-in-use", status_data->player_space_in_use, 5);
	packet->write_integer("player-space-reserved", status_data->player_space_reserved, 5);
	packet->write_integer("player-space-available", status_data->player_space_available, 5);
	packet->write_integer("player-space-needed", status_data->player_space_needed, 5);
	packet->write_integer("squad-can-join-mask", status_data->squad_can_join_mask, 16);
	packet->write_integer("squad-needed-mask", status_data->squad_needed_mask, 16);
	packet->write_integer("hopper", status_data->hopper, 4);
	packet->write_raw_data("creation-time", &status_data->creation_time, SIZEOF_BITS(status_data->creation_time));
	packet->write_integer("average-skill-level", status_data->average_skill_level, 7);
	packet->write_integer("maximum-skill-level", status_data->maximum_skill_level, 7);
	packet->write_integer("minimum-skill-level", status_data->minimum_skill_level, 7);
	packet->write_integer("adjusted-minimum-skill-level", status_data->adjusted_minimum_skill_level, 7);

	match_assert(THIS_FILE, 924, status_data->clan_count>=0&&status_data->clan_count<=k_network_maximum_clans_per_session);
	packet->write_integer("clan-count", status_data->clan_count, 4);
	for (long clan_index = 0; clan_index < status_data->clan_count; clan_index++)
	{
		match_assert(THIS_FILE, 928, clan_identifier_is_valid(&status_data->clan_identifiers[clan_index]));
		packet->write_raw_data("clan-identifier", &status_data->clan_identifiers[clan_index], SIZEOF_BITS(status_data->clan_identifiers[clan_index]));
	}

	packet->write_integer("region", status_data->region, 2);
	packet->write_integer("connection", status_data->connection, 2);
}

bool matchmaking_status_decode(c_bitstream *packet, s_network_matchmaking_status_data *status_data)
{
	bool success = true;

	match_assert(THIS_FILE, 946, packet);
	match_assert(THIS_FILE, 947, status_data);

	status_data->protocol = (short)packet->read_integer("protocol", 8);
	status_data->platform = (short)packet->read_integer("platform", 2);
	status_data->executable_type = (long)packet->read_integer("executable-type", 3);
	status_data->executable_version = (long)packet->read_integer("executable-version", 16) - 1;
	status_data->compatible_version = (long)packet->read_integer("compatible-version", 16) - 1;
	status_data->language = (e_language)packet->read_integer("language", 4);
	packet->read_raw_data("session-id", &status_data->session_id, SIZEOF_BITS(status_data->session_id));
	packet->read_raw_data("session-key", &status_data->session_key, SIZEOF_BITS(status_data->session_key));
	packet->read_secure_address("host-address", &status_data->host_address);
	packet->read_raw_data("best-host-estimated-downstream-bandwidth", &status_data->best_host_estimated_downstream_bandwidth, SIZEOF_BITS(status_data->best_host_estimated_downstream_bandwidth));
	packet->read_raw_data("best-host-estimated-upstream-bandwidth", &status_data->best_host_estimated_upstream_bandwidth, SIZEOF_BITS(status_data->best_host_estimated_upstream_bandwidth));
	status_data->player_space_in_use = (long)packet->read_integer("player-space-in-use", 5);
	status_data->player_space_reserved = (long)packet->read_integer("player-space-reserved", 5);
	status_data->player_space_available = (long)packet->read_integer("player-space-available", 5);
	status_data->player_space_needed = (long)packet->read_integer("player-space-needed", 5);
	status_data->squad_can_join_mask = packet->read_integer("squad-can-join-mask", 16);
	status_data->squad_needed_mask = packet->read_integer("squad-needed-mask", 16);
	status_data->hopper = (e_network_game_hopper)packet->read_integer("hopper", 4);
	packet->read_raw_data("creation-time", &status_data->creation_time, SIZEOF_BITS(status_data->creation_time));
	status_data->average_skill_level = (long)packet->read_integer("average-skill-level", 7);
	status_data->maximum_skill_level = (long)packet->read_integer("maximum-skill-level", 7);
	status_data->minimum_skill_level = (long)packet->read_integer("minimum-skill-level", 7);
	status_data->adjusted_minimum_skill_level = (long)packet->read_integer("adjusted-minimum-skill-level", 7);
	status_data->clan_count = (long)packet->read_integer("clan-count", 4);

	for (long clan_index = 0; clan_index < k_network_maximum_clans_per_session; clan_index++)
	{
		if (clan_index < status_data->clan_count)
		{
			packet->read_raw_data("clan-identifier", &status_data->clan_identifiers[clan_index], SIZEOF_BITS(status_data->clan_identifiers[clan_index]));
		}
		else
		{
			clan_identifier_invalidate(&status_data->clan_identifiers[clan_index]);
		}
	}

	status_data->region = (e_network_connectivity_model_region)packet->read_integer("region", 2);
	status_data->connection = (e_network_connectivity_model_connection)packet->read_integer("connection", 2);

	success = success && !packet->error_occurred();
	success = success && matchmaking_status_verify(status_data);

	return success;
}

bool matchmaking_status_decode_from_block(long block_size, void const *block_data, s_network_matchmaking_status_data *status_data)
{
	bool success = false;

	match_assert(THIS_FILE, 1020, status_data!=NULL);

	if (block_size > 0 && block_data != NULL)
	{
		c_bitstream stream((byte *)block_data, block_size);
		stream.begin_reading();
		success = matchmaking_status_decode(&stream, status_data);
		success = success && !stream.overflowed();
		success = success && !stream.error_occurred();
	}

	return success;
}

void matchmaking_calculate_best_possible_host(long current_host_peer_index, s_network_session_membership const *session_membership, long *out_peer_index, long *out_downstream_bandwidth_bps, long *out_upstream_bandwidth_bps, long *out_maximum_player_count)
{
	long best_peer_index = NONE;
	long best_estimated_upstream_bandwidth_bps = 0;
	long best_estimated_downstream_bandwidth_bps = 0;

	if (current_host_peer_index != NONE)
	{
		match_assert(THIS_FILE, 1053, current_host_peer_index>=0 && current_host_peer_index<session_membership->peer_count);
		best_peer_index = current_host_peer_index;
		best_estimated_downstream_bandwidth_bps = session_membership->peers[current_host_peer_index].properties.estimated_downstream_bandwidth_bps;
		best_estimated_upstream_bandwidth_bps = session_membership->peers[current_host_peer_index].properties.get_estimated_upstream_bandwidth_bps();
	}

	for (long peer_index = 0; peer_index < session_membership->peer_count; peer_index++)
	{
		s_network_session_peer const *peer = &session_membership->peers[peer_index];
		bool check_nat = g_network_configuration.life_cycle.matchmaking.perform_nat_check;
		if (network_globals.matchmaking_nat_check_enabled)
		{
			check_nat = true;
		}
		if ((!check_nat || peer->properties.nat_type != _online_nat_type_strict)
			&& peer->properties.estimated_downstream_bandwidth_bps >= g_network_configuration.bandwidth.minimum_host_downstream_bandwidth_bps
			&& peer->properties.get_estimated_upstream_bandwidth_bps() >= g_network_configuration.bandwidth.minimum_host_upstream_bandwidth_bps
			&& peer->properties.connectivity.connectivity_mask == (unsigned long)((1 << session_membership->peer_count) - 1)
			&& peer->properties.get_estimated_upstream_bandwidth_bps() >= best_estimated_upstream_bandwidth_bps + g_network_configuration.bandwidth.minimum_host_delegation_advantage_bps)
		{
			best_peer_index = peer_index;
			best_estimated_downstream_bandwidth_bps = peer->properties.estimated_downstream_bandwidth_bps;
			best_estimated_upstream_bandwidth_bps = peer->properties.get_estimated_upstream_bandwidth_bps();
		}
	}

	long maximum_player_count = 0;
	for (long test_player_count = k_network_maximum_players_per_session; test_player_count > 0; test_player_count--)
	{
		if (best_estimated_upstream_bandwidth_bps >= g_network_configuration.bandwidth.upstream_bandwidth_requirement_bps[test_player_count])
		{
			maximum_player_count = test_player_count;
			break;
		}
	}
	maximum_player_count = MAX(maximum_player_count, g_network_configuration.bandwidth.minimum_player_restricted_count);

	if (out_peer_index != NULL)
	{
		*out_peer_index = best_peer_index;
	}
	if (out_downstream_bandwidth_bps != NULL)
	{
		*out_downstream_bandwidth_bps = best_estimated_downstream_bandwidth_bps;
	}
	if (out_upstream_bandwidth_bps != NULL)
	{
		*out_upstream_bandwidth_bps = best_estimated_upstream_bandwidth_bps;
	}
	if (out_maximum_player_count != NULL)
	{
		*out_maximum_player_count = maximum_player_count;
	}
}

bool matchmaking_calculate_group_session_squad_composition(c_network_session const *session, s_network_squad_composition *composition)
{
	e_network_game_hopper hopper = session->get_hopper();
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
	c_network_matchmaking_composition const *matchmaking_composition = session->get_matchmaking_composition();
	long maximum_player_count = session->get_maximum_player_count();
	bool group_valid;
	long player_count;
	player_count = 0;
	group_valid = true;

	csmemset(composition, 0, sizeof(*composition));

#ifdef OPENH2_NATIVE
	/* port: check the session composition against the group and local squad tables. */
	if (matchmaking_composition && (!matchmaking_composition->valid() ||
		matchmaking_composition->m_squad_count > k_network_maximum_players_per_session ||
		matchmaking_composition->m_squad_count > k_network_maximum_squads_per_group_session ||
		matchmaking_composition->m_player_count > k_network_maximum_players_per_session))
		return false;
#endif
	if (matchmaking_composition == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, group session matchmaking composition does not exist"));
		group_valid = false;
	}

	if (group_valid)
	{
		player_count = matchmaking_composition->m_player_count;
		if (player_count > maximum_player_count)
		{
			NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, number of players [%d] exceeds maximum number group allows [%d]", player_count, maximum_player_count));
			group_valid = false;
		}
	}

	if (group_valid && hopper_configuration == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, hopper configuration is unavailable"));
		group_valid = false;
	}

	if (group_valid)
	{
		if (maximum_player_count > hopper_configuration->get_maximum_player_count())
		{
			NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, maximum player count allowed by group [%d] exceeds maximum allowed by hopper [%d]", maximum_player_count, hopper_configuration->get_maximum_player_count()));
			group_valid = false;
		}
		else if (maximum_player_count < hopper_configuration->get_minimum_player_count())
		{
			NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, maximum player count allowed by group [%d] is below minimum allowed by hopper [%d]", maximum_player_count, hopper_configuration->get_minimum_player_count()));
			group_valid = false;
		}
	}

	if (group_valid && hopper_configuration->is_clan_based())
	{
		for (long squad_index = 0; squad_index < matchmaking_composition->m_squad_count; squad_index++)
		{
			if (!clan_identifier_is_valid(&matchmaking_composition->m_squad_clan_identifiers[squad_index]))
			{
				NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad composition is invalid, expected squad [%d] clan identifier to be valid for clan based match", squad_index));
				group_valid = false;
			}
		}
	}

	if (group_valid)
	{
		long player_space_available = maximum_player_count - player_count;
		bool has_big_squads = false;
		s_transport_secure_nonce squad_identifiers[k_network_maximum_players_per_session];
		long big_squad_min;
		long big_imbalance;
		long max_big_squad_size;
		long team_count;
		long space_needed_for_teams;
		long team_size;
		space_needed_for_teams = 0;

		match_assert(THIS_FILE, 1185, player_space_available>=0);
		match_assert(THIS_FILE, 1186, hopper_configuration!=NULL);
		match_assert(THIS_FILE, 1187, maximum_player_count<=hopper_configuration->get_maximum_player_count());
		match_assert(THIS_FILE, 1188, maximum_player_count>=hopper_configuration->get_minimum_player_count());

		composition->maximum_player_skill_level = NONE;
		composition->minimum_player_skill_level = NONE;
		composition->average_player_skill_level = NONE;

		composition->player_count = matchmaking_composition->m_player_count;
		composition->non_guest_player_count = 0;
		composition->maximum_player_skill_level = 0;
		composition->minimum_player_skill_level = k_maximum_player_skill_level;
		composition->average_player_skill_level = 0;

		for (long player_index = 0; player_index < composition->player_count; player_index++)
		{
			long player_skill_level = matchmaking_composition->m_player_skill_levels[player_index];

			composition->player_identifiers[player_index] = matchmaking_composition->m_player_identifiers[player_index];
			composition->player_squad_indices[player_index] = matchmaking_composition->m_player_squad_indices[player_index];
			composition->player_skill_levels[player_index] = player_skill_level;
			composition->player_experiences[player_index] = matchmaking_composition->m_player_experiences[player_index];
			composition->player_adjusted_skill_levels[player_index] = matchmaking_composition->get_player_adjusted_skill_level(player_index, hopper);

			if (!player_identifier_is_guest(&composition->player_identifiers[player_index]))
			{
				match_assert(THIS_FILE, 1213, player_skill_level!=NONE);

				composition->maximum_player_skill_level = MAX(composition->maximum_player_skill_level, player_skill_level);
				composition->minimum_player_skill_level = MIN(composition->minimum_player_skill_level, player_skill_level);
				composition->average_player_skill_level += player_skill_level;
				composition->non_guest_player_count++;
			}
		}

		if (composition->non_guest_player_count == 0)
		{
			composition->maximum_player_skill_level = NONE;
			composition->minimum_player_skill_level = NONE;
			composition->average_player_skill_level = NONE;
		}
		else
		{
			composition->average_player_skill_level /= composition->non_guest_player_count;
		}

		composition->squad_count = matchmaking_composition->m_squad_count;
		for (long squad_index = 0; squad_index < composition->squad_count; squad_index++)
		{
			squad_identifiers[squad_index] = matchmaking_composition->m_squad_nonces[squad_index];
			composition->squad_player_counts[squad_index] = 0;
			composition->squad_non_guest_player_counts[squad_index] = 0;
			composition->squad_average_skill_levels[squad_index] = 0;
			composition->squad_clan_identifiers[squad_index] = matchmaking_composition->m_squad_clan_identifiers[squad_index];

			for (long player_index = 0; player_index < composition->player_count; player_index++)
			{
				if (composition->player_squad_indices[player_index] == squad_index)
				{
					long player_skill_level = composition->player_skill_levels[player_index];
					if (!player_identifier_is_guest(&composition->player_identifiers[player_index]))
					{
						match_assert(THIS_FILE, 1250, player_skill_level!=NONE);
						composition->squad_average_skill_levels[squad_index] += player_skill_level;
						composition->squad_non_guest_player_counts[squad_index]++;
					}
					composition->squad_player_counts[squad_index]++;
				}
			}

			/* an original bug: this tests the array, not the entry of the squad, so a squad of only guests divides by zero */
			if (composition->squad_non_guest_player_counts == 0)
			{
				composition->squad_average_skill_levels[squad_index] = NONE;
			}
			else
			{
				composition->squad_average_skill_levels[squad_index] /= composition->squad_non_guest_player_counts[squad_index];
			}
		}

		long squad_size_bin[k_hopper_maximum_squad_size];
		csmemset(squad_size_bin, 0, sizeof(squad_size_bin));

		for (long squad_index = 0; squad_index < composition->squad_count; squad_index++)
		{
			long squad_size = composition->squad_player_counts[squad_index];
			match_assert(THIS_FILE, 1275, squad_size>0&&squad_size<=k_hopper_maximum_squad_size);
			squad_size_bin[squad_size - 1]++;
		}

		long big_squad_count = 0;
		max_big_squad_size = NONE;
		big_squad_min = NONE;
		big_imbalance = 0;
		long big_squad_size_bins[k_hopper_maximum_squad_size];
		csmemset(big_squad_size_bins, 0, sizeof(big_squad_size_bins));

		if (hopper_configuration->is_big_squad_restrictions_enabled())
		{
			for (long squad_index = 0; squad_index < composition->squad_count; squad_index++)
			{
				long squad_size = composition->squad_player_counts[squad_index];
				if (squad_size >= hopper_configuration->get_minimum_big_squad_size()
					&& squad_size <= hopper_configuration->get_maximum_big_squad_size())
				{
					match_assert(THIS_FILE, 1295, squad_size>0&&squad_size<=k_hopper_maximum_squad_size);
					big_squad_size_bins[squad_size - 1]++;
					big_squad_count++;

					if (big_squad_min == NONE)
					{
						big_squad_min = squad_size;
					}
					max_big_squad_size = squad_size;
					big_imbalance = max_big_squad_size - big_squad_min;
				}
			}

			if (big_imbalance > hopper_configuration->get_maximum_big_squad_imbalance())
			{
				NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, big squad imbalance %d>%d", big_imbalance, hopper_configuration->get_maximum_big_squad_imbalance()));
				group_valid = false;
			}

			if (big_squad_count > hopper_configuration->get_team_count())
			{
				NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, big squad count %d>%d", big_squad_count, hopper_configuration->get_team_count()));
				group_valid = false;
			}
		}

		composition->squad_needed_mask = 0;
		composition->squad_can_join_mask = 0;

		if (hopper_configuration->is_big_squad_restrictions_enabled()
			&& big_squad_count > 0
			&& big_squad_count < hopper_configuration->get_team_count())
		{
			has_big_squads = true;
			for (long squad_size = hopper_configuration->get_minimum_big_squad_size(); squad_size <= hopper_configuration->get_maximum_big_squad_size(); squad_size++)
			{
				if (max_big_squad_size - squad_size <= hopper_configuration->get_maximum_big_squad_imbalance()
					&& squad_size - big_squad_min <= hopper_configuration->get_maximum_big_squad_imbalance())
				{
					composition->squad_needed_mask |= (1 << (squad_size - 1));
				}
			}
			composition->squad_can_join_mask = composition->squad_needed_mask;
		}

		team_count = NONE;
		team_size = NONE;
		if (hopper_configuration->is_team_based())
		{
			team_count = hopper_configuration->get_team_count();
#ifdef OPENH2_NATIVE
			/* port: require a team count before dividing the group into teams. */
			if (team_count <= 0)
				return false;
#endif
			match_assert(THIS_FILE, 1354, team_count>0);
			team_size = maximum_player_count / team_count;
		}

		if (hopper_configuration->is_team_based())
		{
			bool ranked = hopper_configuration->is_ranked();
			bool can_pick = network_team_picker::can_pick_teams(
				team_count,
				team_size,
				hopper_configuration->is_big_squad_restrictions_enabled(),
				hopper_configuration->get_minimum_big_squad_size(),
				hopper_configuration->get_maximum_big_squad_size(),
				ranked,
				composition->player_count,
				composition->player_squad_indices,
				&composition->team_imbalance);
			if (!can_pick)
			{
				NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, can not pick teams given current squad composition"));
				group_valid = false;
			}
		}
		else
		{
			composition->team_imbalance = 0;
		}

		if (!has_big_squads)
		{
			space_needed_for_teams = composition->team_imbalance <= hopper_configuration->get_maximum_team_imbalance()
				? 0
				: composition->team_imbalance - hopper_configuration->get_maximum_team_imbalance();
			if (space_needed_for_teams <= player_space_available)
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("session:group: group session squad compositin is invalid, space available = %d but space needed to even out teams = %d", player_space_available, space_needed_for_teams));
				group_valid = false;
			}
		}

		if (group_valid && !has_big_squads && !hopper_configuration->is_clan_based())
		{
			if (hopper_configuration->is_ranked())
			{
				if (hopper_configuration->is_team_based())
				{
					long minimum_squad_size = hopper_configuration->get_minimum_squad_size();
					long maximum_squad_size = hopper_configuration->get_maximum_squad_size();
					if (hopper_configuration->is_big_squad_restrictions_enabled())
					{
						maximum_squad_size = hopper_configuration->get_minimum_big_squad_size() - 1;
						match_assert(THIS_FILE, 1420, maximum_squad_size>=minimum_squad_size);
					}

					for (long squad_size = minimum_squad_size; squad_size <= maximum_squad_size; squad_size++)
					{
						if (squad_size <= player_space_available)
						{
							bool allow_imbalance = true;
							bool can_add = network_team_picker::can_add_squad(
								squad_size,
								team_count,
								team_size,
								hopper_configuration->is_big_squad_restrictions_enabled(),
								hopper_configuration->get_minimum_big_squad_size(),
								hopper_configuration->get_maximum_big_squad_size(),
								allow_imbalance,
								hopper_configuration->get_maximum_team_imbalance(),
								composition->player_count,
								composition->player_squad_indices);
							if (can_add)
							{
								composition->squad_can_join_mask |= (1 << (squad_size - 1));
							}
						}
					}
				}
				else if (player_space_available > 0)
				{
					composition->squad_can_join_mask = 1;
				}
			}
			else
			{
				composition->squad_can_join_mask = (1 << player_space_available) - 1;
			}
		}

		if (!group_valid)
		{
			for (long player_index = 0; player_index < composition->player_count; player_index++)
			{
				NETWORK_EVENT(_network_event_level_message, ("session:group: player %d squad %d identifier %s", player_index, composition->player_squad_indices[player_index], player_identifier_get_string(&composition->player_identifiers[player_index])));
			}
		}
	}

	return group_valid;
}

bool matchmaking_is_squad_clan_based(s_network_session_membership const *session_membership, s_clan_identifier *out_clan_identifier, bool *out_has_non_clan_player, bool *out_has_multiple_clans)
{
	bool has_clan_player;
	bool has_multiple_clans;
	bool has_non_clan_members;
	s_clan_identifier clan_identifier;

	has_clan_player = false;
	has_non_clan_members = false;
	has_multiple_clans = false;

	match_assert(THIS_FILE, 1493, session_membership!=NULL);

	for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(session_membership->player_valid_flags, player_index))
		{
			if (clan_identifier_is_valid(&session_membership->players[player_index].current_player_data.clan))
			{
				if (has_clan_player)
				{
					if (csmemcmp(&clan_identifier, &session_membership->players[player_index].current_player_data.clan, sizeof(clan_identifier)) != 0)
					{
						has_multiple_clans = true;
					}
				}
				else
				{
					csmemcpy(&clan_identifier, &session_membership->players[player_index].current_player_data.clan, sizeof(clan_identifier));
					has_clan_player = true;
				}
			}
			else
			{
				has_non_clan_members = true;
			}
		}
	}

	bool valid_clan_found = has_clan_player && !has_non_clan_members && !has_multiple_clans;

	if (out_has_non_clan_player != NULL)
	{
		*out_has_non_clan_player = has_non_clan_members;
	}
	if (out_has_multiple_clans != NULL)
	{
		*out_has_multiple_clans = has_multiple_clans;
	}
	if (valid_clan_found && out_clan_identifier != NULL)
	{
		csmemcpy(out_clan_identifier, &clan_identifier, sizeof(clan_identifier));
	}

	return valid_clan_found;
}

void player_appearance_encode(c_bitstream *packet, s_player_appearance const *appearance)
{
	packet->write_integer("primary-color", appearance->change_color_index[_object_change_color_primary] + 1, 5);
	packet->write_integer("secondary-color", appearance->change_color_index[_object_change_color_secondary] + 1, 5);
	packet->write_integer("tertiary-color", appearance->change_color_index[_object_change_color_tertiary] + 1, 5);
	packet->write_integer("quaternary-color", appearance->change_color_index[_object_change_color_quaternary] + 1, 5);
	packet->write_integer("player character type", appearance->player_character_type + 1, 3);
	packet->write_integer("foreground-emblem", appearance->emblem_info.foreground_emblem_index, 6);
	packet->write_integer("background-emblem", appearance->emblem_info.background_emblem_index, 6);
	packet->write_integer("emblem-flags", appearance->emblem_info.flags.get_unsafe(), k_emblem_info_flags_count);
}

bool player_appearance_decode(c_bitstream *packet, s_player_appearance *appearance)
{
	csmemset(appearance, 0, sizeof(*appearance));

	appearance->change_color_index[_object_change_color_primary].set_raw_value((char)(packet->read_integer("primary-color", 5) - 1));
	appearance->change_color_index[_object_change_color_secondary].set_raw_value((char)(packet->read_integer("secondary-color", 5) - 1));
	appearance->change_color_index[_object_change_color_tertiary].set_raw_value((char)(packet->read_integer("tertiary-color", 5) - 1));
	appearance->change_color_index[_object_change_color_quaternary].set_raw_value((char)(packet->read_integer("quaternary-color", 5) - 1));
	appearance->player_character_type.set_raw_value((char)(packet->read_integer("player character type", 3) - 1));
	appearance->emblem_info.foreground_emblem_index = (byte)packet->read_integer("foreground-emblem", 6);
	appearance->emblem_info.background_emblem_index = (byte)packet->read_integer("background-emblem", 6);
	appearance->emblem_info.flags.set_unsafe((byte)packet->read_integer("emblem-flags", k_emblem_info_flags_count));

	bool valid = player_appearance_valid(appearance);
	return valid;
}

long player_appearance_required_bits(void)
{
	long bits = 39;
	return bits;
}
