/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "devices/device_controls.h"
#include "devices/devices.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\devices\\device_controls.cpp"

/* ---------- prototypes */

static void control_toggle(long control_index);

/* ---------- public code */

void controls_initialize(void)
{
}

void controls_dispose(void)
{
}

void controls_initialize_for_new_map(void)
{
}

void controls_dispose_from_old_map(void)
{
}

void control_place(long control_index, s_scenario_control *scenario_control)
{
	control_datum *control = control_get(control_index);

	device_add_scenario_information(control_index, &scenario_control->device);

	if (TEST_FLAG(scenario_control->control.flags, _scenario_control_usable_from_both_sides_bit))
	{
		SET_FLAG(control->control.flags, _control_usable_from_both_sides_bit, true);
	}

	if (TEST_FLAG(scenario_control->control.flags, _scenario_device_not_usable_bit))
	{
		SET_FLAG(control->control.flags, _control_not_usable_bit, true);
	}

	control->control.hud_override_index = scenario_control->control.hud_override_string_list_index - 1;
}

bool control_new(long control_index)
{
	return true;
}

void control_delete(long control_index)
{
}

bool control_update(long control_index)
{
	return true;
}

void control_touched(long control_index, long unit_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	if (control_definition->control.trigger == _control_trigger_player)
	{
		control_toggle(control_index);
	}
}

void control_destroyed(long control_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	if (control_definition->control.trigger == _control_trigger_destruction)
	{
		control_toggle(control_index);
	}
}

/* ---------- private code */

static void control_toggle(long control_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	if (control->device.position_group_index != NONE)
	{
		device_group_datum const *device_group = device_group_get(control->device.position_group_index);
		real desired_value;

		switch (control_definition->control.type)
		{
		case _control_toggle_switch:
			desired_value = device_group->desired_value > 0.5f ? 0.0f : 1.0f;
			break;
		case _control_on_button:
			desired_value = 1.0f;
			break;
		case _control_off_button:
			desired_value = 0.0f;
			break;
		case _control_call_button:
			desired_value = control_definition->control.call_value;
			break;
		default:
			match_vassert(THIS_FILE, 132, false, NULL);
		}

		if (device_group_set_desired_value(control->device.position_group_index, desired_value))
		{
			device_effect_new(control_index, desired_value > 0.5f ? control_definition->control.on_effect.index : control_definition->control.off_effect.index);
		}
		else
		{
			device_effect_new(control_index, control_definition->control.deny_effect.index);
		}
	}
}
