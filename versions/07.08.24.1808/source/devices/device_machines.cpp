/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/sector.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "game/game.h"
#include "game/game_portals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "visibility/visibility_portal_activation.h"

/* ---------- constants */

#define THIS_FILE "..\\devices\\device_machines.cpp"

enum
{
	MAXIMUM_OBJECTS_OPENING_MACHINE = 16,
	MACHINE_DOOR_OPEN_TICKS_DELAY = -3
};

/* ---------- prototypes */

static void machine_update_havok_rigid_bodies(long machine_index, bool teleport);
static void machine_stop_havok_rigid_bodies(long machine_index);
static bool machine_definition_is_elevator(machine_definition *machine_definition);

/* ---------- globals */

bool debug_objects_machines = false;

/* ---------- code */

void machine_place(long machine_index, s_scenario_machine *scenario_machine)
{
	machine_datum *machine = machine_get(machine_index);
	short pathfinding_policy;

	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_does_not_operate_automatically_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit, true);
	}
	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_does_not_close_automatically_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_does_not_close_automatically_bit, true);
	}
	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_one_sided_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_one_sided_bit, true);
	}
	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_one_sided_for_player_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_one_sided_for_player_bit, true);
	}
	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_never_appears_locked_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_never_appears_locked_bit, true);
	}
	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_opened_by_melee_attack_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_opened_by_melee_attack_bit, true);
	}

	machine->machine.pathfinding_object_index = NONE;
	machine->object.flags.set(_object_static_pathfinding_bit, false);
	machine->object.flags.set(_object_dynamic_pathfinding_disabled_bit, false);

	pathfinding_policy = machine_pathfinding_policy(machine->definition_index, scenario_machine);
	switch (pathfinding_policy)
	{
		break; // never reached, but the original has the jump

	case _pathfinding_policy_static:
		if (global_structure_bsp_index >= 0 && global_structure_bsp_index < scenario_machine->machine.pathfinding_object_indices.count)
		{
			pathfinding_object_index_list const *index_list = TAG_BLOCK_GET_ELEMENT(&scenario_machine->machine.pathfinding_object_indices, global_structure_bsp_index, pathfinding_object_index_list const);

			machine->machine.pathfinding_object_index = index_list->pathfinding_object_index;
			if (index_list->pathfinding_object_index != NONE)
			{
				pathfinding_data *pathfinding;

				machine->object.flags.set(_object_static_pathfinding_bit, true);
				pathfinding = global_pathfinding_data_get();
				if (pathfinding != NULL
					&& index_list->pathfinding_object_index >= 0
					&& index_list->pathfinding_object_index < pathfinding->object_refs.count)
				{
					environment_object_reference const *object = TAG_BLOCK_GET_ELEMENT(&pathfinding->object_refs, index_list->pathfinding_object_index, environment_object_reference const);

					if (TEST_FLAG(object->flags, _pathfinding_object_mobile_bit))
					{
						environment_object_refresh_reference_frame(pathfinding, machine_index);
					}
				}
			}
		}
		do {} while (0); // the original has an empty loop here, perhaps a macro that marks the fall through
	/* fall through */
	case _pathfinding_policy_cut_out:
	case _pathfinding_policy_none:
		machine->object.flags.set(_object_dynamic_pathfinding_disabled_bit, true);
		break;
	}

	object_update_collision_culling(machine_index);
}

bool machine_new(long machine_index, object_placement_data *data, bool *out_of_memory)
{
	machine_datum *machine = machine_get(machine_index);
	machine_definition const *machine_definition = machine_definition_get(machine->definition_index);

	match_assert(THIS_FILE, 140, machine_definition);

	machine->object.flags.set(_object_dynamic_lighting_recompute_bit, true);
	machine->object.flags.set(_object_static_lighting_recompute_bit, TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit));
	machine->object.flags.set(_object_static_lighting_raycast_sideways_bit, TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit));
	machine->machine.door_machine_first_portal_index = NONE;
	machine->machine.door_machine_portal_index_count = 0;

	return true;
}

void machine_delete(long machine_index)
{
	machine_datum const *machine = machine_get(machine_index);

	if (machine->machine.door_machine_portal_index_count > 0)
	{
		for (long portal_index_index = machine->machine.door_machine_first_portal_index; portal_index_index < machine->machine.door_machine_first_portal_index + machine->machine.door_machine_portal_index_count; portal_index_index++)
		{
			portal_activation_set_portal_active(game_get_machine_door_portal_index((word)portal_index_index), true);
			game_sound_set_door_occlusion(portal_index_index, 0.0f);
		}
	}
}

bool machine_update(long machine_index)
{
	machine_datum *machine = machine_get(machine_index);
	machine_definition const *machine_definition = machine_definition_get(machine->definition_index);

	match_assert(THIS_FILE, 178, machine_definition);

	c_animation_manager const *animation_manager = NULL;
	bool device_animation_active = false;
	bool awake = false;

	if (machine->object.physics_flags.test(_object_has_havok_shape_phantoms_bit)
		&& (!realcmp(machine->device.power, 0.0f) || machine->object.physics_flags.test(_object_physics_phantom_power_on_bit))
		&& machine->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, machine->object.havok_component_index, c_havok_component);
		real phantom_power = machine->object.physics_flags.test(_object_physics_phantom_power_on_bit) ? 1.0f : 0.0f;

		havok_component->update_phantoms(MAX(machine->device.power, phantom_power));
		awake = true;
	}

	if (object_has_animation_manager(machine_index) && machine->device.position_channel.valid())
	{
		animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(machine_index, machine, &match_assert_return(THIS_FILE, 199, machine)->object.animation_manager);
		device_animation_active = true;
	}

	if (machine_definition->machine.type == _machine_gear)
	{
		if (device_animation_active)
		{
			machine->device.position_channel.set_fractional_time(machine->device.position);
		}

		machine->device.position_velocity = 0.0f;
		{
			real depowered_velocity = machine_definition->device.depowered_position_transition_time;
			real powered_velocity = machine_definition->device.powered_position_transition_time;
			real velocity = machine->device.power * powered_velocity + (1.0f - machine->device.power) * depowered_velocity;

			if (fabs(velocity) > 0.0001f)
			{
				machine->device.position += game_tick_length() * velocity;
				if (machine->device.position >= 1.0f)
				{
					machine->device.position -= 1.0f;
					if (device_animation_active)
					{
						machine->device.position_channel.update_fractional_time(1.0f, animation_manager, object_animation_callback, machine_index);
						machine->device.position_channel.set_fractional_time(0.0f);
					}
				}

#ifndef TAG_BUILD
				simulation_action_object_update(machine_index, FLAG(_simulation_device_update_position_bit));
#endif
				device_set_animation_changed(machine_index);
				if (device_animation_active)
				{
					machine->device.position_channel.update_fractional_time(machine->device.position, animation_manager, object_animation_callback, machine_index);
				}

				if (machine->device.position_group_index != NONE)
				{
					device_group_datum *position_group = device_group_get(machine->device.position_group_index);

					position_group->desired_value = machine->device.position;
				}
				awake = true;
			}
		}
	}

	if (!TEST_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit) && machine_definition->machine.type == _machine_door)
	{
		awake = true;
		if (((machine_index + game_time_get()) & 3) == 0 && !game_is_predicted())
		{
			bool should_be_open = false;
			real automatic_activation_radius = machine_definition->device.automatic_activation_radius < 0.0001f ? machine->object.bounding_sphere_radius : machine_definition->device.automatic_activation_radius;
			long nearby_unit_indices[MAXIMUM_OBJECTS_OPENING_MACHINE];
			long object_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_unit, &machine->object.location, &machine->object.bounding_sphere_center, automatic_activation_radius, nearby_unit_indices, NUMBEROF(nearby_unit_indices));

			for (long index = 0; index < object_count; index++)
			{
				unit_datum const *unit = (unit_datum const *)object_get_and_verify_type(nearby_unit_indices[index], _object_mask_unit);
				unit_definition const *unit_definition = (struct unit_definition const *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);
				bool open_for_this_unit = true;

				if (TEST_FLAG(_object_mask_vehicle, object_get_type(nearby_unit_indices[index])))
				{
					vehicle_definition const *vehicle_definition = (struct vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, unit->definition_index);

					if (!vehicle_definition->vehicle.flags.test(_vehicle_can_trigger_automatic_opening_doors_bit))
					{
						open_for_this_unit = false;
					}
				}

				if ((open_for_this_unit && unit->object.damage_flags.test(_object_dead_bit))
					|| unit_definition->unit.flags.test(_unit_cannot_open_doors_automatically_bit))
				{
					open_for_this_unit = false;
				}

				if (open_for_this_unit
					&& (TEST_FLAG(machine->machine.flags, _machine_one_sided_bit)
						|| (TEST_FLAG(machine->machine.flags, _machine_one_sided_for_player_bit) && unit->unit.player_index != NONE))
					&& machine->device.position == 0.0f)
				{
					object_marker one_way_marker;
					real_vector3d door_to_unit;

					if (object_get_markers_by_string_id(machine_index, _string_id_one_way, &one_way_marker, 1) > 0)
					{
					}
					else
					{
						one_way_marker.matrix.position = machine->object.bounding_sphere_center;
						object_get_orientation(machine_index, &one_way_marker.matrix.forward, NULL);
					}

					vector_from_points3d(&one_way_marker.matrix.position, &unit->object.bounding_sphere_center, &door_to_unit);
					if (dot_product3d(&one_way_marker.matrix.forward, &door_to_unit) > 0.0f)
					{
						open_for_this_unit = false;
					}
				}

				if (open_for_this_unit)
				{
					should_be_open = true;
				}
			}

			if (should_be_open)
			{
				if (machine->device.position_group_index != NONE)
				{
					device_group_set_desired_value(machine_index, machine->device.position_group_index, 1.0f);
				}
				machine->machine.door_open_ticks = MACHINE_DOOR_OPEN_TICKS_DELAY;
			}
		}
	}

	if (machine_definition->machine.type == _machine_door)
	{
		bool device_is_active = false;

		if (machine->device.position_group_index != NONE)
		{
			device_group_datum const *position_group = device_group_get(machine->device.position_group_index);

			device_is_active = (TEST_FLAG(machine->device.flags, _device_can_move_bit) && position_group->desired_value != 0.0f) || machine->device.position != 0.0f;
		}

		for (long portal_index_index = machine->machine.door_machine_first_portal_index; portal_index_index < machine->machine.door_machine_first_portal_index + machine->machine.door_machine_portal_index_count; portal_index_index++)
		{
			real door_occlusion = interpolate_linear(machine_definition->machine.door_occlusion_lower_bound, machine_definition->machine.door_occlusion_upper_bound, machine->device.position);

			portal_activation_set_portal_active(game_get_machine_door_portal_index((word)portal_index_index), device_is_active);
			game_sound_set_door_occlusion(portal_index_index, PIN(door_occlusion, 0.0f, 1.0f));
		}

		if (machine->device.position == 1.0f
			&& !TEST_FLAG(machine->machine.flags, _machine_does_not_close_automatically_bit)
			&& !game_is_predicted())
		{
			if (game_ticks_to_seconds((real)++machine->machine.door_open_ticks) > machine_definition->machine.door_open_time
				&& machine->device.position_group_index != NONE)
			{
				device_group_set_desired_value(machine_index, machine->device.position_group_index, 0.0f);
			}
			awake = true;
		}
		else
		{
			machine->machine.door_open_ticks = 0;
		}
	}

	bool const device_animation_changed_bit = TEST_FLAG(machine->device.flags, _device_animation_changed_bit);
	if (device_animation_changed_bit)
	{
		awake = true;
		object_compute_node_matrices(machine_index);
		SET_FLAG(machine->device.flags, _device_animation_changed_bit, false);
	}

	{
		long parent_object_index = machine->object.parent_object_index;
		bool update_havok_rigid_bodides = device_animation_changed_bit;

		while (!update_havok_rigid_bodides && parent_object_index != NONE)
		{
			object_header_datum const *parent_object_header = DATUM_GET(object_header_data, parent_object_index, object_header_datum const);
			device_datum const *parent_object = (device_datum const *)parent_object_header->datum;

			if (TEST_FLAG(parent_object_header->flags, _object_header_requires_motion_bit))
			{
				update_havok_rigid_bodides = true;
			}
			parent_object_index = parent_object->object.parent_object_index;
		}

		if (update_havok_rigid_bodides)
		{
			machine_update_havok_rigid_bodies(machine_index, false);
			awake = true;
			object_set_requires_motion(machine_index);
		}
		else
		{
			machine_stop_havok_rigid_bodies(machine_index);
		}
	}

	return awake;
}

bool machine_compute_activation(long machine_index, unsigned long const *cluster_activation, bool *out_active)
{
	bool custom_activation = false;
	machine_datum const *machine = machine_get(machine_index);

	match_assert(THIS_FILE, 452, cluster_activation);
	match_assert(THIS_FILE, 453, out_active);

	if (machine->machine.door_machine_portal_index_count > 0)
	{
		structure_bsp const *structure = global_structure_bsp_get();

		for (long portal_index_index = machine->machine.door_machine_first_portal_index; portal_index_index < machine->machine.door_machine_first_portal_index + machine->machine.door_machine_portal_index_count; portal_index_index++)
		{
			long portal_index = game_get_machine_door_portal_index((word)portal_index_index);
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 469, structure)->cluster_portals, portal_index, cluster_portal const);

			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 471, cluster_activation), portal->cluster_indices[0])
				|| BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 472, cluster_activation), portal->cluster_indices[1]))
			{
				*out_active = true;
				break;
			}
		}
		custom_activation = true;
	}

	return custom_activation;
}

bool machine_compute_function_value(long machine_index, string_id function, real *value, bool *active)
{
	bool valid = false;
	machine_datum const *machine = machine_get(machine_index);

	if (machine->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, machine->object.havok_component_index, c_havok_component);

		match_assert(THIS_FILE, 498, active!=NULL);

		if (havok_component->compute_function_value(function, value, active))
		{
			valid = true;
		}
	}

	return valid;
}

void machine_render_debug(long machine_index)
{
	machine_datum const *machine = machine_get(machine_index);

	if (debug_objects_machines && machine->machine.door_machine_portal_index_count > 0)
	{
		structure_bsp *structure = global_structure_bsp_get();

		for (long portal_index_index = machine->machine.door_machine_first_portal_index; portal_index_index < machine->machine.door_machine_first_portal_index + machine->machine.door_machine_portal_index_count; portal_index_index++)
		{
			long portal_index = game_get_machine_door_portal_index((word)portal_index_index);
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 523, structure)->cluster_portals, portal_index, cluster_portal const);

			render_debug_line(true, &portal->centroid, &machine->object.bounding_sphere_center, global_real_argb_green);
			render_debug_point(true, &portal->centroid, 0.5f, global_real_argb_green);
		}
	}
}

void machine_align_rigid_bodies_to_node_positions(long machine_index)
{
	machine_update_havok_rigid_bodies(machine_index, true);
}

static void machine_update_havok_rigid_bodies(long machine_index, bool teleport)
{
	machine_datum *machine = machine_get(machine_index);
	s_physics_model_instance instance;

	if (machine->object.havok_component_index != NONE && physics_model_instance_new(&instance, machine_index))
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, machine->object.havok_component_index, c_havok_component);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			if (havok_component->get_rigid_body_is_keyframed(rigid_body_index)
				&& havok_component->get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
			{
				long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, 0);
				s_physics_model_rigid_body const *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body const);

				match_assert(THIS_FILE, 563, physics_model_rigid_body);

				if (teleport)
				{
					havok_component->set_rigid_body_linear_velocity(rigid_body_index, global_zero_vector3d);
					havok_component->set_rigid_body_angular_velocity(rigid_body_index, global_zero_vector3d);
					havok_component->set_rigid_body_transform(rigid_body_index, instance.get_node_matrix(physics_model_rigid_body->node_index));
				}
				else
				{
					havok_component->rigid_body_apply_hard_keyframe(rigid_body_index, instance.get_node_matrix(physics_model_rigid_body->node_index));
				}
			}
		}

		SET_FLAG(machine->machine.flags, _machine_in_motion_bit, !teleport);
	}
}

static void machine_stop_havok_rigid_bodies(long machine_index)
{
	machine_datum *machine = machine_get(machine_index);

	if (TEST_FLAG(machine->machine.flags, _machine_in_motion_bit) && machine->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, machine->object.havok_component_index, c_havok_component);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			if (havok_component->get_rigid_body_is_keyframed(rigid_body_index))
			{
				havok_component->set_rigid_body_linear_velocity(rigid_body_index, global_zero_vector3d);
				havok_component->set_rigid_body_angular_velocity(rigid_body_index, global_zero_vector3d);
			}
		}

		SET_FLAG(machine->machine.flags, _machine_in_motion_bit, false);
	}
}

void machine_try_to_open_with_damage(long machine_index)
{
	machine_datum const *machine = machine_get(machine_index);

	if (TEST_FLAG(machine->machine.flags, _machine_opened_by_melee_attack_bit))
	{
		device_set_actual_position(machine_index, 1.0f);
	}
}

bool object_is_elevator(long object_index)
{
	bool is_elevator = false;

	if (object_index != NONE)
	{
		machine_datum const *machine = machine_try_and_get(object_index);

		if (machine != NULL)
		{
			machine_definition *machine_definition = machine_definition_get(machine->definition_index);

			is_elevator = machine_definition_is_elevator(machine_definition);
		}
	}

	return is_elevator;
}

static bool machine_definition_is_elevator(struct machine_definition *machine_definition)
{
	bool is_elevator = false;

	match_assert(THIS_FILE, 626, machine_definition);

	if (TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit) && machine_definition->machine.elevator_node_index != NONE)
	{
		is_elevator = true;
	}

	return is_elevator;
}

short machine_pathfinding_policy(long machine_definition_index, s_scenario_machine *machine_placement)
{
	short result = _pathfinding_policy_none;

	if (machine_definition_index != NONE)
	{
		machine_definition const *machine_definition = machine_definition_get(machine_definition_index);

		match_assert(THIS_FILE, 669, machine_definition);

		switch (machine_definition->machine.pathfinding_policy)
		{
		case _machine_pathfinding_policy_discs:
			result = _pathfinding_policy_dynamic;
			break;
		case _machine_pathfinding_policy_sectors:
			result = _pathfinding_policy_static;
			break;
		case _machine_pathfinding_policy_cut_out:
			result = _pathfinding_policy_cut_out;
			break;
		default:
			result = _pathfinding_policy_none;
			break;
		}
	}

	return result;
}
