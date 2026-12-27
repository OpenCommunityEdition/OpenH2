#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_game_definitions.cpp"

/* ---------- prototypes */

long bit_count_from_max_count(long max_count);

/* ---------- public code */

long bit_count_from_max_count(long max_count)
{
	long bit_count = 0;

	while ((1 << bit_count) - 1 < max_count)
	{
		bit_count++;
	}

	return bit_count;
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
	valid = valid && status_data->region >= 0 && status_data->region < k_network_connectivity_model_region_count;
	valid = valid && status_data->connection >= 0 && status_data->connection < k_network_connectivity_model_connection_count;

	return valid;
}

void matchmaking_status_encode(c_bitstream *packet, s_network_matchmaking_status_data const *status_data)
{
	match_assert(THIS_FILE, 1014, packet);
	match_assert(THIS_FILE, 1015, status_data);
	match_assert(THIS_FILE, 1016, matchmaking_status_verify(status_data));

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
	packet->write_raw_data("creation-time", &status_data->creation_time, SIZEOF_BITS(status_data->creation_time));
	packet->write_integer("average-skill-level", status_data->average_skill_level, 7);
	packet->write_integer("maximum-skill-level", status_data->maximum_skill_level, 7);
	packet->write_integer("minimum-skill-level", status_data->minimum_skill_level, 7);
	packet->write_integer("adjusted-minimum-skill-level", status_data->adjusted_minimum_skill_level, 7);

	match_assert(THIS_FILE, 1052, status_data->clan_count>=0&&status_data->clan_count<=k_network_maximum_clans_per_session);
	packet->write_integer("clan-count", status_data->clan_count, 4);
	for (long clan_index = 0; clan_index < status_data->clan_count; clan_index++)
	{
		match_assert(THIS_FILE, 1056, clan_identifier_is_valid(&status_data->clan_identifiers[clan_index]));
		packet->write_raw_data("clan-identifier", &status_data->clan_identifiers[clan_index], SIZEOF_BITS(status_data->clan_identifiers[clan_index]));
	}

	packet->write_integer("region", status_data->region, 2);
	packet->write_integer("connection", status_data->connection, 2);
}

bool matchmaking_status_decode(c_bitstream *packet, s_network_matchmaking_status_data *status_data)
{
	bool success = true;

	match_assert(THIS_FILE, 1074, packet);
	match_assert(THIS_FILE, 1075, status_data);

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

	match_assert(THIS_FILE, 1142, status_data!=NULL);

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

/* Without matchmaking nobody fills in the players any more, so little is left of this. */
