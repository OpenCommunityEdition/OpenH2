#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/static_arrays.h"
#include "main/main.h"
#include "memory/data.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "../memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "simulation/simulation.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_queue.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_world.h"

#undef memcpy
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_queue_global_events.cpp"

#define QUEUE_ALLOCATION_ERROR(args) \
	do \
	{ \
		if (game_time_initialized() && (game_time_get_paused() || game_time_get_speed() == 0.0f)) \
		{ \
			NETWORK_EVENT(_network_event_level_warning, args); \
		} \
		else \
		{ \
			NETWORK_EVENT(_network_event_level_critical, args); \
		} \
	} while (0)

static unsigned long pending_global_flags;
extern bool simulation_global_flag_2;

void simulation_queue_game_global_event(long event_type);
void simulation_player_update_encode(c_bitstream *packet, simulation_player_update const *player_update);
bool simulation_player_update_decode(c_bitstream *packet, simulation_player_update *player_update);

void network_process_global_flags(unsigned long const *flags)
{
	if (TEST_BIT(*flags, 1))
		simulation_queue_game_global_event(3);
	if (TEST_BIT(*flags, 0))
		simulation_queue_game_global_event(4);
	simulation_global_flag_2 = TEST_BIT(*flags, 2);
}

void simulation_queue_take_global_flags(unsigned long *flags)
{
	*flags = pending_global_flags;
	pending_global_flags = 0;
}

bool simulation_queue_global_event_ends_transfer(s_simulation_queue_element const *element)
{
	bool ends_transfer = false;
	match_assert(THIS_FILE, 211, element);

	c_bitstream packet(element->data, element->data_size);
	packet.begin_reading();
	long event_type = packet.read_integer("global-event-type", 4);
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode global event"));
	}
	else if (event_type == 3 || event_type == 4 || event_type == 5)
	{
		ends_transfer = true;
	}
	packet.finish_reading();

	return ends_transfer;
}

void simulation_queue_game_global_bookkeeping_event_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 302, element);
	match_assert(THIS_FILE, 303, element->type == _simulation_queue_element_type_game_global_bookkeeping_event);

	c_bitstream packet(element->data, element->data_size);
	packet.begin_reading();
	long event_type = packet.read_integer("game-global-bookkeeping-event-type", 1);
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode game global bookkeeping event"));
	}
	else
	{
		switch (event_type)
		{
		case 0:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: setting game simulation to dist. client"));
			game_simulation_set(_game_simulation_distributed_client);
			break;
		default:
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:global_events: unknown game global bookkeeping event type %d", event_type));
			break;
		}
	}
	packet.finish_reading();
}

void simulation_queue_game_global_event(long event_type)
{
	if ((game_is_playback() || game_is_synchronous_networking()) && !game_is_server())
	{
		if (event_type == 3)
			SET_BIT(pending_global_flags, 1, true);
		else if (event_type == 4)
			SET_BIT(pending_global_flags, 0, true);
		else if (event_type == 9)
			SET_BIT(pending_global_flags, 2, true);
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue: client not allowed to insert this global event type %d", event_type));
		}
	}
	else
	{
		byte buffer[128];
		c_bitstream packet(buffer, sizeof(buffer));
		packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		packet.write_integer("game-global-event-type", event_type, 4);
		packet.finish_writing(NULL);
		long size = packet.get_space_used_in_bytes();

		if (packet.error_occurred())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to insert game global event type %d", event_type));
		}
		else
		{
			s_simulation_queue_element *element = NULL;
			c_simulation_world *world = simulation_get_world();
			world->simulation_queue_allocate(_simulation_queue_element_type_game_global_event, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for game global event %d insertion size %d", event_type, size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				world->simulation_queue_enqueue(element);
			}
		}
	}
}

void simulation_queue_game_global_bookkeeping_event_insert(long event_type)
{
	if (game_is_playback() || (game_is_synchronous_networking() && !game_is_server()))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue: not allowed to insert simulation_queue_game_global_bookkeeping_event_insert type %d", event_type));
	}
	else
	{
		byte buffer[128];
		c_bitstream packet(buffer, sizeof(buffer));
		packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		packet.write_integer("game-global-bookkeeping-event-type", event_type, 1);
		packet.finish_writing(NULL);
		long size = packet.get_space_used_in_bytes();

		if (packet.error_occurred())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue failed to insert game global bookkeeping event type %d", event_type));
		}
		else
		{
			s_simulation_queue_element *element = NULL;
			c_simulation_world *world = simulation_get_world();
			world->simulation_queue_allocate(_simulation_queue_element_type_game_global_bookkeeping_event, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for game global bookkkeeping event %d insertion size %d", event_type, size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				world->simulation_queue_enqueue(element);
			}
		}
	}
}

void simulation_queue_player_update(simulation_player_update const *player_update)
{
	match_assert(THIS_FILE, 463, player_update);

	if (game_is_playback() || (game_is_synchronous_networking() && !game_is_server()))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue: not allowed to insert simulation_queue_player_update_insert"));
	}
	else
	{
		byte buffer[1024];
		c_bitstream packet(buffer, sizeof(buffer));
		packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		simulation_player_update_encode(&packet, player_update);
		packet.finish_writing(NULL);
		long size = packet.get_space_used_in_bytes();

		if (packet.error_occurred())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to insert player update"));
		}
		else
		{
			s_simulation_queue_element *element = NULL;
			c_simulation_world *world = simulation_get_world();
			world->simulation_queue_allocate(_simulation_queue_element_type_player_update, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for player update insertion %d", size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				world->simulation_queue_enqueue(element);
			}
		}
	}
}

void simulation_gamestate_entities_delete_by_flags(c_static_flags<2048> const *flags);

void simulation_queue_gamestates_delete_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 866, element);
	match_assert(THIS_FILE, 867, element->type == _simulation_queue_element_type_gamestates_delete);

	c_bitstream packet(element->data, element->data_size);
	c_static_flags<2048> gamestate_clear_data;
	memset(&gamestate_clear_data, 0, sizeof(gamestate_clear_data));
	packet.begin_reading();
	for (long index = 0; index < 64; index++)
	{
		const_cast<unsigned long *>(gamestate_clear_data.get_bits_direct())[index] = packet.read_integer("clear-data", 32);
	}
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode gamestate clear"));
	}
	else
	{
		simulation_gamestate_entities_delete_by_flags(&gamestate_clear_data);
	}
	packet.finish_reading();
}

void simulation_queue_player_event_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 415, element);
	match_assert(THIS_FILE, 416, element->type == _simulation_queue_element_type_player_event);

	c_bitstream packet(element->data, element->data_size);
	packet.begin_reading();
	long event_type = packet.read_integer("player-event-type", 2);
	long player_index = player_index_from_absolute_player_index(packet.read_integer("player-index", 4));
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode player event"));
	}
	else
	{
		switch (event_type)
		{
		case 0:
			{
				bool active = packet.read_bool("active");
				player_datum *player = player_get(player_index);
				if (TEST_BIT(player->flags, _player_active_in_game_bit) != active)
				{
					if (active)
					{
						SET_BIT(player->flags, _player_active_in_game_bit, true);
						game_engine_player_activated(player_index);
					}
					else
					{
						SET_BIT(player->flags, _player_active_in_game_bit, false);
					}
					simulation_action_game_engine_player_update(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), FLAG(_simulation_game_engine_player_update_active_in_game_bit));
				}
			}
			break;
		default:
			match_vassert(THIS_FILE, 450, false, "unreachable");
			break;
		}
	}
	packet.finish_reading();
}

void simulation_queue_gamestates_delete_insert(c_static_flags<2048> const *gamestate_clear_data)
{
	match_assert(THIS_FILE, 800, gamestate_clear_data);

	if (game_is_playback() || (game_is_synchronous_networking() && !game_is_server()))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue: not allowed to insert simulation_queue_gamestates_delete_insert"));
	}
	else
	{
		byte buffer[1024];
		c_bitstream packet(buffer, sizeof(buffer));
		packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		for (long index = 0; index < 64; index++)
		{
			packet.write_integer("clear-data", gamestate_clear_data->get_bits_direct()[index], 32);
		}
		packet.finish_writing(NULL);
		long size = packet.get_space_used_in_bytes();

		if (packet.error_occurred())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to insert gamestate clear"));
		}
		else
		{
			s_simulation_queue_element *element = NULL;
			c_simulation_world *world = simulation_get_world();
			world->simulation_queue_allocate(_simulation_queue_element_type_gamestates_delete, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for gamestate clear insertion %d", size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				world->simulation_queue_enqueue(element);
			}
		}
	}
}

void simulation_queue_player_event_insert(long event_type, long player_index, bool const *event_data)
{
	match_assert(THIS_FILE, 340, event_data);
	match_assert(THIS_FILE, 341, player_index != NONE);

	if (game_is_playback() || (game_is_synchronous_networking() && !game_is_server()))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue: not allowed to insert simulation_queue_player_event_insert type %d/%d", event_type, player_index));
	}
	else
	{
		byte buffer[128];
		c_bitstream packet(buffer, sizeof(buffer));
		packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		packet.write_integer("player-event-type", event_type, 2);
		packet.write_integer("player-index", DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), 4);
		switch (event_type)
		{
		case 0:
			packet.write_bool("active", *event_data);
			break;
		default:
			match_vassert(THIS_FILE, 369, false, "unreachable");
			break;
		}
		packet.finish_writing(NULL);
		long size = packet.get_space_used_in_bytes();

		if (packet.error_occurred())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to insert player event type %d", event_type));
		}
		else
		{
			s_simulation_queue_element *element = NULL;
			c_simulation_world *world = simulation_get_world();
			world->simulation_queue_allocate(_simulation_queue_element_type_player_event, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for player event insertion %d", size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				world->simulation_queue_enqueue(element);
			}
		}
	}
}

void simulation_game_claim_authority();
void simulation_notify_reset_complete();
void simulation_notify_going_active();
bool simulation_save_and_exit_pending();
void simulation_set_save_and_exit_pending(bool pending);
void main_save_and_exit_from_simulation();
void game_won_from_simulation();

void simulation_queue_game_global_event_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 125, element);
	match_assert(THIS_FILE, 126, element->type == _simulation_queue_element_type_game_global_event);

	c_bitstream packet(element->data, element->data_size);
	packet.begin_reading();
	long event_type = packet.read_integer("game-global-event-type", 4);
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode game global event"));
	}
	else
	{
		switch (event_type)
		{
		case 0:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: claiming authority"));
			simulation_game_claim_authority();
			break;
		case 1:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: setting game simulation to dist. server"));
			game_simulation_set(_game_simulation_distributed_server);
			break;
		case 2:
			NETWORK_EVENT(_network_event_level_verbose, ("networking:simulation:queue:global: calling game won"));
			game_won_from_simulation();
			break;
		case 3:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: calling revert map"));
			main_revert_map();
			break;
		case 4:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: calling reset map"));
			main_reset_map();
			break;
		case 5:
			if (!simulation_save_and_exit_pending())
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: calling save and exit"));
				simulation_set_save_and_exit_pending(true);
				main_save_and_exit_from_simulation();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: redundant call to save and exit"));
			}
			break;
		case 6:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: calling simulation_notify_reset_complete()"));
			simulation_notify_reset_complete();
			break;
		case 8:
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:global: calling simulation_notify_going_active()"));
			simulation_notify_going_active();
			break;
		default:
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:global_events: unknown game global event type %d", event_type));
			break;
		}
	}
	packet.finish_reading();
}
