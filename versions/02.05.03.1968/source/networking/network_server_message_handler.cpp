/*
NETWORK_SERVER_MESSAGE_HANDLER.CPP
*/

/* ---------- headers */

#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "networking/network_server_message_handler.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_server_message_handler.cpp"

#ifdef _XBOX
#define HOSTS_FILENAME "d:\\hosts.txt"
#else
#define HOSTS_FILENAME "hosts.txt"
#endif

enum
{
	MAXIMUM_HOSTS_FILE_LINE_LENGTH = 16,
	QUIT_OUT_OF_GAME_DELAY_TICKS = 33
};

/* ---------- prototypes */

static bool handle_message_client_broadcast_game_search(network_game_server *server, transport_address *source_address, message_client_broadcast_game_search *client_message);
static bool handle_message_client_ping(network_game_server *server, transport_address *source_address, message_client_ping *client_message);
static bool network_game_server_handle_message_client_join_game_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_add_player_request_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_remove_player_request_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_settings_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_player_settings_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_game_start_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_map_is_precached_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_graceful_game_exit_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_loaded(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_add_player_request_ingame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_remove_player_request_ingame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_remove_player_request_postgame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);
static bool network_game_server_handle_message_client_switch_to_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size);

/* ---------- globals */

char address_string[64];

/* ---------- public code */

bool network_game_server_handle_datagram(network_game_server *server, message_header *message, short datagram_size, transport_address const *source_address)
{
	word flags;
	word message_type;
	transport_address client_address;

	match_assert(THIS_FILE, 69, server && message && source_address && (datagram_size > sizeof(message_header)) && (datagram_size == GET_MESSAGE_SIZE(*message)));

	message_type = GET_MESSAGE_TYPE(*message);
	flags = GET_MESSAGE_FLAGS(*message);
	client_address = *source_address;

	if (flags != 0)
	{
		network_event("server received a datagram with invalid flags; sender= '%s'", transport_address_get_string(&client_address));
	}
	else
	{
		switch (message_type)
		{
		case _message_type_error:
			if (datagram_size >= sizeof(message_header) + sizeof(message_error))
			{
				message_error *error_message = (message_error *)(message + 1);

				network_event("server received low-level error message: error= #%d (%s); sender= '%s'", error_message->error_code, error_message->error_string, transport_address_get_string(&client_address));
			}
			else
			{
				network_event("server received a malformed/damaged message; sender= '%s'", transport_address_get_string(&client_address));
			}
			break;
		case _message_type_data:
			network_event("server received a bad message type (_message_type_data); sender= '%s'", transport_address_get_string(&client_address));
			break;
		case _message_type_packet:
		{
			short packet_version = NETWORK_GAME_MESSAGE_VERSION;
			short packet_type = GET_MESSAGE_PACKET_TYPE(message, datagram_size);

			datagram_size -= sizeof(message_header);

			switch (packet_type)
			{
			case _message_type_client_broadcast_game_search:
				if (network_game_should_accept_remote_connections())
				{
					message_client_broadcast_game_search message_packet;

					if (decode_network_game_message(&message_packet, message + 1, &datagram_size, &packet_type))
					{
						if (!handle_message_client_broadcast_game_search(server, &client_address, &message_packet))
						{
							network_event("server failed to advertise game to prospective client at '%s'", transport_address_get_string(&client_address));
						}
					}
					else
					{
						network_event("failed to decode a message_client_broadcast_game_search packet");
					}
				}
				break;
			case _message_type_client_ping:
				if (network_game_should_accept_remote_connections())
				{
					message_client_ping client_message;

					if (decode_network_game_message(&client_message, message + 1, &datagram_size, &packet_type))
					{
						if (!handle_message_client_ping(server, &client_address, &client_message))
						{
							network_event("server failed to handle a client ping");
						}
					}
					else
					{
						network_event("failed to decode a message_client_ping packet");
					}
				}
				break;
			case _message_type_client_game_update:
				if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
				{
					network_client_machine *machine = network_game_server_get_client_machine_at_address(server, &client_address);

					if (machine != NULL)
					{
						message_client_game_update client_message;

						if (decode_network_game_message(&client_message, message + 1, &datagram_size, &packet_type))
						{
							network_game_server_handle_client_update_packet(server, machine, &client_message);
						}
						else
						{
							network_event("failed to decode a message_client_game_update packet");
						}
					}
					else
					{
						network_event("failed to handle a message_client_game_update message; this client doesn't seem to be in the game");
					}
				}
				else
				{
					network_event("ignoring a message_client_game_update message; we are not in game");
				}
				break;
			default:
				network_event("server received datagram with an unexpected packet type; sender= '%s'", transport_address_get_string(&client_address));
				break;
			}
			break;
		}
		default:
			network_event("server received a datagram with an unknown message type (#%d); sender= '%s'", message_type, transport_address_get_string(&client_address));
			break;
		}
	}

	return true;
}

bool network_game_server_handle_client_message(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	word flags;
	word message_type;
	bool result = true;

	match_assert(THIS_FILE, 210, server && machine && message && (message_buffer_size == GET_MESSAGE_SIZE(*message)));

	message_type = GET_MESSAGE_TYPE(*message);
	flags = GET_MESSAGE_FLAGS(*message);

	if (flags != 0)
	{
		network_event("server received client message with invalid flags");
	}
	else
	{
		switch (message_type)
		{
		case _message_type_error:
			if (message_buffer_size >= sizeof(message_header) + sizeof(message_error))
			{
				message_error *error_message = (message_error *)(message + 1);

				network_event("server received low-level error message from a client: error= #%d (%s)", error_message->error_code, error_message->error_string);
			}
			else
			{
				network_event("server received a malformed/damaged message from a client");
			}
			break;
		case _message_type_data:
			network_event("server received a bad message type from a client (_message_type_data)");
			break;
		case _message_type_packet:
		{
			byte packet_type = GET_MESSAGE_PACKET_TYPE(message, message_buffer_size);

			if (network_game_server_client_machine_is_joined_to_game(server, machine) || packet_type == _message_type_client_join_game_request)
			{
				switch (packet_type)
				{
				case _message_type_client_join_game_request:
					result = network_game_server_handle_message_client_join_game_request(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_join_game_request() failed");
					}
					break;
				case _message_type_client_add_player_request_pregame:
					result = network_game_server_handle_message_client_add_player_request_pregame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_add_player_request_pregame() failed");
					}
					break;
				case _message_type_client_remove_player_request_pregame:
					result = network_game_server_handle_message_client_remove_player_request_pregame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_remove_player_request_pregame() failed");
					}
					break;
				case _message_type_client_settings_request:
					result = network_game_server_handle_message_client_settings_request(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_settings_request() failed");
					}
					break;
				case _message_type_client_player_settings_request:
					result = network_game_server_handle_message_client_player_settings_request(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_player_settings_request() failed");
					}
					break;
				case _message_type_client_game_start_request:
					result = network_game_server_handle_message_client_game_start_request(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_game_start_request() failed");
					}
					break;
				case _message_type_client_graceful_game_exit_pregame:
					result = network_game_server_handle_message_client_graceful_game_exit_pregame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_graceful_game_exit_pregame() failed");
					}
					break;
				case _message_type_client_map_is_precached_pregame:
					result = network_game_server_handle_message_client_map_is_precached_pregame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_graceful_game_exit_pregame() failed");
					}
					break;
				case _message_type_client_loaded:
					result = network_game_server_handle_message_client_loaded(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_loaded() failed");
					}
					break;
				case _message_type_client_game_update:
					if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
					{
						message_client_game_update client_message;
						short datagram_size = message_buffer_size - sizeof(message_header);
						short message_packet_type = packet_type;

						if (decode_network_game_message(&client_message, message + 1, &datagram_size, &message_packet_type))
						{
							network_game_server_handle_client_update_packet(server, machine, &client_message);
						}
						else
						{
							network_event("failed to decode a message_client_game_update packet");
							result = false;
						}
					}
					else
					{
						network_event("ignoring a message_client_game_update message; we are not in game");
					}
					break;
				case _message_type_client_add_player_request_ingame:
					result = network_game_server_handle_message_client_add_player_request_ingame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_add_player_request_ingame() failed");
					}
					break;
				case _message_type_client_remove_player_request_ingame:
					result = network_game_server_handle_message_client_remove_player_request_ingame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_remove_player_request_ingame() failed");
					}
					break;
				case _message_type_client_remove_player_request_postgame:
					result = network_game_server_handle_message_client_remove_player_request_postgame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_remove_player_request_postgame() failed");
					}
					break;
				case _message_type_client_switch_to_pregame:
					result = network_game_server_handle_message_client_switch_to_pregame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_switch_to_pregame() failed");
					}
					break;
				case _message_type_client_graceful_game_exit_postgame:
					result = network_game_server_handle_message_client_graceful_game_exit_pregame(server, machine, message, message_buffer_size);

					if (!result)
					{
						network_event("network_game_server_handle_message_client_graceful_game_exit_pregame() failed");
					}
					break;
				default:
					network_event("bad or inappropriate packet type received from a client (#%d)", packet_type);
					break;
				}
			}
			else
			{
				network_event("an un-validated client sent something other than a join request message");
			}
			break;
		}
		default:
			network_event("server received a client message with an unknown message type (#%d)", message_type);
			break;
		}
	}

	return result;
}

bool network_game_server_send_player_joined_info_ingame(network_game_server *server, network_player *player)
{
	bool success = false;
	message_server_add_player_ingame message_packet;
	message_header *message;

	match_assert(THIS_FILE, 398, server && player);

	message_packet.player = *player;
	message = create_network_game_message(_message_type_server_add_player_ingame, &message_packet, sizeof(message_packet));

	if (message != NULL)
	{
		success = network_game_server_send_message_to_all_machines(server, message);

		if (!success)
		{
			network_event("network_game_server_send_message_to_all_machines() failed in network_game_server_send_player_joined_info_ingame()");
		}
	}
	else
	{
		network_event("failed to create a message_server_add_player_ingame message");
	}

	return success;
}

bool network_game_server_send_join_rejection(network_game_server *server, network_client_machine *machine, long rejection_code)
{
	message_server_machine_rejected reply = { (word)rejection_code };
	bool success = false;
	message_header *message = create_network_game_message(_message_type_server_machine_rejected, &reply, sizeof(reply));

	if (message != NULL)
	{
		success = network_game_server_send_message_to_machine(server, machine, message);
	}

	return success;
}

bool network_game_server_send_game_data_pregame(network_game_server *server)
{
	bool success = false;
	network_game_data *game;

	match_assert(THIS_FILE, 439, server);

	game = network_game_server_get_game(server);

	if (game != NULL)
	{
		message_server_game_settings_update message_packet;
		message_header *message;

		csmemcpy(&message_packet.game, game, sizeof(message_packet.game));
		message = create_network_game_message(_message_type_server_game_settings_update, &message_packet, sizeof(message_packet));

		if (message != NULL)
		{
			success = network_game_server_send_message_to_all_machines(server, message);

			if (!success)
			{
				network_event("failed to send message_server_game_settings_update message to all machines");
			}
		}
		else
		{
			network_event("failed to create a message_server_game_settings_update message");
		}
	}
	else
	{
		network_event("failed to handle a message_server_game_settings_update because their was no server game");
	}

	return success;
}

/* ---------- private code */

static bool handle_message_client_broadcast_game_search(network_game_server *server, transport_address *source_address, message_client_broadcast_game_search *client_message)
{
	bool success = true;

	match_assert(THIS_FILE, 479, server && source_address && client_message);

	if (client_message->version == NETWORK_GAME_MESSAGE_VERSION)
	{
		network_game_data *game = network_game_server_get_game(server);

		if (game != NULL)
		{
			bool result = true;
			message_server_game_advertise message_packet = { 0 };
			transport_address destination;
			message_header *message;

			transport_get_broadcast_address(&destination, NETWORK_CLIENT_PORT);
			message_packet.port = NETWORK_SERVER_PORT;
			message_packet.version = NETWORK_GAME_MESSAGE_VERSION;
			message_packet.platform = k_transport_local_platform;
			ustrnzcpy(message_packet.name, game->name, NUMBEROF(message_packet.name));
			message_packet.game_engine = (short)game->variant.game_engine_index;
			csstrnzcpy(message_packet.map_name, game->map_name, sizeof(message_packet.map_name));
			message_packet.current_number_of_machines = game->machine_count;
			message_packet.current_number_of_players = game->player_count;
			message_packet.maximum_number_of_players = game->maximum_players;
			message_packet.score_to_win = (short)game->variant.universal_variant.score_to_win;
			message_packet.flags = 0;

			if (game->variant.universal_variant.teams == true)
			{
				message_packet.flags |= FLAG(_game_advertise_teams_enabled_bit);
			}

			if (game->variant.game_engine_index == _game_engine_oddball &&
				game->variant.game_engine_variant.oddball.oddball_ball_type == _oddball_terminator)
			{
				message_packet.flags |= FLAG(_game_advertise_terminator_bit);
			}

			if (network_game_server_game_is_open(server))
			{
				message_packet.flags |= FLAG(_game_advertise_open_bit);
			}

			network_game_generate_join_game_token(message_packet.join_token);
			message_packet.client_nonce = client_message->client_nonce;
			network_game_server_get_nonce(server, &message_packet.server_nonce);
			result = result && transport_secure_address_get(&message_packet.host_address, NULL);
			result = result && transport_secure_key_get(0, &message_packet.key_id, &message_packet.key);

			if (result)
			{
				message = create_network_game_message(_message_type_server_game_advertise, &message_packet, sizeof(message_packet));

				if (message != NULL)
				{
					success = network_game_server_send_message_unreliable(server, &destination, message);
				}
				else
				{
					network_event("failed to create a message_server_game_advertise message");
					success = false;
				}
			}
			else
			{
				network_event("failed to create join-game advertisement information");
				success = false;
			}
		}
	}

	return success;
}

static bool handle_message_client_ping(network_game_server *server, transport_address *source_address, message_client_ping *client_message)
{
	bool success = false;
	message_server_pong reply;
	message_header *message;

	match_assert(THIS_FILE, 560, server && source_address && client_message);

	reply.timestamp = client_message->timestamp;
	message = create_network_game_message(_message_type_server_pong, &reply, sizeof(reply));

	if (message != NULL)
	{
		transport_address address = *source_address;

		address.port = client_message->port;
		success = network_game_server_send_message_unreliable(server, &address, message);

		if (!success)
		{
			network_event("network_game_server_send_message_unreliable() failed in handle_message_client_ping()");
		}
	}
	else
	{
		network_event("failed to create a message_server_pong message");
	}

	return success;
}

static bool network_game_server_handle_message_client_join_game_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_join_game_request message_packet;
		short packet_type = _message_type_client_join_game_request;

		message_buffer_size -= sizeof(message_header);

		if (network_game_server_client_machine_is_joined_to_game(server, machine))
		{
			network_event("ignoring redundant join request from machine");
		}
		else if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			transport_address address;

			network_game_server_get_client_machine_address(server, machine, &address);

			if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame && network_game_server_game_is_open(server))
			{
				byte join_token[NETWORK_JOIN_GAME_TOKEN_SIZE];

				network_game_generate_join_game_token(join_token);

				if (csmemcmp(message_packet.join_token, join_token, sizeof(join_token)) == 0)
				{
					FILE *hosts;
					bool machine_in_hosts_file = true;

					wide_to_ascii(message_packet.machine_name, (char *)message_packet.machine_name, sizeof(message_packet.machine_name));
					hosts = fopen(HOSTS_FILENAME, "r");

					if (hosts != NULL)
					{
						char host_name[MAXIMUM_HOSTS_FILE_LINE_LENGTH] = "";

						machine_in_hosts_file = false;

						while (fgets(host_name, sizeof(host_name), hosts))
						{
							if (strncmp((char *)message_packet.machine_name, host_name, strlen((char *)message_packet.machine_name)) == 0)
							{
								machine_in_hosts_file = true;
								break;
							}
						}

						fclose(hosts);
					}

					if (!machine_in_hosts_file)
					{
						network_event("server refused client '%s' because it is not in your hosts file", message_packet.machine_name);
						network_game_server_send_join_rejection(server, machine, _rejection_code_blacklisted_machine);
						success = false;
					}
					else if (network_game_server_accept_client_machine_into_game(server, machine))
					{
						message_server_machine_accepted message_packet;
						message_header *message;

						message_packet.machine_index = network_game_server_get_client_machine(server, machine)->machine_index;
						message_packet.server_random_seed = network_game_get_random_seed();
						message = create_network_game_message(_message_type_server_machine_accepted, &message_packet, sizeof(message_packet));

						if (message != NULL)
						{
							if (network_game_server_send_message_to_machine(server, machine, message))
							{
								if (network_game_server_send_game_data_pregame(server))
								{
									success = true;
								}
								else
								{
									network_event("network_game_server_send_game_data_pregame() failed in network_game_server_handle_message_client_join_game_request()");
									success = false;
								}
							}
							else
							{
								network_event("network_game_server_send_message_to_machine() failed to send a _message_type_server_machine_accepted message");
								success = false;
							}
						}
						else
						{
							network_event("create_network_game_message() failed to create a _message_type_server_machine_accepted message");
							success = false;
						}
					}
					else
					{
						network_event("server failed to accept valid client machine '%s' @%s into the game", message_packet.machine_name, transport_address_get_string(&address));
						network_game_server_send_join_rejection(server, machine, _rejection_code_game_is_closed);
						success = false;
					}
				}
				else
				{
					network_event("client machine '%s' @%s tried to join game with a bad join token", message_packet.machine_name, transport_address_get_string(&address));
					network_game_server_send_join_rejection(server, machine, _rejection_code_bad_join_token);
					success = false;
				}
			}
			else
			{
				network_event("client machine '%s' @%s tried to join game when they should not be", message_packet.machine_name, transport_address_get_string(&address));
				network_game_server_send_join_rejection(server, machine, _rejection_code_game_is_closed);
				success = false;
			}
		}
		else
		{
			network_event("server failed to decode a message_client_join_game_request packet");
			success = false;
		}
	}

	return success;
}

static bool network_game_server_handle_message_client_add_player_request_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_add_player_request_pregame message_packet;
		short packet_type = _message_type_client_add_player_request_pregame;
		bool game_updated;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			if (network_game_server_add_player_to_game(server, machine, &message_packet.player, &game_updated))
			{
				if (game_updated && !network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_add_player_request_pregame()");
				}
			}
			else
			{
				network_event("server failed to add a network player in network_game_server_handle_message_client_add_player_request_pregame()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_add_player_request_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_add_player_request_pregame because the server is not in pregame");
	}

	return success;
}

static bool network_game_server_handle_message_client_remove_player_request_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_remove_player_request_pregame message_packet;
		short packet_type = _message_type_client_remove_player_request_pregame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			if (network_game_server_remove_player_from_game(server, machine, &message_packet.player))
			{
				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_remove_player_request_pregame()");
				}
			}
			else
			{
				network_event("server failed to remove a network player in network_game_server_handle_message_client_remove_player_request_pregame()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_remove_player_request_pregame because the server is not in pregame");
	}

	return success;
}

static bool network_game_server_handle_message_client_settings_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_settings_request message_packet;
		short packet_type = _message_type_client_settings_request;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			if (network_game_server_adjust_machine_settings(server, machine, &message_packet.machine))
			{
				network_event("server received machine settings for machine #%d/'%s'", message_packet.machine.machine_index,
					wide_to_ascii(message_packet.machine.name, (char *)message_packet.machine.name, sizeof(message_packet.machine.name)));

				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_settings_request()");
				}
			}
			else
			{
				network_event("network_game_server_adjust_machine_settings() failed in network_game_server_handle_message_client_settings_request()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_settings_request packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_settings_request because the server is not in pregame");
	}

	return success;
}

static bool network_game_server_handle_message_client_player_settings_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_player_settings_request message_packet;
		short packet_type = _message_type_client_player_settings_request;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			if (network_game_update_player(network_game_server_get_game(server), &message_packet.player))
			{
				network_event("server received updated player settings");

				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_player_settings_request()");
				}
			}
			else
			{
				network_event("network_game_update_player() failed in network_game_server_handle_message_client_player_settings_request()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_player_settings_request packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_player_settings_request because the server is not in pregame");
	}

	return success;
}

static bool network_game_server_handle_message_client_game_start_request(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_game_start_request message_packet;
		short packet_type = _message_type_client_game_start_request;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			network_game_server_update_countdown(server, message_packet.request_type);
		}
		else
		{
			network_event("server failed to decode a message_client_game_start_request packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_game_start_request because the server is not in pregame");
	}

	return true;
}

static bool network_game_server_handle_message_client_map_is_precached_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_map_is_precached_pregame message_packet;
		short packet_type = _message_type_client_map_is_precached_pregame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			network_game_server_client_machine_is_precached(server, machine, message_packet.map_name);
		}
		else
		{
			network_event("server failed to decode a message_type_client_map_is_precached_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_type_client_map_is_precached_pregame because the server is not in pregame");
	}

	return true;
}

static bool network_game_server_handle_message_client_graceful_game_exit_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_graceful_game_exit_pregame message_packet;
		short packet_type = _message_type_client_graceful_game_exit_pregame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			if (network_game_server_remove_machine_from_game(server, network_game_server_get_client_machine(server, machine)))
			{
				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_graceful_game_exit_pregame()");
				}
			}
			else
			{
				network_event("network_game_server_remove_machine_from_game() failed in network_game_server_handle_message_client_graceful_game_exit_pregame()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_graceful_game_exit_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_graceful_game_exit_pregame message because the server is not in pregame");
	}

	return success;
}

static bool network_game_server_handle_message_client_loaded(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_loaded message_packet;
		short packet_type = _message_type_client_loaded;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			network_game_server_client_machine_game_loading_complete(server, machine);
		}
		else
		{
			network_event("server failed to decode a message_client_loaded packet");
			success = false;
		}
	}
	else
	{
		network_event("failed to handle a message_client_loaded message because the server is not in pregame");
		success = false;
	}

	return success;
}

static bool network_game_server_handle_message_client_add_player_request_ingame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
	{
		message_client_add_player_request_ingame message_packet;
		short packet_type = _message_type_client_add_player_request_ingame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			network_game_server_queue_player_for_addition(server, &message_packet.player);
		}
		else
		{
			network_event("server failed to decode a message_client_add_player_request_ingame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_add_player_request_ingame because the server is not in game");
	}

	return success;
}

static bool network_game_server_handle_message_client_remove_player_request_ingame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
	{
		message_client_remove_player_request_ingame message_packet;
		short packet_type = _message_type_client_add_player_request_ingame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			network_game_data *game = network_game_server_get_game(server);

			if (network_game_remove_player(game, &message_packet.player))
			{
				message_server_remove_player_ingame outgoing_packet;
				message_header *message;

				outgoing_packet.player = message_packet.player;
				outgoing_packet.quit_out_of_game_time = game_time_get() + QUIT_OUT_OF_GAME_DELAY_TICKS;
				message = create_network_game_message(_message_type_server_remove_player_ingame, &outgoing_packet, sizeof(outgoing_packet));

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
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_ingame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_remove_player_request_ingame because the server is not in game");
	}

	return success;
}

static bool network_game_server_handle_message_client_remove_player_request_postgame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_postgame)
	{
		message_client_remove_player_request_postgame message_packet;
		short packet_type = _message_type_client_remove_player_request_postgame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			if (network_game_server_remove_player_from_game(server, machine, &message_packet.player))
			{
			}
			else
			{
				network_event("server failed to remove a network player post-game");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_postgame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_remove_player_request_postgame because the server is not in post-game");
	}

	return success;
}

static bool network_game_server_handle_message_client_switch_to_pregame(network_game_server *server, network_client_machine *machine, message_header *message, short message_buffer_size)
{
	bool success = true;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_postgame)
	{
		message_client_switch_to_pregame message_packet;
		short packet_type = _message_type_client_switch_to_pregame;

		message_buffer_size -= sizeof(message_header);

		if (decode_network_game_message(&message_packet, message + 1, &message_buffer_size, &packet_type))
		{
			success = network_game_server_switch_machine_from_postgame_to_pregame(server, machine);

			if (!success)
			{
				network_event("network_game_server_switch_machine_from_postgame_to_pregame() failed");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_postgame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_switch_to_pregame because the server is not in post-game");
	}

	return success;
}
