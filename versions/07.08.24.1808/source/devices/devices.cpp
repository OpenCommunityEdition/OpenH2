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

#define THIS_FILE "..\\devices\\devices.cpp"

enum
{
	MAXIMUM_DEVICE_GROUPS_PER_SCENARIO = 128,
	MAXIMUM_DEVICE_GROUPS_PER_MAP = 1024,
	MAXIMUM_EDITOR_DEVICE_GROUPS = 5 * MAXIMUM_DEVICE_GROUPS_PER_MAP
};

static real const k_device_position_epsilon = 0.000001f;

/* ---------- prototypes */

static long device_group_new(real desired_value, unsigned long flags);
static void device_group_delete(long device_group_index);
static void create_initial_device_groups(void);
static void clear_device_animation_control(s_device_animation_control *control);
static bool update_device_animation_control(long device_index, s_device_animation_control *control, c_animation_manager const *animation_manager, c_animation_channel *animation_channel, real frame_pos_in, real *frame_pos_out);
static void setup_device_animation_control(s_device_animation_control *control, real target_pos, real total_time, real acceleration_time, real deceleration_time, real start_velocity, real end_velocity);
static bool device_setup_position_animation_channel(long device_index, string_id animation_name);
static bool device_setup_power_and_overlay_track_animation_channel(long device_index, string_id animation_name);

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

void devices_dispose_from_old_map(void)
{
	data_make_invalid(device_groups_data);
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

void device_unplace(long device_index)
{
	device_datum *device = device_get(device_index);
	device_group_delete(device->device.power_group_index);
	device->device.power_group_index = NONE;
	device_group_delete(device->device.position_group_index);
	device->device.position_group_index = NONE;
	clear_device_animation_control(&device->device.position_track);
	clear_device_animation_control(&device->device.overlay_track);
}

void device_delete(long device_index)
{
	device_unplace(device_index);
}

bool device_update(long device_index)
{
	device_datum *device = device_get(device_index);
	struct device_definition const *device_definition = device_definition_get(device->definition_index);
	bool awake = false;
	c_animation_manager const *animation_manager = NULL;

	if (object_has_animation_manager(device_index))
	{
		animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(device_index, device, &match_assert_return(THIS_FILE, 202, device)->object.animation_manager);
	}

	SET_BIT(device->device.flags, _device_can_move_bit, false);

	if (TEST_BIT(device->device.flags, _device_animation_using_position_track))
	{
		if (!TEST_BIT(device->device.flags, _device_position_track_animation_complete))
		{
			match_assert(THIS_FILE, 217, animation_manager != NULL);
			match_assert(THIS_FILE, 218, device->device.position_channel.valid());

			real old_position = device->device.position;
			real new_position;
			bool playback_finished = update_device_animation_control(device_index, &device->device.position_track, animation_manager, &device->device.position_channel, old_position, &new_position);

			device->device.position = new_position;
			device->device.position_velocity = (new_position - old_position) / game_tick_length();
			SET_BIT(device->device.flags, _device_position_track_animation_complete, playback_finished);
			device_set_animation_changed(device_index);
			awake = true;
		}
	}
	else if (device->device.position_group_index != NONE)
	{
		device_group_datum const *position_group = device_group_get(device->device.position_group_index);

		if (position_group->desired_value != device->device.position ||
			device->device.position_velocity != 0.0f ||
			TEST_BIT(device->device.flags, _device_force_update_bit))
		{
			if (animation_manager != NULL && device->device.position_channel.valid())
			{
				device->device.position_channel.set_fractional_time(device->device.position);
			}

			match_assert(THIS_FILE, 250, device_definition);

			real depowered_acceleration = device_definition->device.depowered_position_acceleration_time;
			real depowered_velocity = device_definition->device.depowered_position_transition_time;
			real powered_acceleration = device_definition->device.powered_position_acceleration_time;
			real powered_velocity = device_definition->device.powered_position_transition_time;
			real acceleration_maximum = device->device.power * powered_acceleration + (1.0f - device->device.power) * depowered_acceleration;
			real velocity_maximum = device->device.power * powered_velocity + (1.0f - device->device.power) * depowered_velocity;
			bool positive_position_velocity = device->device.position_velocity > 0.0f;

			SET_BIT(device->device.flags, _device_can_move_bit, acceleration_maximum > 0.0f && velocity_maximum > 0.0f);

			if (game_ticks_to_seconds(device->device.delay_ticks) >= device_definition->device.delay_time ||
				device->device.position != 0.0f ||
				position_group->desired_value < device->device.position)
			{
				real old_position_velocity = device->device.position_velocity;
				real old_position = device->device.position;

				if (fabs(old_position_velocity) > velocity_maximum)
				{
					device->device.position_velocity = positive_position_velocity ? velocity_maximum : -velocity_maximum;
				}

				if (accelerate_to_position(
					&device->device.position,
					&device->device.position_velocity,
					position_group->desired_value,
					game_tick_length(),
					acceleration_maximum,
					velocity_maximum,
					0.0f,
					1.0f,
					TEST_BIT(device_definition->device.flags, _device_position_loops_bit)))
					{
					device_effect_new(device_index, positive_position_velocity ? device_definition->device.positive_stop_effect.index : device_definition->device.negative_stop_effect.index);
					}
				else if (device->device.position_velocity != 0.0f && old_position_velocity * device->device.position_velocity <= 0.0f)
				{
					device_effect_new(device_index, device->device.position_velocity > old_position_velocity ? device_definition->device.positive_start_effect.index : device_definition->device.negative_start_effect.index);
				}

				if (old_position != device->device.position || TEST_BIT(device->device.flags, _device_force_update_bit))
				{
					device_set_animation_changed(device_index);
					if (animation_manager != NULL && device->device.position_channel.valid())
					{
						device->device.position_channel.update_fractional_time(device->device.position, animation_manager, object_animation_callback, device_index);
					}
				}
			}
			else
			{
				device->device.delay_ticks += 1;
				if (device->device.delay_ticks == 1)
				{
					device_effect_new(device_index, device_definition->device.delay_effect.index);
				}
			}

			awake = true;
		}
		else
		{
			device->device.delay_ticks = 0;
		}
	}

	if (TEST_BIT(device->device.flags, _device_animation_using_overlay_track))
	{
		if (!TEST_BIT(device->device.flags, _device_overlay_track_animation_complete))
		{
			match_assert(THIS_FILE, 334, animation_manager!= NULL);
			match_assert(THIS_FILE, 335, device->device.power_and_overlay_track_channel.valid());

			bool finished = update_device_animation_control(device_index, &device->device.overlay_track, animation_manager, &device->device.power_and_overlay_track_channel, 0.0f, NULL);

			SET_BIT(device->device.flags, _device_overlay_track_animation_complete, finished);
			device_set_animation_changed(device_index);
			awake = true;
		}
	}
	else if (!TEST_BIT(device->device.flags, _device_animation_using_position_track) && device->device.power_group_index != NONE)
	{
		device_group_datum const *power_group = device_group_get(device->device.power_group_index);

		if (power_group->desired_value != device->device.power || device->device.power_velocity != 0.0f)
		{
			if (animation_manager != NULL && device->device.power_and_overlay_track_channel.valid())
			{
				device->device.power_and_overlay_track_channel.set_fractional_time(device->device.power);
			}

			match_assert(THIS_FILE, 360, device_definition);

			real power_acceleration = device_definition->device.power_acceleration_time;
			real power_velocity = device_definition->device.power_transition_time;
			real old_power = device->device.power;

			accelerate_to_position(
				&device->device.power,
				&device->device.power_velocity,
				power_group->desired_value,
				game_tick_length(),
				power_acceleration,
				power_velocity,
				0.0f,
				1.0f,
				false);
			if (old_power != device->device.power)
			{
				device_set_animation_changed(device_index);
				if (animation_manager != NULL && device->device.power_and_overlay_track_channel.valid())
				{
					device->device.power_and_overlay_track_channel.update_fractional_time(device->device.power, animation_manager, object_animation_callback, device_index);
				}
			}

			awake = true;
		}
	}

	if ((TEST_BIT(device->device.flags, _device_animation_using_position_track) || device->device.position_group_index != NONE) &&
		TEST_BIT(device->device.flags, _device_force_update_bit))
	{
		if (TEST_BIT(_object_mask_machine, object_get_type(device_index)))
		{
			object_compute_node_matrices(device_index);
			machine_align_rigid_bodies_to_node_positions(device_index);
		}
		SET_BIT(device->device.flags, _device_force_update_bit, false);
		awake = true;
	}

	return awake;
}

bool device_compute_function_value(long device_index, string_id function, real *value, bool *active)
{
	device_datum const *device = device_get(device_index);
	struct device_definition const *device_definition = device_definition_get(device->definition_index);
	bool exists = true;
	real magnitude = 0.0f;
	switch (function)
	{
	case _string_id_power:
		magnitude = device->device.power;
		break;

	case _string_id_change_in_power:
		if (device->device.power_velocity != 0.0f)
		{
			magnitude = 0.0f;
			match_assert(THIS_FILE, 432, device_definition);
			if (device_definition->device.power_transition_time != 0.0f)
			{
				magnitude = fabs(device->device.power_velocity) / device_definition->device.power_transition_time;
			}
		}
		break;

	case _string_id_position:
		magnitude = device->device.position;
		break;

	case _string_id_change_in_position:
		if (device->device.position_velocity != 0.0f)
		{
			magnitude = 0.0f;
			if (TEST_BIT(device->device.flags, _device_animation_using_position_track))
			{
				if (!TEST_BIT(device->device.flags, _device_position_track_animation_complete))
				{
					if (!realcmp(device->device.position_track.cruise_velocity, 0.0f))
					{
						magnitude = fabs(device->device.position_velocity) / fabs(device->device.position_track.cruise_velocity);
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 461, device_definition);
				if (!realcmp(device_definition->device.powered_position_transition_time, 0.0f))
				{
					magnitude = fabs(device->device.position_velocity) / device_definition->device.powered_position_transition_time;
				}
			}
		}
		break;

	case _string_id_loop:
		magnitude = device->device.position <= 0.9f;
		break;

	case _string_id_locked:
		if (device->device.power == 0.0f)
		{
			magnitude = 1.0f;
		}
		if (device->object.object_identifier.get_type() == _object_type_machine && device->device.position_group_index != NONE)
		{
			machine_datum const *machine = machine_get(device_index);
			device_group_datum const *position_group = device_group_get(machine->device.position_group_index);
			if (TEST_BIT(machine->machine.flags, _machine_does_not_operate_automatically_bit)
				|| TEST_BIT(machine->machine.flags, _machine_one_sided_bit)
				|| TEST_BIT(machine->machine.flags, _machine_one_sided_for_player_bit))
			{
				magnitude = 1.0f;
			}
			if (TEST_BIT(position_group->flags, _device_group_can_change_only_once_bit) && TEST_BIT(position_group->flags, _device_group_changed_once_bit))
			{
				magnitude = 1.0f;
			}
			if (machine->device.position == 1.0f || TEST_BIT(machine->machine.flags, _machine_never_appears_locked_bit))
			{
				magnitude = 0.0f;
			}
		}
		break;

	case _string_id_delay:
		match_assert(THIS_FILE, 506, device_definition);
		if (device_definition->device.delay_time > 0.0f)
		{
			magnitude = game_ticks_to_seconds(device->device.delay_ticks) / device_definition->device.delay_time;
		}
		break;

	default:
		exists = false;
		break;
	}

	magnitude = PIN(magnitude, 0.0f, 1.0f);
	if (exists)
	{
		*value = magnitude;
		*active = magnitude > 0.0f;
	}
	return exists;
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
#ifndef TAG_BUILD
				simulation_action_object_update(current_device_index, FLAG(_simulation_device_update_position_group_position_bit));
#endif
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

void device_effect_new(long device_index, long effect_index)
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

static long device_group_new(real desired_value, unsigned long flags)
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

static void device_group_delete(long device_group_index)
{
	if (device_group_index != NONE)
	{
		device_group_datum const *device_group = device_group_get(device_group_index);

		if (TEST_BIT(device_group->flags, _device_group_runtime_bit))
		{
			datum_delete(device_groups_data, device_group_index);
		}
	}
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

#ifdef TAG_BUILD
	/* the editor gets a group for each that can still be added */
	if (game_in_editor())
	{
		for (long group_index = scenario->device_groups.count; group_index < MAXIMUM_DEVICE_GROUPS_PER_SCENARIO; group_index++)
		{
			long new_group_index = device_group_new(0.0f, 0);

			match_assert(THIS_FILE, 1216, DATUM_INDEX_TO_ABSOLUTE_INDEX(new_group_index)==group_index);
		}
	}
#endif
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

static bool update_device_animation_control(long device_index, s_device_animation_control *control, c_animation_manager const *animation_manager, c_animation_channel *animation_channel, real frame_pos_in, real *frame_pos_out)
{
	match_assert(THIS_FILE, 1358, device_index!=NONE);

	real frame_pos = frame_pos_in;
	device_datum *device = device_get(device_index);
	bool finished = false;

	if (animation_channel->valid())
	{
		real step_size = control->exit_position - control->current_position;
		real distance_traveled = fabs(control->current_position - control->start_position);

		if (!_realcmp(step_size, 0.0f, k_device_position_epsilon))
		{
			real cruising_time = game_tick_length();

			if (distance_traveled < control->acceleration_distance)
			{
				real remaining_distance = control->acceleration_distance - distance_traveled;
				real current_velocity_squared = control->current_velocity * control->current_velocity;
				real cruise_velocity_squared = control->cruise_velocity * control->cruise_velocity;

				if (!_realcmp(remaining_distance, 0.0f, k_device_position_epsilon))
				{
					real acceleration = (cruise_velocity_squared - current_velocity_squared) / (2.0f * remaining_distance);

					control->current_velocity += acceleration * cruising_time;
				}
			}
			else if (distance_traveled > control->deceleration_distance)
			{
				real remaining_distance = fabs(step_size);

				if (!_realcmp(remaining_distance, 0.0f, k_device_position_epsilon))
				{
					real acceleration = -(control->current_velocity * control->current_velocity) / (2.0f * remaining_distance);

					control->current_velocity += acceleration * cruising_time;
				}
			}
			else
			{
				control->current_velocity = control->cruise_velocity;
			}

			control->current_position += control->current_velocity * cruising_time;

			real movement_delta = control->exit_position - control->current_position;
			if (SGN(movement_delta) != SGN(step_size))
			{
				control->current_position = control->exit_position;
				finished = true;
			}
		}
		else
		{
			control->current_position = control->exit_position;
			finished = true;
		}

		control->current_position = PIN(control->current_position, 0.0f, 1.0f);
		frame_pos = control->current_position;
		animation_channel->update_fractional_time(frame_pos, animation_manager, object_animation_callback, device_index);
		SET_BIT(device->device.flags, _device_animation_changed_bit, true);
	}

	if (frame_pos_out)
	{
		*frame_pos_out = frame_pos;
	}

	return finished;
}

bool device_set_position_track(long device_index, string_id animation_name, real interpolation_time)
{
	bool result = false;

	if (device_index != NONE)
	{
		device_datum *device = device_try_and_get(device_index);

		if (device)
		{
			struct device_definition const *device_definition = device_definition_get(device->definition_index);

			match_assert(THIS_FILE, 1457, device_definition);

			if (device_definition->object.model.index != NONE)
			{
				s_model_definition const *device_model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, device_definition->object.model.index);

				if (device_model->render_model.index != NONE)
				{
					render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, device_model->render_model.index);

					if (object_has_animation_manager(device_index))
					{
						c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(device_index, device, &match_assert_return(THIS_FILE, 1469, device)->object.animation_manager);
						bool reposition_device = false;
						real_matrix4x3 desired_object_matrix;
						real_matrix4x3 original_object_matrix;
						real world_units_per_sec = 0.0f;

						matrix4x3_from_point_and_vectors(&original_object_matrix, &device->object.relative_position, &device->object.forward, &device->object.up);
						desired_object_matrix = original_object_matrix;

						if (TEST_BIT(device->device.flags, _device_animation_using_position_track))
						{
							c_animation_id current_animation = device->device.position_channel.get_animation_id();
							real animation_time = device->device.position_channel.get_animation_time();
							real_matrix4x3 start_matrix;
							real_matrix4x3 inv_start_matrix;
							real_matrix4x3 end_matrix;
							real_matrix4x3 adjustment_matrix;

							animation_manager->animation_get_root_matrix(current_animation, 0.0f, render_model, &start_matrix);
							animation_manager->animation_get_root_matrix(current_animation, animation_time, render_model, &end_matrix);

							long origin_marker_node = animation_manager->find_node(_string_id_origin_marker);
							if (origin_marker_node != NONE)
							{
								real_matrix4x3 *marker_node = object_get_node_matrix(device_index, (short)origin_marker_node);

								csmemcpy(&desired_object_matrix, marker_node, sizeof(real_matrix4x3));
							}
							else
							{
								matrix4x3_inverse(&start_matrix, &inv_start_matrix);
								matrix4x3_multiply(&end_matrix, &inv_start_matrix, &adjustment_matrix);
								matrix4x3_multiply(&desired_object_matrix, &adjustment_matrix, &desired_object_matrix);
							}
							reposition_device = true;

							real elapsed_time = game_tick_length();
							if (elapsed_time > 0.0f)
							{
								real previous_time = animation_time - elapsed_time;

								if (previous_time > 0.0f)
								{
									real_matrix4x3 previous_matrix;
									real_vector3d last_move;

									animation_manager->animation_get_root_matrix(current_animation, previous_time, render_model, &previous_matrix);
									vector_from_points3d(&previous_matrix.position, &end_matrix.position, &last_move);

									real squared_distance = magnitude_squared3d(&last_move);
									if (squared_distance > 0.0f)
									{
										world_units_per_sec = square_root(squared_distance);
										world_units_per_sec /= elapsed_time;
									}
								}
							}
						}

						clear_device_animation_control(&device->device.position_track);
						device->device.position = 0.0f;
						device->device.position_velocity = 0.0f;

						if (reposition_device && device->object.parent_object_index == NONE)
						{
							real_vector3d forward = desired_object_matrix.forward;
							real_vector3d up = desired_object_matrix.up;

							normalize3d(&forward);
							normalize3d(&up);

							if (!(realcmp(original_object_matrix.position.x, desired_object_matrix.position.x) &&
								realcmp(original_object_matrix.position.y, desired_object_matrix.position.y) &&
								realcmp(original_object_matrix.position.z, desired_object_matrix.position.z) &&
								realcmp(original_object_matrix.forward.i, forward.i) &&
								realcmp(original_object_matrix.forward.j, forward.j) &&
								realcmp(original_object_matrix.forward.k, forward.k) &&
								realcmp(original_object_matrix.up.i, up.i) &&
								realcmp(original_object_matrix.up.j, up.j) &&
								realcmp(original_object_matrix.up.k, up.k)))
							{
								object_set_position(device_index, &desired_object_matrix.position, &forward, &up, NULL);

								if (object_can_interpolate(device_index))
								{
#ifdef DEBUG
									long current_orientation_count;
									long original_orientation_count;
#endif
									object_datum *object = object_get(device_index);
#ifdef DEBUG
									long node_matrix_count;
									real_matrix4x3 *node_matrices = NULL;

									node_matrices = (real_matrix4x3 *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(device_index, object, &match_assert_return(THIS_FILE, 1573, object)->object.node_matrices, sizeof(real_matrix4x3), &node_matrix_count);

									real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(device_index, object, &match_assert_return(THIS_FILE, 1575, object)->object.node_orientations, sizeof(real_orientation), &current_orientation_count);
									real_orientation *original_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(device_index, object, &match_assert_return(THIS_FILE, 1576, object)->object.original_node_orientations, sizeof(real_orientation), &original_orientation_count);
#else
									real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET(device_index, object, &object->object.node_orientations);
									real_orientation *original_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET(device_index, object, &object->object.original_node_orientations);
#endif
									real_orientation original_position_orientation;
									real_matrix4x3 new_object_matrix;
									real_matrix4x3 inv_new_object_matrix;
									real_orientation inv_position_orientation;

									match_assert(THIS_FILE, 1577, node_orientations && current_orientation_count>0);
									match_assert(THIS_FILE, 1578, original_orientations && original_orientation_count>0);
									match_assert(THIS_FILE, 1579, node_matrices && node_matrix_count>0);

									matrix4x3_to_orientation(&original_object_matrix, &original_position_orientation);
									orientations_multiply(&original_position_orientation, node_orientations, node_orientations);
									orientations_multiply(&original_position_orientation, original_orientations, original_orientations);

									matrix4x3_from_point_and_vectors(&new_object_matrix, &device->object.relative_position, &device->object.forward, &device->object.up);
									matrix4x3_inverse(&new_object_matrix, &inv_new_object_matrix);
									matrix4x3_to_orientation(&inv_new_object_matrix, &inv_position_orientation);
									orientations_multiply(&inv_position_orientation, node_orientations, node_orientations);
									orientations_multiply(&inv_position_orientation, original_orientations, original_orientations);
								}
							}
						}

						if (interpolation_time > 0.0f && object_can_interpolate(device_index))
						{
							object_start_interpolation(device_index, interpolation_time);
						}

						result = device_setup_position_animation_channel(device_index, animation_name);
						if (!result)
						{
							device_setup_position_animation_channel(device_index, _string_id_position);
						}
						else if (world_units_per_sec > 0.0f)
						{
							c_animation_id current_animation = device->device.position_channel.get_animation_id();
							real animation_duration = device->device.position_channel.get_animation_duration();

							if (animation_duration > 0.0f)
							{
								real_matrix4x3 start_matrix;
								real_matrix4x3 end_matrix;
								real_vector3d total_movement;

								animation_manager->animation_get_root_matrix(current_animation, 0.0f, render_model, &start_matrix);
								animation_manager->animation_get_root_matrix(current_animation, animation_duration, render_model, &end_matrix);
								vector_from_points3d(&start_matrix.position, &end_matrix.position, &total_movement);

								real squared_distance = magnitude_squared3d(&total_movement);
								if (squared_distance > 0.0f)
								{
									real world_units = square_root(squared_distance);

									device->device.position_track.current_velocity = world_units * world_units_per_sec;
								}
							}
						}

						object_wake(device_index);
						object_compute_node_matrices(device_index);
						SET_BIT(device->device.flags, _device_animation_changed_bit, true);
						SET_BIT(device->device.flags, _device_animation_using_position_track, result);
					}
				}
			}
		}
	}

	return result;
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

static void setup_device_animation_control(s_device_animation_control *control, real target_pos, real total_time, real acceleration_time, real deceleration_time, real start_velocity, real end_velocity)
{
	match_assert(THIS_FILE, 1245, control);
	match_assert_valid_real(THIS_FILE, 1246, target_pos);
	match_assert_valid_real(THIS_FILE, 1247, total_time);
	match_assert_valid_real(THIS_FILE, 1248, acceleration_time);
	match_assert_valid_real(THIS_FILE, 1249, deceleration_time);
	match_assert_valid_real(THIS_FILE, 1250, start_velocity);
	match_assert_valid_real(THIS_FILE, 1251, end_velocity);

	total_time = MAX(total_time, 0.0f);
	acceleration_time = MAX(acceleration_time, 0.0f);
	deceleration_time = MAX(deceleration_time, 0.0f);
	acceleration_time = MIN(acceleration_time, total_time);
	deceleration_time = MIN(total_time - acceleration_time, deceleration_time);

	real start_pos = PIN(control->current_position, 0.0f, 1.0f);
	real end_pos = PIN(target_pos, 0.0f, 1.0f);
	real total_displacement = end_pos - start_pos;

	control->current_position = end_pos;
	control->start_position = end_pos;
	control->exit_position = end_pos;
	control->acceleration_distance = 0.0f;
	control->deceleration_distance = 0.0f;
	control->current_velocity = 0.0f;
	control->cruise_velocity = 0.0f;
	control->total_time = total_time;

	if (!realcmp(total_time, 0.0f) && !_realcmp(total_displacement, 0.0f, k_device_position_epsilon))
	{
		control->current_position = start_pos;
		control->start_position = start_pos;
		control->exit_position = end_pos;
		control->acceleration_distance = 0.0f;
		control->deceleration_distance = fabs(total_displacement);
		control->current_velocity = start_velocity;
		control->cruise_velocity = 0.0f;

		real cruising_time = total_time - acceleration_time - deceleration_time;
		real half_accel_time = acceleration_time * 0.5f;
		real half_decel_time = deceleration_time * 0.5f;
		real velocity_numerator = total_displacement - half_accel_time * start_velocity - half_decel_time * end_velocity;
		real velocity_denominator = half_accel_time + cruising_time + half_decel_time;

		if (velocity_denominator != 0.0f)
		{
			control->cruise_velocity = velocity_numerator / velocity_denominator;
		}
		else
		{
			control->cruise_velocity = total_displacement / total_time;
		}

		real acceleration_displacement = 0.0f;
		real deceleration_displacement = 0.0f;

		if (acceleration_time > 0.0f)
		{
			real acceleration = (control->cruise_velocity - start_velocity) / acceleration_time;

			if (acceleration != 0.0f)
			{
				real cruise_vel_squared = control->cruise_velocity * control->cruise_velocity;
				real start_vel_squared = start_velocity * start_velocity;

				acceleration_displacement = (cruise_vel_squared - start_vel_squared) / (2.0f * acceleration);
				control->acceleration_distance += acceleration_displacement;
			}
			else
			{
				acceleration_displacement = control->cruise_velocity * acceleration_time;
			}
		}

		if (deceleration_time > 0.0f)
		{
			real acceleration = (end_velocity - control->cruise_velocity) / deceleration_time;

			if (acceleration != 0.0f)
			{
				real cruise_vel_squared = control->cruise_velocity * control->cruise_velocity;
				real end_vel_squared = end_velocity * end_velocity;

				deceleration_displacement = (end_vel_squared - cruise_vel_squared) / (2.0f * acceleration);
				control->deceleration_distance -= deceleration_displacement;
			}
			else
			{
				deceleration_displacement = control->cruise_velocity * deceleration_time;
			}

			real cruising_displacement = control->cruise_velocity * cruising_time;
			real computed_displacement = acceleration_displacement + cruising_displacement + deceleration_displacement;
			match_assert(THIS_FILE, 1343, realcmp(computed_displacement, total_displacement));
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

static bool device_setup_position_animation_channel(long device_index, string_id animation_name)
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

static bool device_setup_power_and_overlay_track_animation_channel(long device_index, string_id animation_name)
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
