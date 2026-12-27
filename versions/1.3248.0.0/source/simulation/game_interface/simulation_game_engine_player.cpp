#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_player.cpp"

/* ---------- globals */

static real const k_speed_multiplier_minimum = 0.0f;
static real const k_speed_multiplier_maximum = 2.0f;

c_simulation_game_engine_player_entity_definition g_simulation_game_engine_player_entity_definition;

/* ---------- public code */

void c_simulation_game_engine_player_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 176, minimum_required_bits);

	*minimum_required_bits = 5;
}

void c_simulation_game_engine_player_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 204, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "player creation: relevance=%5.3f", relevance);
}

void c_simulation_game_engine_player_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 362, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "player update: relevance=%5.3f: period=%d", relevance, update_period);
}

void c_simulation_game_engine_player_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_game_engine_player_creation_data const *player_creation_data = (s_simulation_game_engine_player_creation_data const *)creation_data;

	match_assert(THIS_FILE, 400, creation_data_size==sizeof(struct s_simulation_game_engine_player_creation_data));
	match_assert(THIS_FILE, 401, creation_data);
	match_assert(THIS_FILE, 402, packet);

	packet->push_structure("player-create", NONE, 0);
	packet->write_integer("absolute-player-index", player_creation_data->absolute_player_index, 5);
	packet->pop_structure("player-create", NONE);
}

bool c_simulation_game_engine_player_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	s_simulation_game_engine_player_creation_data *player_creation_data = (s_simulation_game_engine_player_creation_data *)creation_data;

	match_assert(THIS_FILE, 424, creation_data_size==sizeof(struct s_simulation_game_engine_player_creation_data));
	match_assert(THIS_FILE, 425, creation_data);
	match_assert(THIS_FILE, 426, packet);

	packet->push_structure("player-create", NONE, 0);
	player_creation_data->absolute_player_index = (short)packet->read_integer("absolute-player-index", 5);
	packet->pop_structure("player-create", NONE);

	bool success = player_creation_data->absolute_player_index >= 0 && player_creation_data->absolute_player_index < k_maximum_multiplayer_players;

	return success;
}

bool c_simulation_game_engine_player_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	s_simulation_game_engine_player_creation_data const *player_creation_data = (s_simulation_game_engine_player_creation_data const *)creation_data;
	bool baseline_valid = true;

	match_assert(THIS_FILE, 524, baseline_state_data_size==state_data_size());
	match_assert(THIS_FILE, 525, baseline_state_data);
	match_assert(THIS_FILE, 526, player_creation_data->absolute_player_index>=0 && player_creation_data->absolute_player_index<k_maximum_multiplayer_players);

	game_engine_globals_build_player_baseline(player_creation_data->absolute_player_index, baseline_state_data_size, baseline_state_data);

	return baseline_valid;
}

bool c_simulation_game_engine_player_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	match_assert(THIS_FILE, 938, creation_data_a);
	match_assert(THIS_FILE, 939, creation_data_b);
	match_assert(THIS_FILE, 940, creation_data_size == sizeof(s_simulation_game_engine_player_creation_data));

	return true;
}

unsigned long c_simulation_game_engine_player_entity_definition::initial_update_mask()
{
	return 0;
}

bool c_simulation_game_engine_player_entity_definition::entity_replication_required_for_view_activation(
	s_simulation_entity const *entity)
{
	return true;
}

bool c_simulation_game_engine_player_entity_definition::entity_attached_to_object(
	s_simulation_entity const *entity)
{
	return false;
}

bool c_simulation_game_engine_player_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

#define BITSTREAM_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\bitstream.h"

static void write_player_index(c_bitstream *packet, char const *name, long value)
{
	const unsigned long k_maximum_count = 16;
	match_assert(BITSTREAM_H, 299, value==NONE || VALID_INDEX(value, k_maximum_count));
	bool none = value == NONE;
	packet->write_bool(name, none);
	if (!none)
		packet->write_integer(name, value, 4);
}

static long read_player_index(c_bitstream *packet, char const *name)
{
	const unsigned long k_maximum_count = 16;
	long value = packet->read_bool(name) ? NONE : packet->read_integer(name, 4);
	match_assert(BITSTREAM_H, 495, value==NONE || VALID_INDEX(value, k_maximum_count));
	return value;
}

void c_simulation_game_engine_player_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *out_minimum_required_bits)
{
	*out_minimum_required_bits = k_simulation_game_engine_player_update_flag_count;
}

void c_simulation_game_engine_player_entity_definition::rotate_entity_indices(
	s_simulation_entity const *entity)
{
}

bool c_simulation_game_engine_player_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_game_engine_player_state_data const *player_state_data = (s_simulation_game_engine_player_state_data const *)state_data;
	c_entity_update_encode_helper update;
	bool wrote_update = false;

	match_assert(THIS_FILE, 637, state_data);
	match_assert(THIS_FILE, 638, packet);

	packet->push_structure("game-engine-player-state", NONE, 0);
	if (update.make_room_for_update(packet, must_leave_space_bits, 0, k_simulation_game_engine_player_update_flag_count, update_mask))
	{
		if (update.write_component_header(_simulation_game_engine_player_update_respawn_timer_and_dead_location_bit, "respawn-timer-exists"))
		{
			packet->write_integer("respawn-timer", player_state_data->respawn_timer, 16);
			packet->write_raw_data("dead-location", &player_state_data->last_living_location, SIZEOF_BITS(player_state_data->last_living_location));
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_speed_multiplier_bit, "speed-multiplier-exists"))
		{
			packet->write_quantized_real("speed-multiplier", player_state_data->speed_multiplier, k_speed_multiplier_minimum, k_speed_multiplier_maximum, 16, false);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_waypoint_action_bit, "waypoint-action-exists"))
		{
			packet->write_integer("waypoint-action", player_state_data->waypoint_action, 3);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_blocking_teleporter_bit, "blocking-teleporter-exists"))
		{
			packet->write_bool("blocking-teleporter", player_state_data->blocking_teleporter);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_network_debug_bit, "netdebug-exists"))
		{
			packet->write_bool("is-host", player_state_data->netdebug_data.is_host);
			if (player_state_data->netdebug_data.is_host)
			{
				packet->write_integer("host-estimated-bps", player_state_data->netdebug_data.host_estimated_bps, 16);
				packet->write_integer("host-transmission-rate", player_state_data->netdebug_data.host_transmission_rate, 16);
				packet->write_integer("host-transmission-bps", player_state_data->netdebug_data.host_transmission_bps, 16);
			}
			packet->write_integer("client-rtt-msec", player_state_data->netdebug_data.client_rtt_msec, 16);
			packet->write_integer("client-packet-rate", player_state_data->netdebug_data.client_packet_rate, 16);
			packet->write_integer("client-bandwidth-bps", player_state_data->netdebug_data.client_bandwidth_bps, 16);
			packet->write_integer("client-packet-loss", player_state_data->netdebug_data.client_packet_loss, 7);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_lives_remaining_bit, "lives-remaining-exists"))
		{
			packet->write_integer("lives-remaining", player_state_data->lives_remaining + 1, 7);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_last_betrayer_bit, "last-betrayer-exists"))
		{
			packet->write_integer("last-betrayer", player_state_data->last_betrayer_absolute_index + 1, 5);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_respawn_timer_bit, "respawn-timer-exists"))
		{
			packet->write_integer("respawn-timer", player_state_data->respawn_timer_seconds, 10);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_vehicle_entrance_ban_bit, "vehicle-entrance-ban-exists"))
		{
			packet->write_bool("vehicle-entrance-ban", player_state_data->vehicle_entrance_ban);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_active_in_game_bit, "active-in-game-exists"))
		{
			packet->write_bool("active-in-game", player_state_data->active_in_game);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_sitting_out_bit, "sitting-out-exists"))
		{
			packet->write_bool("sitting-out", player_state_data->sitting_out);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_changed_team_bit, "changed-team-exists"))
		{
			write_player_index(packet, "changed-team", player_state_data->changed_team);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_player_update_consecutive_heads_bit, "consecutive-heads-exists"))
		{
			packet->write_integer("consecutive-heads", player_state_data->consecutive_heads, 6);
		}
		update.finish_component();

		update.finish_update(update_mask_written);
		wrote_update = true;
	}
	packet->pop_structure("game-engine-player-state", NONE);

	return wrote_update;
}

#pragma push_macro("memset")
#undef memset

bool c_simulation_game_engine_player_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_simulation_game_engine_player_state_data *player_state_data = (s_simulation_game_engine_player_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 769, update_mask);
	match_assert(THIS_FILE, 770, state_data_size==sizeof(struct s_simulation_game_engine_player_state_data));
	match_assert(THIS_FILE, 771, state_data);

	packet->push_structure("game-engine-player-state", NONE, 0);

	if (packet->read_bool("respawn-timer-exists"))
	{
		player_state_data->respawn_timer = packet->read_integer("respawn-timer", 16);
		packet->read_raw_data("dead-location", &player_state_data->last_living_location, SIZEOF_BITS(player_state_data->last_living_location));
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_respawn_timer_and_dead_location_bit, true);
	}

	if (packet->read_bool("speed-multiplier-exists"))
	{
		player_state_data->speed_multiplier = packet->read_quantized_real("speed-multiplier", k_speed_multiplier_minimum, k_speed_multiplier_maximum, 16, false);
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_speed_multiplier_bit, true);
	}

	if (packet->read_bool("waypoint-action-exists"))
	{
		player_state_data->waypoint_action = (char)packet->read_integer("waypoint-action", 3);
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_waypoint_action_bit, true);
	}

	if (packet->read_bool("blocking-teleporter-exists"))
	{
		player_state_data->blocking_teleporter = packet->read_bool("blocking-teleporter");
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_blocking_teleporter_bit, true);
	}

	if (packet->read_bool("netdebug-exists"))
	{
		memset(&player_state_data->netdebug_data, 0, sizeof(player_state_data->netdebug_data));
		player_state_data->netdebug_data.is_host = packet->read_bool("is-host");
		if (player_state_data->netdebug_data.is_host)
		{
			player_state_data->netdebug_data.host_estimated_bps = (word)packet->read_integer("host-estimated-bps", 16);
			player_state_data->netdebug_data.host_transmission_rate = (word)packet->read_integer("host-transmission-rate", 16);
			player_state_data->netdebug_data.host_transmission_bps = (word)packet->read_integer("host-transmission-bps", 16);
		}
		player_state_data->netdebug_data.client_rtt_msec = (word)packet->read_integer("client-rtt-msec", 16);
		player_state_data->netdebug_data.client_packet_rate = (word)packet->read_integer("client-packet-rate", 16);
		player_state_data->netdebug_data.client_bandwidth_bps = (word)packet->read_integer("client-bandwidth-bps", 16);
		player_state_data->netdebug_data.client_packet_loss = (word)packet->read_integer("client-packet-loss", 7);
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_network_debug_bit, true);
	}

	if (packet->read_bool("lives-remaining-exists"))
	{
		player_state_data->lives_remaining = (short)(packet->read_integer("lives-remaining", 7) - 1);
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_lives_remaining_bit, true);
	}

	if (packet->read_bool("last-betrayer-exists"))
	{
		long betrayer_absolute_index = packet->read_integer("last-betrayer", 5) - 1;
		player_state_data->last_betrayer_absolute_index = betrayer_absolute_index;
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_last_betrayer_bit, true);
	}

	if (packet->read_bool("respawn-timer-exists"))
	{
		player_state_data->respawn_timer_seconds = (word)packet->read_integer("respawn-timer", 10);
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_respawn_timer_bit, true);
	}

	if (packet->read_bool("vehicle-entrance-ban-exists"))
	{
		player_state_data->vehicle_entrance_ban = packet->read_bool("vehicle-entrance-ban");
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_vehicle_entrance_ban_bit, true);
	}

	if (packet->read_bool("active-in-game-exists"))
	{
		player_state_data->active_in_game = packet->read_bool("active-in-game");
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_active_in_game_bit, true);
	}

	if (packet->read_bool("sitting-out-exists"))
	{
		player_state_data->sitting_out = packet->read_bool("sitting-out");
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_sitting_out_bit, true);
	}

	if (packet->read_bool("changed-team-exists"))
	{
		player_state_data->changed_team = read_player_index(packet, "changed-team");
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_changed_team_bit, true);
	}

	if (packet->read_bool("consecutive-heads-exists"))
	{
		player_state_data->consecutive_heads = packet->read_integer("consecutive-heads", 6);
		SET_BIT(update_mask_read, _simulation_game_engine_player_update_consecutive_heads_bit, true);
	}

	packet->pop_structure("game-engine-player-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

#pragma pop_macro("memset")

bool c_simulation_game_engine_player_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_game_engine_player_state_data *player_state_data_a = (s_simulation_game_engine_player_state_data *)state_data_a;
	s_simulation_game_engine_player_state_data *player_state_data_b = (s_simulation_game_engine_player_state_data *)state_data_b;

	match_assert(THIS_FILE, 915, state_data_a);
	match_assert(THIS_FILE, 916, state_data_b);
	match_assert(THIS_FILE, 917, state_data_size == sizeof(s_simulation_game_engine_player_state_data));

	bool result = c_bitstream::compare_quantized_reals(player_state_data_a->speed_multiplier, player_state_data_b->speed_multiplier, k_speed_multiplier_minimum, k_speed_multiplier_maximum, 16, false, false);
	player_state_data_b->speed_multiplier = 0.0f;
	player_state_data_a->speed_multiplier = 0.0f;

	return result;
}

__declspec(noinline) long game_engine_player_get_absolute_index_from_gamestate(long gamestate_index)
{
	match_assert(THIS_FILE, 950, gamestate_index != NONE);

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_multiplayer_players; absolute_player_index++)
	{
		if (game_engine_globals_get_player_entity((short)absolute_player_index) == gamestate_index)
			return absolute_player_index;
	}

	return NONE;
}

bool c_simulation_game_engine_player_entity_definition::build_updated_state_data(
	s_simulation_entity const *entity,
	unsigned long *update_mask,
	long update_state_data_size,
	void *update_state_data)
{
	bool updated_state_data = false;
	long absolute_player_index;

	match_assert(THIS_FILE, 542, update_state_data_size==state_data_size());
	match_assert(THIS_FILE, 543, update_state_data);
	match_assert(THIS_FILE, 544, entity);
	match_assert(THIS_FILE, 545, entity->entity_type==entity_type());
	match_assert(THIS_FILE, 546, entity->gamestate_index != NONE);

	absolute_player_index = game_engine_player_get_absolute_index_from_gamestate(entity->gamestate_index);

	if (absolute_player_index != NONE)
	{
		game_engine_globals_build_player_update(absolute_player_index, update_mask, update_state_data_size, update_state_data);
		updated_state_data = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:game-engine: player not found for entity index [%d]", entity->entity_index));
	}

	return updated_state_data;
}
