/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_light_fixtures.h"
#include "devices/device_machines.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	DEVICE_DEFINITION_VERSION = 1,
	MACHINE_DEFINITION_VERSION = 1,
	CONTROL_DEFINITION_VERSION = 1,
	LIGHT_FIXTURE_DEFINITION_VERSION = 1
};

/* ---------- macros */

/* what changes in each tick to get from 0 to 1 in this time */
#define TRANSITION_TIME_TO_RATE(seconds) ((seconds) == 0.0f ? 0.0f : 1.0f / ((seconds) * TICKS_PER_SECOND))

/* ---------- prototypes */

static byte device_postprocess(long tag_index, byte editing);
static byte machine_postprocess(long tag_index, byte editing);

/* ---------- globals */

static unsigned long device_effect_reference_group_tags[] =
{
	SOUND_DEFINITION_TAG,
	EFFECT_DEFINITION_TAG,
	NONE
};

static tag_reference_definition device_effect_reference =
{
	0,
	NONE,
	device_effect_reference_group_tags
};

TAG_ENUM(device_function_mode_enum, NUMBER_OF_DEVICE_FUNCTION_MODES)
{
	"none",
	"power",
	"change in power",
	"position",
	"change in position",
	"locked",
	"delay"
};

TAG_FLAGS(device_definition_flags, NUMBER_OF_DEVICE_DEFINITION_FLAGS)
{
	"position loops",
	"position not interpolated"
};

TAG_GROUP(device, DEVICE_DEFINITION_TAG, DEVICE_DEFINITION_VERSION, sizeof(_device_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, device_postprocess)
{
	FIELD_EXPLANATION("$$$ DEVICE $$$", ""),
	{ _field_long_flags, "flags", &device_definition_flags },
	{ _field_real, "power transition time:seconds" },
	{ _field_real, "power acceleration time:seconds" },
	{ _field_real, "position transition time:seconds" },
	{ _field_real, "position acceleration time:seconds" },
	{ _field_real, "depowered position transition time:seconds" },
	{ _field_real, "depowered position acceleration time:seconds" },
	{ _field_enum, "A in", &device_function_mode_enum },
	{ _field_enum, "B in", &device_function_mode_enum },
	{ _field_enum, "C in", &device_function_mode_enum },
	{ _field_enum, "D in", &device_function_mode_enum },
	{ _field_tag_reference, "open (up)", &device_effect_reference },
	{ _field_tag_reference, "close (down)", &device_effect_reference },
	{ _field_tag_reference, "opened", &device_effect_reference },
	{ _field_tag_reference, "closed", &device_effect_reference },
	{ _field_tag_reference, "depowered", &device_effect_reference },
	{ _field_tag_reference, "repowered", &device_effect_reference },
	{ _field_real, "delay time:seconds" },
	FIELD_PAD(8),
	{ _field_tag_reference, "delay effect", &device_effect_reference },
	{ _field_real, "automatic activation radius:world units" },
	FIELD_PAD(84),
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_ENUM(machine_type_enum, NUMBER_OF_MACHINE_TYPES)
{
	"door",
	"platform",
	"gear"
};

TAG_FLAGS(machine_definition_flags, NUMBER_OF_MACHINE_FLAGS)
{
	"pathfinding obstacle",
	"...but not when open",
	"elevator#lighting based on what's around, rather than what's below"
};

TAG_ENUM(machine_collision_response_enum, NUMBER_OF_MACHINE_COLLISION_RESPONSES)
{
	"pause until crushed",
	"reverse directions"
};

TAG_GROUP(device_machine, MACHINE_DEFINITION_TAG, MACHINE_DEFINITION_VERSION, sizeof(_machine_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), DEVICE_DEFINITION_TAG, machine_postprocess)
{
	FIELD_EXPLANATION("$$$ MACHINE $$$", ""),
	{ _field_enum, "type", &machine_type_enum },
	{ _field_word_flags, "flags", &machine_definition_flags },
	{ _field_real, "door open time:seconds" },
	FIELD_PAD(80),
	{ _field_enum, "collision response", &machine_collision_response_enum },
	{ _field_short_integer, "elevator node" },
	FIELD_PAD(52),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_ENUM(control_type_enum, NUMBER_OF_CONTROL_TYPES)
{
	"toggle switch",
	"on button",
	"off button",
	"call button"
};

TAG_ENUM(control_trigger_enum, NUMBER_OF_CONTROL_TRIGGERS)
{
	"touched by player",
	"destroyed"
};

TAG_GROUP(device_control, CONTROL_DEFINITION_TAG, CONTROL_DEFINITION_VERSION, sizeof(_control_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), DEVICE_DEFINITION_TAG, NULL)
{
	FIELD_EXPLANATION("$$$ CONTROL $$$", ""),
	{ _field_enum, "type", &control_type_enum },
	{ _field_enum, "triggers when", &control_trigger_enum },
	{ _field_real, "call value:[0,1]" },
	FIELD_PAD(80),
	{ _field_tag_reference, "on", &device_effect_reference },
	{ _field_tag_reference, "off", &device_effect_reference },
	{ _field_tag_reference, "deny", &device_effect_reference },
	FIELD_TERMINATOR
};

TAG_GROUP(device_light_fixture, LIGHT_FIXTURE_DEFINITION_TAG, LIGHT_FIXTURE_DEFINITION_VERSION, sizeof(_light_fixture_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), DEVICE_DEFINITION_TAG, NULL)
{
	FIELD_EXPLANATION("$$$ LIGHT FIXTURE $$$", ""),
	FIELD_PAD(64),
	FIELD_TERMINATOR
};

/* ---------- private code */

static byte device_postprocess(long tag_index, byte editing)
{
	device_definition *definition = device_definition_get(tag_index);

	if (!editing)
	{
		_device_definition *device = &definition->device;

		device->runtime_maximum_power_acceleration = TRANSITION_TIME_TO_RATE(device->power_acceleration_time);
		device->runtime_maximum_power_velocity = TRANSITION_TIME_TO_RATE(device->power_transition_time);
		device->runtime_maximum_depowered_position_acceleration = TRANSITION_TIME_TO_RATE(device->depowered_position_acceleration_time);
		device->runtime_maximum_depowered_position_velocity = TRANSITION_TIME_TO_RATE(device->depowered_position_transition_time);
		device->runtime_maximum_powered_position_acceleration = TRANSITION_TIME_TO_RATE(device->powered_position_acceleration_time);
		device->runtime_maximum_powered_position_velocity = TRANSITION_TIME_TO_RATE(device->powered_position_transition_time);
		device->runtime_delay_ticks = device->delay_time * TICKS_PER_SECOND;
	}

	return true;
}

static byte machine_postprocess(long tag_index, byte editing)
{
	machine_definition *definition = machine_definition_get(tag_index);

	if (!editing)
	{
		definition->machine.runtime_door_open_ticks = (long)(definition->machine.door_open_time * TICKS_PER_SECOND);
	}

	return true;
}
