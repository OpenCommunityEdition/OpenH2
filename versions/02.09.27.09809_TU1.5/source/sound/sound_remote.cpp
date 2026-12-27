/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/data_packet_groups.h"
#include "networking/tools/remote_command.h"
#include "sound/sound_remote.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_remote.cpp"

enum
{
	k_maximum_encoded_sound_command_length = 1024,
	k_maximum_decoded_sound_command_length = 1024,
	k_remote_sound_command_version = 1
};

enum
{
	_sound_packet_class_command = 0,
	NUMBER_OF_SOUND_PACKET_CLASSES
};

/* ---------- prototypes */

static bool process_looping_sound_command(long sound_command, long tag_index, void *command_data);
static bool process_impulse_sound_command(long sound_command, long tag_index, void *command_data);
static long sound_tag_load(unsigned long group_tag, char const *tag_name);

/* ---------- globals */

static data_packet_field start_sound_command_packet_definition_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_long, 1 },
	{ __pack_end }
};

static data_packet_definition start_sound_command_packet_definition =
{
	"start_sound_command_packet_definition",
	0,
	264,
	k_remote_sound_command_version,
	start_sound_command_packet_definition_fields
};

static data_packet_field stop_sound_command_packet_definition_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_char, 1 },
	{ __pack_pad, 3 },
	{ __pack_end }
};

static data_packet_definition stop_sound_command_packet_definition =
{
	"stop_sound_command_packet_definition",
	0,
	264,
	k_remote_sound_command_version,
	stop_sound_command_packet_definition_fields
};

static data_packet_field set_scale_sound_command_packet_definition_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_long, 1 },
	{ __pack_end }
};

static data_packet_definition set_scale_sound_command_packet_definition =
{
	"set_scale_sound_command_packet_definition",
	0,
	264,
	k_remote_sound_command_version,
	set_scale_sound_command_packet_definition_fields
};

static data_packet_field set_alternate_sound_command_packet_definition_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_string, 255 },
	{ __pack_char, 1 },
	{ __pack_pad, 3 },
	{ __pack_end }
};

static data_packet_definition set_alternate_sound_command_packet_definition =
{
	"set_alternate_sound_command_packet_definition",
	0,
	264,
	k_remote_sound_command_version,
	set_alternate_sound_command_packet_definition_fields
};

static data_packet_group_packet remote_sound_command_packets_group_packets[NUMBER_OF_REMOTE_SOUND_COMMANDS] =
{
	{ _sound_packet_class_command, &start_sound_command_packet_definition },
	{ _sound_packet_class_command, &stop_sound_command_packet_definition },
	{ _sound_packet_class_command, &set_scale_sound_command_packet_definition },
	{ _sound_packet_class_command, &set_alternate_sound_command_packet_definition }
};

static data_packet_group_definition remote_sound_command_packets_group =
{
	"remote_sound_command_packets_group",
	NUMBER_OF_REMOTE_SOUND_COMMANDS,
	NUMBER_OF_SOUND_PACKET_CLASSES,
	k_maximum_decoded_sound_command_length,
	k_maximum_encoded_sound_command_length,
	remote_sound_command_packets_group_packets
};

/* ---------- public code */

bool process_remote_sound_command(long sound_command, void const *command_data, long command_length)
{
	bool success = false;

	{
		short decoded_length = (short)command_length;
		short decoded_command_type;
		short decoded_command_version;
		byte decoded_command_data[k_maximum_decoded_sound_command_length];

		if (data_packet_group_decode_packet(&remote_sound_command_packets_group, decoded_command_data, (void *)command_data, &decoded_length,
				&decoded_command_type, &decoded_command_version, _sound_packet_class_command) &&
			decoded_command_version == k_remote_sound_command_version &&
			decoded_command_type == sound_command)
		{
			s_sound_command_header const *header = (s_sound_command_header const *)decoded_command_data;

			if (header->group_tag == SOUND_DEFINITION_TAG || header->group_tag == LOOPING_SOUND_DEFINITION_TAG)
			{
				long tag_index = sound_tag_load(header->group_tag, header->tag_name);

				if (tag_index != NONE)
				{
					switch (header->group_tag)
					{
					case SOUND_DEFINITION_TAG:
						success = process_impulse_sound_command(sound_command, tag_index, decoded_command_data);
						break;
					case LOOPING_SOUND_DEFINITION_TAG:
						success = process_looping_sound_command(sound_command, tag_index, decoded_command_data);
						break;
					default:
						match_vwarn(THIS_FILE, 124, false, "trying to run a sound command on an invalid tag type");
					}
				}
				else
				{
					success = true;
				}
			}
		}
	}

	return success;
}

bool send_remote_sound_command(long sound_command, void const *command_data, long command_length)
{
	bool success = false;
	short encoded_length = (short)command_length;
	byte encoded_command_data[k_maximum_encoded_sound_command_length];

	if (data_packet_group_encode_packet(&remote_sound_command_packets_group, (void *)command_data, encoded_command_data, &encoded_length,
			(short)sound_command, k_remote_sound_command_version))
	{
		success = remote_sound_command(sound_command, encoded_command_data, encoded_length);
	}

	return success;
}

/* ---------- private code */

static bool process_looping_sound_command(long sound_command, long tag_index, void *command_data)
{
	bool success = true;

	return success;
}

static bool process_impulse_sound_command(long sound_command, long tag_index, void *command_data)
{
	bool success = true;

	return success;
}

static long sound_tag_load(unsigned long group_tag, char const *tag_name)
{
	return tag_loaded(group_tag, tag_name);
}
