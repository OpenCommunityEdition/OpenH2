/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "devices/device_machines.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_model_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\sector_environment_objects.cpp"

/* ---------- prototypes */

short environment_object_get_node_count(long runtime_object_index);

/* ---------- public code */

void environment_objects_fix_runtime_references(scenario *scenario, short bsp_index)
{
	{
		c_object_iterator<scenery_datum> scenery_iterator;
		scenery_iterator.begin(_object_mask_scenery, 0);
		while (scenery_iterator.next())
		{
			scenery_datum *scenery = scenery_iterator.get_datum();
			s_scenario_scenery *scenario_scenery = (s_scenario_scenery *)scenery->object.object_identifier.find_scenario_object(NULL);
			scenery->object.flags.set(_object_static_pathfinding_bit, false);
			scenery->scenery.pathfinding_object_index = NONE;

			if (scenario_scenery != NULL)
			{
				short policy = scenery_pathfinding_policy(scenery->definition_index, scenario_scenery);
				switch (policy)
				{
				case _pathfinding_policy_static:
					if (bsp_index < scenario_scenery->scenery.pathfinding_object_indices.count)
					{
						pathfinding_object_index_list *ref = TAG_BLOCK_GET_ELEMENT(&scenario_scenery->scenery.pathfinding_object_indices, bsp_index, pathfinding_object_index_list);
						scenery->scenery.pathfinding_object_index = ref->pathfinding_object_index;
						if (ref->pathfinding_object_index != NONE)
						{
							scenery->object.flags.set(_object_static_pathfinding_bit, true);
						}
						if (ref->pathfinding_object_index != NONE)
						{
							pathfinding_data *pf_data = global_pathfinding_data_get();
							if (pf_data != NULL && scenery->scenery.pathfinding_object_index >= 0 && scenery->scenery.pathfinding_object_index < pf_data->object_refs.count)
							{
								pathfinding_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, scenery->scenery.pathfinding_object_index, pathfinding_object_reference);
								if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
								{
									if (object_ref->nodes.count != environment_object_get_node_count(scenery_iterator.get_index()))
									{
										scenery_datum *datum = scenery_iterator.get_datum();
										error(_error_silent, "AI WARNING: Node counts don't match in environment_object_fix_runtime_references: %s", tag_get_name(datum->definition_index));
									}
								}
							}
						}
					}
				case _pathfinding_policy_cut_out:
				case _pathfinding_policy_none:
					scenery->object.flags.set(_object_dynamic_pathfinding_disabled_bit, true);
					break;
				}
			}

			object_update_collision_culling(scenery_iterator.get_index());
		}
	}

	{
		c_object_iterator<machine_datum> machine_iterator;
		machine_iterator.begin(_object_mask_machine, 0);
		while (machine_iterator.next())
		{
			machine_datum *machine = machine_iterator.get_datum();
			s_scenario_machine *scenario_machine = (s_scenario_machine *)machine->object.object_identifier.find_scenario_object(NULL);
			machine->object.flags.set(_object_static_pathfinding_bit, false);
			machine->machine.pathfinding_object_index = NONE;

			if (scenario_machine != NULL)
			{
				short policy = machine_pathfinding_policy(machine->definition_index, scenario_machine);
				switch (policy)
				{
				case _pathfinding_policy_static:
					if (bsp_index < scenario_machine->machine.pathfinding_object_indices.count)
					{
						pathfinding_object_index_list *ref = TAG_BLOCK_GET_ELEMENT(&scenario_machine->machine.pathfinding_object_indices, bsp_index, pathfinding_object_index_list);
						machine->machine.pathfinding_object_index = ref->pathfinding_object_index;
						if (ref->pathfinding_object_index != NONE)
						{
							machine->object.flags.set(_object_static_pathfinding_bit, true);
						}
						if (ref->pathfinding_object_index != NONE)
						{
							pathfinding_data *pf_data = global_pathfinding_data_get();
							if (pf_data != NULL && machine->machine.pathfinding_object_index >= 0 && machine->machine.pathfinding_object_index < pf_data->object_refs.count)
							{
								pathfinding_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, machine->machine.pathfinding_object_index, pathfinding_object_reference);
								if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
								{
									if (object_ref->nodes.count != environment_object_get_node_count(machine_iterator.get_index()))
									{
										machine_datum *datum = machine_iterator.get_datum();
										error(_error_silent, "AI WARNING: Node counts don't match in environment_object_fix_runtime_references: %s", tag_get_name(datum->definition_index));
									}
								}
							}
						}
					}
				case _pathfinding_policy_cut_out:
				case _pathfinding_policy_none:
					machine->object.flags.set(_object_dynamic_pathfinding_disabled_bit, true);
					break;
				}
			}

			object_update_collision_culling(machine_iterator.get_index());
		}
	}
}

long find_runtime_environment_objects(scenario *scenario, long *out_runtime_object_indices, long maximum_object_count)
{
	short instanced_geometry_count = 0;

	match_assert(THIS_FILE, 1905, out_runtime_object_indices);
	match_assert(THIS_FILE, 1906, scenario->scenery.count<=maximum_object_count);

	csmemset(out_runtime_object_indices, NONE, maximum_object_count * sizeof(long));

	{
		c_object_iterator<scenery_datum> scenery_iterator;
		scenery_iterator.begin(_object_mask_scenery, 0);
		while (scenery_iterator.next())
		{
			long placement_index;
			long scenery_index = scenery_iterator.get_index();
			scenery_datum *scenery = scenery_iterator.get_datum();
			placement_index = NONE;

			if (scenery->object.object_identifier.find_scenario_object(&placement_index) != NULL)
			{
				match_assert(THIS_FILE, 1923, placement_index!=NONE);
				match_assert(THIS_FILE, 1924, IN_RANGE(placement_index, 0, scenario->scenery.count-1));

				short eo_index = (short)placement_index;
				if (eo_index < maximum_object_count)
				{
					match_assert(THIS_FILE, 1929, out_runtime_object_indices[eo_index]==NONE);
					out_runtime_object_indices[eo_index] = scenery_index;
				}
				else
				{
					break;
				}
			}
		}
	}

	{
		c_object_iterator<machine_datum> machine_iterator;
		machine_iterator.begin(_object_mask_machine, 0);
		while (machine_iterator.next())
		{
			long machine_index = machine_iterator.get_index();
			machine_datum *machine = machine_iterator.get_datum();
			long placement_index = NONE;

			if (machine->object.object_identifier.find_scenario_object(&placement_index) != NULL)
			{
				match_assert(THIS_FILE, 1954, placement_index!=NONE);
				match_assert(THIS_FILE, 1955, IN_RANGE(placement_index, 0, scenario->machines.count-1));

				short eo_index = (short)(placement_index + scenario->scenery.count);
				if (eo_index < maximum_object_count)
				{
					match_assert(THIS_FILE, 1960, out_runtime_object_indices[eo_index]==NONE);
					out_runtime_object_indices[eo_index] = machine_index;
				}
				else
				{
					break;
				}
			}
		}
	}

	{
		structure_bsp *bsp = global_structure_bsp_get();
		instanced_geometry_count = (short)bsp->instanced_geometry_instances.count;

		for (short index = 0; index < instanced_geometry_count; index++)
		{
			short eo_index = (short)(index + scenario->scenery.count + scenario->machines.count);
			if (eo_index < maximum_object_count)
			{
				out_runtime_object_indices[eo_index] = NONE;
			}
			else
			{
				break;
			}
		}
	}

	return scenario->scenery.count + scenario->machines.count + instanced_geometry_count;
}

short environment_object_get_node_count(long runtime_object_index)
{
	short result = 0;
	object_datum *object = (object_datum *)object_get_and_verify_type(runtime_object_index, _object_mask_all);
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		if (model->collision_model.index != NONE)
		{
			collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.index);
			result = (short)collision_model->nodes.count;
		}
	}

	return result;
}

short environment_object_get_object_ref_index(long runtime_object_index)
{
	short result = NONE;
	object_datum *object = (object_datum *)object_get_and_verify_type(runtime_object_index, _object_mask_all);

	if (object->object.object_identifier.get_type() == _object_type_scenery)
	{
		scenery_datum *scenery = (scenery_datum *)object;
		result = scenery->scenery.pathfinding_object_index;
	}
	else if (object->object.object_identifier.get_type() == _object_type_machine)
	{
		machine_datum *machine = (machine_datum *)object;
		result = machine->machine.pathfinding_object_index;
	}

	return result;
}
