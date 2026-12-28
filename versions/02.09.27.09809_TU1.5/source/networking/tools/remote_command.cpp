/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/remote/hs_remote.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data_packet_groups.h"
#include "memory/data_packets.h"
#include "memory/static_arrays.h"
#include "networking/tools/remote_command.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario_lights.h"
#include "sound/sound_remote.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\tools\\remote_command.cpp"

enum
{
	_remote_command_map_reset = 0,
	_remote_command_map_synch,
	_remote_command_camera,
	_remote_command_add_object,
	_remote_command_modify_object,
	_remote_command_delete_object,
	_remote_command_sound_command,
	_remote_command_hs_expression,
	_remote_command_tag_placement,
	_remote_command_flag_placement,
	NUMBER_OF_REMOTE_COMMANDS,
};

enum
{
	REMOTE_COMMAND_CHUNK_SIZE = 32,
	REMOTE_COMMAND_PORT = 1030,
	REMOTE_COMMAND_PACKET_VERSION = 1,
	MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE = 32,
	MAXIMUM_DECODED_REMOTE_COMMAND_PACKET_SIZE = 1024,
	MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE = 1024,
	MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE = 65536,
	REMOTE_COMMAND_HEADER_START = '>',
	REMOTE_COMMAND_HEADER_PAYLOAD = ':',
	REMOTE_COMMAND_HEADER_END = '/',
	REMOTE_COMMAND_HEADER_TAG_LENGTH = 3,
};

enum
{
	_packet_class_remote_command = 0,
	NUMBER_OF_REMOTE_COMMAND_PACKET_CLASSES,
};

/* ---------- types */

struct remote_synchronize_map
{
	short bsp_index;
};

struct s_remote_sound_command
{
	long sound_command;
};

struct s_remote_tag_placement
{
	unsigned long group_tag;
	char tag_path[256];
};

struct s_remote_flag_placement
{
	real_point3d position;
	char name[32];
	char description[256];
};

struct remote_command_globals_s
{
	transport_endpoint *send_endpoint;
	transport_endpoint *receive_endpoint;
	transport_endpoint *listen_endpoint;
	long reception_header_size;
	char reception_header_buffer[MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE];
	long reception_packet_total_size;
	long reception_packet_payload_size;
	long reception_packet_received;
	char reception_packet_buffer[MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE];
	long last_camera_sync_milliseconds;
	s_observer_result last_camera_synch_state;
	long last_light_modify_index;
	long last_light_modify_time;
	s_scenario_light last_light_modify_state;
	long last_map_sync_time;
	long map_resync_count;
};

/* ---------- prototypes */

void remote_command_transport_shutdown(void *context);
bool remote_camera_update(long user_index, s_observer_result const *result);

static void remote_command_disconnect(void);
static bool remote_command_send_encoded(long encoded_command_size, void const *encoded_command_buffer, long payload_size, void const *payload);
static bool remote_command_process_received_chunk(char *buffer, long buffer_length);
static bool remote_command_process_command(long command_type, void const *command_buffer, long payload_size, void const *payload);
static bool remote_command_process_map_synch(remote_synchronize_map const *synch_map);
static bool remote_command_process_tag_placement(s_remote_tag_placement const *tag_placement);

/* ---------- globals */

extern char const *REMOTE_COMMAND_HEADER_TAG;
char const *REMOTE_COMMAND_HEADER_TAG = "RCN";

static remote_command_globals_s remote_command_globals;

static data_packet_field remote_command_packet_map_reset_fields[1] =
{
	{ __pack_end },
};

static data_packet_definition remote_command_packet_map_reset =
{
	"remote_command_packet_map_reset",
	0,
	0,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_map_reset_fields,
};

static data_packet_field remote_command_packet_map_synch_fields[2] =
{
	{ __pack_short, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_map_synch =
{
	"remote_command_packet_map_synch",
	0,
	2,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_map_synch_fields,
};

static data_packet_field remote_command_packet_camera_fields[13] =
{
	{ __pack_long, 3 },
	{ __pack_long, 1 },
	{ __pack_short, 2 },
	{ __pack_long, 3 },
	{ __pack_long, 3 },
	{ __pack_long, 3 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 2 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_camera =
{
	"remote_command_packet_camera",
	0,
	84,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_camera_fields,
};

static data_packet_field remote_command_packet_add_object_fields[4] =
{
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_add_object =
{
	"remote_command_packet_add_object",
	0,
	12,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_add_object_fields,
};

static data_packet_field remote_command_packet_modify_object_fields[7] =
{
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_modify_object =
{
	"remote_command_packet_modify_object",
	0,
	276,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_modify_object_fields,
};

static data_packet_field remote_command_packet_delete_object_fields[5] =
{
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_long, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_delete_object =
{
	"remote_command_packet_delete_object",
	0,
	16,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_delete_object_fields,
};

static data_packet_field remote_command_packet_sound_command_fields[2] =
{
	{ __pack_long, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_sound_command =
{
	"remote_command_packet_sound_command",
	0,
	4,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_sound_command_fields,
};

static data_packet_field remote_command_packet_hs_expression_fields[2] =
{
	{ __pack_string, 768 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_hs_expression =
{
	"remote_command_packet_hs_expression",
	0,
	769,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_hs_expression_fields,
};

static data_packet_field remote_command_packet_tag_placement_fields[3] =
{
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_tag_placement =
{
	"remote_command_packet_tag_placement",
	0,
	260,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_tag_placement_fields,
};

static data_packet_field remote_command_packet_flag_placement_fields[4] =
{
	{ __pack_long, 3 },
	{ __pack_string, 31 },
	{ __pack_string, 255 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_flag_placement =
{
	"remote_command_packet_flag_placement",
	0,
	300,
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_flag_placement_fields,
};

static data_packet_group_packet remote_command_packets_group_packets[10] =
{
	{ _packet_class_remote_command, &remote_command_packet_map_reset },
	{ _packet_class_remote_command, &remote_command_packet_map_synch },
	{ _packet_class_remote_command, &remote_command_packet_camera },
	{ _packet_class_remote_command, &remote_command_packet_add_object },
	{ _packet_class_remote_command, &remote_command_packet_modify_object },
	{ _packet_class_remote_command, &remote_command_packet_delete_object },
	{ _packet_class_remote_command, &remote_command_packet_sound_command },
	{ _packet_class_remote_command, &remote_command_packet_hs_expression },
	{ _packet_class_remote_command, &remote_command_packet_tag_placement },
	{ _packet_class_remote_command, &remote_command_packet_flag_placement },
};

static data_packet_group_definition remote_command_packets_group =
{
	"remote_command_packets_group",
	NUMBER_OF_REMOTE_COMMANDS,
	NUMBER_OF_REMOTE_COMMAND_PACKET_CLASSES,
	MAXIMUM_DECODED_REMOTE_COMMAND_PACKET_SIZE,
	MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE,
	remote_command_packets_group_packets,
};

/* ---------- public code */

void remote_command_initialize(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: native builds keep the game system slot without starting a developer service. */
	remote_command_globals.reception_header_size = NONE;
	remote_command_globals.last_light_modify_index = NONE;
	data_packet_group_initialize(&remote_command_packets_group);
	remote_command_globals.map_resync_count = 0;
	remote_command_globals.last_map_sync_time = 0;

	if (remote_command_globals.listen_endpoint == NULL)
	{
		remote_command_globals.listen_endpoint = transport_endpoint_create(_transport_type_tcp);
		if (remote_command_globals.listen_endpoint != NULL)
		{
			transport_address server_address = { 0 };
			transport_register_transition_functions(NULL, remote_command_transport_shutdown, NULL, NULL);
			transport_get_listen_address(&server_address, REMOTE_COMMAND_PORT);
			if (transport_endpoint_bind(remote_command_globals.listen_endpoint, &server_address) &&
				transport_endpoint_listen(remote_command_globals.listen_endpoint))
			{
			}
			else
			{
				error(_error_silent, "### ERROR remote command client couldn't listen for incoming commands");
				transport_endpoint_delete(remote_command_globals.listen_endpoint);
				remote_command_globals.listen_endpoint = NULL;
			}
		}
		else
		{
			error(_error_silent, "### ERROR remote command client couldn't create_transport_endpoint() for incoming commands");
		}
	}
#endif
}

void remote_command_transport_shutdown(
	void *context)
{
	remote_command_dispose();
}

void remote_command_dispose(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: no native transport was opened. */
	remote_command_disconnect();
	if (remote_command_globals.listen_endpoint != NULL)
	{
		transport_endpoint_delete(remote_command_globals.listen_endpoint);
		remote_command_globals.listen_endpoint = NULL;
	}
#endif
}

bool remote_command_connect(
	char const *client_name)
{
	bool success = false;
	return success;
}

bool remote_command_connected(
	void)
{
	bool connected = false;
	if (remote_command_globals.send_endpoint != NULL)
	{
		connected = transport_endpoint_connected(remote_command_globals.send_endpoint);
	}
	return connected;
}

bool remote_command_send(
	long command_type,
	void const *command_structure,
	long payload_size,
	void const *payload)
{
	bool success = false;

	match_assert(THIS_FILE, 767, (command_type >= 0) && (command_type < NUMBER_OF_REMOTE_COMMANDS));

	if (remote_command_connected())
	{
		short encoded_packet_size = MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE;
		char encoded_packet[MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE];
		if (data_packet_group_encode_packet(
			&remote_command_packets_group,
			const_cast<void *>(command_structure),
			encoded_packet,
			&encoded_packet_size,
			static_cast<short>(command_type),
			REMOTE_COMMAND_PACKET_VERSION))
		{
			success = remote_command_send_encoded(encoded_packet_size, encoded_packet, payload_size, payload);
		}
		else
		{
			error(_error_silent, "### ERROR remote command couldn't encode packet type %d (%s)", command_type, data_packet_groups_get_error());
		}
	}

	return success;
}

void remote_command_process(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: the native frame loop does not poll developer services. */
	if (remote_command_globals.listen_endpoint != NULL && transport_endpoint_readable(remote_command_globals.listen_endpoint))
	{
		transport_endpoint *endpoint = transport_endpoint_accept(remote_command_globals.listen_endpoint);
		if (endpoint != NULL)
		{
			if (remote_command_globals.receive_endpoint != NULL)
			{
				error(_error_silent, "### remote connection attempt causing us to drop existing connection to a host");
				remote_command_disconnect();
			}
			match_assert(THIS_FILE, 812, remote_command_globals.receive_endpoint==NULL);
			remote_command_globals.receive_endpoint = endpoint;
			if (transport_endpoint_writeable(remote_command_globals.receive_endpoint))
			{
				remote_command_globals.send_endpoint = remote_command_globals.receive_endpoint;
			}
			error(_error_silent, "received a connection from a remote host!");
		}
	}

	if (remote_command_globals.send_endpoint != NULL)
	{
		if (transport_endpoint_connected(remote_command_globals.send_endpoint) &&
			transport_endpoint_writeable(remote_command_globals.send_endpoint))
		{
		}
		else
		{
			error(_error_silent, "### lost connection to remote xbox");
			remote_command_disconnect();
		}
	}

	if (remote_command_globals.receive_endpoint != NULL)
	{
		while (transport_endpoint_connected(remote_command_globals.receive_endpoint) &&
			transport_endpoint_readable(remote_command_globals.receive_endpoint))
		{
			char buffer[REMOTE_COMMAND_CHUNK_SIZE];
			long buffer_length = transport_endpoint_read(remote_command_globals.receive_endpoint, buffer, sizeof(buffer));
			if (buffer_length > 0)
			{
				if (!remote_command_process_received_chunk(buffer, buffer_length))
				{
					error(_error_silent, "### ERROR remote command client couldn't process received command");
					remote_command_disconnect();
					break;
				}
			}
			else
			{
				error(_error_silent, "### lost connection to remote host");
				remote_command_disconnect();
				break;
			}
		}
	}

	if (game_in_progress())
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				s_observer_result const *observer = observer_try_and_get_camera(user_index);
				if (observer != NULL)
				{
					remote_camera_update(user_index, observer);
				}
			}
		}
	}
#endif
}

bool remote_scenario_update(
	void)
{
	return false;
}

bool remote_camera_update(
	long user_index,
	s_observer_result const *result)
{
	return false;
}

void remote_camera_force_update(
	void)
{
}

bool remote_add_object(
	long object_type,
	long original_object_count)
{
	return false;
}

bool remote_modify_object(
	long object_type,
	long current_object_count,
	long scenario_datum_index,
	bool force_transmission)
{
	return false;
}

bool remote_delete_object(
	long object_type,
	long pre_deletion_object_count,
	long deleted_scenario_datum_index)
{
	return false;
}

bool remote_add_light(
	long original_light_count)
{
	return false;
}

bool remote_modify_light(
	long current_light_count,
	long scenario_light_index,
	bool force_transmission)
{
	return false;
}

bool remote_delete_light(
	long original_light_count,
	long scenario_light_index)
{
	return false;
}

bool remote_sound_command(
	long sound_command,
	void *command_data,
	long command_length)
{
	return false;
}

bool remote_hs_expression_send(
	char const *expression)
{
	return false;
}

bool remote_tag_placement(
	unsigned long group_tag,
	char const *tag_path)
{
	return false;
}

void remote_flag_new(
	char const *name,
	char const *description,
	real_point3d const *position)
{
	match_assert(THIS_FILE, 1910, name);
	match_assert(THIS_FILE, 1911, description);
	match_assert(THIS_FILE, 1912, position);

	s_remote_flag_placement placement_command;
	placement_command.position = *position;
	csstrnzcpy(placement_command.name, name, sizeof(placement_command.name));
	csstrnzcpy(placement_command.description, description, sizeof(placement_command.description));
	remote_command_send(_remote_command_flag_placement, &placement_command, 0, NULL);
}

/* ---------- private code */

static void remote_command_disconnect(
	void)
{
	if (remote_command_globals.receive_endpoint != NULL)
	{
		if (remote_command_globals.send_endpoint == remote_command_globals.receive_endpoint)
		{
			remote_command_globals.send_endpoint = NULL;
		}
		transport_endpoint_delete(remote_command_globals.receive_endpoint);
		remote_command_globals.receive_endpoint = NULL;
	}
	if (remote_command_globals.send_endpoint != NULL)
	{
		transport_endpoint_delete(remote_command_globals.send_endpoint);
		remote_command_globals.send_endpoint = NULL;
	}
}

static bool remote_command_send_encoded(
	long encoded_command_size,
	void const *encoded_command_buffer,
	long payload_size,
	void const *payload)
{
#ifdef OPENH2_NATIVE
	/* port: native builds have no developer transport for outgoing commands. */
	return false;
#else
	bool success = false;

	match_assert(THIS_FILE, 721, (encoded_command_size > 0) && (encoded_command_size <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE));
	match_assert(THIS_FILE, 722, encoded_command_buffer);
	match_assert(THIS_FILE, 724, ((payload_size == 0) && (payload == NULL)) || ((payload_size > 0) && (payload_size <= MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE) && (payload != NULL)));

	if (remote_command_connected())
	{
		char packet[MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE + MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE];
		long total_size = encoded_command_size + payload_size;
		long packet_size = 0;

		packet_size += _snprintf(
			packet,
			MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE,
			"%c%s%d:%d%c",
			REMOTE_COMMAND_HEADER_START,
			REMOTE_COMMAND_HEADER_TAG,
			total_size,
			payload_size,
			REMOTE_COMMAND_HEADER_END);
		csmemcpy(packet + packet_size, encoded_command_buffer, static_cast<unsigned int>(encoded_command_size));
		packet_size += encoded_command_size;
		if (payload_size > 0)
		{
			csmemcpy(packet + packet_size, payload, static_cast<unsigned int>(payload_size));
			packet_size += payload_size;
		}
		match_assert(THIS_FILE, 745, remote_command_globals.send_endpoint!=NULL);
		long bytes_written = transport_endpoint_write(remote_command_globals.send_endpoint, packet, static_cast<short>(packet_size));
		success = bytes_written > 0;
		if (!success)
		{
			error(_error_silent, "### lost connection to remote xbox");
			remote_command_disconnect();
		}
	}

	return success;
#endif
}

static bool remote_command_process_received_chunk(
	char *buffer,
	long buffer_length)
{
	match_assert(THIS_FILE, 926, buffer);
	match_assert(THIS_FILE, 927, buffer_length > 0);

	long buffer_index = 0;
	while (buffer_index < buffer_length)
	{
		while (buffer_index < buffer_length && remote_command_globals.reception_packet_total_size == 0)
		{
			char input_character = buffer[buffer_index];
			buffer_index++;
			if (input_character == REMOTE_COMMAND_HEADER_START)
			{
				remote_command_globals.reception_header_size = 0;
			}
			else if (input_character == REMOTE_COMMAND_HEADER_END && remote_command_globals.reception_header_size > 0)
			{
				remote_command_globals.reception_header_buffer[remote_command_globals.reception_header_size] = 0;
				if (remote_command_globals.reception_header_buffer[0] == REMOTE_COMMAND_HEADER_START)
				{
					if (strncmp(&remote_command_globals.reception_header_buffer[1], REMOTE_COMMAND_HEADER_TAG, REMOTE_COMMAND_HEADER_TAG_LENGTH) == 0)
					{
						char const *packet_length_string = &remote_command_globals.reception_header_buffer[1 + REMOTE_COMMAND_HEADER_TAG_LENGTH];
						char const *separator = strchr(packet_length_string, REMOTE_COMMAND_HEADER_PAYLOAD);
						long payload_size = 0;
						long packet_length = atoi(packet_length_string);
						if (separator != NULL)
						{
							payload_size = atoi(separator + 1);
						}
						long encoded_packet_length = packet_length - payload_size;
						if (encoded_packet_length > 0 && encoded_packet_length <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE && payload_size < MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE)
						{
							remote_command_globals.reception_packet_total_size = packet_length;
							remote_command_globals.reception_packet_payload_size = payload_size;
							remote_command_globals.reception_packet_received = 0;
						}
					}
				}
				remote_command_globals.reception_header_size = NONE;
			}

			if (remote_command_globals.reception_header_size >= 0)
			{
				if (remote_command_globals.reception_header_size >= static_cast<long>(NUMBEROF(remote_command_globals.reception_header_buffer)) - 1)
				{
					remote_command_globals.reception_header_size = NONE;
					remote_command_globals.reception_packet_total_size = 0;
					remote_command_globals.reception_packet_payload_size = 0;
					remote_command_globals.reception_packet_received = 0;
				}
				else
				{
					remote_command_globals.reception_header_buffer[remote_command_globals.reception_header_size] = input_character;
					remote_command_globals.reception_header_size++;
				}
			}
		}

		if (remote_command_globals.reception_packet_total_size > 0)
		{
			long expected_length = remote_command_globals.reception_packet_total_size - remote_command_globals.reception_packet_received;
			long add_length = MIN(expected_length, buffer_length - buffer_index);
			match_assert(THIS_FILE, 1006, remote_command_globals.reception_packet_received + add_length <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE);
			csmemcpy(
				&remote_command_globals.reception_packet_buffer[remote_command_globals.reception_packet_received],
				&buffer[buffer_index],
				static_cast<unsigned int>(add_length));
			buffer_index += add_length;
			remote_command_globals.reception_packet_received += add_length;
			match_assert(THIS_FILE, 1012, remote_command_globals.reception_packet_received <= remote_command_globals.reception_packet_total_size);
			if (remote_command_globals.reception_packet_received == remote_command_globals.reception_packet_total_size)
			{
				long original_encoded_size = remote_command_globals.reception_packet_total_size - remote_command_globals.reception_packet_payload_size;
				short encoded_packet_size = static_cast<short>(original_encoded_size);
				char decoded_packet[MAXIMUM_DECODED_REMOTE_COMMAND_PACKET_SIZE];
				short packet_type;
				short packet_version;
				if (data_packet_group_decode_packet(
					&remote_command_packets_group,
					decoded_packet,
					remote_command_globals.reception_packet_buffer,
					&encoded_packet_size,
					&packet_type,
					&packet_version,
					_packet_class_remote_command))
				{
					char const *payload = (remote_command_globals.reception_packet_payload_size == 0)
						? NULL
						: &remote_command_globals.reception_packet_buffer[original_encoded_size];
					if (packet_version != REMOTE_COMMAND_PACKET_VERSION)
					{
						error(_error_silent, "### ERROR remote command client received packet of wrong version (%d != REMOTE_COMMAND_PACKET_VERSION %d)", packet_version, REMOTE_COMMAND_PACKET_VERSION);
					}
					else if (remote_command_process_command(packet_type, decoded_packet, remote_command_globals.reception_packet_payload_size, payload))
					{
					}
					else
					{
						error(_error_silent, "### ERROR remote command client couldn't process command type %d (range [0, %d)", packet_type, NUMBER_OF_REMOTE_COMMANDS);
					}
				}
				else
				{
					char const *error_string = data_packet_groups_get_error();
					error(_error_silent, "### ERROR remote command client couldn't decode packet; reason '%s'", (error_string == NULL) ? "unknown" : error_string);
				}
				remote_command_globals.reception_header_size = NONE;
				remote_command_globals.reception_packet_total_size = 0;
				remote_command_globals.reception_packet_payload_size = 0;
				remote_command_globals.reception_packet_received = 0;
			}
		}
	}

	return true;
}

static bool remote_command_process_command(
	long command_type,
	void const *command_buffer,
	long payload_size,
	void const *payload)
{
	bool success = false;

	if (game_in_progress())
	{
		switch (command_type)
		{
		case _remote_command_map_reset:
			main_reset_map();
			success = true;
			break;

		case _remote_command_map_synch:
			remote_command_process_map_synch(static_cast<remote_synchronize_map const *>(command_buffer));
			success = true;
			break;

		case _remote_command_camera:
			director_synchronize_with_remote_camera(static_cast<s_observer_result const *>(command_buffer));
			remote_command_globals.last_camera_sync_milliseconds =
				static_cast<long>(static_cast<real>(system_milliseconds()) + game_ticks_to_seconds(1.0f));
			success = true;
			break;

		case _remote_command_tag_placement:
			success = remote_command_process_tag_placement(static_cast<s_remote_tag_placement const *>(command_buffer));
			break;

		case _remote_command_sound_command:
			success = process_remote_sound_command(
				static_cast<s_remote_sound_command const *>(command_buffer)->sound_command,
				payload,
				payload_size);
			break;

		case _remote_command_hs_expression:
			success = hs_process_remote_command(static_cast<char const *>(command_buffer));
			break;

		default:
			break;
		}
	}

	return success;
}

static bool remote_command_process_map_synch(
	remote_synchronize_map const *synch_map)
{
	remote_command_globals.map_resync_count++;
	return true;
}

static bool remote_command_process_tag_placement(
	s_remote_tag_placement const *tag_placement)
{
	cheat_drop_tag(tag_placement->group_tag, tag_placement->tag_path, false);
	return true;
}
