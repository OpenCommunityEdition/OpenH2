/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_machines.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\devices\\device_definitions.cpp"

enum
{
	k_device_fixture_size = 0
};

/* one tick, and the acceleration that takes one tick */
static real const k_minimum_acceleration_time = 1.0f / (30.0f * 30.0f);
static real const k_minimum_transition_time = 1.0f / 30.0f;

/* ---------- prototypes */

static bool device_postprocess(long tag_index, bool for_editing);
static bool machine_postprocess(long tag_index, bool for_editing);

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

TAG_FLAGS(device_definition_flags, NUMBER_OF_DEVICE_DEFINITION_FLAGS)
{
	"position loops",
	"(unused)",
	"allow interpolation"
};

TAG_FLAGS(device_lightmap_flags, 2)
{
	"don't use in lightmap",
	"don't use in lightprobe"
};

TAG_GROUP(device, DEVICE_DEFINITION_TAG, 1, sizeof(struct _device_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, device_postprocess)
{
	FIELD_EXPLANATION("$$$ DEVICE $$$", ""),
	{ _field_long_flags, "flags", &device_definition_flags },
	{ _field_real, "power transition time:seconds" },
	{ _field_real, "power acceleration time:seconds" },
	{ _field_real, "position transition time:seconds" },
	{ _field_real, "position acceleration time:seconds" },
	{ _field_real, "depowered position transition time:seconds" },
	{ _field_real, "depowered position acceleration time:seconds" },
	{ _field_word_flags, "lightmap flags", &device_lightmap_flags },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(4),
	{ _field_tag_reference, "open (up)", &device_effect_reference },
	{ _field_tag_reference, "close (down)", &device_effect_reference },
	{ _field_tag_reference, "opened", &device_effect_reference },
	{ _field_tag_reference, "closed", &device_effect_reference },
	{ _field_tag_reference, "depowered", &device_effect_reference },
	{ _field_tag_reference, "repowered", &device_effect_reference },
	{ _field_real, "delay time:seconds" },
	FIELD_USELESS_PAD(8),
	{ _field_tag_reference, "delay effect", &device_effect_reference },
	{ _field_real, "automatic activation radius:world units" },
	FIELD_USELESS_PAD(112),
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

TAG_ENUM(machine_collision_response_enum, 2)
{
	"pause until crushed",
	"reverse directions"
};

TAG_ENUM(machine_pathfinding_policy_enum, NUMBER_OF_MACHINE_PATHFINDING_POLICIES)
{
	"discs",
	"sectors",
	"cut_out",
	"none"
};

TAG_GROUP(device_machine, MACHINE_DEFINITION_TAG, 1, sizeof(struct _machine_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), DEVICE_DEFINITION_TAG, machine_postprocess)
{
	FIELD_EXPLANATION("$$$ MACHINE $$$", ""),
	{ _field_enum, "type", &machine_type_enum },
	{ _field_word_flags, "flags", &machine_definition_flags },
	{ _field_real, "door open time:seconds" },
	{ _field_real_fraction_bounds, "door occlusion bounds#maps position [0,1] to occlusion" },
	FIELD_USELESS_PAD(72),
	{ _field_enum, "collision response", &machine_collision_response_enum },
	{ _field_short_integer, "elevator node" },
	FIELD_USELESS_PAD(68),
	{ _field_enum, "pathfinding policy", &machine_pathfinding_policy_enum },
	FIELD_PAD(2),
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

TAG_GROUP(device_control, CONTROL_DEFINITION_TAG, 1, sizeof(struct _control_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), DEVICE_DEFINITION_TAG, NULL)
{
	FIELD_EXPLANATION("$$$ CONTROL $$$", ""),
	{ _field_enum, "type", &control_type_enum },
	{ _field_enum, "triggers when", &control_trigger_enum },
	{ _field_real, "call value:[0,1]" },
	{ _field_string_id, "action string" },
	FIELD_USELESS_PAD(76),
	{ _field_tag_reference, "on", &device_effect_reference },
	{ _field_tag_reference, "off", &device_effect_reference },
	{ _field_tag_reference, "deny", &device_effect_reference },
	FIELD_TERMINATOR
};

TAG_GROUP(device_light_fixture, LIGHT_FIXTURE_DEFINITION_TAG, 1, k_device_fixture_size, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), DEVICE_DEFINITION_TAG, NULL)
{
	FIELD_EXPLANATION("$$$ LIGHT FIXTURE $$$", ""),
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(device_export_functions, 9)
{
	"power",
	"change_in_power",
	"position",
	"change_in_position",
	"locked",
	"delay",
	"phantom_power",
	"phantom_speed",
	"phantom_on"
};

/* ---------- private code */

static bool device_postprocess(long tag_index, bool for_editing)
{
	device_definition *device_definition = device_definition_get(tag_index);
	bool success = true;

	if (!for_editing)
	{
		match_assert(THIS_FILE, 47, device_definition);

		device_definition->device.power_acceleration_time = 1.0f / MAX(device_definition->device.power_acceleration_time, k_minimum_acceleration_time);
		device_definition->device.depowered_position_acceleration_time = 1.0f / MAX(device_definition->device.depowered_position_acceleration_time, k_minimum_acceleration_time);
		device_definition->device.powered_position_acceleration_time = 1.0f / MAX(device_definition->device.powered_position_acceleration_time, k_minimum_acceleration_time);

		if (device_definition->device.power_transition_time != 0.0f)
		{
			device_definition->device.power_transition_time = 1.0f / MAX(device_definition->device.power_transition_time, k_minimum_transition_time);
		}

		if (device_definition->device.depowered_position_transition_time != 0.0f)
		{
			device_definition->device.depowered_position_transition_time = 1.0f / MAX(device_definition->device.depowered_position_transition_time, k_minimum_transition_time);
		}

		if (device_definition->device.powered_position_transition_time != 0.0f)
		{
			device_definition->device.powered_position_transition_time = 1.0f / MAX(device_definition->device.powered_position_transition_time, k_minimum_transition_time);
		}
	}

	return success;
}

static bool machine_postprocess(long tag_index, bool for_editing)
{
	machine_definition *machine_definition = machine_definition_get(tag_index);

	match_assert(THIS_FILE, 206, machine_definition);

	machine_definition->object.sweetener_size = _large_sweetener;

	return true;
}
