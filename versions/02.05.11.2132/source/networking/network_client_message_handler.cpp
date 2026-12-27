/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/network_client_manager.h"
#include "networking/network_client_message_handler.h"
#include "networking/network_messages.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_client_message_handler.cpp"

/* ---------- prototypes */

static bool network_game_client_handle_message_server_game_advertise(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_pong(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_machine_accepted(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_machine_rejected(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_game_settings_update(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_pregame_countdown(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_pregame_keep_alive(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_postgame_keep_alive(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_begin_game(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_graceful_game_exit_pregame(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_game_update(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_add_player_ingame(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_remove_player_ingame(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_game_over(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_switch_to_pregame(network_game_client *client, message_header *message, short message_size, transport_address *source_address);
static bool network_game_client_handle_message_server_graceful_game_exit_postgame(network_game_client *client, message_header *message, short message_size, transport_address *source_address);

/* ---------- public code */

bool network_game_client_handle_message(network_game_client *client, message_header *message, short message_size, transport_address const *source_address)
{
	bool success = true;
	word type;
	word flags;
	transport_address address;

	match_assert(THIS_FILE, 48, client && message && (message_size == GET_MESSAGE_SIZE(*message)) && source_address);

	type = GET_MESSAGE_TYPE(*message);
	flags = GET_MESSAGE_FLAGS(*message);
	address = *source_address;

	if (flags)
	{
		network_event("client received client message with invalid flags");
	}
	else
	{
		switch (type)
		{
		case _message_type_error:
			if (message_size >= sizeof(*message) + sizeof(message_error))
			{
				message_error *error = (message_error *)(message + 1);

				network_event("client received low-level error message: error= #%d (%s)", error->error_code, error->error_string);
			}
			else
			{
				network_event("client received a malformed/damaged message from a server");
			}

			break;

#ifdef DEBUG
		case _message_type_data:
			network_event("client received a bad message type (_message_type_data)");
			break;
#endif

		case _message_type_packet:
		{
			byte packet_type = GET_MESSAGE_PACKET_TYPE(message, message_size);

			switch (packet_type)
			{
			case _message_type_client_broadcast_game_search:
			case _message_type_client_ping:
				break;

			case _message_type_server_game_advertise:
				success = network_game_client_handle_message_server_game_advertise(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_advertise() failed");
				}

				break;

			case _message_type_server_pong:
				success = network_game_client_handle_message_server_pong(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_pong() failed");
				}

				break;

			case _message_type_server_machine_accepted:
				success = network_game_client_handle_message_server_machine_accepted(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_machine_accepted() failed");
				}

				break;

			case _message_type_server_machine_rejected:
				success = network_game_client_handle_message_server_machine_rejected(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_machine_rejected() failed");
				}

				break;

			case _message_type_server_game_settings_update:
				success = network_game_client_handle_message_server_game_settings_update(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_settings_update() failed");
				}

				break;

			case _message_type_server_pregame_countdown:
				success = network_game_client_handle_message_server_pregame_countdown(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_pregame_countdown() failed");
				}

				break;

			case _message_type_server_pregame_keep_alive:
				success = network_game_client_handle_message_server_pregame_keep_alive(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_pregame_keep_alive() failed");
				}

				break;

			case _message_type_server_postgame_keep_alive:
				success = network_game_client_handle_message_server_postgame_keep_alive(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_postgame_keep_alive() failed");
				}

				break;

			case _message_type_server_begin_game:
				success = network_game_client_handle_message_server_begin_game(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_begin_game() failed");
				}

				break;

			case _message_type_server_graceful_game_exit_pregame:
				success = network_game_client_handle_message_server_graceful_game_exit_pregame(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_graceful_game_exit_pregame() failed");
				}

				break;

			case _message_type_server_game_update:
				success = network_game_client_handle_message_server_game_update(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_update() failed");
				}

				break;

			case _message_type_server_add_player_ingame:
				success = network_game_client_handle_message_server_add_player_ingame(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_add_player_ingame() failed");
				}

				break;

			case _message_type_server_remove_player_ingame:
				success = network_game_client_handle_message_server_remove_player_ingame(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_remove_player_ingame() failed");
				}

				break;

			case _message_type_server_game_over:
				success = network_game_client_handle_message_server_game_over(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_over() failed");
				}

				break;

			case _message_type_server_switch_to_pregame:
				success = network_game_client_handle_message_server_switch_to_pregame(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_switch_to_pregame() failed");
				}

				break;

			case _message_type_server_graceful_game_exit_postgame:
				success = network_game_client_handle_message_server_graceful_game_exit_postgame(client, message, message_size, &address);

				if (!success)
				{
					network_event("network_game_client_handle_message_server_graceful_game_exit_postgame() failed");
				}

				break;

			default:
			{
				char address_string[256];

				network_event(
					"unknown packet type received from system @ address: %s",
					transport_address_to_string(&address, address_string, sizeof(address_string), true, true));
				break;
			}
			}

			break;
		}

		default:
			network_event("client received a message with an unknown message type");
			break;
		}
	}

	return success;
}

/* ---------- private code */

static bool network_game_client_handle_message_server_game_advertise(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = true;

	if (network_game_client_get_state(client, NULL) == _network_game_client_state_searching)
	{
		message_server_game_advertise message_packet;
		short packet_type = _message_type_server_game_advertise;

		message_size -= sizeof(*message);

		if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
		{
			s_transport_secure_nonce nonce;

			network_game_client_get_nonce(client, &nonce);

			if (transport_secure_nonce_compare(&message_packet.client_nonce, &nonce))
			{
				network_game_client_new_advertised_game(client, &message_packet);
			}
		}
		else
		{
			network_event("failed to decode a message_server_game_advertise packet");
		}
	}
	else
	{
		network_event("ignoring an advertised game because we are not looking for new games");
	}

	return success;
}

static bool network_game_client_handle_message_server_pong(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = true;

	if (network_game_client_get_state(client, NULL) == _network_game_client_state_searching)
	{
		message_server_pong message_packet;
		short packet_type = _message_type_server_pong;

		message_size -= sizeof(*message);

		if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
		{
			network_game_client_ponged(client, source_address, message_packet.timestamp);
		}
		else
		{
			network_event("failed to decode a message_server_pong packet");
		}
	}
	else
	{
		network_event("ignoring a pong message because we are not listening for them");
	}

	return success;
}

static bool network_game_client_handle_message_server_machine_accepted(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = true;

	if (network_game_client_address_matches_server(client, source_address) &&
		network_game_client_get_state(client, NULL) == _network_game_client_state_joining)
	{
		message_server_machine_accepted message_packet;
		short packet_type = _message_type_server_machine_accepted;

		message_size -= sizeof(*message);

		if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
		{
			network_game_client_accepted_into_game(client, source_address, &message_packet);
		}
		else
		{
			network_event("failed to decode a message_server_machine_accepted packet");
			success = false;
		}
	}
	else
	{
		network_event("ignoring a message_server_machine_accepted message; either a bad machine or we aren't joining");
		success = false;
	}

	return success;
}

static bool network_game_client_handle_message_server_machine_rejected(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = true;

	if (network_game_client_address_matches_server(client, source_address) &&
		network_game_client_get_state(client, NULL) == _network_game_client_state_joining)
	{
		message_server_machine_rejected message_packet;
		short packet_type = _message_type_server_machine_rejected;

		message_size -= sizeof(*message);

		if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
		{
			network_game_client_rejected_by_game(client, source_address, message_packet.rejection_code);
		}
		else
		{
			network_event("failed to decode a message_server_machine_rejected packet");
			success = false;
		}
	}
	else
	{
		network_event("ignoring a message_server_machine_rejected message; either a bad machine or we aren't joining");
		success = false;
	}

	return success;
}

static bool network_game_client_handle_message_server_game_settings_update(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	match_assert(THIS_FILE, 369, client != NULL);
	match_assert(THIS_FILE, 370, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_pregame)
		{
			message_server_game_settings_update message_packet;
			short packet_type = _message_type_server_game_settings_update;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				success = network_game_client_game_settings_updated(client, &message_packet);

				if (!success)
				{
					network_event("network_game_client_game_settings_updated() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_game_settings_update packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_game_settings_update message; not in pregame state");
			success = true;
		}
	}
	else
	{
		network_event("ignoring a message_server_game_settings_update; came from a bad machine");
		success = true;
	}

	return success;
}

static bool network_game_client_handle_message_server_pregame_countdown(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	match_assert(THIS_FILE, 417, client != NULL);
	match_assert(THIS_FILE, 418, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_pregame)
		{
			message_server_pregame_countdown message_packet;
			short packet_type = _message_type_server_pregame_countdown;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				network_game_client_countdown_timer_update(client, message_packet.seconds_to_game_start);
			}
			else
			{
				network_event("failed to decode a message_server_pregame_countdown packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_pregame_countdown message; not in pregame state");
		}
	}
	else
	{
		network_event("ignoring a message_server_pregame_countdown; came from a bad machine");
	}

	return true;
}

static bool network_game_client_handle_message_server_pregame_keep_alive(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	match_assert(THIS_FILE, 456, client != NULL);
	match_assert(THIS_FILE, 457, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_pregame)
		{
			message_server_pregame_keep_alive message_packet;
			short packet_type = _message_type_server_pregame_keep_alive;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
			}
			else
			{
				network_event("failed to decode a message_server_pregame_keep_alive packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_pregame_keep_alive message; not in pregame state");
		}
	}
	else
	{
		network_event("ignoring a message_server_pregame_keep_alive; came from a bad machine");
	}

	return true;
}

static bool network_game_client_handle_message_server_postgame_keep_alive(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	match_assert(THIS_FILE, 494, client != NULL);
	match_assert(THIS_FILE, 495, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_postgame)
		{
			message_server_postgame_keep_alive message_packet;
			short packet_type = _message_type_server_postgame_keep_alive;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
			}
			else
			{
				network_event("failed to decode a message_server_postgame_keep_alive packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_postgame_keep_alive message; not in postgame state");
		}
	}
	else
	{
		network_event("ignoring a message_server_postgame_keep_alive; came from a bad machine");
	}

	return true;
}

static bool network_game_client_handle_message_server_begin_game(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_pregame)
		{
			message_server_begin_game message_packet;
			short packet_type = _message_type_server_begin_game;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				success = network_game_client_game_has_started(client);

				if (!success)
				{
					network_event("network_game_client_game_has_started() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_begin_game packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_begin_game message; we are not in pregame");
		}
	}
	else
	{
		network_event("ignoring a message_server_begin_game message; came from a bad machine");
		success = true;
	}

	return success;
}

static bool network_game_client_handle_message_server_graceful_game_exit_pregame(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = true;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_pregame)
		{
			message_server_graceful_game_exit_pregame message_packet;
			short packet_type = _message_type_server_graceful_game_exit_pregame;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				network_game_client_game_shutdown(client);
			}
			else
			{
				network_event("failed to decode a message_server_graceful_game_exit_pregame packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_graceful_game_exit_pregame message; we are not in pregame");
		}
	}
	else
	{
		network_event("ignoring a message_server_graceful_game_exit_pregame message; came from a bad machine");
	}

	return success;
}

static bool network_game_client_handle_message_server_game_update(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_ingame)
		{
			message_server_game_update message_packet;
			short packet_type = _message_type_server_game_update;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				success = network_game_client_handle_game_update(client, &message_packet);

				if (!success)
				{
					network_event("network_game_client_handle_game_update() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_game_update packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_game_update message; we are not in game");
		}
	}
	else
	{
		network_event("ignoring a message_server_game_update message; came from a bad machine");
		success = true;
	}

	if (!success)
	{
		network_game_client_game_out_of_sync(client);
	}

	return success;
}

static bool network_game_client_handle_message_server_add_player_ingame(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_ingame)
		{
			message_server_add_player_ingame message_packet;
			short packet_type = _message_type_server_add_player_ingame;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				success = network_game_client_add_player_to_game(client, &message_packet.player);

				if (!success)
				{
					network_event("network_game_client_add_player_to_game() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_add_player_ingame packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_add_player_ingame message; we are not in game");
		}
	}
	else
	{
		network_event("ignoring a message_server_add_player_ingame message; came from a bad machine");
		success = true;
	}

	if (!success)
	{
		network_game_client_game_out_of_sync(client);
	}

	return success;
}

static bool network_game_client_handle_message_server_remove_player_ingame(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_ingame)
		{
			message_server_remove_player_ingame message_packet;
			short packet_type = _message_type_server_remove_player_ingame;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
				success = network_game_client_remove_player(client, &message_packet.player, message_packet.quit_out_of_game_time);

				if (!success)
				{
					network_event("network_game_client_remove_player() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_remove_player_ingame packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_remove_player_ingame message; we are not in game");
		}
	}
	else
	{
		network_event("ignoring a message_server_remove_player_ingame message; came from a bad machine");
		success = true;
	}

	if (!success)
	{
		network_game_client_game_out_of_sync(client);
	}

	return success;
}

static bool network_game_client_handle_message_server_game_over(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = true;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_ingame)
		{
			message_server_game_over message_packet;
			short packet_type = _message_type_server_game_over;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
			}
			else
			{
				network_event("failed to decode a message_server_game_over message (not critical)");
			}

			network_game_client_switch_to_postgame(client);
		}
		else
		{
			network_event("failed to handle a message_server_game_over message; we are not in game");
		}
	}
	else
	{
		network_event("ignoring a message_server_game_over message; came from a bad machine");
	}

	return success;
}

static bool network_game_client_handle_message_server_switch_to_pregame(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_postgame)
		{
			message_server_switch_to_pregame message_packet;
			short packet_type = _message_type_server_switch_to_pregame;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
			}
			else
			{
				network_event("failed to decode a message_server_switch_to_pregame packet");
			}

			success = network_game_client_switch_to_pregame(client);

			if (!success)
			{
				network_event("network_game_client_switch_to_pregame() failed");
			}
		}
		else
		{
			network_event("failed to handle a message_server_switch_to_pregame message; we are not in post-game");
		}
	}
	else
	{
		network_event("ignoring a message_server_switch_to_pregame message; came from a bad machine");
		success = true;
	}

	return success;
}

static bool network_game_client_handle_message_server_graceful_game_exit_postgame(network_game_client *client, message_header *message, short message_size, transport_address *source_address)
{
	bool success = false;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _network_game_client_state_postgame)
		{
			message_server_graceful_game_exit_postgame message_packet;
			short packet_type = _message_type_server_graceful_game_exit_postgame;

			message_size -= sizeof(*message);

			if (decode_network_game_message(&message_packet, message + 1, &message_size, &packet_type))
			{
			}
			else
			{
				network_event("failed to decode a message_server_graceful_game_exit_postgame packet (not critical)");
			}

			network_game_client_game_shutdown(client);
		}
		else
		{
			network_event("failed to handle a message_server_graceful_game_exit_postgame message; we are not in post-game");
		}
	}
	else
	{
		network_event("ignoring a message_server_graceful_game_exit_postgame message; came from a bad machine");
		success = true;
	}

	return success;
}
