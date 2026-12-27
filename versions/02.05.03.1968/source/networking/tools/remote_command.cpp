/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs_remote.h"
#include "main/console.h"
#include "main/main.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data_packet_groups.h"
#include "networking/tools/remote_command.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_dns_winsock.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "scenario/scenario_lights.h"
#include "sound/sound_remote.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TAG_BUILD
#include "cseries/cseries_platform.h"
#include <xboxdbg.h>
#endif

/* The game only has the functions: the scenario can be changed where there are tags. */
#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\remote_command.cpp"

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
	NUMBER_OF_REMOTE_COMMANDS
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
	MAXIMUM_REMOTE_HS_EXPRESSION_LENGTH = 1024,
	REMOTE_COMMAND_HEADER_START = '>',
	REMOTE_COMMAND_HEADER_PAYLOAD = ':',
	REMOTE_COMMAND_HEADER_END = '/',
	REMOTE_COMMAND_HEADER_TAG_LENGTH = 3
};

enum
{
	_packet_class_remote_command = 0,
	NUMBER_OF_REMOTE_COMMAND_PACKET_CLASSES
};

enum
{
	_remote_placement_light = 0,
	_remote_placement_object,
	NUMBER_OF_REMOTE_PLACEMENT_TYPES
};

enum
{
	REMOTE_CAMERA_SYNCH_TICKS = 4,
	REMOTE_OBJECT_SYNCH_TICKS = 2
};

#define REMOTE_COMMAND_REAL_EPSILON 0.01f
#define REMOTE_COMMAND_ANGLE_EPSILON 0.0087266462f // half a degree

/* ---------- macros */

#define REMOTE_COMMAND_REALS_EQUAL(a, b, epsilon) (fabs((a) - (b)) < epsilon)

#define REMOTE_COMMAND_POINTS_EQUAL(a, b) \
	(REMOTE_COMMAND_REALS_EQUAL((a).x, (b).x, REMOTE_COMMAND_REAL_EPSILON) && \
	REMOTE_COMMAND_REALS_EQUAL((a).y, (b).y, REMOTE_COMMAND_REAL_EPSILON) && \
	REMOTE_COMMAND_REALS_EQUAL((a).z, (b).z, REMOTE_COMMAND_REAL_EPSILON))

#define REMOTE_COMMAND_VECTORS_EQUAL(a, b) \
	(REMOTE_COMMAND_REALS_EQUAL((a).i, (b).i, REMOTE_COMMAND_REAL_EPSILON) && \
	REMOTE_COMMAND_REALS_EQUAL((a).j, (b).j, REMOTE_COMMAND_REAL_EPSILON) && \
	REMOTE_COMMAND_REALS_EQUAL((a).k, (b).k, REMOTE_COMMAND_REAL_EPSILON))

/* ---------- types */

struct remote_synchronize_map
{
	short bsp_index;
};

/* the functions that send these three have the same names */
struct remote_add_object
{
	long placement_type;
	long object_count; // before the change, as in the next two
	long object_type;
};

struct remote_modify_object
{
	long placement_type;
	long object_count;
	long object_type;
	long datum_index;
	long palette_index;
	char palette_name[256];
};

struct remote_delete_object
{
	long placement_type;
	long object_count;
	long object_type;
	long datum_index;
};

struct s_remote_sound_command
{
	long sound_command;
};

struct remote_hs_expression
{
	char expression[MAXIMUM_REMOTE_HS_EXPRESSION_LENGTH + 1];
};

struct s_remote_tag_placement
{
	unsigned long group_tag;
	char tag_path[256];
};

/* what the scenario can place, and how a remote command changes it */
struct remote_command_placement_handler
{
	long placement_type;
	char const *name;
	bool (*find_block)(long type, tag_block **block, tag_block **palette, long *element_size);
	bool (*apply_addition)(long type);
	bool (*apply_modification)(long type, long datum_index, void const *placement_data);
	bool (*apply_update)(long type, long datum_index);
	bool (*apply_deletion)(long type, long datum_index);
};

/* the reception of one connection, the globals below still have the same members of their own */
class c_reception_packet_manager
{
public:
	bool process_received_chunk(char *buffer, long buffer_length);

private:
	long reception_header_size;
	char reception_header_buffer[MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE];
	long reception_packet_total_size;
	long reception_packet_payload_size;
	long reception_packet_received;
	char reception_packet_buffer[MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE];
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
	long last_camera_synch_time;
	observer_result last_camera_synch_state;
	long last_light_modify_index;
	long last_light_modify_time;
	s_scenario_light last_light_modify_state;
};

/* ---------- prototypes */

static void remote_command_disconnect(void);
static bool remote_command_send_encoded(long encoded_command_size, void const *encoded_command_buffer, long payload_size, void const *payload);
static bool remote_command_process_received_chunk(char *buffer, long buffer_length);
static bool remote_command_process_command(long command_type, void const *command_buffer, long payload_size, void const *payload);
static bool remote_command_get_object_handler(char const *command_name, long placement_type, long object_type, remote_command_placement_handler const **out_handler, tag_block **out_datum_tag_block, tag_block **out_palette_tag_block, long *out_element_size);
static bool remote_command_process_add_object(struct remote_add_object const *command);
static bool remote_command_process_modify_object(struct remote_modify_object const *command, long placement_data_size, void const *placement_data);
static bool remote_command_process_delete_object(struct remote_delete_object const *command);
static bool remote_command_process_tag_placement(s_remote_tag_placement const *tag_placement);
static bool require_camera_transmission(observer_result const *new_result, observer_result const *old_result);
static bool require_object_transmission(s_scenario_object const *new_object, s_scenario_object const *old_object);
static bool require_light_transmission(s_scenario_light_datum const *new_light, s_scenario_light_datum const *old_light);
static bool find_scenario_datum_block(long type, tag_block **block, tag_block **palette, long *element_size);
static bool apply_object_addition(long type);
static bool apply_object_modification(long type, long datum_index, void const *placement_data);
static bool apply_object_update(long type, long datum_index);
static bool apply_object_deletion(long type, long datum_index);
static bool find_light_block(long type, tag_block **block, tag_block **palette, long *element_size);
static bool apply_light_addition(long type);
static bool apply_light_modification(long type, long scenario_light_index, void const *placement_data);
static bool apply_light_update(long type, long scenario_light_index);
static bool apply_light_deletion(long type, long scenario_light_index);

/* ---------- globals */

extern char const *REMOTE_COMMAND_HEADER_TAG;
char const *REMOTE_COMMAND_HEADER_TAG = "RCN";

static remote_command_globals_s remote_command_globals;

static remote_command_placement_handler const remote_command_placement_handlers[NUMBER_OF_REMOTE_PLACEMENT_TYPES] =
{
	{ _remote_placement_light, "light", find_light_block, apply_light_addition, apply_light_modification, apply_light_update, apply_light_deletion },
	{ _remote_placement_object, "object", find_scenario_datum_block, apply_object_addition, apply_object_modification, apply_object_update, apply_object_deletion },
};

static data_packet_field remote_command_packet_map_reset_fields[] =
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

static data_packet_field remote_command_packet_map_synch_fields[] =
{
	{ __pack_short, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_map_synch =
{
	"remote_command_packet_map_synch",
	0,
	sizeof(remote_synchronize_map),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_map_synch_fields,
};

static data_packet_field remote_command_packet_camera_fields[] =
{
	{ __pack_long, 3 },
	{ __pack_long, 1 },
	{ __pack_short, 2 },
	{ __pack_long, 3 },
	{ __pack_long, 3 },
	{ __pack_long, 3 },
	{ __pack_long, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_camera =
{
	"remote_command_packet_camera",
	0,
	sizeof(observer_result),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_camera_fields,
};

static data_packet_field remote_command_packet_add_object_fields[] =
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
	sizeof(struct remote_add_object),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_add_object_fields,
};

static data_packet_field remote_command_packet_modify_object_fields[] =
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
	sizeof(struct remote_modify_object),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_modify_object_fields,
};

static data_packet_field remote_command_packet_delete_object_fields[] =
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
	sizeof(struct remote_delete_object),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_delete_object_fields,
};

static data_packet_field remote_command_packet_sound_command_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_sound_command =
{
	"remote_command_packet_sound_command",
	0,
	sizeof(s_remote_sound_command),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_sound_command_fields,
};

static data_packet_field remote_command_packet_hs_expression_fields[] =
{
	{ __pack_string, MAXIMUM_REMOTE_HS_EXPRESSION_LENGTH },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_hs_expression =
{
	"remote_command_packet_hs_expression",
	0,
	sizeof(remote_hs_expression),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_hs_expression_fields,
};

static data_packet_field remote_command_packet_tag_placement_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_end },
};

static data_packet_definition remote_command_packet_tag_placement =
{
	"remote_command_packet_tag_placement",
	0,
	sizeof(s_remote_tag_placement),
	REMOTE_COMMAND_PACKET_VERSION,
	remote_command_packet_tag_placement_fields,
};

static data_packet_group_packet remote_command_packets_group_packets[NUMBER_OF_REMOTE_COMMANDS] =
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

void remote_command_initialize(void)
{
	remote_command_globals.reception_header_size = NONE;
	remote_command_globals.last_light_modify_index = NONE;
}

void remote_command_dispose(void)
{
	remote_command_disconnect();
	if (remote_command_globals.listen_endpoint != NULL)
	{
		transport_endpoint_delete(remote_command_globals.listen_endpoint);
		remote_command_globals.listen_endpoint = NULL;
	}
}

static void remote_command_disconnect(void)
{
	if (remote_command_globals.receive_endpoint == remote_command_globals.send_endpoint)
	{
		remote_command_globals.send_endpoint = NULL;
	}
	if (remote_command_globals.receive_endpoint != NULL)
	{
		transport_endpoint_delete(remote_command_globals.receive_endpoint);
		remote_command_globals.receive_endpoint = NULL;
	}
	if (remote_command_globals.send_endpoint != NULL)
	{
		transport_endpoint_delete(remote_command_globals.send_endpoint);
		remote_command_globals.send_endpoint = NULL;
	}
}

bool remote_command_connect(char const *client_name)
{
	bool success = false;
	transport_address address;
	dns_result result;

	csmemset(&address, 0, sizeof(address));
	if (client_name)
	{
		DmSetXboxNameNoRegister(client_name);
	}
	{
		unsigned long ipv4_address;

		if (DmGetAltAddress(&ipv4_address) == XBDM_NOERR)
		{
			transport_address_ipv4_build(&address, ipv4_address, REMOTE_COMMAND_PORT);
		}
	}

	if (!transport_address_valid(&address) && client_name)
	{
		csmemset(&result, 0, sizeof(result));
		csstrnzcpy(result.name, client_name, sizeof(result.name));
		if (transport_dns_name_to_address(&result))
		{
			for (long address_index = 0; address_index < k_maximum_dns_addresses; address_index++)
			{
				if (transport_address_valid(&result.addresses[address_index]))
				{
					csmemcpy(&address, &result.addresses[address_index], sizeof(address));
					address.port = REMOTE_COMMAND_PORT;
					break;
				}
			}
		}
		else
		{
			error(_error_silent, "### ERROR remote_command_connect: dns lookup on '%s' failed", client_name);
		}
	}

	if (transport_address_valid(&address))
	{
		remote_command_disconnect();
		match_assert(THIS_FILE, 573, remote_command_globals.send_endpoint == NULL);

		remote_command_globals.send_endpoint = transport_endpoint_create(_transport_type_tcp);
		if (remote_command_globals.send_endpoint)
		{
			if (transport_endpoint_connect(remote_command_globals.send_endpoint, &address))
			{
				transport_endpoint_set_blocking(remote_command_globals.send_endpoint, false);
				console_printf("connected to remote xbox '%s'...", transport_address_to_string(&address, result.name, sizeof(result.name), false, false));
				success = true;
			}
			else
			{
				error(_error_silent, "### couldn't connect to remote xbox '%s'", transport_address_to_string(&address, result.name, sizeof(result.name), false, false));
			}
		}
		else
		{
			error(_error_silent, "### ERROR remote_command_connect couldn't create an endpoint");
		}
	}
	else
	{
		error(_error_silent, "### ERROR remote_command_connect couldn't find '%s'", !client_name ? "default xbox" : client_name);
	}

	return success;
}

bool remote_command_connected(void)
{
	return remote_command_globals.send_endpoint != NULL;
}

bool remote_command_send(long command_type, void const *command_structure, long payload_size, void const *payload)
{
	bool success = false;

	match_assert(THIS_FILE, 673, (command_type >= 0) && (command_type < NUMBER_OF_REMOTE_COMMANDS));

	if (remote_command_globals.send_endpoint != NULL)
	{
		short encoded_packet_size = MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE;
		char encoded_packet[MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE];

		if (data_packet_group_encode_packet(&remote_command_packets_group, (void *)command_structure, encoded_packet, &encoded_packet_size, (short)command_type, REMOTE_COMMAND_PACKET_VERSION))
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

static bool remote_command_send_encoded(long encoded_command_size, void const *encoded_command_buffer, long payload_size, void const *payload)
{
	bool success = false;

	match_assert(THIS_FILE, 628, (encoded_command_size > 0) && (encoded_command_size <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE));
	match_assert(THIS_FILE, 629, encoded_command_buffer);
	match_assert(THIS_FILE, 631, ((payload_size == 0) && (payload == NULL)) || ((payload_size > 0) && (payload_size <= MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE) && (payload != NULL)));

	if (remote_command_globals.send_endpoint != NULL)
	{
		char packet[MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE + MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE];
		long packet_size = 0;

		packet_size += _snprintf(
			packet,
			MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE,
			"%c%s%d:%d%c",
			REMOTE_COMMAND_HEADER_START,
			REMOTE_COMMAND_HEADER_TAG,
			encoded_command_size + payload_size,
			payload_size,
			REMOTE_COMMAND_HEADER_END);
		csmemcpy(packet + packet_size, encoded_command_buffer, encoded_command_size);
		packet_size += encoded_command_size;
		if (payload_size > 0)
		{
			csmemcpy(packet + packet_size, payload, payload_size);
			packet_size += payload_size;
		}

		short bytes_written = transport_endpoint_write(remote_command_globals.send_endpoint, packet, (short)packet_size);

		success = bytes_written > 0;
		if (!success)
		{
			error(_error_silent, "### lost connection to remote xbox");
			remote_command_disconnect();
		}
	}

	return success;
}

bool c_reception_packet_manager::process_received_chunk(char *buffer, long buffer_length)
{
	match_assert(THIS_FILE, 817, buffer);
	match_assert(THIS_FILE, 818, buffer_length > 0);

	long buffer_index = 0;

	while (buffer_index < buffer_length)
	{
		while (buffer_index < buffer_length && reception_packet_total_size == 0)
		{
			char input_character = buffer[buffer_index++];

			if (input_character == REMOTE_COMMAND_HEADER_START)
			{
				reception_header_size = 0;
			}
			else if (input_character == REMOTE_COMMAND_HEADER_END && reception_header_size > 0)
			{
				reception_header_buffer[reception_header_size] = '\0';
				if (reception_header_buffer[0] == REMOTE_COMMAND_HEADER_START && strncmp(&reception_header_buffer[1], REMOTE_COMMAND_HEADER_TAG, REMOTE_COMMAND_HEADER_TAG_LENGTH) == 0)
				{
					char const *packet_length_string = &reception_header_buffer[1 + REMOTE_COMMAND_HEADER_TAG_LENGTH];
					char const *separator = strchr(packet_length_string, REMOTE_COMMAND_HEADER_PAYLOAD);
					long payload_size = 0;
					long packet_length = atoi(packet_length_string);

					if (separator)
					{
						payload_size = atoi(separator + 1);
					}

					if (packet_length - payload_size > 0 && packet_length - payload_size <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE &&
						payload_size < MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE)
					{
						reception_packet_total_size = packet_length;
						reception_packet_payload_size = payload_size;
						reception_packet_received = 0;
					}
				}
				reception_header_size = NONE;
			}

			if (reception_header_size >= 0)
			{
				if (reception_header_size >= MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE - 1)
				{
					reception_header_size = NONE;
					reception_packet_total_size = 0;
					reception_packet_payload_size = 0;
					reception_packet_received = 0;
				}
				else
				{
					reception_header_buffer[reception_header_size++] = input_character;
				}
			}
		}

		if (reception_packet_total_size > 0)
		{
			long expected_length = reception_packet_total_size - reception_packet_received;
			long add_length = MIN(expected_length, buffer_length - buffer_index);

			match_assert(THIS_FILE, 897, reception_packet_received + add_length <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE);
			csmemcpy(&reception_packet_buffer[reception_packet_received], &buffer[buffer_index], add_length);
			reception_packet_received += add_length;
			buffer_index += add_length;
			match_assert(THIS_FILE, 903, reception_packet_received <= reception_packet_total_size);

			if (reception_packet_received == reception_packet_total_size)
			{
				long original_encoded_size = reception_packet_total_size - reception_packet_payload_size;
				short encoded_packet_size = (short)original_encoded_size;
				short packet_type;
				short packet_version;
				char decoded_packet[MAXIMUM_DECODED_REMOTE_COMMAND_PACKET_SIZE];

				if (data_packet_group_decode_packet(&remote_command_packets_group, decoded_packet, reception_packet_buffer, &encoded_packet_size, &packet_type, &packet_version, _packet_class_remote_command))
				{
					void const *payload = reception_packet_payload_size == 0 ? NULL : &reception_packet_buffer[original_encoded_size];

					if (packet_version != REMOTE_COMMAND_PACKET_VERSION)
					{
						error(_error_silent, "### ERROR remote command client received packet of wrong version (%d != REMOTE_COMMAND_PACKET_VERSION %d)", packet_version, REMOTE_COMMAND_PACKET_VERSION);
					}
					else if (!remote_command_process_command(packet_type, decoded_packet, reception_packet_payload_size, payload))
					{
						error(_error_silent, "### ERROR remote command client couldn't process command type %d (range [0, %d)", packet_type, NUMBER_OF_REMOTE_COMMANDS);
					}
				}
				else
				{
					char const *reason = data_packet_groups_get_error();

					error(_error_silent, "### ERROR remote command client couldn't decode packet; reason '%s'", reason ? reason : "unknown");
				}

				reception_header_size = NONE;
				reception_packet_total_size = 0;
				reception_packet_payload_size = 0;
				reception_packet_received = 0;
			}
		}
	}

	return true;
}

void remote_command_process(void)
{
	if (remote_command_globals.receive_endpoint == NULL)
	{
		if (remote_command_globals.send_endpoint != NULL && transport_endpoint_readable(remote_command_globals.send_endpoint))
		{
			remote_command_globals.receive_endpoint = remote_command_globals.send_endpoint;
			error(_error_silent, "can receive commands from remote xbox");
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
				remote_camera_update(user_index, observer_get_camera(user_index));
			}
		}
	}
}

static bool remote_command_process_received_chunk(char *buffer, long buffer_length)
{
	match_assert(THIS_FILE, 963, buffer);
	match_assert(THIS_FILE, 964, buffer_length > 0);

	long buffer_index = 0;

	while (buffer_index < buffer_length)
	{
		while (buffer_index < buffer_length && remote_command_globals.reception_packet_total_size == 0)
		{
			char input_character = buffer[buffer_index++];

			if (input_character == REMOTE_COMMAND_HEADER_START)
			{
				remote_command_globals.reception_header_size = 0;
			}
			else if (input_character == REMOTE_COMMAND_HEADER_END && remote_command_globals.reception_header_size > 0)
			{
				remote_command_globals.reception_header_buffer[remote_command_globals.reception_header_size] = '\0';
				if (remote_command_globals.reception_header_buffer[0] == REMOTE_COMMAND_HEADER_START && strncmp(&remote_command_globals.reception_header_buffer[1], REMOTE_COMMAND_HEADER_TAG, REMOTE_COMMAND_HEADER_TAG_LENGTH) == 0)
				{
					char const *packet_length_string = &remote_command_globals.reception_header_buffer[1 + REMOTE_COMMAND_HEADER_TAG_LENGTH];
					char const *separator = strchr(packet_length_string, REMOTE_COMMAND_HEADER_PAYLOAD);
					long payload_size = 0;
					long packet_length = atoi(packet_length_string);

					if (separator)
					{
						payload_size = atoi(separator + 1);
					}

					if (packet_length - payload_size > 0 && packet_length - payload_size <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE &&
						payload_size < MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE)
					{
						remote_command_globals.reception_packet_total_size = packet_length;
						remote_command_globals.reception_packet_payload_size = payload_size;
						remote_command_globals.reception_packet_received = 0;
					}
				}
				remote_command_globals.reception_header_size = NONE;
			}

			if (remote_command_globals.reception_header_size >= 0)
			{
				if (remote_command_globals.reception_header_size >= MAXIMUM_REMOTE_COMMAND_PACKET_HEADER_SIZE - 1)
				{
					remote_command_globals.reception_header_size = NONE;
					remote_command_globals.reception_packet_total_size = 0;
					remote_command_globals.reception_packet_payload_size = 0;
					remote_command_globals.reception_packet_received = 0;
				}
				else
				{
					remote_command_globals.reception_header_buffer[remote_command_globals.reception_header_size++] = input_character;
				}
			}
		}

		if (remote_command_globals.reception_packet_total_size > 0)
		{
			long expected_length = remote_command_globals.reception_packet_total_size - remote_command_globals.reception_packet_received;
			long add_length = MIN(expected_length, buffer_length - buffer_index);

			match_assert(THIS_FILE, 1043, remote_command_globals.reception_packet_received + add_length <= MAXIMUM_ENCODED_REMOTE_COMMAND_PACKET_SIZE + MAXIMUM_REMOTE_COMMAND_PAYLOAD_SIZE);
			csmemcpy(&remote_command_globals.reception_packet_buffer[remote_command_globals.reception_packet_received], &buffer[buffer_index], add_length);
			remote_command_globals.reception_packet_received += add_length;
			buffer_index += add_length;
			match_assert(THIS_FILE, 1049, remote_command_globals.reception_packet_received <= remote_command_globals.reception_packet_total_size);

			if (remote_command_globals.reception_packet_received == remote_command_globals.reception_packet_total_size)
			{
				long original_encoded_size = remote_command_globals.reception_packet_total_size - remote_command_globals.reception_packet_payload_size;
				short encoded_packet_size = (short)original_encoded_size;
				short packet_type;
				short packet_version;
				char decoded_packet[MAXIMUM_DECODED_REMOTE_COMMAND_PACKET_SIZE];

				if (data_packet_group_decode_packet(&remote_command_packets_group, decoded_packet, remote_command_globals.reception_packet_buffer, &encoded_packet_size, &packet_type, &packet_version, _packet_class_remote_command))
				{
					void const *payload = remote_command_globals.reception_packet_payload_size == 0 ? NULL : &remote_command_globals.reception_packet_buffer[original_encoded_size];

					if (packet_version != REMOTE_COMMAND_PACKET_VERSION)
					{
						error(_error_silent, "### ERROR remote command client received packet of wrong version (%d != REMOTE_COMMAND_PACKET_VERSION %d)", packet_version, REMOTE_COMMAND_PACKET_VERSION);
					}
					else if (!remote_command_process_command(packet_type, decoded_packet, remote_command_globals.reception_packet_payload_size, payload))
					{
						error(_error_silent, "### ERROR remote command client couldn't process command type %d (range [0, %d)", packet_type, NUMBER_OF_REMOTE_COMMANDS);
					}
				}
				else
				{
					char const *error_string = data_packet_groups_get_error();

					error(_error_silent, "### ERROR remote command client couldn't decode packet; reason '%s'", error_string ? error_string : "unknown");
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

static bool remote_command_process_command(long command_type, void const *command_buffer, long payload_size, void const *payload)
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

		case _remote_command_camera:
			director_synchronize_with_remote_camera((observer_result const *)command_buffer);
			remote_command_globals.last_camera_synch_time = game_time_get() + TICKS_PER_SECOND;
			success = true;
			break;

		case _remote_command_add_object:
			success = remote_command_process_add_object((struct remote_add_object const *)command_buffer);
			break;

		case _remote_command_modify_object:
			success = remote_command_process_modify_object((struct remote_modify_object const *)command_buffer, payload_size, payload);
			break;

		case _remote_command_delete_object:
			success = remote_command_process_delete_object((struct remote_delete_object const *)command_buffer);
			break;

		case _remote_command_sound_command:
			success = process_remote_sound_command(((s_remote_sound_command const *)command_buffer)->sound_command, payload, payload_size);
			break;

		case _remote_command_hs_expression:
			success = hs_process_remote_command(((remote_hs_expression const *)command_buffer)->expression);
			break;

		case _remote_command_tag_placement:
			success = remote_command_process_tag_placement((s_remote_tag_placement const *)command_buffer);
			break;
		}
	}

	return success;
}

static bool remote_command_get_object_handler(char const *command_name, long placement_type, long object_type, remote_command_placement_handler const **out_handler, tag_block **out_datum_tag_block, tag_block **out_palette_tag_block, long *out_element_size)
{
	bool success = false;
	remote_command_placement_handler const *handler = NULL;
	tag_block *datum_tag_block = NULL;
	tag_block *palette_tag_block = NULL;
	long element_size = NONE;

	if (placement_type >= 0 && placement_type < NUMBER_OF_REMOTE_PLACEMENT_TYPES)
	{
		handler = &remote_command_placement_handlers[placement_type];
		match_assert(THIS_FILE, 1198, handler->placement_type == placement_type);

		handler->find_block(object_type, &datum_tag_block, &palette_tag_block, &element_size);
		match_assert(THIS_FILE, 1206, palette_tag_block->definition->current_field_set->element_size == sizeof(struct scenario_object_palette_entry));
		success = true;
	}
	else
	{
		error(_error_silent, "### ERROR remote command client %s: unknown placement type type %d (range [0, %d)", command_name, placement_type, NUMBER_OF_REMOTE_PLACEMENT_TYPES);
	}

	*out_handler = handler;
	*out_datum_tag_block = datum_tag_block;
	*out_palette_tag_block = palette_tag_block;
	*out_element_size = element_size;

	return success;
}

static bool remote_command_process_add_object(struct remote_add_object const *command)
{
	remote_command_placement_handler const *handler;
	tag_block *datum_tag_block;
	tag_block *palette_tag_block;
	long element_size;

	bool success = remote_command_get_object_handler("add-object", command->placement_type, command->object_type, &handler, &datum_tag_block, &palette_tag_block, &element_size);

	if (success)
	{
		if (datum_tag_block->count != command->object_count)
		{
			error(_error_silent, "### cannot remotely add %s object - editor scenario does not match xbox", handler->name);
			success = false;
		}
		else
		{
			success = handler->apply_addition(command->object_type);
		}
	}

	return success;
}

static bool remote_command_process_modify_object(struct remote_modify_object const *command, long placement_data_size, void const *placement_data)
{
	remote_command_placement_handler const *handler;
	tag_block *datum_tag_block;
	tag_block *palette_tag_block;
	long element_size = NONE;

	bool success = remote_command_get_object_handler("modify-object", command->placement_type, command->object_type, &handler, &datum_tag_block, &palette_tag_block, &element_size);

	if (success && datum_tag_block->count != command->object_count)
	{
		error(_error_silent, "### cannot remotely modify %s object - editor scenario does not match xbox", handler->name);
		success = false;
	}

	if (success && !VALID_INDEX(command->datum_index, datum_tag_block->count))
	{
		error(_error_silent, "### ERROR remote command client modify-object: object index %d outside scenario range [0, %d)", command->datum_index, datum_tag_block->count);
		success = false;
	}

	if (success && placement_data_size != element_size)
	{
		error(_error_silent, "### ERROR remote command client modify-object: placement data size %d bytes does not match expected %d bytes", placement_data_size, element_size);
		success = false;
	}

	if (success)
	{
		success = handler->apply_modification(command->object_type, command->datum_index, placement_data);
	}

	if (success)
	{
		success = handler->apply_update(command->object_type, command->datum_index);
	}

	return success;
}

static bool remote_command_process_delete_object(struct remote_delete_object const *command)
{
	remote_command_placement_handler const *handler;
	tag_block *datum_tag_block;
	tag_block *palette_tag_block;
	long element_size;

	bool success = remote_command_get_object_handler("delete-object", command->placement_type, command->object_type, &handler, &datum_tag_block, &palette_tag_block, &element_size);

	if (success && datum_tag_block->count != command->object_count)
	{
		error(_error_silent, "### cannot remotely delete %s object - editor scenario does not match xbox", handler->name);
		success = false;
	}

	if (success && !VALID_INDEX(command->datum_index, datum_tag_block->count))
	{
		error(_error_silent, "### ERROR remote command client delete-object: object index %d outside scenario range [0, %d)", command->datum_index, datum_tag_block->count);
		success = false;
	}

	if (success)
	{
		success = handler->apply_deletion(command->object_type, command->datum_index);
	}

	return success;
}

static bool remote_command_process_tag_placement(s_remote_tag_placement const *tag_placement)
{
	bool success = false;
	tag_group *group = tag_group_get(tag_placement->group_tag);
	char const *group_name = group == NULL ? "unknown" : group->name;
	char const *tag_path = tag_placement->tag_path;
	long tag_index = tag_loaded(tag_placement->group_tag, tag_path);

	if (tag_index == NONE)
	{
		tag_index = tag_load(tag_placement->group_tag, tag_path, 0);
	}

	if (tag_index != NONE)
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			observer_result const *camera = observer_get_camera(user_index);
			unsigned long base_group_tag = tag_group_get_base_class(tag_placement->group_tag);
			bool placeable = base_group_tag == OBJECT_DEFINITION_TAG && tag_index != NONE;

			if (placeable)
			{
				object_definition const *definition = (object_definition const *)tag_get(base_group_tag, tag_index);
				object_placement_data data;

				global_random_seed_allow_use();
				object_placement_data_new(&data, tag_index, NONE);
				point_from_line3d(&camera->position, &camera->forward, definition->object.bounding_radius + 1.0f, &data.position);

				long object_index = object_new(&data);

				if (object_index != NONE)
				{
					object_force_inside_bsp(object_index, &camera->position);
					console_printf("placed '%s.%s'", tag_path, group_name);
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR couldn't place '%s.%s'", tag_path, group_name);
				}
				global_random_seed_disallow_use();
			}
			else
			{
				error(_error_silent, "### ERROR don't know how to place tags of type '%s'", group_name);
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR couldn't load tag '%s.%s' to place", tag_path, group_name);
	}

	return success;
}

static bool require_camera_transmission(observer_result const *new_result, observer_result const *old_result)
{
	bool equal =
		REMOTE_COMMAND_POINTS_EQUAL(new_result->position, old_result->position) &&
		REMOTE_COMMAND_VECTORS_EQUAL(new_result->velocity, old_result->velocity) &&
		REMOTE_COMMAND_VECTORS_EQUAL(new_result->forward, old_result->forward) &&
		REMOTE_COMMAND_VECTORS_EQUAL(new_result->up, old_result->up) &&
		REMOTE_COMMAND_REALS_EQUAL(new_result->horizontal_field_of_view, old_result->horizontal_field_of_view, REMOTE_COMMAND_REAL_EPSILON);

	return !equal;
}

static bool require_object_transmission(s_scenario_object const *new_object, s_scenario_object const *old_object)
{
	bool equal =
		new_object->header.palette_entry_index == old_object->header.palette_entry_index &&
		new_object->header.name_index == old_object->header.name_index &&
		new_object->object.placement_flags == old_object->object.placement_flags &&
		new_object->object.scale == old_object->object.scale &&
		new_object->object.manual_bsp_flags == old_object->object.manual_bsp_flags &&
		REMOTE_COMMAND_POINTS_EQUAL(new_object->object.position, old_object->object.position) &&
		REMOTE_COMMAND_REALS_EQUAL(new_object->object.rotation.yaw, old_object->object.rotation.yaw, REMOTE_COMMAND_ANGLE_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(new_object->object.rotation.pitch, old_object->object.rotation.pitch, REMOTE_COMMAND_ANGLE_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(new_object->object.rotation.roll, old_object->object.rotation.roll, REMOTE_COMMAND_ANGLE_EPSILON);

	return !equal;
}

static bool require_light_transmission(s_scenario_light_datum const *new_light, s_scenario_light_datum const *old_light)
{
	bool equal =
		new_light->type == old_light->type &&
		new_light->flags == old_light->flags &&
		REMOTE_COMMAND_REALS_EQUAL(new_light->width, old_light->width, REMOTE_COMMAND_REAL_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(new_light->height_scale, old_light->height_scale, REMOTE_COMMAND_REAL_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(new_light->field_of_view, old_light->field_of_view, REMOTE_COMMAND_REAL_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(*(real const *)&new_light->near_distance, *(real const *)&old_light->near_distance, REMOTE_COMMAND_REAL_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(new_light->falloff_distance, old_light->falloff_distance, REMOTE_COMMAND_REAL_EPSILON) &&
		REMOTE_COMMAND_REALS_EQUAL(new_light->cutoff_distance, old_light->cutoff_distance, REMOTE_COMMAND_REAL_EPSILON);

	if (equal)
	{
		equal = distance_squared3d(&new_light->target_point, &old_light->target_point) < REMOTE_COMMAND_REAL_EPSILON * REMOTE_COMMAND_REAL_EPSILON;
	}

	return !equal;
}

bool remote_scenario_update(void)
{
	remote_synchronize_map command;

	command.bsp_index = global_structure_bsp_index_get();
	remote_command_send(_remote_command_map_synch, &command, 0, NULL);

	return true;
}

bool remote_camera_update(long user_index, observer_result const *result)
{
	bool success = false;
	long game_time;

	if (!game_in_editor() || user_index != players_first_active_user())
	{
		goto exit;
	}

	game_time = game_time_get();
	if (game_time < remote_command_globals.last_camera_synch_time + REMOTE_CAMERA_SYNCH_TICKS)
	{
		remote_command_globals.last_camera_synch_state = *result;
	}
	else if (require_camera_transmission(result, &remote_command_globals.last_camera_synch_state) && !observer_command_has_finished(user_index))
	{
		success = remote_command_send(_remote_command_camera, result, 0, NULL);
		remote_command_globals.last_camera_synch_time = game_time;
		remote_command_globals.last_camera_synch_state = *result;
	}

exit:
	return success;
}

void remote_camera_force_update(void)
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		remote_command_send(_remote_command_camera, observer_get_camera(user_index), 0, NULL);
	}
}

bool remote_add_object(long object_type, long original_object_count)
{
	struct remote_add_object command;

	command.placement_type = _remote_placement_object;
	command.object_count = original_object_count;
	command.object_type = object_type;

	return remote_command_send(_remote_command_add_object, &command, 0, NULL);
}

bool remote_modify_object(long object_type, long current_object_count, long scenario_datum_index, bool force_transmission)
{
	bool success = false;
	scenario *scenario = global_scenario_get();
	long element_size = NONE;
	tag_block *datum_block = scenario_get_object_type_scenario_datums(scenario, (short)object_type, &element_size);
	tag_block *palette_block = scenario_get_object_type_scenario_palette(scenario, (short)object_type);
	s_scenario_object const *object = (s_scenario_object const *)tag_block_get_element(datum_block, scenario_datum_index);
	long game_time = game_time_get();

	match_assert(THIS_FILE, 1636, current_object_count==datum_block->count);

	if (force_transmission || game_time % REMOTE_OBJECT_SYNCH_TICKS == 0)
	{
		scenario_object_palette_entry const *palette_entry = object->header.palette_entry_index == NONE ?
			NULL : (scenario_object_palette_entry const *)tag_block_get_element(palette_block, object->header.palette_entry_index);
		struct remote_modify_object command;

		command.placement_type = _remote_placement_object;
		command.object_count = datum_block->count;
		command.object_type = object_type;
		command.datum_index = scenario_datum_index;
		command.palette_index = object->header.palette_entry_index;
		csstrnzcpy(command.palette_name, palette_entry == NULL ? "" : palette_entry->reference.name, sizeof(command.palette_name) - 1);

		success = remote_command_send(_remote_command_modify_object, &command, element_size, object);
	}

	return success;
}

bool remote_delete_object(long object_type, long pre_deletion_object_count, long deleted_scenario_datum_index)
{
	struct remote_delete_object command;

	match_assert(THIS_FILE, 1682, IN_RANGE(deleted_scenario_datum_index, 0, pre_deletion_object_count-1));

	command.placement_type = _remote_placement_object;
	command.object_count = pre_deletion_object_count;
	command.object_type = object_type;
	command.datum_index = deleted_scenario_datum_index;

	return remote_command_send(_remote_command_delete_object, &command, 0, NULL);
}

static bool find_scenario_datum_block(long type, tag_block **block, tag_block **palette, long *element_size)
{
	scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 1544, palette);
	match_assert(THIS_FILE, 1545, block);
	match_assert(THIS_FILE, 1546, element_size);

	*block = scenario_get_object_type_scenario_datums(scenario, (short)type, element_size);
	*palette = scenario_get_object_type_scenario_palette(scenario, (short)type);

	return true;
}

static bool apply_object_addition(long type)
{
	scenario *scenario = global_scenario_get();
	tag_block *block = scenario_get_object_type_scenario_datums(scenario, (short)type, NULL);

	tag_block_add_element(block);

	return true;
}

static bool apply_object_modification(long type, long datum_index, void const *placement_data)
{
	scenario *scenario = global_scenario_get();
	long element_size = NONE;
	tag_block *block = scenario_get_object_type_scenario_datums(scenario, (short)type, &element_size);

	void *scenario_object = tag_block_get_element_with_size(block, datum_index, element_size);

	csmemcpy(scenario_object, placement_data, element_size);

	return true;
}

static bool apply_object_update(long type, long datum_index)
{
	object_placement_synchronize_in_game((short)type, datum_index);

	return true;
}

static bool apply_object_deletion(long type, long datum_index)
{
	scenario *scenario = global_scenario_get();
	tag_block *block = scenario_get_object_type_scenario_datums(scenario, (short)type, NULL);
	s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element(block, datum_index);

	scenario_object->header.palette_entry_index = NONE;
	object_placement_synchronize_in_game((short)type, datum_index);
	tag_block_delete_element(block, datum_index);

	return true;
}

bool remote_add_light(long original_light_count)
{
	struct remote_add_object command;

	command.placement_type = _remote_placement_light;
	command.object_count = original_light_count;
	command.object_type = NONE;

	return remote_command_send(_remote_command_add_object, &command, 0, NULL);
}

bool remote_modify_light(long current_light_count, long scenario_light_index, bool force_transmission)
{
	bool success = false;
	scenario *scenario = global_scenario_get();
	long game_time = game_time_get();

	match_assert(THIS_FILE, 1792, current_light_count == scenario->lights.count);

	s_scenario_light const *light = TAG_BLOCK_GET_ELEMENT(&scenario->lights, scenario_light_index, s_scenario_light);

	/* an original bug: the comparison of the object starts behind the header of the old light, not at it */
	if (force_transmission ||
		scenario_light_index != remote_command_globals.last_light_modify_index ||
		(require_object_transmission((s_scenario_object const *)light, (s_scenario_object const *)&remote_command_globals.last_light_modify_state.object) ||
			require_light_transmission(&light->light, &remote_command_globals.last_light_modify_state.light)) &&
		game_time >= remote_command_globals.last_light_modify_time + REMOTE_OBJECT_SYNCH_TICKS)
	{
		scenario_object_palette_entry const *palette_entry = light->header.palette_entry_index == NONE ?
			NULL : TAG_BLOCK_GET_ELEMENT(&scenario->lights_palette, light->header.palette_entry_index, scenario_object_palette_entry);
		struct remote_modify_object command;

		command.placement_type = _remote_placement_light;
		command.object_count = scenario->lights.count;
		command.object_type = NONE;
		command.datum_index = scenario_light_index;
		command.palette_index = light->header.palette_entry_index;
		csstrnzcpy(command.palette_name, palette_entry == NULL ? "" : palette_entry->reference.name, sizeof(command.palette_name) - 1);

		success = remote_command_send(_remote_command_modify_object, &command, sizeof(s_scenario_light), light);
		remote_command_globals.last_light_modify_time = game_time;
		remote_command_globals.last_light_modify_index = scenario_light_index;
		remote_command_globals.last_light_modify_state = *light;
	}

	return success;
}

bool remote_delete_light(long original_light_count, long scenario_light_index)
{
	struct remote_delete_object command;

	match_assert(THIS_FILE, 1853, (scenario_light_index >= 0) && (scenario_light_index < original_light_count));

	command.placement_type = _remote_placement_light;
	command.object_count = original_light_count;
	command.object_type = NONE;
	command.datum_index = scenario_light_index;

	return remote_command_send(_remote_command_delete_object, &command, 0, NULL);
}

static bool find_light_block(long type, tag_block **block, tag_block **palette, long *element_size)
{
	scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 1702, palette);
	match_assert(THIS_FILE, 1703, block);
	match_assert(THIS_FILE, 1704, element_size);

	*palette = &scenario->lights_palette;
	*block = &scenario->lights;
	*element_size = sizeof(s_scenario_light);

	return true;
}

static bool apply_light_addition(long type)
{
	tag_block_add_element(&global_scenario_get()->lights);

	return true;
}

static bool apply_light_modification(long type, long scenario_light_index, void const *placement_data)
{
	scenario *scenario = global_scenario_get();
	s_scenario_light *light = TAG_BLOCK_GET_ELEMENT(&scenario->lights, scenario_light_index, s_scenario_light);

	match_assert(THIS_FILE, 1732, placement_data);

	csmemcpy(light, placement_data, sizeof(*light));

	return true;
}

static bool apply_light_update(long type, long scenario_light_index)
{
	return light_update_from_scenario(scenario_light_index);
}

static bool apply_light_deletion(long type, long scenario_light_index)
{
	scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 1754, (scenario_light_index >= 0) && (scenario_light_index < scenario->lights.count));

	light_deleted_from_scenario(scenario_light_index);
	tag_block_delete_element(&scenario->lights, scenario_light_index);

	return true;
}

bool remote_sound_command(long sound_command, void *command_data, long command_length)
{
	s_remote_sound_command command;

	command.sound_command = sound_command;

	return remote_command_send(_remote_command_sound_command, &command, command_length, command_data);
}

bool remote_hs_expression_send(char const *expression)
{
	bool success = false;

	if (strlen(expression) <= MAXIMUM_REMOTE_HS_EXPRESSION_LENGTH)
	{
		success = remote_command_send(_remote_command_hs_expression, expression, 0, NULL);
	}

	return success;
}

bool remote_tag_placement(unsigned long group_tag, char const *tag_path)
{
	s_remote_tag_placement command;

	match_assert(THIS_FILE, 1884, group_tag!=NONE);
	match_assert(THIS_FILE, 1885, tag_path);

	command.group_tag = group_tag;
	csstrnzcpy(command.tag_path, tag_path, sizeof(command.tag_path));

	return remote_command_send(_remote_command_tag_placement, &command, 0, NULL);
}

#else

/* ---------- public code */

void remote_command_initialize(void)
{
}

void remote_command_dispose(void)
{
}

bool remote_command_connect(char const *client_name)
{
	return false;
}

bool remote_command_send(long command_type, void const *command_structure, long payload_size, void const *payload)
{
	return false;
}

void remote_command_process(void)
{
}

bool remote_scenario_update(void)
{
	return false;
}

bool remote_camera_update(long user_index, observer_result const *result)
{
	return false;
}

void remote_camera_force_update(void)
{
}

bool remote_add_object(long object_type, long original_object_count)
{
	return false;
}

bool remote_modify_object(long object_type, long current_object_count, long scenario_datum_index, bool force_transmission)
{
	return false;
}

bool remote_delete_object(long object_type, long pre_deletion_object_count, long deleted_scenario_datum_index)
{
	return false;
}

bool remote_add_light(long original_light_count)
{
	return false;
}

bool remote_modify_light(long current_light_count, long scenario_light_index, bool force_transmission)
{
	return false;
}

bool remote_delete_light(long original_light_count, long scenario_light_index)
{
	return false;
}

bool remote_sound_command(long sound_command, void *command_data, long command_length)
{
	return false;
}

bool remote_hs_expression_send(char const *expression)
{
	return false;
}

bool remote_tag_placement(unsigned long group_tag, char const *tag_path)
{
	return false;
}

#endif // TAG_BUILD
