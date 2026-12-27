#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "devices/device_controls.h"
#include "devices/devices.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\devices\\device_controls.cpp"

/* ---------- prototypes */

void control_toggle(long control_index);

/* ---------- public code */

void control_place(long control_index, s_scenario_control *scenario_control)
{
	control_datum *control = control_get(control_index);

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

void control_touched(long control_index, long unit_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	match_assert(THIS_FILE, 48, control_definition);

	if (control_definition->control.trigger == _control_trigger_player)
	{
		control_toggle(control_index);
	}
}

void control_destroyed(long control_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	match_assert(THIS_FILE, 63, control_definition);

	if (control_definition->control.trigger == _control_trigger_destruction)
	{
		control_toggle(control_index);
	}
}

string_id control_get_action_string(long control_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	match_assert(THIS_FILE, 78, control_definition);

	string_id action_string = control_definition->control.action_string;

	return action_string;
}

/* ---------- private code */

void control_toggle(long control_index)
{
	control_datum const *control = control_get(control_index);
	control_definition const *control_definition = control_definition_get(control->definition_index);

	if (control->device.position_group_index != NONE)
	{
		device_group_datum const *position_group = device_group_get(control->device.position_group_index);
		real new_desired_value;

		match_assert(THIS_FILE, 97, control_definition);

		switch (control_definition->control.type)
		{
		case _control_toggle_switch:
			new_desired_value = position_group->desired_value > 0.5f ? 0.0f : 1.0f;
			break;
		case _control_on_button:
			new_desired_value = 1.0f;
			break;
		case _control_off_button:
			new_desired_value = 0.0f;
			break;
		case _control_call_button:
			new_desired_value = control_definition->control.call_value;
			break;
		default:
			match_unreachable(THIS_FILE, 105);
		}

		if (device_group_set_desired_value(control_index, control->device.position_group_index, new_desired_value))
		{
			device_effect_new(control_index, new_desired_value > 0.5f ? control_definition->control.on_effect.index : control_definition->control.off_effect.index);
		}
		else
		{
			device_effect_new(control_index, control_definition->control.deny_effect.index);
		}
	}
}
