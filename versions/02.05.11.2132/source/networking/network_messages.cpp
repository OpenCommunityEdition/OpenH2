/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/bungiexnet/data_encode.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/messages/network_messages.h"
#include "networking/network_messages.h"
#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_messages.cpp"

enum
{
	MAXIMUM_NETWORK_GAME_ENCODED_MESSAGE_SIZE = 1024
};

/* ---------- types */

struct network_game_message_definition
{
	long structure_size;
	unsigned short *encoding;
};

/* ---------- prototypes */

static bool encode_network_game_message(void *message_struct, void *encoded_message, long *encoded_message_size, unsigned short packet_type);

/* ---------- globals */

static unsigned short message_client_broadcast_game_search_encoding[] =
{
	_encode_word,
	_encode_word,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_end
};

static unsigned short message_client_ping_encoding[] =
{
	_encode_dword,
	_encode_word,
	_encode_pad, 2,
	_encode_end
};

static unsigned short message_server_game_advertise_encoding[] =
{
	_encode_raw, sizeof(message_server_game_advertise),
	_encode_end
};

static unsigned short message_server_pong_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_server_machine_accepted_encoding[] =
{
	_encode_dword,
	_encode_word,
	_encode_pad, 2,
	_encode_end
};

static unsigned short message_server_machine_rejected_encoding[] =
{
	_encode_word,
	_encode_end
};

static unsigned short message_server_game_settings_update_encoding[] =
{
	_encode_raw, sizeof(message_server_game_settings_update),
	_encode_end
};

static unsigned short message_server_pregame_countdown_encoding[] =
{
	_encode_word,
	_encode_end
};

static unsigned short message_server_pregame_keep_alive_encoding[] =
{
	_encode_word,
	_encode_end
};

static unsigned short message_server_postgame_keep_alive_encoding[] =
{
	_encode_word,
	_encode_end
};

static unsigned short message_server_begin_game_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_server_graceful_game_exit_pregame_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_client_join_game_request_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH,
	_encode_raw, NETWORK_JOIN_GAME_TOKEN_SIZE,
	_encode_end
};

static unsigned short message_client_add_player_request_pregame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_remove_player_request_pregame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_settings_request_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_player_settings_request_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_game_start_request_encoding[] =
{
	_encode_word,
	_encode_end
};

static unsigned short message_client_graceful_game_exit_pregame_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_client_map_is_precached_pregame_encoding[] =
{
	_encode_ascii_string, MAXIMUM_PRECACHED_MAP_NAME_LENGTH,
	_encode_end
};

static unsigned short message_server_game_update_encoding[] =
{
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_pad, 2,
	_encode_array, NETWORK_GAME_MAXIMUM_PLAYER_COUNT,
		_encode_dword,
		_encode_float,
		_encode_float,
		_encode_float,
		_encode_float,
		_encode_float,
		_encode_word,
		_encode_word,
		_encode_word,
		_encode_pad, 2,
	_encode_end,
	_encode_end
};

static unsigned short message_server_add_player_ingame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_server_remove_player_ingame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_dword,
	_encode_end
};

static unsigned short message_server_game_over_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_client_loaded_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_client_game_update_encoding[] =
{
	_encode_dword,
	_encode_pad, 2,
	_encode_array, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS,
		_encode_dword,
		_encode_float,
		_encode_float,
		_encode_float,
		_encode_float,
		_encode_float,
		_encode_word,
		_encode_word,
		_encode_word,
		_encode_pad, 2,
	_encode_end,
	_encode_end
};

static unsigned short message_client_add_player_request_ingame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_remove_player_request_ingame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_host_crashed_cry_for_help_encoding[] =
{
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_word,
	_encode_pad, 2,
	_encode_end
};

static unsigned short message_client_join_new_host_encoding[] =
{
	_encode_dword,
	_encode_dword,
	_encode_dword,
	_encode_word,
	_encode_pad, 2,
	_encode_end
};

static unsigned short message_server_switch_to_pregame_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_server_graceful_game_exit_postgame_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_client_remove_player_request_postgame_encoding[] =
{
	_encode_utf16_string, MAXIMUM_NETWORK_GAME_PLAYER_NAME_LENGTH,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_byte,
	_encode_pad, 3,
	_encode_end
};

static unsigned short message_client_switch_to_pregame_encoding[] =
{
	_encode_dword,
	_encode_end
};

static unsigned short message_client_graceful_game_exit_postgame_encoding[] =
{
	_encode_dword,
	_encode_end
};

static network_game_message_definition network_game_messages[NUMBER_OF_NETWORK_GAME_MESSAGE_TYPES] =
{
	{ sizeof(message_client_broadcast_game_search), message_client_broadcast_game_search_encoding },
	{ sizeof(message_client_ping), message_client_ping_encoding },
	{ sizeof(message_server_game_advertise), message_server_game_advertise_encoding },
	{ sizeof(message_server_pong), message_server_pong_encoding },
	{ sizeof(message_server_machine_accepted), message_server_machine_accepted_encoding },
	{ sizeof(message_server_machine_rejected), message_server_machine_rejected_encoding },
	{ sizeof(message_server_game_settings_update), message_server_game_settings_update_encoding },
	{ sizeof(message_server_pregame_countdown), message_server_pregame_countdown_encoding },
	{ sizeof(message_server_begin_game), message_server_begin_game_encoding },
	{ sizeof(message_server_graceful_game_exit_pregame), message_server_graceful_game_exit_pregame_encoding },
	{ sizeof(message_server_pregame_keep_alive), message_server_pregame_keep_alive_encoding },
	{ sizeof(message_server_postgame_keep_alive), message_server_postgame_keep_alive_encoding },
	{ sizeof(message_client_join_game_request), message_client_join_game_request_encoding },
	{ sizeof(message_client_add_player_request_pregame), message_client_add_player_request_pregame_encoding },
	{ sizeof(message_client_remove_player_request_pregame), message_client_remove_player_request_pregame_encoding },
	{ sizeof(message_client_settings_request), message_client_settings_request_encoding },
	{ sizeof(message_client_player_settings_request), message_client_player_settings_request_encoding },
	{ sizeof(message_client_game_start_request), message_client_game_start_request_encoding },
	{ sizeof(message_client_graceful_game_exit_pregame), message_client_graceful_game_exit_pregame_encoding },
	{ sizeof(message_client_map_is_precached_pregame), message_client_map_is_precached_pregame_encoding },
	{ sizeof(message_server_game_update), message_server_game_update_encoding },
	{ sizeof(message_server_add_player_ingame), message_server_add_player_ingame_encoding },
	{ sizeof(message_server_remove_player_ingame), message_server_remove_player_ingame_encoding },
	{ sizeof(message_server_game_over), message_server_game_over_encoding },
	{ sizeof(message_client_loaded), message_client_loaded_encoding },
	{ sizeof(message_client_game_update), message_client_game_update_encoding },
	{ sizeof(message_client_add_player_request_ingame), message_client_add_player_request_ingame_encoding },
	{ sizeof(message_client_remove_player_request_ingame), message_client_remove_player_request_ingame_encoding },
	{ sizeof(message_client_host_crashed_cry_for_help), message_client_host_crashed_cry_for_help_encoding },
	{ sizeof(message_client_join_new_host), message_client_join_new_host_encoding },
	{ sizeof(message_server_switch_to_pregame), message_server_switch_to_pregame_encoding },
	{ sizeof(message_server_graceful_game_exit_postgame), message_server_graceful_game_exit_postgame_encoding },
	{ sizeof(message_client_remove_player_request_postgame), message_client_remove_player_request_postgame_encoding },
	{ sizeof(message_client_switch_to_pregame), message_client_switch_to_pregame_encoding },
	{ sizeof(message_client_graceful_game_exit_postgame), message_client_graceful_game_exit_postgame_encoding }
};

static dword network_game_message_buffer[(MAXIMUM_NETWORK_GAME_ENCODED_MESSAGE_SIZE + sizeof(dword)) / sizeof(dword)];

/* ---------- public code */

unsigned short *create_network_game_message(short packet_type, void *message_struct, unsigned short message_struct_size)
{
	byte encoded_message[MAXIMUM_NETWORK_GAME_ENCODED_MESSAGE_SIZE];
	long encoded_message_size = sizeof(encoded_message);
	message_header *message = NULL;
	char const *packet_type_name = "<unknown packet type>";

#ifdef DEBUG
	switch (packet_type)
	{
	case _message_type_client_broadcast_game_search:
		match_assert(THIS_FILE, 145, message_struct_size==sizeof(message_client_broadcast_game_search));
		break;
	case _message_type_client_ping:
		match_assert(THIS_FILE, 146, message_struct_size==sizeof(message_client_ping));
		break;
	case _message_type_server_game_advertise:
		match_assert(THIS_FILE, 149, message_struct_size==sizeof(message_server_game_advertise));
		break;
	case _message_type_server_pong:
		match_assert(THIS_FILE, 150, message_struct_size==sizeof(message_server_pong));
		break;
	case _message_type_server_machine_accepted:
		match_assert(THIS_FILE, 153, message_struct_size==sizeof(message_server_machine_accepted));
		break;
	case _message_type_server_machine_rejected:
		match_assert(THIS_FILE, 154, message_struct_size==sizeof(message_server_machine_rejected));
		break;
	case _message_type_server_game_settings_update:
		match_assert(THIS_FILE, 155, message_struct_size==sizeof(message_server_game_settings_update));
		break;
	case _message_type_server_pregame_countdown:
		match_assert(THIS_FILE, 156, message_struct_size==sizeof(message_server_pregame_countdown));
		break;
	case _message_type_server_pregame_keep_alive:
		match_assert(THIS_FILE, 157, message_struct_size==sizeof(message_server_pregame_keep_alive));
		break;
	case _message_type_server_begin_game:
		match_assert(THIS_FILE, 158, message_struct_size==sizeof(message_server_begin_game));
		break;
	case _message_type_server_graceful_game_exit_pregame:
		match_assert(THIS_FILE, 159, message_struct_size==sizeof(message_server_graceful_game_exit_pregame));
		break;
	case _message_type_server_postgame_keep_alive:
		match_assert(THIS_FILE, 162, message_struct_size==sizeof(message_server_postgame_keep_alive));
		break;
	case _message_type_client_join_game_request:
		match_assert(THIS_FILE, 165, message_struct_size==sizeof(message_client_join_game_request));
		break;
	case _message_type_client_add_player_request_pregame:
		match_assert(THIS_FILE, 166, message_struct_size==sizeof(message_client_add_player_request_pregame));
		break;
	case _message_type_client_remove_player_request_pregame:
		match_assert(THIS_FILE, 167, message_struct_size==sizeof(message_client_remove_player_request_pregame));
		break;
	case _message_type_client_settings_request:
		match_assert(THIS_FILE, 168, message_struct_size==sizeof(message_client_settings_request));
		break;
	case _message_type_client_player_settings_request:
		match_assert(THIS_FILE, 169, message_struct_size==sizeof(message_client_player_settings_request));
		break;
	case _message_type_client_game_start_request:
		match_assert(THIS_FILE, 170, message_struct_size==sizeof(message_client_game_start_request));
		break;
	case _message_type_client_graceful_game_exit_pregame:
		match_assert(THIS_FILE, 171, message_struct_size==sizeof(message_client_graceful_game_exit_pregame));
		break;
	case _message_type_client_map_is_precached_pregame:
		match_assert(THIS_FILE, 172, message_struct_size==sizeof(message_client_map_is_precached_pregame));
		break;
	case _message_type_server_game_update:
		match_assert(THIS_FILE, 175, message_struct_size==sizeof(message_server_game_update));
		break;
	case _message_type_server_add_player_ingame:
		match_assert(THIS_FILE, 176, message_struct_size==sizeof(message_server_add_player_ingame));
		break;
	case _message_type_server_remove_player_ingame:
		match_assert(THIS_FILE, 177, message_struct_size==sizeof(message_server_remove_player_ingame));
		break;
	case _message_type_server_game_over:
		match_assert(THIS_FILE, 178, message_struct_size==sizeof(message_server_game_over));
		break;
	case _message_type_client_loaded:
		match_assert(THIS_FILE, 181, message_struct_size==sizeof(message_client_loaded));
		break;
	case _message_type_client_game_update:
		match_assert(THIS_FILE, 182, message_struct_size==sizeof(message_client_game_update));
		break;
	case _message_type_client_add_player_request_ingame:
		match_assert(THIS_FILE, 183, message_struct_size==sizeof(message_client_add_player_request_ingame));
		break;
	case _message_type_client_remove_player_request_ingame:
		match_assert(THIS_FILE, 184, message_struct_size==sizeof(message_client_remove_player_request_ingame));
		break;
	case _message_type_client_host_crashed_cry_for_help:
		match_assert(THIS_FILE, 186, message_struct_size==sizeof(message_client_host_crashed_cry_for_help));
		break;
	case _message_type_client_join_new_host:
		match_assert(THIS_FILE, 187, message_struct_size==sizeof(message_client_join_new_host));
		break;
	case _message_type_server_switch_to_pregame:
		match_assert(THIS_FILE, 190, message_struct_size==sizeof(message_server_switch_to_pregame));
		break;
	case _message_type_server_graceful_game_exit_postgame:
		match_assert(THIS_FILE, 191, message_struct_size==sizeof(message_server_graceful_game_exit_postgame));
		break;
	case _message_type_client_remove_player_request_postgame:
		match_assert(THIS_FILE, 194, message_struct_size==sizeof(message_client_remove_player_request_postgame));
		break;
	case _message_type_client_switch_to_pregame:
		match_assert(THIS_FILE, 195, message_struct_size==sizeof(message_client_switch_to_pregame));
		break;
	case _message_type_client_graceful_game_exit_postgame:
		match_assert(THIS_FILE, 196, message_struct_size==sizeof(message_client_graceful_game_exit_postgame));
		break;
	default:
		match_vassert(THIS_FILE, 198, false, "unknown network game message structure type");
		break;
	}
#endif

	switch (packet_type)
	{
	case _message_type_client_broadcast_game_search:
		packet_type_name = "_message_type_client_broadcast_game_search";
		break;
	case _message_type_client_ping:
		packet_type_name = "_message_type_client_ping";
		break;
	case _message_type_server_game_advertise:
		packet_type_name = "_message_type_server_game_advertise";
		break;
	case _message_type_server_pong:
		packet_type_name = "_message_type_server_pong";
		break;
	case _message_type_server_machine_accepted:
		packet_type_name = "_message_type_server_machine_accepted";
		break;
	case _message_type_server_machine_rejected:
		packet_type_name = "_message_type_server_machine_rejected";
		break;
	case _message_type_server_game_settings_update:
		packet_type_name = "_message_type_server_game_settings_update";
		break;
	case _message_type_server_pregame_countdown:
		packet_type_name = "_message_type_server_pregame_countdown";
		break;
	case _message_type_server_begin_game:
		packet_type_name = "_message_type_server_begin_game";
		break;
	case _message_type_server_graceful_game_exit_pregame:
		packet_type_name = "_message_type_server_graceful_game_exit_pregame";
		break;
	case _message_type_client_join_game_request:
		packet_type_name = "_message_type_client_join_game_request";
		break;
	case _message_type_client_add_player_request_pregame:
		packet_type_name = "_message_type_client_add_player_request_pregame";
		break;
	case _message_type_client_remove_player_request_pregame:
		packet_type_name = "_message_type_client_remove_player_request_pregame";
		break;
	case _message_type_client_settings_request:
		packet_type_name = "_message_type_client_settings_request";
		break;
	case _message_type_client_graceful_game_exit_pregame:
		packet_type_name = "_message_type_client_graceful_game_exit_pregame";
		break;
	case _message_type_server_game_update:
		packet_type_name = "_message_type_server_game_update";
		break;
	case _message_type_server_add_player_ingame:
		packet_type_name = "_message_type_server_add_player_ingame";
		break;
	case _message_type_server_remove_player_ingame:
		packet_type_name = "_message_type_server_remove_player_ingame";
		break;
	case _message_type_server_game_over:
		packet_type_name = "_message_type_server_game_over";
		break;
	case _message_type_client_loaded:
		packet_type_name = "_message_type_client_loaded";
		break;
	case _message_type_client_game_update:
		packet_type_name = "_message_type_client_game_update";
		break;
	case _message_type_client_add_player_request_ingame:
		packet_type_name = "_message_type_client_add_player_request_ingame";
		break;
	case _message_type_client_remove_player_request_ingame:
		packet_type_name = "_message_type_client_remove_player_request_ingame";
		break;
	case _message_type_client_host_crashed_cry_for_help:
		packet_type_name = "_message_type_client_host_crashed_cry_for_help";
		break;
	case _message_type_client_join_new_host:
		packet_type_name = "_message_type_client_join_new_host";
		break;
	case _message_type_server_switch_to_pregame:
		packet_type_name = "_message_type_server_switch_to_pregame";
		break;
	case _message_type_server_graceful_game_exit_postgame:
		packet_type_name = "_message_type_server_graceful_game_exit_postgame";
		break;
	case _message_type_client_remove_player_request_postgame:
		packet_type_name = "_message_type_client_remove_player_request_postgame";
		break;
	case _message_type_client_switch_to_pregame:
		packet_type_name = "_message_type_client_switch_to_pregame";
		break;
	case _message_type_client_graceful_game_exit_postgame:
		packet_type_name = "_message_type_client_graceful_game_exit_postgame";
		break;
	}

	if (encode_network_game_message(message_struct, encoded_message, &encoded_message_size, packet_type))
	{
		if (encoded_message_size < sizeof(encoded_message))
		{
			encoded_message[encoded_message_size] = (byte)packet_type;
			encoded_message_size++;

			message = create_message(_message_type_packet, encoded_message, (word)encoded_message_size, network_game_message_buffer, sizeof(network_game_message_buffer));
			if (message)
			{
			}
			else
			{
				network_event("create_message() failed");
			}
		}
		else
		{
			network_event("encoded message too large to append packet type");
		}
	}
	else
	{
		network_event("encode_network_game_message() failed");
	}

	return message;
}

bool decode_network_game_message(void *message_struct, void *encoded_message, short *encoded_message_size, short *expected_packet_type)
{
	bool success = false;
	short packet_type;

	match_assert(THIS_FILE, 309, message_struct != NULL);
	match_assert(THIS_FILE, 310, encoded_message != NULL);
	match_assert(THIS_FILE, 311, encoded_message_size != NULL);
	match_assert(THIS_FILE, 312, *encoded_message_size>0);
	match_assert(THIS_FILE, 313, expected_packet_type != NULL);
	match_assert(THIS_FILE, 314, *expected_packet_type>=0);
	match_assert(THIS_FILE, 315, *expected_packet_type<NUMBER_OF_NETWORK_GAME_MESSAGE_TYPES);

	packet_type = ((byte *)encoded_message)[*encoded_message_size - 1];
	if (packet_type == *expected_packet_type)
	{
		success = data_decode(message_struct, network_game_messages[packet_type].structure_size, network_game_messages[packet_type].encoding, encoded_message, *encoded_message_size - 1, false);
		if (!success)
		{
			network_event("decode_network_game_message() failed");
		}
	}
	else
	{
		network_event("actual message packet type != expected packet type");
	}

	return success;
}

bool pack_network_game_message_into_raw_message(unsigned short const *message, s_network_message_raw_data *raw_message)
{
	bool success = false;
	long message_type;
	long message_flags;
	long header_size;
	long encoded_size;
	long packet_type;

	match_assert(THIS_FILE, 352, message);

	message_type = GET_MESSAGE_TYPE(*message);
	message_flags = GET_MESSAGE_FLAGS(*message);
	header_size = GET_MESSAGE_SIZE(*message);

	if (message_flags == 0 && message_type == _message_type_packet)
	{
		encoded_size = header_size - sizeof(message_header) - sizeof(byte);
		packet_type = ((byte const *)message)[header_size - 1];

		if (encoded_size >= 0 && encoded_size <= k_network_message_raw_data_maximum_size)
		{
			match_assert(THIS_FILE, 368, raw_message);

			raw_message->header.raw_message_size = encoded_size;
			raw_message->header.raw_message_type = packet_type;
			csmemcpy(raw_message->data, message + 1, header_size - sizeof(message_header));
			success = true;
		}
		else
		{
			error(_error_silent, "### NET pack_network_game_message_into_raw_message: encoded size %d outside valid range [0, %d]", encoded_size, k_network_message_raw_data_maximum_size);
		}
	}
	else
	{
		error(_error_silent, "### NET pack_network_game_message_into_raw_message: can only pack unencrypted messages of type _message_type_packet!");
	}

	return success;
}

unsigned short *unpack_network_game_message_from_raw_message(s_network_message_raw_data const *raw_message, void *buffer, unsigned short buffer_size)
{
	message_header *message = NULL;

	match_assert(THIS_FILE, 397, raw_message);
	match_assert(THIS_FILE, 398, buffer);

	if (raw_message->header.raw_message_type >= 0 && raw_message->header.raw_message_type < NUMBER_OF_NETWORK_GAME_MESSAGE_TYPES &&
		raw_message->header.raw_message_size >= 0 && raw_message->header.raw_message_size <= k_network_message_raw_data_maximum_size)
	{
		byte encoded_buffer[MAXIMUM_NETWORK_GAME_ENCODED_MESSAGE_SIZE + sizeof(byte)];
		long encoded_message_size = raw_message->header.raw_message_size;

		csmemcpy(encoded_buffer, raw_message->data, encoded_message_size);
		encoded_buffer[encoded_message_size] = (byte)raw_message->header.raw_message_type;
		encoded_message_size++;

		message = create_message(_message_type_packet, encoded_buffer, (word)encoded_message_size, buffer, buffer_size);
	}

	return message;
}

#ifdef DEBUG
void network_event(char *format, ...)
{
	va_list arglist;

	match_assert(THIS_FILE, 430, format);

	va_start(arglist, format);
	_vsnprintf(temporary, sizeof(temporary) - 1, format, arglist);
	va_end(arglist);
	error(_error_log, temporary);
}
#endif

/* ---------- private code */

static bool encode_network_game_message(void *message_struct, void *encoded_message, long *encoded_message_size, unsigned short packet_type)
{
	bool success = data_encode(message_struct, network_game_messages[packet_type].structure_size, network_game_messages[packet_type].encoding, encoded_message, encoded_message_size, false);

	return success;
}
