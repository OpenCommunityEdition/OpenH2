/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

enum
{
	MAXIMUM_OBJECTS_OPENING_MACHINE = 16,
	MACHINE_DOOR_OPEN_TICKS_DELAY = -3
};

/* ---------- public code */

void machines_initialize(void)
{
}

void machines_dispose(void)
{
}

void machines_initialize_for_new_map(void)
{
}

void machines_dispose_from_old_map(void)
{
}

void machine_place(long machine_index, s_scenario_machine *scenario_machine)
{
	machine_datum *machine = machine_get(machine_index);

	device_add_scenario_information(machine_index, &scenario_machine->device);

	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_does_not_operate_automatically_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit, true);
	}

	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_one_sided_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_one_sided_bit, true);
	}

	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_never_appears_locked_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_never_appears_locked_bit, true);
	}

	if (TEST_FLAG(scenario_machine->machine.flags, _scenario_machine_opened_by_melee_attack_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_opened_by_melee_attack_bit, true);
	}
}

bool machine_new(long machine_index)
{
	machine_datum *machine = machine_get(machine_index);
	machine_definition const *machine_definition = machine_definition_get(machine->definition_index);

	SET_FLAG(machine->object.flags, _object_dynamic_lighting_recompute_bit, true);
	SET_FLAG(machine->object.flags, _object_static_lighting_recompute_bit, TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit));
	SET_FLAG(machine->object.flags, _object_static_lighting_raycast_sideways_bit, TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit));

	return true;
}

void machine_delete(long machine_index)
{
}

bool machine_update(long machine_index)
{
	machine_datum *machine = machine_get(machine_index);
	machine_definition const *machine_definition = machine_definition_get(machine->definition_index);

	if (machine_definition->machine.type == _machine_gear)
	{
		real velocity = machine->device.power * machine_definition->device.runtime_maximum_powered_position_velocity +
			(1.0f - machine->device.power) * machine_definition->device.runtime_maximum_depowered_position_velocity;

		machine->device.position += velocity;
		if (machine->device.position >= 1.0f)
		{
			machine->device.position -= 1.0f;
		}
		machine->device.position_velocity = 0.0f;
		SET_FLAG(machine->device.flags, _device_animation_changed_bit, true);

		if (machine->device.position_group_index != NONE)
		{
			device_group_datum *device_group = device_group_get(machine->device.position_group_index);

			device_group->desired_value = machine->device.position;
		}
	}

	if (!TEST_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit) &&
		machine_definition->machine.type == _machine_door &&
		!((game_time_get() + machine_index) & 3))
	{
		bool should_be_open = false;
		short object_index;
		real automatic_activation_radius = machine_definition->device.automatic_activation_radius < _real_epsilon ? machine->object.bounding_sphere_radius : machine_definition->device.automatic_activation_radius;
		long nearby_unit_indices[MAXIMUM_OBJECTS_OPENING_MACHINE];
		short nearby_unit_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_biped, &machine->object.location, &machine->object.bounding_sphere_center, automatic_activation_radius, nearby_unit_indices, NUMBEROF(nearby_unit_indices));

		for (object_index = 0; object_index < nearby_unit_count; object_index++)
		{
			unit_datum const *unit = unit_get(nearby_unit_indices[object_index]);
			unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
			bool open_for_this_unit = true;

			if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit) ||
				TEST_FLAG(unit_definition->unit.flags, _unit_cannot_open_doors_automatically_bit))
			{
				open_for_this_unit = false;
			}

			if (TEST_FLAG(machine->machine.flags, _machine_one_sided_bit) &&
				machine->device.position == 0.0f &&
				game_is_campaign() &&
				!game_team_is_enemy(_campaign_team_player, unit->object.owner_team_index))
			{
				real_vector3d door_to_unit;

				vector_from_points3d(&machine->object.bounding_sphere_center, &unit->object.bounding_sphere_center, &door_to_unit);
				if (dot_product3d(&machine->object.forward, &door_to_unit) > 0.0f)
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
				device_group_set_desired_value(machine->device.position_group_index, 1.0f);
			}
			machine->machine.door_open_ticks = MACHINE_DOOR_OPEN_TICKS_DELAY;
		}
	}

	if (machine_definition->machine.type == _machine_door)
	{
		if (machine->device.position == 1.0f)
		{
			if (++machine->machine.door_open_ticks > machine_definition->machine.runtime_door_open_ticks &&
				machine->device.position_group_index != NONE)
			{
				device_group_set_desired_value(machine->device.position_group_index, 0.0f);
			}
		}
		else
		{
			machine->machine.door_open_ticks = 0;
		}
	}

	if (TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit) &&
		machine_definition->machine.elevator_node_index != NONE)
	{
		real_matrix4x3 *node_matrix = object_get_node_matrix(machine_index, machine_definition->machine.elevator_node_index);
		real_vector3d velocity;

		vector_from_points3d(&machine->machine.elevator_position, &node_matrix->position, &velocity);
		if (velocity.i != 0.0f || velocity.j != 0.0f || velocity.k != 0.0f)
		{
			long biped_indices[k_maximum_objects_per_map];
			short object_index;
			short biped_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_biped, &machine->object.location, &machine->object.bounding_sphere_center, machine->object.bounding_sphere_radius, biped_indices, NUMBEROF(biped_indices));

			for (object_index = 0; object_index < biped_count; object_index++)
			{
				long biped_index = biped_indices[object_index];
				biped_datum const *biped = biped_get(biped_index);

				if (biped->biped.elevator_object_index == machine_index)
				{
					real_point3d position;

					add_vectors3d((real_vector3d *)&biped->object.position, &velocity, (real_vector3d *)&position);
					object_translate(biped_index, &position, NULL);
				}
			}
		}

		machine->machine.elevator_position = node_matrix->position;
	}

	if (TEST_FLAG(machine->device.flags, _device_animation_changed_bit))
	{
		object_translate(machine_index, &machine->object.position, NULL);
		SET_FLAG(machine->device.flags, _device_animation_changed_bit, false);
	}

	return true;
}

void machine_bumped(long machine_index, long unit_index)
{
}

void machine_try_to_open_with_damage(long machine_index)
{
	machine_datum const *machine = machine_get(machine_index);

	if (TEST_FLAG(machine->machine.flags, _machine_opened_by_melee_attack_bit))
	{
		device_set_actual_position(machine_index, 1.0f);
	}
}
