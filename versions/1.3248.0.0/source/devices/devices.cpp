#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/allocation.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage_owner.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\devices\\devices.cpp"

enum
{
	MAXIMUM_DEVICE_GROUPS_PER_SCENARIO = 128,
	MAXIMUM_DEVICE_GROUPS_PER_MAP = 1024,
	MAXIMUM_EDITOR_DEVICE_GROUPS = 5 * MAXIMUM_DEVICE_GROUPS_PER_MAP
};

static real const k_device_position_epsilon = 0.000001f;

/* ---------- prototypes */

long device_group_new(real desired_value, unsigned long flags);
static void create_initial_device_groups(void);
static void clear_device_animation_control(s_device_animation_control *control);
void setup_device_animation_control(s_device_animation_control *control, real target_pos, real total_time, real acceleration_time, real deceleration_time, real start_velocity, real end_velocity);
bool device_setup_position_animation_channel(long device_index, string_id animation_name);
bool device_setup_power_and_overlay_track_animation_channel(long device_index, string_id animation_name);

/* ---------- globals */

bool debug_objects_devices;
s_data_array *device_groups_data;
bool device_groups_non_gamestate;

/* ---------- code */

void devices_initialize(void)
{
	if (game_in_editor())
	{
		device_groups_data = data_new("device groups", MAXIMUM_EDITOR_DEVICE_GROUPS, sizeof(device_group_datum), 0, THIS_FILE, 98, g_normal_allocation);
		device_groups_non_gamestate = true;
	}
	else
	{
		device_groups_data = data_new("device groups", MAXIMUM_DEVICE_GROUPS_PER_MAP, sizeof(device_group_datum), 0, THIS_FILE, 103, g_gamestate_allocation);
		device_groups_non_gamestate = false;
	}

	match_assert(THIS_FILE, 106, device_groups_data);
}

void devices_dispose(void)
{
	if (device_groups_non_gamestate)
	{
		if (device_groups_data != NULL)
		{
			data_dispose(device_groups_data, THIS_FILE, 118);
			device_groups_data = NULL;
		}
		device_groups_non_gamestate = false;
	}
}

void devices_initialize_for_new_map(void)
{
	data_make_valid(device_groups_data);
	create_initial_device_groups();
}

bool device_new(long device_index, object_placement_data *data, bool *out_of_memory)
{
	device_datum *device = device_get(device_index);
	device->device.position_group_index = NONE;
	device->device.power_group_index = NONE;
	device->device.position_channel.initialize();
	device->device.power_and_overlay_track_channel.initialize();
	clear_device_animation_control(&device->device.position_track);
	clear_device_animation_control(&device->device.overlay_track);
	return true;
}

void device_preprocess_node_orientations(long device_index, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *node_orientations)
{
	device_datum *device = device_get(device_index);
	struct device_definition const *device_definition = device_definition_get(device->definition_index);

	match_assert(THIS_FILE, 536, device_definition);
	if (device_definition->object.model.index != NONE)
	{
		s_model_definition const *device_model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, device_definition->object.model.index);
		if (device_model->render_model.index != NONE)
		{
			render_model_definition const *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, device_model->render_model.index);
			if (object_has_animation_manager(device_index))
			{
				match_assert(THIS_FILE, 548, render_model->nodes.count>=node_orientations_count);
				if (device->device.position_channel.valid())
				{
					device->device.position_channel.apply_node_orientations(render_model, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, device_index);
				}
				if (device->device.power_and_overlay_track_channel.valid())
				{
					device->device.power_and_overlay_track_channel.apply_node_orientations(render_model, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, device_index);
				}
			}
		}
	}
}

void device_render_debug(long device_index)
{
	device_datum const *device = device_get(device_index);
	if (debug_objects_devices)
	{
		char tempstring[512];
		real_point3d text_point;

		csnzprintf(tempstring, sizeof(tempstring), "power %.2f/vel %.2f", device->device.power, device->device.power_velocity);
		if (device->device.power_group_index != NONE)
		{
			device_group_datum const *power_group = device_group_get(device->device.power_group_index);
			csnzappendf(tempstring, sizeof(tempstring), " (group %d desired %.2f)", DATUM_INDEX_TO_ABSOLUTE_INDEX(device->device.power_group_index), power_group->desired_value);
		}
		csnzappendf(tempstring, sizeof(tempstring), "|nposition %.2f/vel %.2f", device->device.position, device->device.position_velocity);
		if (device->device.position_group_index != NONE)
		{
			device_group_datum const *position_group = device_group_get(device->device.position_group_index);
			csnzappendf(tempstring, sizeof(tempstring), " (group %d desired %.2f)", DATUM_INDEX_TO_ABSOLUTE_INDEX(device->device.position_group_index), position_group->desired_value);
		}

		object_get_origin(device_index, &text_point);
		point_from_line3d(&text_point, global_up3d, 0.4f, &text_point);
		render_debug_string_at_point(&text_point, tempstring, global_real_argb_white);
	}
}

long device_group_get_from_scenario_index(short scenario_device_group_index)
{
	long device_group_index = NONE;
	if (_tmpl_IN_RANGE<int>(scenario_device_group_index, 0, global_scenario_get()->device_groups.count - 1))
	{
		device_group_index = datum_absolute_index_to_index(device_groups_data, scenario_device_group_index);
		device_group_datum const *device_group = device_group_get(device_group_index);
		if (TEST_BIT(device_group->flags, _device_group_runtime_bit))
		{
			device_group_index = NONE;
		}
	}
	return device_group_index;
}

bool device_set_desired_position(long device_index, real desired_value)
{
	bool position_set = false;
	if (device_index != NONE)
	{
		device_datum const *device = device_get(device_index);
		if (device->device.position_group_index != NONE)
		{
			position_set = device_group_set_desired_value(device_index, device->device.position_group_index, desired_value);
		}
		object_wake(device_index);
	}
	return position_set;
}

real device_get_position(long device_index)
{
	real position = 0.0f;
	if (device_index != NONE)
	{
		device_datum const *device = device_get(device_index);
		position = device->device.position;
	}
	return position;
}

void device_set_power(long device_index, real power)
{
	if (device_index != NONE)
	{
		device_datum *device = device_get(device_index);
		device_set_animation_changed(device_index);
		device->device.power = power;
		object_wake(device_index);
		device_group_set_desired_value(device_index, device->device.power_group_index, power);
	}
}

real device_get_power(long device_index)
{
	real power = 0.0f;
	if (device_index != NONE)
	{
		device_datum const *device = device_get(device_index);
		power = device->device.power;
	}
	return power;
}

bool device_group_set_desired_value(long device_index, long group_index, real desired_value)
{
	bool success = false;
	desired_value = PIN(desired_value, 0.0f, 1.0f);

	if (group_index != NONE)
	{
		device_group_datum *device_group = device_group_get(group_index);
		if (device_group->desired_value != desired_value && !(TEST_BIT(device_group->flags, _device_group_can_change_only_once_bit) && TEST_BIT(device_group->flags, _device_group_changed_once_bit)))
		{
			SET_BIT(device_group->flags, _device_group_changed_once_bit, true);
			device_group->desired_value = desired_value;
			success = true;
		}
	}

	if (success)
	{
		c_object_iterator<device_datum> iterator;
		iterator.begin(_object_mask_device, 0);
		while (iterator.next())
		{
			device_datum const *device = iterator.get_datum();
			struct device_definition const *device_definition = device_definition_get(device->definition_index);
			long current_device_index = iterator.get_index();
			if (device->device.power_group_index == group_index)
			{
				device_effect_new(current_device_index, desired_value > 0.0f ? device_definition->device.repowered_effect.index : device_definition->device.depowered_effect.index);
				object_wake(current_device_index);
			}
			if (device->device.position_group_index == group_index)
			{
				simulation_action_object_update(current_device_index, FLAG(_simulation_device_update_position_group_position_bit));
				object_wake(current_device_index);
			}
		}
	}
	return success;
}

void device_set_actual_position(long device_index, real desired_value)
{
	if (device_index != NONE)
	{
		device_datum *device = device_get(device_index);
		if (device->device.position_group_index != NONE)
		{
			device_group_set_actual_value(device->device.position_group_index, desired_value);
		}
		SET_BIT(device->device.flags, _device_force_update_bit, true);
		object_wake(device_index);
	}
}

void device_set_never_appears_locked(long device_index, bool never_appears_locked)
{
	if (device_index != NONE)
	{
		machine_datum *machine = machine_try_and_get(device_index);
		if (machine != NULL)
		{
			SET_BIT(machine->machine.flags, _machine_never_appears_locked_bit, never_appears_locked);
		}
	}
}

void device_groups_reset(void)
{
	c_data_iterator<device_group_datum> device_group_iterator;
	device_group_iterator.begin(device_groups_data);
	while (device_group_iterator.next())
	{
		device_group_set_actual_value(device_group_iterator.get_index(), device_group_iterator.get_datum()->initial_value);
		SET_BIT(device_group_iterator.get_datum()->flags, _device_group_changed_once_bit, false);
	}
}

void device_group_set_actual_value(long group_index, real value)
{
	if (group_index != NONE)
	{
		value = PIN(value, 0.0f, 1.0f);
		device_group_datum *device_group = device_group_get(group_index);
		device_group->desired_value = value;
		c_object_iterator<device_datum> iterator;
		iterator.begin(_object_mask_device, 0);
		while (iterator.next())
		{
			long device_index = iterator.get_index();
			device_datum *device = iterator.get_datum();
			if (device->device.power_group_index == group_index)
			{
				device_set_animation_changed(device_index);
				device->device.power = value;
				device->device.power_velocity = 0.0f;
				object_wake(device_index);
			}
			if (device->device.position_group_index == group_index)
			{
				device_set_animation_changed(device_index);
				device->device.position = value;
				device->device.position_velocity = 0.0f;
				object_wake(device_index);
			}
		}
	}
}

void device_set_animation_changed(long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index;

	if (TEST_BIT(_object_mask_device, object->object.object_identifier.get_type()))
	{
		device_datum *device = (device_datum *)object;

		SET_BIT(device->device.flags, _device_animation_changed_bit, true);
		object_wake(object_index);
	}

	child_object_index = object->object.first_child_object_index;
	while (child_object_index != NONE)
	{
		device_set_animation_changed(child_object_index);
		child_object_index = object_get(child_object_index)->object.next_object_index;
	}
}

void device_one_sided_set(long device_index, bool one_sided)
{
	machine_datum *machine = machine_try_and_get(device_index);
	if (machine != NULL)
	{
		SET_BIT(machine->machine.flags, _machine_one_sided_bit, one_sided);
	}
}

void device_one_sided_for_player_set(long device_index, bool one_sided_for_player)
{
	machine_datum *machine = machine_try_and_get(device_index);
	if (machine != NULL)
	{
		SET_BIT(machine->machine.flags, _machine_one_sided_for_player_bit, one_sided_for_player);
		object_wake(device_index);
	}
}

void device_operates_automatically_set(long device_index, bool operates_automatically)
{
	machine_datum *machine = machine_try_and_get(device_index);
	if (machine != NULL)
	{
		SET_BIT(machine->machine.flags, _machine_does_not_operate_automatically_bit, !operates_automatically);
		object_wake(device_index);
	}
}

void device_closes_automatically_set(long device_index, bool closes_automatically)
{
	machine_datum *machine = machine_try_and_get(device_index);
	if (machine != NULL)
	{
		SET_BIT(machine->machine.flags, _machine_does_not_close_automatically_bit, !closes_automatically);
		object_wake(device_index);
	}
}

void device_group_change_only_once_more_set(long device_group_index, bool change_only_once)
{
	if (device_group_index != NONE)
	{
		device_group_datum *device_group = device_group_get(device_group_index);
		SET_BIT(device_group->flags, _device_group_can_change_only_once_bit, change_only_once);
		SET_BIT(device_group->flags, _device_group_changed_once_bit, false);
		c_object_iterator<device_datum> iterator;
		iterator.begin(_object_mask_device, 0);
		while (iterator.next())
		{
			long device_index = iterator.get_index();
			device_datum const *device = iterator.get_datum();
			if (device->device.power_group_index == device_group_index)
			{
				object_wake(device_index);
			}
			if (device->device.position_group_index == device_group_index)
			{
				object_wake(device_index);
			}
		}
	}
}

real device_group_get_value(long group_index)
{
	device_group_datum const *device_group = device_group_get(group_index);

	return device_group->desired_value;
}

void device_place(long device_index, s_scenario_device *actual_scenario_device)
{
	device_datum *device = device_get(device_index);
	s_scenario_device_datum const *scenario_device = &actual_scenario_device->device;

	match_assert(THIS_FILE, 1006, device->device.power_group_index==NONE);
	match_assert(THIS_FILE, 1007, device->device.position_group_index==NONE);

	if (scenario_device->power_group_index == NONE)
	{
		device->device.power_group_index = device_group_new(TEST_BIT(scenario_device->flags, _scenario_device_initially_off_bit) ? 0.0f : 1.0f,
			FLAG(_device_group_runtime_bit));
	}
	else
	{
		device->device.power_group_index = device_group_get_from_scenario_index(scenario_device->power_group_index);
	}

	match_assert(THIS_FILE, 1017, TEST_BIT(device_group_get(device->device.power_group_index)->flags, _device_group_runtime_bit)==(scenario_device->power_group_index==NONE));

	if (scenario_device->position_group_index == NONE)
	{
		device->device.position_group_index = device_group_new(TEST_BIT(scenario_device->flags, _scenario_device_initially_open_bit) ? 1.0f : 0.0f,
			TEST_BIT(scenario_device->flags, _scenario_device_changes_only_once_bit) ?
				FLAG(_device_group_runtime_bit) | FLAG(_device_group_can_change_only_once_bit) :
				FLAG(_device_group_runtime_bit));
	}
	else
	{
		device->device.position_group_index = device_group_get_from_scenario_index(scenario_device->position_group_index);
	}

	match_assert(THIS_FILE, 1027, TEST_BIT(device_group_get(device->device.position_group_index)->flags, _device_group_runtime_bit)==(scenario_device->position_group_index==NONE));

	device->device.power = device_group_get(device->device.power_group_index)->desired_value;
	device->device.position = device_group_get(device->device.position_group_index)->desired_value;

	if (TEST_BIT(scenario_device->flags, _scenario_device_position_reversed_bit))
	{
		SET_BIT(device->device.flags, _device_position_reversed_bit, true);
	}
	if (TEST_BIT(scenario_device->flags, _scenario_device_not_usable_bit))
	{
		SET_BIT(device->device.flags, _device_not_usable_bit, true);
	}

	device_setup_position_animation_channel(device_index, _string_id_position);
	device_setup_power_and_overlay_track_animation_channel(device_index, _string_id_power);
	SET_BIT(device->device.flags, _device_force_update_bit, true);
}

void device_touched(long device_index, long unit_index)
{
	device_datum const *device = device_get(device_index);

	switch (device->object.object_identifier.get_type())
	{
	case _object_type_control:
		control_touched(device_index, unit_index);
		break;
	}
}

bool device_can_change_position(long device_index)
{
	device_datum const *device = device_get(device_index);
	bool can_change_position = false;

	if (device->device.position_group_index != NONE)
	{
		device_group_datum const *position_group = device_group_get(device->device.position_group_index);
		device_group_datum const *power_group = device_group_get(device->device.power_group_index);

		can_change_position = true;
		if (TEST_BIT(position_group->flags, _device_group_can_change_only_once_bit) &&
			TEST_BIT(position_group->flags, _device_group_changed_once_bit))
		{
			can_change_position = false;
		}
		if (TEST_BIT(device->device.flags, _device_not_usable_bit))
		{
			can_change_position = false;
		}
		if (power_group->desired_value != 1.0f)
		{
			can_change_position = false;
		}
	}

	return can_change_position;
}

bool device_frontfacing(long device_index, real_point3d const *point, real_vector3d const *vector)
{
	control_datum const *control = control_try_and_get(device_index);
	bool frontfacing = true;

	if (control && !TEST_BIT(control->control.flags, _control_usable_from_both_sides_bit))
	{
		object_marker marker;

		if (object_get_markers_by_string_id(device_index, _string_id_front, &marker, 1) == 1 &&
			dot_product3d(&marker.matrix.forward, vector) > 0.0f)
		{
			frontfacing = false;
		}
	}

	return frontfacing;
}

__declspec(noinline) void device_effect_new(long device_index, long effect_index)
{
	if (effect_index != NONE)
	{
		device_datum const *device = device_get(device_index);
		s_damage_owner damage_owner;

		object_get_damage_owner(device_index, &damage_owner);
		switch (tag_get_group_tag(effect_index))
		{
		case EFFECT_DEFINITION_TAG:
			effect_new_from_object(effect_index, &damage_owner, device_index, device->device.position, device->device.power, NULL, NULL);
			break;
		case SOUND_DEFINITION_TAG:
			object_impulse_sound_new(device_index, effect_index, NONE, global_origin3d, global_forward3d, 1.0f);
			break;
		default:
			match_halt(THIS_FILE, 1142);
			break;
		}
	}
}

long device_group_new(real desired_value, unsigned long flags)
{
	long group_index = datum_new(device_groups_data);

	if (group_index != NONE)
	{
		device_group_datum *device_group = device_group_get(group_index);

		device_group->desired_value = desired_value;
		device_group->initial_value = desired_value;
		device_group->flags = (word)flags;
	}
	else
	{
		match_vassert(THIS_FILE, 1167, false, "no more free device groups");
	}

	return group_index;
}

static void create_initial_device_groups(void)
{
	scenario *scenario = global_scenario_get();

	for (long group_index = 0; group_index < scenario->device_groups.count; group_index++)
	{
		scenario_device_group *device_group = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1196, scenario)->device_groups, group_index, scenario_device_group);
		long new_group_index;
		unsigned long flags = 0;

		if (TEST_BIT(device_group->flags, _scenario_device_group_can_change_only_once_bit))
		{
			SET_BIT(flags, _device_group_can_change_only_once_bit, true);
		}

		new_group_index = device_group_new(device_group->initial_value, flags);
		match_assert(THIS_FILE, 1206, DATUM_INDEX_TO_ABSOLUTE_INDEX(new_group_index)==group_index);
	}

}

static void clear_device_animation_control(s_device_animation_control *control)
{
	control->current_position = 0.0f;
	control->current_velocity = 0.0f;
	control->start_position = 0.0f;
	control->exit_position = 0.0f;
	control->cruise_velocity = 0.0f;
	control->acceleration_distance = 0.0f;
	control->deceleration_distance = 0.0f;
}

bool device_set_overlay_track(long device_index, string_id animation_name)
{
	bool result = false;

	if (device_index != NONE)
	{
		device_datum *object = device_try_and_get(device_index);

		if (object && object_has_animation_manager(device_index))
		{
			device_datum *device = device_get(device_index);

			clear_device_animation_control(&device->device.overlay_track);
			result = device_setup_power_and_overlay_track_animation_channel(device_index, animation_name);
			if (!result)
			{
				device_setup_power_and_overlay_track_animation_channel(device_index, _string_id_power);
			}
			object_wake(device_index);
			SET_BIT(device->device.flags, _device_animation_using_overlay_track, result);
		}
	}

	return result;
}

void device_animate_position(long device_index, real target_pos, real travel_time, real acceleration_time, real deceleration_time, bool inherit_current_velocity)
{
	if (device_index != NONE)
	{
		device_datum *device = device_try_and_get(device_index);

		if (device && TEST_BIT(device->device.flags, _device_animation_using_position_track))
		{
			SET_BIT(device->device.flags, _device_position_track_animation_complete, false);
			setup_device_animation_control(&device->device.position_track, target_pos, travel_time, acceleration_time, deceleration_time,
				inherit_current_velocity ? device->device.position_track.current_velocity : 0.0f, 0.0f);
			object_wake(device_index);
		}
	}
}

void device_animate_overlay(long device_index, real target_pos, real travel_time, real acceleration_time, real deceleration_time)
{
	if (device_index != NONE)
	{
		device_datum *object = device_try_and_get(device_index);

		if (object && TEST_BIT(object->device.flags, _device_animation_using_overlay_track))
		{
			SET_BIT(object->device.flags, _device_overlay_track_animation_complete, false);

			device_datum *device = device_get(device_index);
			setup_device_animation_control(&device->device.overlay_track, target_pos, travel_time, acceleration_time, deceleration_time, 0.0f, 0.0f);
			object_wake(device_index);
		}
	}
}

__declspec(noinline) bool device_setup_position_animation_channel(long device_index, string_id animation_name)
{
	bool result = false;

	if (device_index != NONE && object_has_animation_manager(device_index))
	{
		device_datum *device = device_get(device_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(device_index, device, &match_assert_return(THIS_FILE, 1773, device)->object.animation_manager);

		result = animation_manager->setup_animation_channel_by_name(&device->device.position_channel, animation_name, FLAG(_animation_playback_force_subframe_interpolation));
		if (!result)
		{
			result = animation_manager->setup_animation_channel_by_parallel_impulse(&device->device.position_channel, _string_id_current, _string_id_current, animation_name, FLAG(_animation_playback_force_subframe_interpolation));
		}
		object_wake(device_index);
	}

	return result;
}

bool device_setup_power_and_overlay_track_animation_channel(long device_index, string_id animation_name)
{
	bool result = false;

	if (device_index != NONE && object_has_animation_manager(device_index))
	{
		device_datum *device = device_get(device_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(device_index, device, &match_assert_return(THIS_FILE, 1803, device)->object.animation_manager);

		result = animation_manager->setup_animation_channel_by_name(&device->device.power_and_overlay_track_channel, animation_name, FLAG(_animation_playback_force_subframe_interpolation));
		if (!result)
		{
			result = animation_manager->setup_animation_channel_by_parallel_impulse(&device->device.power_and_overlay_track_channel, _string_id_current, _string_id_current, animation_name, FLAG(_animation_playback_force_subframe_interpolation));
		}
		object_wake(device_index);
	}

	return result;
}
