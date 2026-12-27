/*
NETWORK_SERVER_MANAGER.CPP
*/

/* ---------- headers */

#include "cseries/cseries_platform.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "main/levels.h"
#include "math/random_math.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/delivery/network_channel.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_messages.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_globals.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "networking/network_server_message_handler.h"
#include "networking/network_utilities.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "saved_games/player_profile.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_server_manager.cpp"

enum
{
	SERVER_SHUTDOWN_DELAY_MILLISECONDS = 1000,
#ifdef _XBOX
	CLIENT_STALL_TIMEOUT_MILLISECONDS = 10000,
	LEVEL_LOADING_TIMEOUT_MILLISECONDS = 15000,
#else
	CLIENT_STALL_TIMEOUT_MILLISECONDS = 2000,
	LEVEL_LOADING_TIMEOUT_MILLISECONDS = 60000,
#endif
	KEEP_ALIVE_INTERVAL_MILLISECONDS = 5000,
	COUNTDOWN_MESSAGE_INTERVAL_MILLISECONDS = 1000,
	COUNTDOWN_ADJUSTMENT_MILLISECONDS = 5000,
	MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS = 999,
	SPLITSCREEN_GAME_START_COUNTDOWN_MILLISECONDS = 10999,
	GAME_START_COUNTDOWN_MILLISECONDS = 30999,
	QUIT_OUT_OF_GAME_DELAY_TICKS = 33,
	MAXIMUM_RANDOM_NAME_ATTEMPTS = 100,
	NUMBER_OF_NETWORK_GAME_TEAMS = 2,
	TEST_MESSAGE_UPDATE_INTERVAL = 100,
	MINIMUM_NUMBER_OF_SERVER_PLAYERS = 2,
	MAXIMUM_CLIENT_MESSAGE_SIZE = 2048,
	MAXIMUM_SERVER_MESSAGE_SIZE = 1024,
	MAXIMUM_SERVER_DATAGRAM_SIZE = 400
};

/* ---------- macros */

#define client_machine_is_valid(client_machine) ((client_machine)->machine_index >= 0 && (client_machine)->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT)

/* ---------- prototypes */

static void network_game_server_remove_players_from_machine_ingame(network_game_server *server, network_client_machine *client_machine);
static bool is_name_unique(network_game_server *server, network_player *player);
static long network_game_server_find_free_client_machine(network_game_server *server);
static bool network_game_server_handle_public_endpoint(network_game_server *server);
static void network_game_server_invalidate_client_machine(network_client_machine *client_machine);
static bool network_game_server_handle_client_machines(network_game_server *server);
static bool network_game_server_idle_postgame_tasks(network_game_server *server);
static bool network_game_server_idle_pregame_tasks(network_game_server *server);
static bool network_game_server_have_all_machines_have_precached(network_game_server *server);
static bool network_game_server_setup_game_from_playlist(network_game_server *server);
static short network_game_server_number_of_machines_connected(network_game_server *server);
static void network_game_server_dump(network_game_server *server);
static void dump_network_game_data(char *prefix, network_game_data *game);
static long countdown_timer_get_time_remaining(countdown_timer *timer);
static void countdown_timer_update(countdown_timer *timer);
static void countdown_timer_increment(countdown_timer *timer, long adjustment, long maximum);
static void countdown_timer_decrement(countdown_timer *timer, long adjustment);
static void countdown_timer_set_time_remaining(countdown_timer *timer, long time_remaining);
static bool network_game_server_client_channel_exists(network_game_server *server, network_client_machine *client_machine);
static bool network_game_server_client_channel_connected(network_game_server *server, network_client_machine *client_machine);
static bool network_game_server_client_channel_closed(network_game_server *server, network_client_machine *client_machine);
static void network_game_server_client_channel_close(network_game_server *server, network_client_machine *client_machine);
static void network_game_server_client_channel_delete(network_game_server *server, network_client_machine *client_machine);
static void network_game_server_client_channel_get_remote_address(network_game_server *server, network_client_machine *client_machine, transport_address *address);
static bool network_game_server_client_channel_idle(network_game_server *server, network_client_machine *client_machine);
static bool network_game_server_client_channel_send_reliable(network_game_server *server, network_client_machine *client_machine, message_header *message);
static bool network_game_server_client_channel_read(network_game_server *server, network_client_machine *client_machine, message_header *message_buffer, word message_buffer_size, word *message_size);
static bool network_game_server_out_of_band_channel_create(network_game_server *server);
static void network_game_server_out_of_band_channel_delete(network_game_server *server);
static bool network_game_server_out_of_band_channel_idle(network_game_server *server);
static bool network_game_server_out_of_band_channel_send_unreliable(network_game_server *server, transport_address const *address, message_header *message);
static bool network_game_server_out_of_band_channel_read(network_game_server *server, message_header *message_buffer, word message_buffer_size, word *message_size, transport_address *address);

/* ---------- globals */

network_game_server network_game_server_memory_do_not_use_directly;
bool network_game_server_memory_do_not_use_directly_in_use = false;

/* ---------- public code */

network_game_server *network_game_server_create(void)
{
	network_game_server *server = &network_game_server_memory_do_not_use_directly;
	long machine_index;

	match_assert(THIS_FILE, 174, !network_game_server_memory_do_not_use_directly_in_use);

	network_game_server_memory_do_not_use_directly_in_use = true;
	csmemset(server, 0, sizeof(*server));
	network_game_invalidate(&server->game);
	server->game.difficulty_level = 1;
	server->game.number_of_games_played = NONE;

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		network_game_server_invalidate_client_machine(&server->client_machines[machine_index]);
		network_game_invalidate_machine(&server->game, (word)machine_index);
	}

	server->sent_start_game_message = false;
	server->time_of_first_client_loading_completion = 0;
	transport_secure_nonce_generate(&server->nonce);

	if (network_game_server_out_of_band_channel_create(server) &&
		transport_secure_key_create(0, k_transport_local_platform) &&
		transport_secure_address_get(NULL, NULL))
	{
		server->state = _network_game_server_state_pregame;
		server->flags = FLAG(_network_game_server_game_valid_bit);

		if (!network_game_server_reset_to_pregame(server))
		{
			error(_error_silent, "failed to initialize server pregame settings");
			network_game_server_dispose(server);
			server = NULL;
		}
	}
	else
	{
		error(_error_silent, "failed to create the server out-of-band interface and secure key+address pair (no network?)");
		network_game_server_dispose(server);
		server = NULL;
	}

	return server;
}

void network_game_server_dispose(network_game_server *server)
{
	match_assert(THIS_FILE, 220, server);

	switch (server->state)
	{
	case _network_game_server_state_pregame:
	{
		message_server_graceful_game_exit_pregame graceful_game_exit;
		message_header *message = create_network_game_message(_message_type_server_graceful_game_exit_pregame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (message != NULL)
		{
			if (network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("notified all clients that we are going down");
			}
			else
			{
				network_event("failed to notify all clients that we are going down");
			}
		}
		else
		{
			network_event("failed to create a _message_type_server_graceful_game_exit_pregame message");
		}
		break;
	}
	case _network_game_server_state_postgame:
	{
		message_server_graceful_game_exit_postgame graceful_game_exit;
		message_header *message = create_network_game_message(_message_type_server_graceful_game_exit_postgame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (message != NULL)
		{
			if (network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("notified all clients that we are going down");
			}
			else
			{
				network_event("failed to notify all clients that we are going down");
			}
		}
		else
		{
			network_event("failed to create a _message_type_server_graceful_game_exit_postgame message");
		}
		break;
	}
	}

	if (!network_game_server_handle_client_machines(server))
	{
		error(_error_silent, "network_game_server_handle_client_machines() failed inside network_game_server_dispose()");
	}

	for (long machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		network_client_machine *client_machine = &server->client_machines[machine_index];

		network_game_server_client_channel_close(server, client_machine);
		network_game_server_client_channel_delete(server, client_machine);
		network_game_server_invalidate_client_machine(client_machine);
	}

	network_game_server_out_of_band_channel_delete(server);
	Sleep(SERVER_SHUTDOWN_DELAY_MILLISECONDS);
	transport_secure_key_discard(0);
	csmemset(server, 0, sizeof(*server));
	match_assert(THIS_FILE, 309, network_game_server_memory_do_not_use_directly_in_use);

	network_game_server_memory_do_not_use_directly_in_use = false;
	network_event("network server disposed");
}

bool network_game_server_idle(network_game_server *server)
{
	bool success = true;

	if (transport_network_available() || network_game_is_splitscreen_local())
	{
		if (network_game_server_game_is_valid(server))
		{
			if (network_game_server_out_of_band_channel_idle(server))
			{
				success = network_game_server_handle_public_endpoint(server);

				if (success)
				{
					success = network_game_server_handle_client_machines(server);

					if (success)
					{
						switch (server->state)
						{
						case _network_game_server_state_pregame:
							success = network_game_server_idle_pregame_tasks(server);
							break;
						case _network_game_server_state_ingame:
							break;
						case _network_game_server_state_postgame:
							success = network_game_server_idle_postgame_tasks(server);
							break;
						default:
							network_event("unknown server state");
							success = false;
							break;
						}
					}
					else
					{
						network_event("network_game_server_handle_client_machines() failed");
						success = false;
					}
				}
				else
				{
					network_event("network_game_server_handle_public_endpoint() failed");
					success = false;
				}
			}
			else
			{
				network_event("network_game_server_out_of_band_channel_idle() failed");
				success = false;
			}
		}
		else
		{
			network_event("the server's game is invalid");
			success = false;
		}
	}
	else
	{
		error(_error_silent, "network connection went down!");
		success = false;
	}

	return success;
}

bool network_game_server_set_game_name(network_game_server *server, wchar_t *const name)
{
	match_assert(THIS_FILE, 396, server);
	match_assert(THIS_FILE, 397, name);

	ustrnzcpy(server->game.name, name, NUMBEROF(server->game.name));

	return false;
}

wchar_t *network_game_server_get_game_name(network_game_server *server)
{
	match_assert(THIS_FILE, 407, server);

	return server->game.name;
}

word network_game_server_get_state(network_game_server *server, word *progress)
{
	match_assert(THIS_FILE, 416, server);

	if (progress != NULL)
	{
		*progress = 0;
	}

	return server->state;
}

void network_game_server_open_game(network_game_server *server)
{
	match_assert(THIS_FILE, 426, server);

	SET_FLAG(server->flags, _network_game_server_game_open_bit, true);
	network_event("opening game");
}

void network_game_server_close_game(network_game_server *server)
{
	match_assert(THIS_FILE, 437, server);

	SET_FLAG(server->flags, _network_game_server_game_open_bit, false);
	network_event("closing game");
}

bool network_game_server_game_is_open(network_game_server *server)
{
	match_assert(THIS_FILE, 447, server);

	return TEST_FLAG(server->flags, _network_game_server_game_open_bit);
}

bool network_game_server_game_is_valid(network_game_server *server)
{
	match_assert(THIS_FILE, 455, server);

	return TEST_FLAG(server->flags, _network_game_server_game_valid_bit);
}

bool network_game_server_desire_new_client(network_game_server *server, transport_address const *client_address)
{
	bool desired = false;

	match_assert(THIS_FILE, 466, server);
	match_assert(THIS_FILE, 467, transport_address_valid(client_address));

	if (!network_game_server_game_is_open(server))
	{
		network_event("not accepting client '%s' because the game is closed", transport_address_get_string(client_address));
	}
	else if (!transport_address_is_loopback(client_address) && !network_game_should_accept_remote_connections())
	{
		network_event("not accepting remote client '%s' because we are not accepting remote connections", transport_address_get_string(client_address));
	}
	else if (network_game_server_find_free_client_machine(server) == NONE)
	{
		network_event("not accepting client '%s' because the game is full", transport_address_get_string(client_address));
	}
	else
	{
		desired = true;
	}

	return desired;
}

bool network_game_server_add_new_client(network_game_server *server, transport_address const *new_address, network_connection *new_connection, long new_channel_index)
{
	bool success = false;
	long client_machine_index;

	match_assert(THIS_FILE, 499, server);
	match_assert(THIS_FILE, 500, transport_address_valid(new_address));
	match_assert(THIS_FILE, 502, new_channel_index!=NONE);

	client_machine_index = network_game_server_find_free_client_machine(server);

	if (client_machine_index != NONE)
	{
		network_client_machine *client_machine = &server->client_machines[client_machine_index];

		match_assert(THIS_FILE, 513, client_machine_index>=0 && client_machine_index<MAXIMUM_NETWORK_MACHINE_COUNT);
		match_assert(THIS_FILE, 514, client_machine->machine_index==NONE);

		network_game_invalidate_machine(&server->game, (word)client_machine_index);
		client_machine->channel_index = new_channel_index;
		client_machine->machine_index = (short)client_machine_index;
		client_machine->flags = FLAG(_client_machine_connected_bit);
		success = true;
	}
	else
	{
		network_event("network_game_server_add_new_client() failed because there are no free client slots");
	}

	return success;
}

bool network_game_server_remove_client_machine_from_game(network_game_server *server, network_client_machine *client)
{
	long index;
	bool success = false;

	match_assert(THIS_FILE, 543, server);
	match_assert(THIS_FILE, 544, client);

	if (server->state == _network_game_server_state_ingame)
	{
		network_game_server_remove_players_from_machine_ingame(server, client);
	}

	for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
	{
		if (server->game.machines[index].machine_index == client->machine_index)
		{
			if (!network_game_remove_machine(&server->game, &server->game.machines[index]))
			{
				error(_error_silent, "network_game_server_remove_client_machine_from_game() failed to remove the offending machine from the server's copy of the game");
			}
			break;
		}
	}

	for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
	{
		network_client_machine *client_machine = &server->client_machines[index];

		if (client_machine == client)
		{
			network_game_server_client_channel_close(server, client_machine);
			network_game_server_client_channel_delete(server, client_machine);
			network_game_server_invalidate_client_machine(client_machine);
			success = true;
			break;
		}
	}

	if (!success)
	{
		network_event("network_game_server_remove_client_machine_from_game() failed to find the specified machine");
	}

	return success;
}

static void network_game_server_remove_players_from_machine_ingame(network_game_server *server, network_client_machine *client_machine)
{
	network_game_data *game;
	network_player *player;
	long i;

	match_assert(THIS_FILE, 590, _network_game_server_state_ingame == server->state);

	game = &server->game;
	player = NULL;

	for (i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
	{
		if (network_player_is_valid(&game->players[i]) &&
			game->players[i].machine_index == client_machine->machine_index)
		{
			message_server_remove_player_ingame message_packet;
			message_header *message;
			bool success;

			player = &game->players[i];
			message_packet.player = *player;
			message_packet.quit_out_of_game_time = game_time_get() + QUIT_OUT_OF_GAME_DELAY_TICKS;
			error(_error_silent, "sending quit out of game, time = %x", message_packet.quit_out_of_game_time);
			message = create_network_game_message(_message_type_server_remove_player_ingame, &message_packet, sizeof(message_packet));

			if (message != NULL)
			{
				success = network_game_server_send_message_to_all_machines(server, message);

				if (!success)
				{
					network_event("network_game_server_send_message_to_all_machines() failed in network_game_server_handle_message_client_remove_player_request_ingame()");
				}
			}
		}
	}
}

bool network_game_server_remove_machine_from_game(network_game_server *server, network_machine *machine)
{
	bool success = false;

	match_assert(THIS_FILE, 640, server);

	if (machine->machine_index == NONE)
	{
		network_event("network_game_server_remove_machine_from_game called with a machine_index of NONE");
	}

	if (network_machine_is_valid(machine))
	{
		long index;

		for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
		{
			if (server->client_machines[index].machine_index == machine->machine_index)
			{
				success = network_game_server_remove_client_machine_from_game(server, &server->client_machines[index]);

				if (!success)
				{
					network_event("network_game_server_remove_client_machine_from_game() failed in network_game_server_remove_machine_from_game()");
				}
				break;
			}
		}

		if (index == MAXIMUM_NETWORK_MACHINE_COUNT)
		{
			network_event("network_game_server_remove_machine_from_game() failed to find the specified machine");
		}

		if (machine->machine_index != NONE)
		{
			success = network_game_remove_machine(&server->game, machine);

			if (!success)
			{
				network_event("network_game_remove_machine() failed in network_game_server_remove_machine_from_game()");
			}
		}

		if (server->state == _network_game_server_state_pregame)
		{
			bool sent_game_data = network_game_server_send_game_data_pregame(server);

			if (!sent_game_data)
			{
				network_event("network_game_server_remove_machine_from_game() failed to send updated game settings to remaining clients");
			}
		}
	}
	else
	{
		network_event("attempted to remove an invalid machine from the game in network_game_server_remove_machine_from_game()");
		network_event("machine name = <not implemented>");
		network_event("machine index = %x", machine->machine_index);
		network_game_server_dump(server);
	}

	return success;
}

bool network_game_server_start_network_game(network_game_server *server)
{
	bool success = true;

	match_assert(THIS_FILE, 709, server);

	if (!server->sent_start_game_message)
	{
		message_server_begin_game message_packet = { 0 };
		network_game_data game;
		message_header *message;

		csmemcpy(&game, &server->game, sizeof(game));

		if ((message = create_network_game_message(_message_type_server_game_settings_update, &game, sizeof(game))) != NULL &&
			network_game_server_send_message_to_all_machines(server, message) &&
			(message = create_network_game_message(_message_type_server_begin_game, &message_packet, sizeof(message_packet))) != NULL &&
			network_game_server_send_message_to_all_machines(server, message))
		{
			network_event("signalling client machines to begin loading for network game");
			server->sent_start_game_message = true;
			success = true;
		}
		else
		{
			network_event("failed to signal client machines to begin loading for network game");
		}
	}

	server->next_update_number = 0;

	return success;
}

void network_game_server_switch_to_postgame(network_game_server *server)
{
	match_assert(THIS_FILE, 742, server);

	if (server->state == _network_game_server_state_ingame)
	{
		message_server_game_over game_over = { 0 };
		message_header *message;

		server->state = _network_game_server_state_postgame;
		message = create_network_game_message(_message_type_server_game_over, &game_over, sizeof(game_over));

		if (message != NULL)
		{
			if (network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("server sent message_game_over to all clients");
			}
			else
			{
				network_event("failed to signal all client machines to switch to postgame");
			}
		}
		else
		{
			network_event("failed to create a _message_type_server_game_over message");
		}
	}
}

bool network_game_server_reset_to_pregame(network_game_server *server)
{
	bool success = false;
	message_server_switch_to_pregame switch_to_pregame = { 0 };
	message_header *message;
	long i;

	match_assert(THIS_FILE, 779, server);

	csmemset(&server->countdown, 0, sizeof(server->countdown));
	server->next_update_number = 0;
	server->time_of_first_client_loading_completion = 0;
	server->sent_start_game_message = false;
	server->queued_player_valid = false;
	server->game.number_of_games_played++;

	if (server->state == _network_game_server_state_postgame)
	{
		message = create_network_game_message(_message_type_server_switch_to_pregame, &switch_to_pregame, sizeof(switch_to_pregame));

		if (message != NULL && network_game_server_send_message_to_all_machines(server, message))
		{
			network_event("server resetting to pregame");
			game_time_set_paused(true);

			if (server->game.variant.universal_variant.teams)
			{
				for (i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
				{
					if (network_player_is_valid(&server->game.players[i]))
					{
						switch (server->game.players[i].team_index)
						{
						case _multiplayer_team_red:
							server->game.players[i].team_index = _multiplayer_team_blue;
							break;
						case _multiplayer_team_blue:
							server->game.players[i].team_index = _multiplayer_team_red;
							break;
						}
					}
				}
			}

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				server->client_machines[i].flags &= ~FLAG(_client_machine_loaded_bit);
				server->client_machines[i].last_received_update_sequence_number = 0;
				server->client_machines[i].stall_start_time = 0;
			}

			network_game_server_pause_countdown(server, true);

			if (network_game_server_setup_game_from_playlist(server))
			{
				network_game_data game;
				message_header *message;

				csmemcpy(&game, &server->game, sizeof(game));
				message = create_network_game_message(_message_type_server_game_settings_update, &game, sizeof(game));

				if (message != NULL && network_game_server_send_message_to_all_machines(server, message))
				{
					server->state = _network_game_server_state_pregame;
					success = true;
				}
			}
			else
			{
				message_server_graceful_game_exit_pregame graceful_game_exit = { 0 };

				message = create_network_game_message(_message_type_server_graceful_game_exit_pregame, &graceful_game_exit, sizeof(graceful_game_exit));

				if (message != NULL &&
					network_game_server_send_message_to_all_machines(server, message) &&
					network_game_server_handle_client_machines(server))
				{
					network_event("the playlist has ended - server going down");
				}
				else
				{
					network_event("the playlist has ended - server going down, but failed to alert client machines");
				}
			}
		}
		else
		{
			network_event("failed to signal all client machines to switch to pregame");
		}
	}
	else
	{
		success = network_game_server_setup_game_from_playlist(server);

		if (server->game.variant.universal_variant.teams)
		{
			for (i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&server->game.players[i]))
				{
					switch (server->game.players[i].team_index)
					{
					case _multiplayer_team_red:
						server->game.players[i].team_index = _multiplayer_team_blue;
						break;
					case _multiplayer_team_blue:
						server->game.players[i].team_index = _multiplayer_team_red;
						break;
					}
				}
			}
		}
	}

	return success;
}

bool network_game_server_graceful_shutdown(network_game_server *server)
{
	bool success = false;
	message_header *message = NULL;

	match_assert(THIS_FILE, 909, server);

	switch (network_game_server_get_state(server, NULL))
	{
	case _network_game_server_state_pregame:
	{
		message_server_graceful_game_exit_pregame graceful_game_exit = { 0 };

		message = create_network_game_message(_message_type_server_graceful_game_exit_pregame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (message == NULL)
		{
			network_event("failed to create a message_server_graceful_game_exit_pregame");
		}
		break;
	}
	case _network_game_server_state_postgame:
	{
		message_server_graceful_game_exit_postgame graceful_game_exit = { 0 };

		message = create_network_game_message(_message_type_server_graceful_game_exit_postgame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (message == NULL)
		{
			network_event("failed to create a message_server_graceful_game_exit_postgame");
		}
		break;
	}
	}

	if (message != NULL)
	{
		success = network_game_server_send_message_to_all_machines(server, message);

		if (success == true)
		{
			network_event("server closing down; all client machines were properly informed");
		}
		else
		{
			network_event("server going down, but failed to properly inform all client machines");
		}
	}

	return success;
}

bool network_game_server_client_machine_is_joined_to_game(network_game_server *server, network_client_machine *machine)
{
	match_assert(THIS_FILE, 955, server);
	match_assert(THIS_FILE, 956, machine);

	return TEST_FLAG(machine->flags, _client_machine_joined_bit);
}

bool network_game_server_accept_client_machine_into_game(network_game_server *server, network_client_machine *machine)
{
	long i;
	bool success = false;

	match_assert(THIS_FILE, 968, server);
	match_assert(THIS_FILE, 969, machine);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->game.machines[i]))
		{
		}
		else
		{
			network_machine new_machine;

			csmemcpy(&new_machine, &server->game.machines[i], sizeof(new_machine));
			new_machine.machine_index = (char)i;
			success = network_game_add_machine(&server->game, &new_machine);

			if (success == true)
			{
				transport_address address = { 0 };

				machine->machine_index = (short)i;
				machine->flags |= FLAG(_client_machine_joined_bit);
				network_game_server_client_channel_get_remote_address(server, machine, &address);

				if (transport_address_is_loopback(&address))
				{
					SET_FLAG(machine->flags, _client_machine_local_bit, true);
					network_event("server added local machine to the game at machine index #%d", i);
				}
				else
				{
					network_event("server added machine @ %s to the game at machine index #%d", transport_address_get_string(&address), i);
				}
			}
			else
			{
				network_event("network_game_add_machine() failed in network_game_server_accept_client_machine_into_game()");
			}
			break;
		}
	}

	if (i == MAXIMUM_NETWORK_MACHINE_COUNT)
	{
		network_event("network_game_server_accept_client_machine_into_game() failed to find an available opening for the new machine");
	}

	return success;
}

void get_unique_random_name(network_game_server *server, network_player *player)
{
	wchar_t name[MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH];
	bool unique = false;
	long attempts = 0;

	ustrnzcpy(name, L"", NUMBEROF(name));

	do
	{
		long duplicate_count;
		long player_index;

		if (!network_get_random_player_name(name, NUMBEROF(name)))
		{
			error(_error_silent, "### WARNING get_unique_random_name: couldn't generate a random player name");
			break;
		}

		for (player_index = duplicate_count = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
		{
			if (network_player_is_valid(&server->game.players[player_index]) &&
				ustrcmp(server->game.players[player_index].name, name) == 0)
			{
				duplicate_count++;
			}
		}

		attempts++;
		unique = duplicate_count == 0;
	}
	while (!unique && attempts < MAXIMUM_RANDOM_NAME_ATTEMPTS);

	if (!unique)
	{
		error(_error_silent, "### WARNING get_unique_random_name: unable to find a unique random player name after 100 attempts");
	}

	ustrnzcpy(player->name, name, NUMBEROF(player->name));
}

void get_unique_random_color(network_game_server *server, network_player *player)
{
	bool unique = false;
	long retries = 0;
	long good_color_retries = 10;
	long color_index;

	do
	{
		long player_index;

		if (retries < good_color_retries)
		{
			color_index = player_profile_get_random_good_color();
		}
		else
		{
			color_index = player_profile_get_random_color();
		}

		unique = true;

		for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
		{
			if (network_player_is_valid(&server->game.players[player_index]) &&
				server->game.players[player_index].primary_color_index == color_index)
			{
				unique = false;
				break;
			}
		}

		retries++;
	}
	while (!unique);

	player->primary_color_index = (char)color_index;
}

bool network_game_server_add_player_to_game(network_game_server *server, network_client_machine *machine, network_player *player, bool *game_updated)
{
	static long next_team_index = 0;
	bool success = false;

	match_assert(THIS_FILE, 1137, server);
	match_assert(THIS_FILE, 1138, machine);
	match_assert(THIS_FILE, 1139, player);
	match_assert(THIS_FILE, 1140, game_updated);

	*game_updated = false;

	if (network_game_find_player(&server->game, player) != NONE)
	{
		success = true;
	}
	else if (machine->machine_index == player->machine_index)
	{
		player->team_index = (char)next_team_index;
		next_team_index = (next_team_index + 1) % NUMBER_OF_NETWORK_GAME_TEAMS;

		if (player->name[0] == 0)
		{
			get_unique_random_name(server, player);
		}

		if (!is_name_unique(server, player))
		{
			get_unique_random_name(server, player);
		}

		if (player->primary_color_index == NONE)
		{
			get_unique_random_color(server, player);
		}

		success = network_game_add_player(&server->game, player);

		if (success == true)
		{
			success = true;
			*game_updated = true;
			network_event("server added player from machine #%d at controller index #%d to the game", player->machine_index, player->machine_controller_index);
		}
		else
		{
			network_event("network_game_add_player() failed in network_game_server_add_player_to_game()");
		}
	}
	else
	{
		network_event("client machine tried to add a player with a non-matching machine identifier");
	}

	return success;
}

static bool is_name_unique(network_game_server *server, network_player *player)
{
	wchar_t const *test_name = L"";
	long duplicate_count;
	long player_index;

	test_name = player->name;

	for (player_index = duplicate_count = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
	{
		if (network_player_is_valid(&server->game.players[player_index]) &&
			ustrcmp(server->game.players[player_index].name, test_name) == 0)
		{
			return false;
		}
	}

	return true;
}

bool network_game_server_remove_player_from_game(network_game_server *server, network_client_machine *machine, network_player *player)
{
	bool success = false;

	match_assert(THIS_FILE, 1201, server);
	match_assert(THIS_FILE, 1202, machine);
	match_assert(THIS_FILE, 1203, player);

	if (machine->machine_index == player->machine_index)
	{
		success = network_game_remove_player(&server->game, player);

		if (success == true)
		{
			network_event("server removed player from machine #%d at controller index #%d from the game", player->machine_index, player->machine_controller_index);
		}
		else
		{
			network_event("network_game_remove_player() failed in network_game_server_remove_player_from_game()");
		}
	}
	else
	{
		network_event("client machine tried to remove a player with a non-matching machine identifier");
	}

	return success;
}

bool network_game_server_adjust_machine_settings(network_game_server *server, network_client_machine *machine, network_machine *machine_description)
{
	bool success = false;

	match_assert(THIS_FILE, 1232, server && machine && machine_description);

	if (machine->machine_index == machine_description->machine_index)
	{
		success = network_game_update_machine(&server->game, machine_description);

		if (success == true)
		{
			network_event("server updated machine #%d settings", machine_description->machine_index);
		}
		else
		{
			network_event("network_game_update_machine() failed in network_game_server_adjust_machine_settings()");
		}
	}
	else
	{
		network_event("client machine tried to update itself with a non-matching machine identifier");
	}

	return success;
}

void network_game_server_all_machines_have_loaded(network_game_server *server)
{
	network_event("all machines have successfully loaded");
	server->state = _network_game_server_state_ingame;
	server->time_of_first_client_loading_completion = 0;
	match_vassert(THIS_FILE, 1262, network_game_client_has_loaded_game(global_network_game_client_get()), "server has not loaded the game");
}

void network_game_server_client_machine_game_loading_complete(network_game_server *server, network_client_machine *machine)
{
	bool all_machines_loaded = true;
	long i;

	match_assert(THIS_FILE, 1274, server);
	match_assert(THIS_FILE, 1275, machine);

	machine->flags |= FLAG(_client_machine_loaded_bit);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->client_machines[i]) &&
			!TEST_FLAG(server->client_machines[i].flags, _client_machine_loaded_bit))
		{
			network_event("still waiting on machine #%d to finish loading", server->client_machines[i].machine_index);
			all_machines_loaded = false;
		}
	}

	if (all_machines_loaded == true)
	{
		network_game_server_all_machines_have_loaded(server);
	}

	if (server->time_of_first_client_loading_completion == 0)
	{
		server->time_of_first_client_loading_completion = system_milliseconds();
	}
}

void network_game_server_client_machine_is_precached(network_game_server *server, network_client_machine *machine, char *map_name)
{
	if (strcmp(server->game.map_name, map_name) == 0)
	{
		SET_FLAG(machine->flags, _client_machine_precached_bit, true);
	}
}

void network_game_server_handle_client_update_packet(network_game_server *server, network_client_machine *machine, message_client_game_update *message_packet)
{
	match_assert(THIS_FILE, 1321, server);
	match_assert(THIS_FILE, 1322, machine);
	match_assert(THIS_FILE, 1323, message_packet);

	if (TEST_FLAG(message_packet->bits, _client_update_out_of_sync_bit) != false)
	{
		network_event("client machine #%d is out of sync @ game tick #%ld; switching to post-game", machine->machine_index, game_time_get());
#ifdef _XBOX
		random_seed_debug_out_of_sync();
#endif
		game_engine_switch_to_postgame();
	}
	else if ((message_packet->bits & CLIENT_UPDATE_NUMBER_MASK) < machine->last_received_update_sequence_number)
	{
		network_event("received an outdated client update packet; ignoring (#%d / #%d)", message_packet->bits & CLIENT_UPDATE_NUMBER_MASK, machine->last_received_update_sequence_number);
	}
	else if (message_packet->player_count < 0 || message_packet->player_count > MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		network_event("client update packet from machine #%d had a bad player count %d; ignoring", machine->machine_index, message_packet->player_count);
	}
	else
	{
		player_action_collection actions = { 0 };
		long player_index;

		for (player_index = 0; player_index < message_packet->player_count; player_index++)
		{
			actions.actions[player_index] = message_packet->action_update[player_index];
		}

		update_server_handle_client_update(machine->machine_index, &actions);
		machine->last_received_update_sequence_number = message_packet->bits & CLIENT_UPDATE_NUMBER_MASK;
	}
}

bool network_game_server_switch_machine_from_postgame_to_pregame(network_game_server *server, network_client_machine *machine)
{
	bool success = true;

	match_assert(THIS_FILE, 1363, server && machine);

	network_event("machine #%d has successfully switched to pregame", machine->machine_index);
	machine->flags &= ~FLAG(_client_machine_loaded_bit);

	return success;
}

void network_game_server_update_ticks(network_game_server *server, short tick_count)
{
	match_assert(THIS_FILE, 1375, server);

	switch (network_game_server_get_state(server, NULL))
	{
	case _network_game_server_state_ingame:
	{
		while (tick_count-- > 0)
		{
			long update_number = server->next_update_number++;
			game_update update;
			message_server_game_update game_update;
			message_header *message;
			long i;

			update_server_next_update();
			update_server_build_server_update(NONE, &update, &update_number);
			game_update.update_number = update_number;
			game_update.debug_random_seed = get_random_seed();
			game_update.debug_game_time = game_time_get();

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				game_update.client_update_numbers[i] = server->client_machines[i].last_received_update_sequence_number;
			}

			game_update.player_count = update.number_of_actions;
			csmemcpy(game_update.action_update, update.actions, update.number_of_actions * sizeof(update.actions[0]));
			message = create_network_game_message(_message_type_server_game_update, &game_update, sizeof(game_update));

			if (message != NULL && !network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("server failed to send game update message to all machines; client machine may be out of sync");
			}
		}

		if (server->queued_player_valid)
		{
			network_client_machine *machine = NULL;
			long i;
			bool game_updated;

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				if (server->client_machines[i].machine_index == server->queued_player.machine_index)
				{
					machine = &server->client_machines[i];
					break;
				}
			}

			if (machine != NULL &&
				network_game_server_add_player_to_game(server, machine, &server->queued_player, &game_updated))
			{
				if (game_updated && !network_game_server_send_player_joined_info_ingame(server, &server->queued_player))
				{
					network_event("network_game_server_send_player_joined_info_ingame() failed in network_game_server_handle_message_client_add_player_request_ingame()");
				}
			}
			else
			{
				network_event("server failed to add a network player in-game");
			}

			server->queued_player_valid = false;
		}
		break;
	}
	case _network_game_server_state_postgame:
		game_engine_update();
		break;
	}
}

void network_game_server_stalled_on_client(network_game_server *server, bool stalled)
{
	long machine_index;

	match_assert(THIS_FILE, 1463, server);

	if (stalled)
	{
		unsigned long oldest_update_number = LONG_MAX;
		long culprit = NONE;

		for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
		{
			if (client_machine_is_valid(&server->client_machines[machine_index]) &&
				server->client_machines[machine_index].last_received_update_sequence_number < oldest_update_number)
			{
				oldest_update_number = server->client_machines[machine_index].last_received_update_sequence_number;
				culprit = machine_index;
			}
		}

		match_assert(THIS_FILE, 1482, culprit != NONE);

		if (server->client_machines[culprit].stall_start_time != 0)
		{
			if (!network_globals.disable_timeout &&
				system_milliseconds() - server->client_machines[culprit].stall_start_time >= CLIENT_STALL_TIMEOUT_MILLISECONDS)
			{
				char ascii_name[MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH];
				bool removed;

				network_event("forcibly removing client system '%s' due to timeout in-game",
					wide_to_ascii(server->game.machines[server->client_machines[culprit].machine_index].name, ascii_name, sizeof(ascii_name)) ? ascii_name : "<unknown name>");
				removed = network_game_server_remove_client_machine_from_game(server, &server->client_machines[culprit]);
				match_assert(THIS_FILE, 1502, removed);
			}
		}
		else
		{
			server->client_machines[culprit].stall_start_time = system_milliseconds();
		}

		for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
		{
			if (machine_index != culprit)
			{
				server->client_machines[machine_index].stall_start_time = 0;
			}
		}
	}
	else
	{
		for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
		{
			server->client_machines[machine_index].stall_start_time = 0;
		}
	}
}

void network_game_server_queue_player_for_addition(network_game_server *server, network_player *player)
{
	match_assert(THIS_FILE, 1532, server && player);

	if (!server->queued_player_valid && network_player_is_valid(player))
	{
		csmemcpy(&server->queued_player, player, sizeof(server->queued_player));
		server->queued_player_valid = true;
	}
}

void network_game_server_begin_game_start_countdown(network_game_server *server, unsigned long time_remaining)
{
	match_assert(THIS_FILE, 1547, server);

	if (!server->countdown.active && !server->countdown.paused)
	{
		countdown_timer_set_time_remaining(&server->countdown.timer, time_remaining);
		server->countdown.adjusted_this_tick = false;
		server->countdown.active = true;
		network_event("server game start countdown started");
	}
}

bool server_needs_more_teams(network_game_server *server)
{
	bool needs_more_teams = false;

	if (server->game.variant.universal_variant.teams)
	{
		short team_player_count[NUMBER_OF_NETWORK_GAME_TEAMS] = { 0 };
		long i;

		for (i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&server->game.players[i]) &&
				server->game.players[i].team_index >= 0 &&
				server->game.players[i].team_index < NUMBER_OF_NETWORK_GAME_TEAMS)
			{
				team_player_count[server->game.players[i].team_index] = team_player_count[server->game.players[i].team_index] + 1;
			}
		}

		for (i = 0; i < NUMBER_OF_NETWORK_GAME_TEAMS; i++)
		{
			if (team_player_count[i] == 0)
			{
				needs_more_teams = true;
				break;
			}
		}
	}

	return needs_more_teams;
}

bool server_has_a_player_on_each_machine(network_game_server *server)
{
	bool result = true;
	long machine_index;

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		bool machine_valid = client_machine_is_valid(&server->client_machines[machine_index]);

		if (machine_valid)
		{
			bool has_player = false;
			long player_index;

			for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
			{
				if (network_player_is_valid(&server->game.players[player_index]) &&
					server->game.players[player_index].machine_index == server->client_machines[machine_index].machine_index)
				{
					has_player = true;
				}
			}

			if (!has_player)
			{
				result = false;
				break;
			}
		}
	}

	return result;
}

bool server_has_enough_machines(network_game_server *server)
{
	bool has_enough_machines;
	long required_machines = network_game_is_splitscreen_local() ? 1 : 2;
	long machine_count = 0;
	long machine_index;

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		bool machine_valid = client_machine_is_valid(&server->client_machines[machine_index]);

		if (machine_valid)
		{
			machine_count++;
		}
	}

	has_enough_machines = machine_count >= required_machines;

	return has_enough_machines;
}

bool server_ok_to_countdown(network_game_server *server)
{
	bool result = true;

	result = result && server_has_enough_machines(server);
	result = result && server_has_a_player_on_each_machine(server);
	result = result && !server_needs_more_teams(server);
	result = result && server->game.player_count >= server->game.minimum_players;

	return result;
}

void network_game_server_update_countdown(network_game_server *server, short countdown_event)
{
	match_assert(THIS_FILE, 1676, server && server->state == _network_game_server_state_pregame);

	if (!server->countdown.paused)
	{
		bool ok_to_countdown = server_ok_to_countdown(server);

		if (ok_to_countdown || countdown_event == _game_start_request_defer_countdown)
		{
			if (server->countdown.active == true)
			{
				if (!server->countdown.adjusted_this_tick)
				{
					switch (countdown_event)
					{
					case _game_start_request_delay_countdown:
						server->countdown.adjusted_this_tick = true;
						countdown_timer_increment(&server->countdown.timer, COUNTDOWN_ADJUSTMENT_MILLISECONDS, GAME_START_COUNTDOWN_MILLISECONDS);
						break;
					case _game_start_request_speed_countdown:
						server->countdown.adjusted_this_tick = true;

						if (countdown_timer_get_time_remaining(&server->countdown.timer) > MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS)
						{
							countdown_timer_decrement(&server->countdown.timer, COUNTDOWN_ADJUSTMENT_MILLISECONDS);

							if (countdown_timer_get_time_remaining(&server->countdown.timer) < MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS)
							{
								countdown_timer_set_time_remaining(&server->countdown.timer, MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS);
							}
						}
						break;
					case _game_start_request_defer_countdown:
						server->countdown.adjusted_this_tick = true;
						server->countdown.active = false;
						break;
					case _game_start_request_start_now:
						server->countdown.adjusted_this_tick = true;
						countdown_timer_set_time_remaining(&server->countdown.timer, 0);
						break;
					}
				}
			}
			else if (countdown_event == _game_start_request_start_now)
			{
				countdown_timer_set_time_remaining(&server->countdown.timer, 0);
				server->countdown.active = true;
				server->countdown.adjusted_this_tick = false;
			}
			else if (!network_game_should_accept_remote_connections() ||
				network_game_server_number_of_machines_connected(server) > 1)
			{
				long countdown_time;

				if (network_game_is_splitscreen_local())
				{
					countdown_time = SPLITSCREEN_GAME_START_COUNTDOWN_MILLISECONDS;
				}
				else
				{
					countdown_time = GAME_START_COUNTDOWN_MILLISECONDS;
				}

				server->countdown.active = true;
				countdown_timer_set_time_remaining(&server->countdown.timer, countdown_time);
				server->countdown.adjusted_this_tick = false;
				server->countdown.last_message_time = 0;
			}
		}
	}
}

void network_game_server_invalidate_network_machine(network_machine *machine)
{
	match_assert(THIS_FILE, 1765, machine);

	csmemset(machine, 0, sizeof(*machine));
	machine->machine_index = NONE;
}

void network_game_generate_join_game_token(byte *const join_token)
{
	char const join_token_seed[19] = { 'm', 'e', 's', 's', 'a', 'g', 'e', ' ', 'i', 'n', ' ', 'a', ' ', 'b', 'o', 't', 't', 'l', 'e' };

	match_assert(THIS_FILE, 1782, join_token);

	/* an original bug: the size is that of the pointer */
	csmemset(join_token, 0, sizeof(join_token));
	csmemcpy(join_token, join_token_seed, MIN(NETWORK_JOIN_GAME_TOKEN_SIZE, sizeof(join_token_seed)));
}

void network_game_server_get_nonce(network_game_server *server, s_transport_secure_nonce *nonce)
{
	match_assert(THIS_FILE, 1818, server);
	match_assert(THIS_FILE, 1819, nonce);

	*nonce = server->nonce;
}

network_machine *network_game_server_get_client_machine(network_game_server *server, network_client_machine *client_machine)
{
	network_machine *machine;

	match_assert(THIS_FILE, 1832, server && client_machine);
	match_assert(THIS_FILE, 1833, client_machine->machine_index<MAXIMUM_NETWORK_MACHINE_COUNT);

	machine = &server->game.machines[client_machine->machine_index];
	match_vassert(THIS_FILE, 1837, network_machine_is_valid(machine), "network_machine_is_valid(machine)");

	return machine;
}

void network_game_server_get_client_machine_address(network_game_server *server, network_client_machine *client_machine, transport_address *address)
{
	network_game_server_client_channel_get_remote_address(server, client_machine, address);
}

network_client_machine *network_game_server_get_client_machine_at_index(network_game_server *server, int index)
{
	match_assert(THIS_FILE, 1855, server && (index<MAXIMUM_NETWORK_MACHINE_COUNT));

	return &server->client_machines[index];
}

network_client_machine *network_game_server_get_client_machine_at_address(network_game_server *server, transport_address const *client_address)
{
	network_client_machine *result = NULL;
	long i;

	match_assert(THIS_FILE, 1867, server && client_address);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_client_machine *client_machine = &server->client_machines[i];

		if (client_machine_is_valid(client_machine))
		{
			transport_address address;

			network_game_server_client_channel_get_remote_address(server, client_machine, &address);

			if (transport_address_equivalent(client_address, &address, false))
			{
				result = client_machine;
				break;
			}
		}
	}

	if (result == NULL)
	{
		network_event("no machine found @ address %s", transport_address_get_string(client_address));
	}

	return result;
}

network_client_machine *network_game_server_get_client_machine_at_connection(network_game_server *server, network_connection const *connection, long channel_index)
{
	network_client_machine *result = NULL;
	long i;

	match_assert(THIS_FILE, 1902, server);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_client_machine *client_machine = &server->client_machines[i];

		if (client_machine_is_valid(client_machine))
		{
			bool found = channel_index == client_machine->channel_index;

			if (found)
			{
				result = client_machine;
				break;
			}
		}
	}

	if (result == NULL)
	{
		network_event("no machine found @ connection %x/%d", connection, channel_index);
	}

	return result;
}

network_game_data *network_game_server_get_game(network_game_server *server)
{
	match_assert(THIS_FILE, 1937, server);

	return &server->game;
}

unsigned long network_game_server_get_oldest_client_update_received(network_game_server *server)
{
	unsigned long oldest_update = LONG_MAX;
	long index;

	match_assert(THIS_FILE, 1948, server);

	for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
	{
		if (client_machine_is_valid(&server->client_machines[index]))
		{
			oldest_update = MIN(oldest_update, server->client_machines[index].last_received_update_sequence_number);
		}
	}

	return oldest_update;
}

bool network_game_server_game_can_start(network_game_server *server)
{
	match_assert(THIS_FILE, 1963, server);

	return server->state == _network_game_server_state_pregame && server->game.player_count >= server->game.minimum_players;
}

void network_game_server_pause_countdown(network_game_server *server, bool pause)
{
	match_assert(THIS_FILE, 1973, server);

	if (pause == true)
	{
		csmemset(&server->countdown, 0, sizeof(server->countdown));
	}

	server->countdown.paused = pause;
}

void network_game_server_change_map_name(network_game_server *server, char const *map_name)
{
	long machine_index;

	match_assert(THIS_FILE, 1988, server && map_name && (map_name[0] != '\0'));
	match_assert(THIS_FILE, 1989, server->state == _network_game_server_state_pregame);

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		network_client_machine *client_machine = &server->client_machines[machine_index];

		if (client_machine_is_valid(client_machine))
		{
			SET_FLAG(client_machine->flags, _client_machine_precached_bit, false);
		}
	}

	csstrnzcpy(server->game.map_name, map_name, sizeof(server->game.map_name));

	if (!network_game_server_send_game_data_pregame(server))
	{
		network_event("network_game_server_change_map_name() failed to send updated game settings to clients");
	}
}

void network_game_server_change_game_variant(network_game_server *server, game_variant *variant)
{
	match_assert(THIS_FILE, 2020, server && variant);
	match_assert(THIS_FILE, 2021, server->state == _network_game_server_state_pregame);

	csmemcpy(&server->game.variant, variant, sizeof(server->game.variant));

	if (!network_game_server_send_game_data_pregame(server))
	{
		network_event("network_game_server_change_game_variant() failed to send updated game settings to clients");
	}
}

bool network_game_server_build_rejection_message(long message_buffer_size, long *message_length, void *message_buffer)
{
	message_server_machine_rejected rejection = { _rejection_code_game_is_full };
	bool success = false;
	message_header *message;

	match_assert(THIS_FILE, 2043, message_length);
	match_assert(THIS_FILE, 2044, message_buffer);

	message = create_network_game_message(_message_type_server_machine_rejected, &rejection, sizeof(rejection));

	if (message != NULL)
	{
		long length = GET_MESSAGE_SIZE(*message);

		match_assert(THIS_FILE, 2050, message_buffer_size>=length);
		byte_swap_message_header(message, _byte_order_network);
		csmemcpy(message_buffer, message, length);
		*message_length = length;
		success = true;
	}

	return success;
}

bool network_game_server_send_message_to_all_machines(network_game_server *server, unsigned short *message)
{
	bool success = true;
	long i;

	match_assert(THIS_FILE, 2069, server && message);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_client_machine *client_machine = &server->client_machines[i];

		if (network_game_server_client_machine_is_joined_to_game(server, client_machine) &&
			network_game_server_client_channel_connected(server, client_machine))
		{
			byte message_buffer[MAXIMUM_SERVER_MESSAGE_SIZE];

			match_assert(THIS_FILE, 2082, GET_MESSAGE_SIZE(*message)<=sizeof(message_buffer));
			csmemcpy(message_buffer, message, GET_MESSAGE_SIZE(*message));

			if (!network_game_server_send_message_to_machine(server, client_machine, (message_header *)message_buffer))
			{
				network_event("network_game_server_send_message_to_machine() failed in network_game_server_send_message_to_all_machines()");
				success = false;
				break;
			}
		}
	}

	return success;
}

bool network_game_server_send_message_to_machine(network_game_server *server, network_client_machine *client_machine, unsigned short *message)
{
	match_assert(THIS_FILE, 2102, server);
	match_assert(THIS_FILE, 2103, client_machine);
	match_assert(THIS_FILE, 2104, message);

	return network_game_server_client_channel_send_reliable(server, client_machine, message);
}

bool network_game_server_send_message_unreliable(network_game_server *server, transport_address const *address, unsigned short *message)
{
	match_assert(THIS_FILE, 2114, server);
	match_assert(THIS_FILE, 2115, address);
	match_assert(THIS_FILE, 2116, message);

	return network_game_server_out_of_band_channel_send_unreliable(server, address, message);
}

/* ---------- private code */

static long network_game_server_find_free_client_machine(network_game_server *server)
{
	long result = NONE;
	long i;

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (server->client_machines[i].machine_index == NONE)
		{
			result = i;
			break;
		}
	}

	return result;
}

static bool network_game_server_handle_public_endpoint(network_game_server *server)
{
	byte datagram_buffer[MAXIMUM_SERVER_DATAGRAM_SIZE];
	message_header *message = (message_header *)datagram_buffer;
	bool success = true;
	transport_address source_address;
	word datagram_size;

	match_assert(THIS_FILE, 2151, server);

	while (network_game_server_out_of_band_channel_read(server, message, sizeof(datagram_buffer), &datagram_size, &source_address))
	{
		if (!network_game_server_handle_datagram(server, message, (short)datagram_size, &source_address))
		{
			network_event("network_game_server_handle_datagram() failed in network_game_server_handle_public_endpoint()");
			success = false;
			break;
		}
	}

	return success;
}

static void network_game_server_invalidate_client_machine(network_client_machine *client_machine)
{
	match_assert(THIS_FILE, 2170, client_machine);

	client_machine->channel_index = NONE;
	client_machine->channel_lost = false;
	client_machine->last_received_update_sequence_number = 0;
	client_machine->stall_start_time = 0;
	client_machine->machine_index = NONE;
	client_machine->flags = 0;
}

static bool network_game_server_handle_client_machines(network_game_server *server)
{
	bool success = true;
	long i;

	match_assert(THIS_FILE, 2193, server);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_client_machine *client_machine = &server->client_machines[i];

		if (client_machine->machine_index != NONE)
		{
			bool remove_client = false;

			if (network_game_server_client_channel_exists(server, client_machine) &&
				network_game_server_client_channel_idle(server, client_machine) &&
				network_game_server_client_channel_connected(server, client_machine) &&
				!client_machine->channel_lost)
			{
				byte message_buffer[MAXIMUM_CLIENT_MESSAGE_SIZE];
				message_header *message = (message_header *)message_buffer;
				word message_size;

				while (network_game_server_client_channel_read(server, client_machine, message, sizeof(message_buffer), &message_size))
				{
					if (!network_game_server_handle_client_message(server, client_machine, message, (short)message_size))
					{
						network_event("network_game_server_handle_client_message() failed in network_game_server_handle_client_machines()");
						remove_client = true;
						break;
					}
				}
			}
			else
			{
				network_event("client %d connection died", client_machine->machine_index);
				remove_client = true;
			}

			if (remove_client)
			{
				if (TEST_FLAG(client_machine->flags, _client_machine_local_bit))
				{
					network_event("server is removing local client from game, tearing down server also");
					success = false;
				}
				else if (network_game_server_remove_machine_from_game(server, network_game_server_get_client_machine(server, client_machine)))
				{
					network_event("client machine removed from game");
				}
				else if (network_game_server_remove_client_machine_from_game(server, client_machine))
				{
					network_event("client machine directly removed from game");
				}
				else
				{
					network_event("failed to remove client machine from game");
					success = false;
					break;
				}
			}
		}
	}

	return success;
}

static bool network_game_server_idle_postgame_tasks(network_game_server *server)
{
	unsigned long now = system_milliseconds();
	bool success = true;

	if (now > server->time_of_last_keep_alive + KEEP_ALIVE_INTERVAL_MILLISECONDS)
	{
		message_server_postgame_keep_alive keep_alive = { 0 };
		message_header *message = create_network_game_message(_message_type_server_postgame_keep_alive, &keep_alive, sizeof(keep_alive));

		if (message != NULL)
		{
			network_game_server_send_message_to_all_machines(server, message);
			server->time_of_last_keep_alive = now;
		}
	}

	return success;
}

static bool network_game_server_idle_pregame_tasks(network_game_server *server)
{
	long now = system_milliseconds();
	bool success = true;

	if (!server->sent_start_game_message)
	{
		long machine_index;

		for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
		{
			network_client_machine *client_machine = &server->client_machines[machine_index];

			if (client_machine->machine_index != NONE && !network_game_server_client_channel_connected(server, client_machine))
			{
				network_event("booting dead client machine %d", machine_index);
				network_game_server_remove_client_machine_from_game(server, client_machine);
			}
		}

		if (server->countdown.active == true)
		{
			bool send_countdown_update = false;
			bool ok_to_countdown = server_ok_to_countdown(server);

			if (!ok_to_countdown)
			{
				csmemset(&server->countdown, 0, sizeof(server->countdown));
				send_countdown_update = true;
			}
			else if (countdown_timer_get_time_remaining(&server->countdown.timer) == 0 &&
				network_game_server_have_all_machines_have_precached(server) &&
				!server->countdown.paused)
			{
				network_game_server_close_game(server);
				success = network_game_server_start_network_game(server);

				if (success != true)
				{
					network_event("network_game_server_start_network_game() failed");
				}
			}
			else if ((long)(now - server->countdown.last_message_time) > COUNTDOWN_MESSAGE_INTERVAL_MILLISECONDS)
			{
				send_countdown_update = true;
			}

			if (send_countdown_update == true)
			{
				message_server_pregame_countdown countdown;
				message_header *message;

				server->countdown.adjusted_this_tick = false;

				if (ok_to_countdown)
				{
					long time_remaining = countdown_timer_get_time_remaining(&server->countdown.timer);

					countdown.seconds_to_game_start = (short)(time_remaining / MILLISECONDS_PER_SECOND);
				}
				else
				{
					countdown.seconds_to_game_start = NONE;
				}

				message = create_network_game_message(_message_type_server_pregame_countdown, &countdown, sizeof(countdown));

				if (message != NULL)
				{
					if (network_game_server_send_message_to_all_machines(server, message))
					{
						server->countdown.last_message_time = now;
					}
					else
					{
						network_event("failed to send a message_server_pregame_countdown to all clients");
					}
				}
			}
		}
		else if (now > (long)(server->time_of_last_keep_alive + KEEP_ALIVE_INTERVAL_MILLISECONDS))
		{
			message_server_pregame_keep_alive keep_alive = { 0 };
			message_header *message = create_network_game_message(_message_type_server_pregame_keep_alive, &keep_alive, sizeof(keep_alive));

			network_game_server_send_message_to_all_machines(server, message);
			server->time_of_last_keep_alive = now;
		}
	}
	else if (server->time_of_first_client_loading_completion != 0 &&
		!network_globals.disable_timeout &&
		system_milliseconds() - server->time_of_first_client_loading_completion >= LEVEL_LOADING_TIMEOUT_MILLISECONDS)
	{
		long machine_index;

		for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
		{
			if (TEST_FLAG(server->client_machines[machine_index].flags, _client_machine_connected_bit) &&
				!TEST_FLAG(server->client_machines[machine_index].flags, _client_machine_loaded_bit))
			{
				char ascii_name[MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH];
				bool removed;

				network_event("forcibly removing client system '%s' due to timeout while loading for game",
					wide_to_ascii(server->game.machines[server->client_machines[machine_index].machine_index].name, ascii_name, sizeof(ascii_name)) ? ascii_name : "<unknown name>");
				removed = network_game_server_remove_client_machine_from_game(server, &server->client_machines[machine_index]);
				match_assert(THIS_FILE, 2437, removed);
			}
		}

		network_game_server_all_machines_have_loaded(server);
	}

	return success;
}

static bool network_game_server_have_all_machines_have_precached(network_game_server *server)
{
	bool all_machines_have_precached = true;
	long i;

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_client_machine *client_machine = &server->client_machines[i];

		if (client_machine_is_valid(client_machine))
		{
			bool client_has_precached = TEST_FLAG(server->client_machines[i].flags, _client_machine_precached_bit);

			if (!client_has_precached)
			{
				all_machines_have_precached = false;
				break;
			}
		}
	}

	return all_machines_have_precached;
}

static bool network_game_server_setup_game_from_playlist(network_game_server *server)
{
	bool succeeded = false;
	char const *user_selected_map;

	match_assert(THIS_FILE, 2457, server);

	network_event("setting up a net game");
	user_selected_map = multiplayer_level_number_to_path(0);
	match_assert(THIS_FILE, 2470, user_selected_map);

	csstrnzcpy(server->game.map_name, user_selected_map, sizeof(server->game.map_name));

	wchar_t local_machine_name[MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH] = L"<unknown>";

	network_get_machine_name(local_machine_name, NUMBEROF(local_machine_name));
	ustrnzcpy(server->game.name, local_machine_name, NUMBEROF(server->game.name));
	server->game.minimum_players = MINIMUM_NUMBER_OF_SERVER_PLAYERS;
	server->game.maximum_players = NETWORK_GAME_MAXIMUM_PLAYER_COUNT;

	if (server->game.variant.universal_variant.teams)
	{
		server->game.maximum_teams = NUMBER_OF_NETWORK_GAME_TEAMS;
	}
	else
	{
		server->game.maximum_teams = 1;
	}

	network_game_server_open_game(server);
	succeeded = true;

	return succeeded;
}

static short network_game_server_number_of_machines_connected(network_game_server *server)
{
	short client_machine_count = 0;
	long machine_index;

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		network_client_machine *client_machine = &server->client_machines[machine_index];

		if (client_machine->machine_index != NONE && network_game_server_client_channel_exists(server, client_machine))
		{
			client_machine_count = client_machine_count + 1;
		}
	}

	return client_machine_count;
}

static void network_game_server_dump(network_game_server *server)
{
	long machine_index;

	network_event("*************BEGIN*************");
	network_event("\tstate %x", server->state);
	network_event("\tflags %x", server->flags);
	dump_network_game_data("\t", &server->game);
	network_event("client_machines:");

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		network_client_machine *client_machine = &server->client_machines[machine_index];
		char *connection_status = "no connection";

		if (network_game_server_client_channel_connected(server, client_machine))
		{
			connection_status = "(connected)";
		}
		else if (network_game_server_client_channel_exists(server, client_machine))
		{
			connection_status = "(dead)";
		}
		else
		{
			connection_status = "(no connection)";
		}

		network_event("\tclient %d", machine_index);
		network_event("\t\tconnection %s", connection_status);
		network_event("\t\tlast_received_update_sequence_number %d", client_machine->last_received_update_sequence_number);
		network_event("\t\tstall_start_time %d", client_machine->stall_start_time);
		network_event("\t\tmachine_index %x", client_machine->machine_index);
		network_event("\t\tflags %x", client_machine->flags);
	}

	network_event("\tnext_update_number %d", server->next_update_number);
	network_event("\ttime_of_last_keep_alive %d", server->time_of_last_keep_alive);
	network_event("\ttime_of_first_client_loading_completion %d", server->time_of_first_client_loading_completion);
	network_event("*************END*************");
}

static void dump_network_game_data(char *prefix, network_game_data *game)
{
	long i;
	long player_index;

	network_event("%snetwork_game_data", prefix);
	network_event("%smachine_count %d", prefix, game->machine_count);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_event("\t%smachine %d %x", prefix, i, game->machines[i].machine_index);
	}

	network_event("%splayer_count %d", prefix, game->player_count);

	for (player_index = 0; player_index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; player_index++)
	{
		network_event("%splayer %d", prefix, player_index);
		network_event("%s\tmachine_index %x", prefix, game->players[player_index].machine_index);
		network_event("%s\tmachine_controller_index %x", prefix, game->players[player_index].machine_controller_index);
		network_event("%s\tteam_index %x", prefix, game->players[player_index].team_index);
		network_event("%s\tplayer_list_index %x", prefix, game->players[player_index].player_list_index);
	}

	network_event("%snetwork_game_random_seed %x", prefix, game->network_game_random_seed);
	network_event("%snumber_of_games_played %d", prefix, game->number_of_games_played);
}

static long countdown_timer_get_time_remaining(countdown_timer *timer)
{
	long time_remaining;

	countdown_timer_update(timer);
	time_remaining = timer->time_remaining;
	match_assert(THIS_FILE, 2647, timer->time_remaining >= 0);

	return time_remaining;
}

static void countdown_timer_update(countdown_timer *timer)
{
	long current_time = system_milliseconds();

	if (current_time > timer->last_update_time)
	{
		long elapsed_time = current_time - timer->last_update_time;

		if (elapsed_time < timer->time_remaining)
		{
			timer->time_remaining -= elapsed_time;
		}
		else
		{
			timer->time_remaining = 0;
		}
	}

	timer->last_update_time = current_time;
}

static void countdown_timer_increment(countdown_timer *timer, long adjustment, long maximum)
{
	countdown_timer_update(timer);
	match_assert(THIS_FILE, 2659, adjustment >= 0);

	if (timer->time_remaining + adjustment < adjustment)
	{
		timer->time_remaining = maximum;
	}
	else
	{
		timer->time_remaining += adjustment;
		timer->time_remaining = MIN(timer->time_remaining, maximum);
	}

	match_assert(THIS_FILE, 2672, timer->time_remaining >= 0);
}

static void countdown_timer_decrement(countdown_timer *timer, long adjustment)
{
	countdown_timer_update(timer);
	match_assert(THIS_FILE, 2683, adjustment >= 0);

	if (timer->time_remaining > adjustment)
	{
		timer->time_remaining -= adjustment;
	}
	else
	{
		timer->time_remaining = 0;
	}

	match_assert(THIS_FILE, 2694, timer->time_remaining >= 0);
}

static void countdown_timer_set_time_remaining(countdown_timer *timer, long time_remaining)
{
	long current_time = system_milliseconds();

	timer->time_remaining = time_remaining;
	timer->last_update_time = current_time;
	match_assert(THIS_FILE, 2708, timer->time_remaining >= 0);
}

static bool network_game_server_client_channel_exists(network_game_server *server, network_client_machine *client_machine)
{
	match_assert(THIS_FILE, 2721, client_machine);

	return client_machine->channel_index != NONE;
}

static bool network_game_server_client_channel_connected(network_game_server *server, network_client_machine *client_machine)
{
	bool connected = false;

	if (network_game_server_client_channel_exists(server, client_machine) &&
		!network_game_server_client_channel_closed(server, client_machine))
	{
		c_network_channel *channel = network_channel_get(client_machine->channel_index);

		connected = channel->connected();
	}

	return connected;
}

static bool network_game_server_client_channel_closed(network_game_server *server, network_client_machine *client_machine)
{
	bool closed = true;

	match_assert(THIS_FILE, 2731, client_machine);

	if (network_game_server_client_channel_exists(server, client_machine))
	{
		c_network_channel *channel = network_channel_get(client_machine->channel_index);

		closed = channel->closed();
	}

	return closed;
}

static void network_game_server_client_channel_close(network_game_server *server, network_client_machine *client_machine)
{
	match_assert(THIS_FILE, 2763, client_machine);

	if (network_game_server_client_channel_exists(server, client_machine))
	{
		c_network_channel *channel = network_channel_get(client_machine->channel_index);

		if (!channel->closed())
		{
			channel->close(_network_channel_reason_session_ended);
		}
	}
}

static void network_game_server_client_channel_delete(network_game_server *server, network_client_machine *client_machine)
{
	match_assert(THIS_FILE, 2781, client_machine);

	if (client_machine->channel_index != NONE)
	{
		network_channel_delete(client_machine->channel_index);
		client_machine->channel_index = NONE;
	}
}

static void network_game_server_client_channel_get_remote_address(network_game_server *server, network_client_machine *client_machine, transport_address *address)
{
	c_network_channel *channel;

	match_assert(THIS_FILE, 2798, client_machine);

	channel = network_channel_get(client_machine->channel_index);

	if (channel->get_remote_address(address))
	{
	}
	else
	{
		csmemset(address, 0, sizeof(*address));
	}
}

static bool network_game_server_client_channel_idle(network_game_server *server, network_client_machine *client_machine)
{
	c_network_channel *channel;

	match_assert(THIS_FILE, 2820, client_machine);

	channel = network_channel_get(client_machine->channel_index);

	return !channel->closed();
}

static bool network_game_server_client_channel_send_reliable(network_game_server *server, network_client_machine *client_machine, message_header *message)
{
	bool success = false;
	c_network_channel *channel;

	match_assert(THIS_FILE, 2841, client_machine);
	match_assert(THIS_FILE, 2842, message);

	channel = network_channel_get(client_machine->channel_index);

	if (channel->connected())
	{
		s_network_message_raw_data raw_message;

		if (g_network_test_legacy_update_server_latency)
		{
			short message_size = GET_MESSAGE_SIZE(*message);
			short packet_type = GET_MESSAGE_PACKET_TYPE(message, message_size);

			if (packet_type == _message_type_server_game_update)
			{
				message_server_game_update game_update;

				message_size -= sizeof(message_header);

				if (decode_network_game_message(&game_update, message + 1, &message_size, &packet_type) &&
					game_update.update_number % TEST_MESSAGE_UPDATE_INTERVAL == 0)
				{
					s_network_message_test test_message;

					test_message.in_sequence = false;
					test_message.identifier = game_update.update_number / TEST_MESSAGE_UPDATE_INTERVAL;
					channel->send_message(_network_message_test, sizeof(test_message), &test_message);
				}
			}
		}

		if (pack_network_game_message_into_raw_message(message, &raw_message))
		{
			channel->send_message(_network_message_raw_data, raw_message.header.raw_message_size + sizeof(raw_message.header), &raw_message);
			success = true;
		}
		else
		{
			long message_size = GET_MESSAGE_SIZE(*message);
			byte packet_type = GET_MESSAGE_PACKET_TYPE(message, message_size);

			error(_error_silent, "### NET network_game_server_client_channel_send_reliable: could not send message (type %d size %d)", packet_type, message_size);
		}
	}

	return success;
}

static bool network_game_server_client_channel_read(network_game_server *server, network_client_machine *client_machine, message_header *message_buffer, word message_buffer_size, word *message_size)
{
	return false;
}

static bool network_game_server_out_of_band_channel_create(network_game_server *server)
{
	return true;
}

static void network_game_server_out_of_band_channel_delete(network_game_server *server)
{
}

static bool network_game_server_out_of_band_channel_idle(network_game_server *server)
{
	return true;
}

static bool network_game_server_out_of_band_channel_send_unreliable(network_game_server *server, transport_address const *address, message_header *message)
{
	c_network_message_gateway *gateway = network_message_gateway_get();
	bool success = false;
	s_network_message_raw_data raw_message;

	match_assert(THIS_FILE, 2940, server);
	match_assert(THIS_FILE, 2941, message);
	match_assert(THIS_FILE, 2942, transport_address_valid(address));

	if (pack_network_game_message_into_raw_message(message, &raw_message))
	{
		gateway->send_message_directed(address, _network_message_raw_data, raw_message.header.raw_message_size + sizeof(raw_message.header), &raw_message);
		success = true;
	}
	else
	{
		error(_error_silent, "### NET network_game_server_out_of_band_channel_send_unreliable: could not send message (type %d size %d)", GET_MESSAGE_TYPE(*message), GET_MESSAGE_SIZE(*message));
	}

	return success;
}

static bool network_game_server_out_of_band_channel_read(network_game_server *server, message_header *message_buffer, word message_buffer_size, word *message_size, transport_address *address)
{
	return false;
}
