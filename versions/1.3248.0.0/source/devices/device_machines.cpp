#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\devices\\device_machines.cpp"

enum
{
	MAXIMUM_OBJECTS_OPENING_MACHINE = 16,
	MACHINE_DOOR_OPEN_TICKS_DELAY = -3
};

/* ---------- prototypes */

void machine_update_havok_rigid_bodies(long machine_index, bool teleport);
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

void machine_update_havok_rigid_bodies(long machine_index, bool teleport);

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
