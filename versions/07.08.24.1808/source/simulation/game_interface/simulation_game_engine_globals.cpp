/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_event.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"

/* ---------- constants */

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_engine_globals.cpp"

/* ---------- globals */

c_simulation_game_engine_event_definition g_simulation_game_engine_event_definition;
c_simulation_game_engine_request_boot_player_event_definition g_simulation_game_engine_request_boot_player_event_definition;

/* ---------- public code */

bool c_simulation_game_engine_globals_definition::entity_replication_required_for_view_activation(s_simulation_entity const *entity)
{
	return true;
}

bool c_simulation_game_engine_globals_definition::entity_attached_to_object(s_simulation_entity const *entity)
{
	return false;
}

bool c_simulation_game_engine_globals_definition::build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data)
{
	bool baseline_valid = false;

	match_assert(THIS_FILE, 67, creation_data_size==0);
	match_assert(THIS_FILE, 68, baseline_state_data_size==state_data_size());
	match_assert(THIS_FILE, 69, baseline_state_data);

	if (entity_type() == game_engine_globals_get_simulation_entity_type())
	{
		game_engine_globals_build_simulation_baseline(baseline_state_data_size, baseline_state_data);
		baseline_valid = true;
	}

	return baseline_valid;
}

bool c_simulation_game_engine_globals_definition::build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long update_state_data_size, void *update_state_data)
{
	bool updated_state_data = false;

	match_assert(THIS_FILE, 91, update_state_data_size==state_data_size());
	match_assert(THIS_FILE, 92, update_state_data);
	match_assert(THIS_FILE, 93, entity);
	match_assert(THIS_FILE, 94, entity->entity_type==entity_type());

	long game_engine_entity_type = game_engine_globals_get_simulation_entity_type();
	if (entity_type() == game_engine_entity_type)
	{
		game_engine_globals_build_simulation_update(update_mask, update_state_data_size, update_state_data);
		updated_state_data = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:game-engine: can't build state data for entity type %d (game engine entity type %d)", entity->entity_type, game_engine_entity_type));
	}

	return updated_state_data;
}

void c_simulation_game_engine_globals_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	match_assert(THIS_FILE, 117, entity);
	match_assert(THIS_FILE, 118, entity->entity_type==entity_type());

	long game_engine_entity_type = game_engine_globals_get_simulation_entity_type();
	if (entity_type() == game_engine_entity_type)
	{
		long current_entity_index = game_engine_globals_get_simulation_entity();

		if (current_entity_index != NONE && ENTITY_INDEX_TO_ABSOLUTE_INDEX(current_entity_index) == ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity->entity_index))
		{
			game_engine_globals_set_simulation_entity(entity->entity_index);

			NETWORK_EVENT(_network_event_level_status, ("simulation:entity: game-engine entity rotation 0x%08X -> 0x%08X", current_entity_index, entity->entity_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: game-engine entity 0x%08X can't rotate attached entity 0x%08X", entity->entity_index, current_entity_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:game-engine: can't rotate entity type %d index [0x%08X] (game engine entity type %d)", entity->entity_type, entity->entity_index, game_engine_entity_type));
	}
}

bool c_simulation_game_engine_globals_definition::update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long update_state_data_size, void const *update_state_data)
{
	bool updated_entity = false;

	match_assert(THIS_FILE, 164, update_state_data_size==state_data_size());
	match_assert(THIS_FILE, 165, update_state_data);
	match_assert(THIS_FILE, 166, entity);
	match_assert(THIS_FILE, 167, entity->entity_type==entity_type());

	long game_engine_entity_type = game_engine_globals_get_simulation_entity_type();
	if (entity_type() == game_engine_entity_type)
	{
		updated_entity = game_engine_globals_apply_simulation_update(update_mask, update_state_data_size, update_state_data);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:game-engine: can't update globals entity type %d (game engine entity type %d)", entity->entity_type, game_engine_entity_type));
	}

	return updated_entity;
}

bool c_simulation_game_engine_globals_definition::promote_entity_to_authority(s_simulation_entity *entity)
{
	bool promoted_entity = false;

	match_assert(THIS_FILE, 190, entity);
	match_assert(THIS_FILE, 191, entity->entity_type==entity_type());

	long game_engine_entity_type = game_engine_globals_get_simulation_entity_type();
	if (entity_type() == game_engine_entity_type)
	{
		game_engine_globals_set_simulation_entity(entity->entity_index);
		promoted_entity = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:game-engine: can't promote globals entity type %d to authority (game engine entity type %d)", entity->entity_type, game_engine_entity_type));
	}

	return promoted_entity;
}

long c_simulation_game_engine_globals_definition::creation_data_size()
{
	return 0;
}

void c_simulation_game_engine_globals_definition::build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data)
{
	match_assert(THIS_FILE, 223, creation_data_size==0);
}

bool c_simulation_game_engine_globals_definition::entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_game_engine_globals_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 239, minimum_required_bits);

	*minimum_required_bits = 0;
}

void c_simulation_game_engine_globals_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 268, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "game engine global creation: relevance=%5.3f", relevance);
}

void c_simulation_game_engine_globals_definition::entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet)
{
	match_assert(THIS_FILE, 285, creation_data_size==0);
}

bool c_simulation_game_engine_globals_definition::entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet)
{
	match_assert(THIS_FILE, 297, creation_data_size==0);

	return true;
}

bool c_simulation_game_engine_globals_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	match_assert(THIS_FILE, 308, creation_data_size==0);

	return true;
}

bool c_simulation_game_engine_globals_definition::create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	long current_entity_index = game_engine_globals_get_simulation_entity();
	long game_engine_entity_type = game_engine_globals_get_simulation_entity_type();
	bool success = false;

	if (entity->entity_type != game_engine_entity_type)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:game-engine: can't create globals entity type %d (game engine entity type %d)", entity->entity_type, game_engine_entity_type));
	}
	else
	{
		if (current_entity_index != NONE)
		{
			match_assert(THIS_FILE, 335, current_entity_index!=entity->entity_index);

			NETWORK_EVENT(_network_event_level_warning, ("simulation:game-engine: globals entity 0x%08X replacing existing entity 0x%08X", entity->entity_index, current_entity_index));

			game_engine_globals_set_simulation_entity(NONE);
		}

		game_engine_globals_set_simulation_entity(entity->entity_index);

		if (initial_update_mask != 0)
		{
			game_engine_globals_apply_simulation_update(initial_update_mask, initial_state_data_size, initial_state_data);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:game_engine: game engine %s creation did not have an update mask!", entity_type_name()));
		}

		success = true;
	}

	match_assert(THIS_FILE, 358, creation_data_size==0);

	return success;
}

bool c_simulation_game_engine_globals_definition::delete_game_entity(s_simulation_entity *entity)
{
	long current_entity_index = game_engine_globals_get_simulation_entity();
	bool deleted = false;

	if (entity->entity_index == current_entity_index)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:game-engine: detaching globals entity 0x%08X", entity->entity_index));

		game_engine_globals_set_simulation_entity(NONE);
		deleted = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:game-engine: deleting globals entity 0x%08X which is not attached to globals (entity 0x%08X)", entity->entity_index, current_entity_index));
	}

	return deleted;
}

long c_simulation_game_engine_globals_definition::global_update_minimum_required_bits(s_entity_update_data const *update_data)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits = LONG_MAX;

	if (TEST_BIT(update_mask, _simulation_game_engine_update_team_mapping_bit))
	{
		long required_bits = 74;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_state_bit))
	{
		long current_state_bits = 7;
		minimum_required_bits = MIN(minimum_required_bits, current_state_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_game_finished_bit))
	{
		long game_finished_bits = 6;
		minimum_required_bits = MIN(minimum_required_bits, game_finished_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_round_bit))
	{
		long current_round_bits = 10;
		minimum_required_bits = MIN(minimum_required_bits, current_round_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_round_timer_bit))
	{
		long round_timer_bits = 21;
		minimum_required_bits = MIN(minimum_required_bits, round_timer_bits);
	}

	if (minimum_required_bits == LONG_MAX)
	{
		minimum_required_bits = 0;
	}

	return minimum_required_bits;
}

void c_simulation_game_engine_globals_definition::global_update_write_description_to_string(s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	unsigned long update_mask = update_data->update_mask;

	csstrnzcpy(buffer, "", buffer_length);

	if (update_mask & _simulation_game_engine_update_team_mapping_bit)
	{
		csstrnzcat(buffer, "team-mapping:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_current_state_bit)
	{
		csstrnzcat(buffer, "current-state:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_game_finished_bit)
	{
		csstrnzcat(buffer, "game-finished:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_current_round_bit)
	{
		csstrnzcat(buffer, "current-round:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_round_timer_bit)
	{
		csstrnzcat(buffer, "round-timer:", buffer_length);
	}
}

bool c_simulation_game_engine_globals_definition::global_update_encode(unsigned long update_mask, unsigned long *update_mask_written, s_game_engine_state_data const *state_data, c_bitstream *packet, long must_leave_space_bits)
{
	c_entity_update_encode_helper update;
	bool wrote_update = false;

	match_assert(THIS_FILE, 489, state_data);
	match_assert(THIS_FILE, 490, packet);

	packet->push_structure("global-game-state", NONE, 0);

	if (update.make_room_for_update(packet, must_leave_space_bits, 0, k_simulation_game_engine_update_flag_count, update_mask))
	{
		if (update.write_component_header(_simulation_game_engine_update_team_mapping_bit, "team-mapping-exists"))
		{
			packet->write_integer("initial-teams", state_data->initial_teams, 8);
			packet->write_integer("valid-designators", state_data->valid_team_designators, 9);
			packet->write_integer("valid-teams", state_data->valid_teams, 8);
			packet->write_integer("active-teams", state_data->active_teams, 8);
			packet->write_integer("ever-active-teams", state_data->ever_active_teams, 8);
			packet->write_integer("initial-team-count", state_data->initial_team_count, 5);

			for (long team_designator_index = 0; team_designator_index < k_multiplayer_team_designator_count; team_designator_index++)
			{
				if (TEST_BIT(state_data->valid_team_designators, team_designator_index))
				{
					packet->write_integer("team-designator-to-team-index", state_data->team_designator_to_team_index[team_designator_index], 4);
				}
				else
				{
					match_assert(THIS_FILE, 516, state_data->team_designator_to_team_index[team_designator_index]==NONE);
				}
			}
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_current_state_bit, "current-state-exists"))
		{
			packet->write_integer("current-state", state_data->current_state, 2);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_game_finished_bit, "game-finished-exists"))
		{
			packet->write_bool("game-finished", state_data->game_finished != 0);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_current_round_bit, "current-round-exists"))
		{
			packet->write_integer("current-round", state_data->round_index, 5);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_round_timer_bit, "round-timer-exists"))
		{
			packet->write_integer("round-timer", state_data->round_timer + 1, 16);
		}
		update.finish_component();

		update.finish_update(update_mask_written);
		wrote_update = true;
	}

	packet->pop_structure("global-game-state", NONE);

	return wrote_update;
}

bool c_simulation_game_engine_globals_definition::global_update_decode(unsigned long *update_mask, s_game_engine_state_data *state_data, c_bitstream *packet)
{
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 567, update_mask);
	match_assert(THIS_FILE, 568, state_data);
	match_assert(THIS_FILE, 569, packet);

	bandwidth_profiler_record_push(_bandwidth_usage_type_game_engine, packet);
	packet->push_structure("global-game-state", NONE, 0);

	if (packet->read_bool("team-mapping-exists"))
	{
		state_data->initial_teams = (word)packet->read_integer("initial-teams", 8);
		state_data->valid_team_designators = (word)packet->read_integer("valid-designators", 9);
		state_data->valid_teams = (word)packet->read_integer("valid-teams", 8);
		state_data->active_teams = (word)packet->read_integer("active-teams", 8);
		state_data->ever_active_teams = (word)packet->read_integer("ever-active-teams", 8);
		state_data->initial_team_count = (short)packet->read_integer("initial-team-count", 5);

		success = success && (state_data->valid_teams & ~state_data->initial_teams) == 0;
		success = success && (state_data->ever_active_teams & ~state_data->valid_teams) == 0;
		success = success && (state_data->active_teams & ~state_data->ever_active_teams) == 0;
		success = success && state_data->initial_team_count >= 0 && state_data->initial_team_count <= k_maximum_multiplayer_players;

		for (long team_designator_index = 0; success && team_designator_index < k_multiplayer_team_designator_count; team_designator_index++)
		{
			if (TEST_BIT(state_data->valid_team_designators, team_designator_index))
			{
				state_data->team_designator_to_team_index[team_designator_index] = (short)packet->read_integer("team-designator-to-team-index", 4);
				success = success && state_data->team_designator_to_team_index[team_designator_index] >= 0 && state_data->team_designator_to_team_index[team_designator_index] < k_multiplayer_team_count;
			}
			else
			{
				state_data->team_designator_to_team_index[team_designator_index] = NONE;
			}
		}
		SET_BIT(update_mask_read, _simulation_game_engine_update_team_mapping_bit, true);
	}

	if (packet->read_bool("current-state-exists"))
	{
		state_data->current_state = (byte)packet->read_integer("current-state", 2);
		SET_BIT(update_mask_read, _simulation_game_engine_update_current_state_bit, true);
	}

	if (packet->read_bool("game-finished-exists"))
	{
		state_data->game_finished = packet->read_bool("game-finished");
		SET_BIT(update_mask_read, _simulation_game_engine_update_game_finished_bit, true);
	}

	if (packet->read_bool("current-round-exists"))
	{
		state_data->round_index = (short)packet->read_integer("current-round", 5);
		SET_BIT(update_mask_read, _simulation_game_engine_update_current_round_bit, true);
	}

	if (packet->read_bool("round-timer-exists"))
	{
		state_data->round_timer = (short)(packet->read_integer("round-timer", 16) - 1);
		SET_BIT(update_mask_read, _simulation_game_engine_update_round_timer_bit, true);
	}

	bandwidth_profiler_record_pop(_bandwidth_usage_type_game_engine, packet);
	packet->pop_structure("global-game-state", NONE);

	*update_mask |= update_mask_read;

	return success;
}

bool c_simulation_game_engine_globals_definition::global_state_compare(s_game_engine_state_data *state_data_a, s_game_engine_state_data *state_data_b)
{
	return true;
}

long c_simulation_game_engine_event_definition::event_type()
{
	return _simulation_event_type_game_engine;
}

char const *c_simulation_game_engine_event_definition::event_type_name()
{
	return "game-engine-event";
}

long c_simulation_game_engine_event_definition::payload_size()
{
	return sizeof(s_game_engine_event_data);
}

long c_simulation_game_engine_event_definition::number_of_entity_references()
{
	return 0;
}

bool c_simulation_game_engine_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_game_engine_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	bool event_may_be_transmitted = true;
	s_game_engine_event_data const *event_data = (s_game_engine_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 698, sizeof(*event_data)==event->get_payload_size());

	if (event_data->audience_player_index != NONE)
	{
		event_may_be_transmitted = event_may_be_transmitted && TEST_BIT(telemetry_data->player_acknowledged_mask, event_data->audience_player_index);
	}

	if (event_data->cause_player_index != NONE)
	{
		event_may_be_transmitted = event_may_be_transmitted && TEST_BIT(telemetry_data->player_acknowledged_mask, event_data->cause_player_index);
	}

	if (event_data->effect_player_index != NONE)
	{
		event_may_be_transmitted = event_may_be_transmitted && TEST_BIT(telemetry_data->player_acknowledged_mask, event_data->effect_player_index);
	}

	return event_may_be_transmitted;
}

void c_simulation_game_engine_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	s_game_engine_event_data const *event_data = (s_game_engine_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 728, sizeof(*event_data)==event->get_payload_size());

	long required_bits = ((event_data->audience_player_index != NONE) ? 4 : 0) + 12
		+ ((event_data->cause_player_index != NONE) ? 4 : 0) + 1
		+ ((event_data->cause_team_index != NONE) ? 4 : 0) + 1
		+ ((event_data->effect_player_index != NONE) ? 4 : 0) + 1
		+ ((event_data->effect_team_index != NONE) ? 4 : 0) + 1
		+ ((event_data->event_quantity != 0) ? ((event_data->event_quantity != 1) ? 32 : 0) + 1 : 0);

	/* an original bug: this tests event in place of event_type, so the territory index of a territories event is not counted */
	if (event_data->event == _game_engine_event_type_territories)
	{
		required_bits += 4;
	}

	if (event_data->event == _game_engine_general_event_unused1)
	{
		required_bits += 32 * CHAR_BITS;
	}

	*minimum_required_bits = required_bits;
}

real c_simulation_game_engine_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	return 0.0f;
}

void c_simulation_game_engine_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	csnzprintf(buffer, buffer_length, "game engine");
}

void c_simulation_game_engine_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_game_engine_event_data const *event_data = (s_game_engine_event_data const *)payload;

	match_assert(THIS_FILE, 854, payload_size==sizeof(struct s_game_engine_event_data));
	match_assert(THIS_FILE, 855, payload);
	match_assert(THIS_FILE, 856, packet);

	packet->write_integer("event-type", event_data->event_type, 4);
	packet->write_integer("type", event_data->event, 6);

	packet->write_bool("audience-player-index-is-none", event_data->audience_player_index == NONE);
	if (event_data->audience_player_index != NONE)
	{
		packet->write_integer("audience-player-index", event_data->audience_player_index, 4);
	}

	packet->write_bool("cause-player-index-is-none", event_data->cause_player_index == NONE);
	if (event_data->cause_player_index != NONE)
	{
		packet->write_integer("cause-player-index", event_data->cause_player_index, 4);
	}

	packet->write_bool("cause-team-index-is-none", event_data->cause_team_index == NONE);
	if (event_data->cause_team_index != NONE)
	{
		packet->write_integer("cause-team-index", event_data->cause_team_index, 4);
	}

	packet->write_bool("effect-player-index-is-none", event_data->effect_player_index == NONE);
	if (event_data->effect_player_index != NONE)
	{
		packet->write_integer("effect-player-index", event_data->effect_player_index, 4);
	}

	packet->write_bool("effect-team-index-is-none", event_data->effect_team_index == NONE);
	if (event_data->effect_team_index != NONE)
	{
		packet->write_integer("effect-team-index", event_data->effect_team_index, 4);
	}

	packet->write_bool("event-quantity-is-zero", event_data->event_quantity == 0);
	if (event_data->event_quantity != 0)
	{
		packet->write_bool("event-quantity-is-one", event_data->event_quantity == 1);
		if (event_data->event_quantity != 1)
		{
			packet->write_integer("event-quantity", event_data->event_quantity, 32);
		}
	}

	if (event_data->event_type == _game_engine_event_type_territories)
	{
		packet->write_integer("territories", event_data->territory_index + 1, 4);
	}

	if (event_data->event == _game_engine_general_event_unused1)
	{
		byte dummy_bytes[32];
		csmemset(dummy_bytes, 0, sizeof(dummy_bytes));
		packet->write_raw_data("dummy", dummy_bytes, SIZEOF_BITS(dummy_bytes));
	}
}

bool c_simulation_game_engine_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_game_engine_event_data *event_data = (s_game_engine_event_data *)payload;

	match_assert(THIS_FILE, 927, payload_size==sizeof(struct s_game_engine_event_data));
	match_assert(THIS_FILE, 928, payload);
	match_assert(THIS_FILE, 929, packet);

	event_data->event_type = packet->read_integer("event-type", 4);
	event_data->event = packet->read_integer("type", 6);

	event_data->audience_player_index = NONE;
	if (!packet->read_bool("audience-player-index-is-none"))
	{
		event_data->audience_player_index = packet->read_integer("audience-player-index", 4);
	}

	event_data->cause_player_index = NONE;
	if (!packet->read_bool("cause-player-index-is-none"))
	{
		event_data->cause_player_index = packet->read_integer("cause-player-index", 4);
	}

	event_data->cause_team_index = NONE;
	if (!packet->read_bool("cause-team-index-is-none"))
	{
		event_data->cause_team_index = packet->read_integer("cause-team-index", 4);
	}

	event_data->effect_player_index = NONE;
	if (!packet->read_bool("effect-player-index-is-none"))
	{
		event_data->effect_player_index = packet->read_integer("effect-player-index", 4);
	}

	event_data->effect_team_index = NONE;
	if (!packet->read_bool("effect-team-index-is-none"))
	{
		event_data->effect_team_index = packet->read_integer("effect-team-index", 4);
	}

	event_data->event_quantity = 0;
	if (!packet->read_bool("event-quantity-is-zero"))
	{
		event_data->event_quantity = 1;
		if (!packet->read_bool("event-quantity-is-one"))
		{
			event_data->event_quantity = packet->read_integer("event-quantity", 32);
		}
	}

	if (event_data->event_type == _game_engine_event_type_territories)
	{
		event_data->territory_index = (short)(packet->read_integer("territories", 4) - 1);
	}
	else
	{
		event_data->territory_index = 0;
	}

	if (event_data->event == _game_engine_general_event_unused1)
	{
		byte dummy_bytes[32];
		packet->read_raw_data("dummy", dummy_bytes, SIZEOF_BITS(dummy_bytes));
	}

	return true;
}

bool c_simulation_game_engine_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_game_engine_event_data const *event_data = (s_game_engine_event_data const *)payload;
	bool event_valid = true;

	match_assert(THIS_FILE, 1006, entity_reference_count==0);
	match_assert(THIS_FILE, 1007, entity_reference_indices==NULL);
	match_assert(THIS_FILE, 1008, payload_size==sizeof(struct s_game_engine_event_data));
	match_assert(THIS_FILE, 1009, payload);

	s_game_engine_event_data actual_event_data = *event_data;

	if (event_valid && event_data->audience_player_index != NONE)
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, event_data->audience_player_index);
		if (player)
		{
			actual_event_data.audience_player_index = BUILD_DATUM_INDEX(player->identifier, event_data->audience_player_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: invalid audience_player_index (player_index [0x%08X])", event_data->audience_player_index));
			event_valid = false;
		}
	}

	if (event_valid && event_data->cause_player_index != NONE)
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, event_data->cause_player_index);
		if (player)
		{
			actual_event_data.cause_player_index = BUILD_DATUM_INDEX(player->identifier, event_data->cause_player_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: invalid cause_player_index (player_index [0x%08X])", event_data->cause_player_index));
			event_valid = false;
		}
	}

	if (event_valid && event_data->effect_player_index != NONE)
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, event_data->effect_player_index);
		if (player)
		{
			actual_event_data.effect_player_index = BUILD_DATUM_INDEX(player->identifier, event_data->effect_player_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: invalid effect_player_index (player_index [0x%08X])", event_data->effect_player_index));
			event_valid = false;
		}
	}

	if (event_valid)
	{
		game_engine_handle_event(&actual_event_data);
	}

	return event_valid;
}

long c_simulation_game_engine_request_boot_player_event_definition::event_type()
{
	return _simulation_event_type_game_engine_request_boot_player;
}

char const *c_simulation_game_engine_request_boot_player_event_definition::event_type_name()
{
	return "game-engine-request-boot-player-event";
}

long c_simulation_game_engine_request_boot_player_event_definition::payload_size()
{
	return sizeof(s_game_engine_request_boot_player_event_data);
}

long c_simulation_game_engine_request_boot_player_event_definition::number_of_entity_references()
{
	return 0;
}

bool c_simulation_game_engine_request_boot_player_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_game_engine_request_boot_player_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_game_engine_request_boot_player_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1121, event);
	match_assert(THIS_FILE, 1122, telemetry_data);
	match_assert(THIS_FILE, 1123, out_minimum_required_bits);

	*out_minimum_required_bits = 8;
}

real c_simulation_game_engine_request_boot_player_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	return 0.8f;
}

void c_simulation_game_engine_request_boot_player_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	match_assert(THIS_FILE, 1145, buffer);
	match_assert(THIS_FILE, 1146, buffer_length > 0);

	csnzprintf(buffer, buffer_length, "game engine request boot player");
}

void c_simulation_game_engine_request_boot_player_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_game_engine_request_boot_player_event_data const *event_data = (s_game_engine_request_boot_player_event_data const *)payload;

	match_assert(THIS_FILE, 1161, payload_size==sizeof(struct s_game_engine_request_boot_player_event_data));
	match_assert(THIS_FILE, 1162, payload);
	match_assert(THIS_FILE, 1163, packet);

	packet->write_integer("booted-player-index", event_data->booted_player_index, 4);
	packet->write_integer("booting-player-index", event_data->booting_player_index, 4);
}

bool c_simulation_game_engine_request_boot_player_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_game_engine_request_boot_player_event_data *event_data = (s_game_engine_request_boot_player_event_data *)payload;

	match_assert(THIS_FILE, 1179, payload_size==sizeof(struct s_game_engine_request_boot_player_event_data));
	match_assert(THIS_FILE, 1180, payload);
	match_assert(THIS_FILE, 1181, packet);

	event_data->booted_player_index = packet->read_integer("booted-player-index", 4);
	event_data->booting_player_index = packet->read_integer("booting-player-index", 4);

	return true;
}

bool c_simulation_game_engine_request_boot_player_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_game_engine_request_boot_player_event_data const *event_data = (s_game_engine_request_boot_player_event_data const *)payload;
	long booted_player_index = NONE;
	long booting_player_index = NONE;
	bool event_valid = false;

	match_assert(THIS_FILE, 1201, entity_reference_count==0);
	match_assert(THIS_FILE, 1202, entity_reference_indices==NULL);
	match_assert(THIS_FILE, 1203, payload_size==sizeof(struct s_game_engine_request_boot_player_event_data));
	match_assert(THIS_FILE, 1204, payload);

	if (event_data->booted_player_index != NONE)
	{
		player_datum *booted_player = (player_datum *)datum_try_and_get_absolute(player_data, event_data->booted_player_index);
		if (!booted_player)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: invalid booted player index (player_index [0x%08X])", event_data->booted_player_index));
		}
		else
		{
			booted_player_index = BUILD_DATUM_INDEX(booted_player->identifier, event_data->booted_player_index);

			if (event_data->booting_player_index != NONE)
			{
				player_datum *booting_player = (player_datum *)datum_try_and_get_absolute(player_data, event_data->booting_player_index);
				if (!booting_player)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:event: invalid booting player index (player_index [0x%08X])", event_data->booting_player_index));
				}
				else
				{
					booting_player_index = BUILD_DATUM_INDEX(booting_player->identifier, event_data->booting_player_index);
					game_engine_boot_player(booted_player_index);
					event_valid = true;
				}
			}
		}
	}

	return event_valid;
}
