/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_initialize.h"
#include "math/real_math.h"
#include "memory/byte_swapping.h"
#include "units/unit_control.h"

#include <stddef.h>

/* ---------- structures */

struct unit_control_data_entry
{
	byte_swap_definition *bs_def;
	long size;
	long offset;
};

/* ---------- globals */

static byte_swap_code real_vector2d_bs_codes[] =
{
	_4byte,
	_4byte
};

static byte_swap_definition real_vector2d_bs_definition =
{
	"real_vector2d",
	sizeof(real_vector2d),
	real_vector2d_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code real_vector3d_bs_codes[] =
{
	_4byte,
	_4byte,
	_4byte
};

static byte_swap_definition real_vector3d_bs_definition =
{
	"real_vector3d",
	sizeof(real_vector3d),
	real_vector3d_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* Every version of the unit control data adds fields to the one before it. */

/* an original bug: the first three fields were made larger but are still swapped as one byte, one byte and two bytes; nothing calls the swapping */
static unit_control_data_entry unit_control_v1_map[] =
{
	{ &byte_bs_definition, sizeof(long), offsetof(unit_control_data, animation_seat) },
	{ &byte_bs_definition, sizeof(short), offsetof(unit_control_data, aiming_speed) },
	{ &word_bs_definition, sizeof(unsigned long), offsetof(unit_control_data, control_flags) },
	{ &word_bs_definition, sizeof(short), offsetof(unit_control_data, weapon_set.set_identifier) },
	{ &byte_bs_definition, sizeof(char), offsetof(unit_control_data, weapon_set.weapon_indices[_unit_weapon_set_primary]) },
	{ &byte_bs_definition, sizeof(char), offsetof(unit_control_data, weapon_set.weapon_indices[_unit_weapon_set_secondary]) },
	{ &word_bs_definition, sizeof(short), NONE },
	{ &real_vector2d_bs_definition, sizeof(real_vector2d), offsetof(unit_control_data, throttle) },
	{ &real_vector3d_bs_definition, sizeof(real_vector3d), offsetof(unit_control_data, facing_vector) },
	{ &real_vector3d_bs_definition, sizeof(real_vector3d), offsetof(unit_control_data, aiming_vector) },
	{ &real_vector3d_bs_definition, sizeof(real_vector3d), offsetof(unit_control_data, looking_vector) },
	{ NULL, NONE, NONE }
};

static unit_control_data_entry unit_control_v2_map[] =
{
	{ &long_bs_definition, sizeof(real), offsetof(unit_control_data, primary_trigger) },
	{ NULL, NONE, NONE }
};

static unit_control_data_entry unit_control_v3_map[] =
{
	{ &word_bs_definition, sizeof(short), offsetof(unit_control_data, grenade_index) },
	{ NULL, NONE, NONE }
};

static unit_control_data_entry unit_control_v4_map[] =
{
	{ &word_bs_definition, sizeof(short), offsetof(unit_control_data, zoom_level) },
	{ NULL, NONE, NONE }
};

static unit_control_data_entry *unit_control_data_map[RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION] =
{
	unit_control_v1_map,
	unit_control_v2_map,
	unit_control_v3_map,
	unit_control_v4_map
};

/* ---------- public code */

#ifdef OPENH2_NATIVE
/* port: use the same cumulative field maps as recorded_animation_initialize_unit_control. */
long recorded_animation_unit_control_size(unsigned char unit_version)
{
	if (unit_version > RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION)
		return NONE;

	long size = 0;
	for (short index = 0; index < MAX(unit_version, 1); index++)
	{
		for (unit_control_data_entry const *entry = unit_control_data_map[index]; entry->size != NONE; entry++)
			size += entry->size;
	}
	return size;
}
#endif

void recorded_animation_byteswap_unit_control(char **playback_stream, unsigned char unit_version)
{
	for (short map_entry_index = 0; map_entry_index < MAX(unit_version, 1); map_entry_index++)
	{
		unit_control_data_entry *offset_entry = unit_control_data_map[map_entry_index];

		while (offset_entry->size != NONE)
		{
			byte_swap_data(offset_entry->bs_def, *playback_stream, 1);
			*playback_stream += offset_entry->size;
			offset_entry++;
		}
	}
}

void recorded_animation_initialize_unit_control(unit_control_data *control, char const **playback_stream, unsigned char unit_version)
{
	csmemset(control, 0, sizeof(unit_control_data));
	control->zoom_level = NONE;

	for (short map_entry_index = 0; map_entry_index < MAX(unit_version, 1); map_entry_index++)
	{
		unit_control_data_entry *offset_entry = unit_control_data_map[map_entry_index];

		while (offset_entry->size != NONE)
		{
			if (offset_entry->offset != NONE)
			{
				csmemcpy((char *)control + offset_entry->offset, *playback_stream, offset_entry->size);
			}

			*playback_stream += offset_entry->size;
			offset_entry++;
		}
	}
}

void recorded_animation_write_unit_control(unit_control_data *control, char **playback_stream, unsigned char unit_version)
{
	for (short map_entry_index = 0; map_entry_index < MAX(unit_version, 1); map_entry_index++)
	{
		unit_control_data_entry *offset_entry = unit_control_data_map[map_entry_index];

		while (offset_entry->size != NONE)
		{
			csmemcpy(*playback_stream, (char *)control + offset_entry->offset, offset_entry->size);
			*playback_stream += offset_entry->size;
			offset_entry++;
		}
	}
}
