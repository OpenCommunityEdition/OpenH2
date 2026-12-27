/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "devices/device_machines.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_sector_environment_objects.cpp"

#define POINT_ON_PLANE_EPSILON 0.005
#define POINT_ON_LINK_EPSILON 0.001
#define VERTEX_WELD_DISTANCE 0.002f
#define MAXIMUM_INTERSECTION_ERROR 0.006f

/* ---------- macros */

/* The indices of environment objects count the scenery first, then the machines, then the instanced geometry. */
#define ENVIRONMENT_OBJECT_IS_OBJECT(scenario, index) (environment_object_get_type(scenario, index) != NONE)

/* ---------- prototypes */

short environment_object_get_node_count(long runtime_object_index);
#ifdef TAG_BUILD
void environment_object_set_pathfinding_ref_index(pathfinding_data *pf_data, scenario *scenario, long index, short object_ref_index);
bool environment_object_is_machine(scenario *scenario, long index);
s_scenario_object *environment_object_get_scenario_object(scenario *scenario, long index);
char const *environment_object_get_name(scenario *scenario, long index);
bool environment_object_bsp_iterator_new(long definition_index, collision_model_bsp_iterator *iterator);
bool environment_object_get_bounding_sphere(scenario *scenario, short eo_index, long const *object_indices, real_point3d *center, real *radius);
bool environment_object_placed_in_bsp(scenario *scenario, long index, short bsp_index);
bool test_environment_object(scenario *scenario, long index, long runtime_object_index, long bsp_index, short *policy_out, collision_model_bsp_iterator *iterator);
bool create_sectors_from_bsp(scenario *scenario, short environment_object_index, environment_object_reference *object_ref, unsigned long bsp_reference, collision_bsp const *bsp, short node_index, real_matrix4x3 const *matrix, bool cut_out_policy, environment_object_bounds *bounds);
bool quick_sphere_sector_intersection(real_point3d const *center, real radius, long sector_index);
real point_to_line_segment_distance_squared3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height);
bool mark_intersection_link(long link_index, long sector_index, long other_sector_index, short object_index, real dot, bool make_hint, bool crouchable);
bool break_intersection_links(long sector_index, short object_index, real dot, real_vector3d const *normal, long link_index, short link_count, real_point3d *intersection_point1, real_point3d *intersection_point2, bool point1_bounded, bool point2_bounded, long other_sector_index, bool other_sector_incident, bool make_hints, bool crouchable);
bool sectors_generate_intersection(long sector1_index, long sector2_index, short object_index, bool make_hints, bool crouchable);
bool test_collinearity(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2);
bool create_sector_cap(long sector_index, long link_index, real_point3d *point, long *new_vertex_index, long *new_link_index);
bool split_sector2(long sector_index, real_vector3d const *normal, real_plane3d const *cutting_plane, long *new_link_index, bool point1_bounded, bool point2_bounded, real_point3d *intersection_point1, real_point3d *intersection_point2);
void test_link(pathfinding_data *pf_data, long link_index);

/* ---------- globals */

bool g_ignore_two_sided_ceilings = true;

environment_object_bounds *g_environment_object_bounds;
short *g_environment_object_pathfinding_policy;
long *g_environment_object_last_sector_index;
long *g_environment_object_first_sector_index;
bool *g_environment_object_used;
bool stop_generating_intersections;

/* two sectors to stop at in the debugger */
long g_debug_intersection_sector1_index = NONE;
long g_debug_intersection_sector2_index = NONE;
#endif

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
				case _pathfinding_policy_dynamic:
					break;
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
								environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, scenery->scenery.pathfinding_object_index, environment_object_reference);
								if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
								{
									if (object_ref->nodes.count != environment_object_get_node_count(scenery_iterator.get_index()))
									{
										scenery_datum *datum = scenery_iterator.get_datum();
										/* "AI WARNING: Node counts don't match in environment_object_fix_runtime_references: %s" in 2004 */
#ifdef TAG_BUILD
										error(_error_silent, c_string_resource(2237).c_str(), c_string_converter(tag_get_name(datum->definition_index)).get_wide());
#else
										error(_error_silent, "AI WARNING: Node counts don't match in environment_object_fix_runtime_references: %s", tag_get_name(datum->definition_index));
#endif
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
				case _pathfinding_policy_dynamic:
					break;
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
								environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, machine->machine.pathfinding_object_index, environment_object_reference);
								if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
								{
									if (object_ref->nodes.count != environment_object_get_node_count(machine_iterator.get_index()))
									{
										machine_datum *datum = machine_iterator.get_datum();
										/* "AI WARNING: Node counts don't match in environment_object_fix_runtime_references: %s" in 2004 */
#ifdef TAG_BUILD
										error(_error_silent, c_string_resource(2237).c_str(), c_string_converter(tag_get_name(datum->definition_index)).get_wide());
#else
										error(_error_silent, "AI WARNING: Node counts don't match in environment_object_fix_runtime_references: %s", tag_get_name(datum->definition_index));
#endif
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

	match_assert(THIS_FILE, 1918, out_runtime_object_indices);
	match_assert(THIS_FILE, 1919, scenario->scenery.count<=maximum_object_count);

	csmemset(out_runtime_object_indices, NONE, maximum_object_count * sizeof(long));

	{
		c_object_iterator<scenery_datum> scenery_iterator;
		scenery_iterator.begin(_object_mask_scenery, 0);
		while (scenery_iterator.next())
		{
			long scenery_index = scenery_iterator.get_index();
			scenery_datum *scenery = scenery_iterator.get_datum();
			long placement_index = NONE;

			if (scenery->object.object_identifier.find_scenario_object(&placement_index) != NULL)
			{
				match_assert(THIS_FILE, 1936, placement_index!=NONE);
				match_assert(THIS_FILE, 1937, IN_RANGE(placement_index, 0, scenario->scenery.count-1));

				short eo_index = (short)placement_index;
				if (eo_index < maximum_object_count)
				{
					match_assert(THIS_FILE, 1942, out_runtime_object_indices[eo_index]==NONE);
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
				match_assert(THIS_FILE, 1967, placement_index!=NONE);
				match_assert(THIS_FILE, 1968, IN_RANGE(placement_index, 0, scenario->machines.count-1));

				short eo_index = (short)(placement_index + scenario->scenery.count);
				if (eo_index < maximum_object_count)
				{
					match_assert(THIS_FILE, 1973, out_runtime_object_indices[eo_index]==NONE);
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

#ifdef TAG_BUILD
e_object_type environment_object_get_type(scenario *scenario, short index)
{
	e_object_type type;

	if (index < scenario->scenery.count)
	{
		type = _object_type_scenery;
	}
	else if (index < scenario->scenery.count + scenario->machines.count)
	{
		type = _object_type_machine;
	}
	else
	{
		type = (e_object_type)NONE;
	}

	return type;
}

bool environment_object_is_machine(scenario *scenario, long index)
{
	bool result = false;

	if (environment_object_get_type(scenario, (short)index) == _object_type_machine)
	{
		result = true;
	}

	return result;
}

short environment_object_get_placement_index(scenario *scenario, short index)
{
	short result;

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, index))
	{
		result = index - (scenario->scenery.count + scenario->machines.count);
		match_assert(THIS_FILE, 154, result >= 0);
	}
	else
	{
		match_assert(THIS_FILE, 158, ENVIRONMENT_OBJECT_IS_OBJECT(scenario, index));

		if (index < scenario->scenery.count)
		{
			result = index;
		}
		else
		{
			result = index - scenario->scenery.count;
		}
	}

	return result;
}

/* Makes sectors, links and vertices from the collision models of the objects that actors can walk on. */
bool generate_sectors_from_environment_objects(scenario *scenario, short structure_index, long const *object_indices, long object_count)
{
	short object_ref_count = 0;
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 444, scenario)->ai_pathfinding_data, structure_index, pathfinding_data);

	match_assert(THIS_FILE, 447, structure_index == global_structure_bsp_index);

	structure_bsp *structure_bsp = global_structure_bsp_get();

	tag_block_resize(&pf_data->object_refs, object_count);
	tag_block_resize(&pf_data->instanced_geometry_refs, structure_bsp->instanced_geometry_instances.count);

	for (short environment_object_index = 0; environment_object_index < object_count; environment_object_index++)
	{
		collision_model_bsp_iterator iterator;
		collision_model_instance instance;
		long runtime_object_index = object_indices[environment_object_index];
		short policy;
		bool cut_out_policy = false;

		g_environment_object_first_sector_index[environment_object_index] = NONE;
		g_environment_object_last_sector_index[environment_object_index] = NONE;
		g_environment_object_used[environment_object_index] = false;
		g_environment_object_pathfinding_policy[environment_object_index] = _pathfinding_policy_none;

		environment_object_bounds *bounds = &g_environment_object_bounds[environment_object_index];

		object_datum *runtime_object;

		bounds->valid = false;
		bounds->bounds.x0 = REAL_MAX;
		bounds->bounds.x1 = REAL_MIN;
		bounds->bounds.y0 = REAL_MAX;
		bounds->bounds.y1 = REAL_MIN;
		bounds->bounds.z0 = REAL_MAX;
		bounds->bounds.z1 = REAL_MIN;

		if (ENVIRONMENT_OBJECT_IS_OBJECT(scenario, environment_object_index))
		{
			bool valid = true;

			if (runtime_object_index == NONE)
			{
				valid = false;
			}
			else
			{
				runtime_object = (object_datum *)object_get_and_verify_type(runtime_object_index, _object_mask_all);
				if (runtime_object->object.location.cluster_index == NONE)
				{
					valid = false;
				}
			}

			if (!valid)
			{
				if (environment_object_placed_in_bsp(scenario, environment_object_index, structure_index))
				{
					if (runtime_object_index != NONE)
					{
						/* "AI ERROR: object %s on bsp %i has INVALID LOCATION (%f, %f, %f)" in 2004 */
						error(
							_error_category_design,
							_error_silent,
							c_string_resource(2235).c_str(),
							c_string_converter(environment_object_get_name(scenario, environment_object_index)).get_wide(),
							global_structure_bsp_index,
							runtime_object->object.bounding_sphere_center.x,
							runtime_object->object.bounding_sphere_center.y,
							runtime_object->object.bounding_sphere_center.z);
					}
					else
					{
						/* "AI ERROR: object %s on bsp %i not placed when it SHOULD be" in 2004 */
						error(
							_error_silent,
							c_string_resource(2236).c_str(),
							c_string_converter(environment_object_get_name(scenario, environment_object_index)).get_wide(),
							global_structure_bsp_index);
						match_vassert(THIS_FILE, 517, false, "Pathfinding error: object should exist in current bsp, but it doesn't");
					}
				}

				((long *)object_indices)[environment_object_index] = NONE;
				environment_object_set_pathfinding_ref_index(pf_data, scenario, environment_object_index, NONE);
				continue;
			}
		}
		else
		{
			match_assert(THIS_FILE, 529, ENVIRONMENT_OBJECT_IS_POOP(scenario, environment_object_index));
			match_assert(THIS_FILE, 530, runtime_object_index == NONE);
		}

		if (test_environment_object(scenario, environment_object_index, runtime_object_index, structure_index, &policy, &iterator) &&
			(ENVIRONMENT_OBJECT_IS_POOP(scenario, environment_object_index) || collision_model_instance_new(&instance, runtime_object_index)))
		{
			environment_object_reference *object_ref = NULL;
			bool is_machine = environment_object_is_machine(scenario, environment_object_index);

			match_vassert(THIS_FILE, 540, object_ref_count < k_maximum_runtime_environment_objects, "###AI ERROR: Too many pathfindable environment objects on bsp. Tell damian to increase the max allowable!");

			cut_out_policy = policy == _pathfinding_policy_cut_out;

			if (!cut_out_policy)
			{
				object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_count, environment_object_reference);
				object_ref->first_sector_index = NONE;
				object_ref->last_sector_index = NONE;
				object_ref->flags = 0;
				environment_object_set_pathfinding_ref_index(pf_data, scenario, environment_object_index, object_ref_count);
				object_ref_count++;
				tag_block_resize(&object_ref->bsps, 0);
				tag_block_resize(&object_ref->nodes, 0);

				if (is_machine)
				{
					match_assert(THIS_FILE, 559, ENVIRONMENT_OBJECT_IS_OBJECT(scenario, environment_object_index));
					match_assert(THIS_FILE, 560, runtime_object_index != NONE);

					short node_count = environment_object_get_node_count(runtime_object_index);

					tag_block_resize(&object_ref->nodes, node_count);
					for (short node_index = 0; node_index < node_count; node_index++)
					{
						environment_object_node_reference *node = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);

						node->reference_frame_index = NONE;
					}
					SET_FLAG(object_ref->flags, _pathfinding_object_mobile_bit, true);
				}
			}
			else
			{
				environment_object_set_pathfinding_ref_index(pf_data, scenario, environment_object_index, NONE);
			}

			g_environment_object_used[environment_object_index] = true;
			g_environment_object_pathfinding_policy[environment_object_index] = policy;

			if (ENVIRONMENT_OBJECT_IS_OBJECT(scenario, environment_object_index))
			{
				while (collision_model_bsp_iterator_next(&iterator))
				{
					collision_bsp const *bsp = iterator.bsp;
					long node_index = collision_model_get_bsp_node_index(&instance, iterator.bsp_reference);
					real_matrix4x3 const *matrix = &instance.matrices[node_index];

					match_assert(THIS_FILE, 589, node_index>=0 && node_index<instance.collision_model->nodes.count);

					create_sectors_from_bsp(scenario, environment_object_index, object_ref, iterator.bsp_reference, bsp, (short)node_index, matrix, cut_out_policy, bounds);
				}
			}
			else
			{
				real_matrix4x3 const *matrix;
				collision_bsp const *bsp;
				struct structure_bsp *structure_bsp = global_structure_bsp_get();
				structure_instanced_geometry_instance *poop;
				structure_instanced_geometry_definition *poop_definition;
				short poop_index;

				match_assert(THIS_FILE, 613, global_structure_bsp_index == structure_index);
				match_assert(THIS_FILE, 614, ENVIRONMENT_OBJECT_IS_POOP(scenario, environment_object_index));

				poop_index = environment_object_get_placement_index(scenario, environment_object_index);
				match_assert(THIS_FILE, 617, (poop_index >= 0) && (poop_index < structure_bsp->instanced_geometry_instances.count));

				poop = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, poop_index, structure_instanced_geometry_instance);
				match_assert(THIS_FILE, 620, (poop->definition_block_index >= 0) && (poop->definition_block_index < structure_bsp->instanced_geometry_definitions.count));

				poop_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, poop->definition_block_index, structure_instanced_geometry_definition);
				matrix = &poop->world_transform;
				bsp = &poop_definition->bsp;

				create_sectors_from_bsp(scenario, environment_object_index, object_ref, 0, bsp, 0, matrix, cut_out_policy, bounds);
			}

			if (object_ref)
			{
				object_ref->first_sector_index = g_environment_object_first_sector_index[environment_object_index];
				object_ref->last_sector_index = g_environment_object_last_sector_index[environment_object_index];
			}
		}
		else
		{
			environment_object_set_pathfinding_ref_index(pf_data, scenario, environment_object_index, NONE);
		}
	}

	tag_block_resize(&pf_data->object_refs, object_ref_count);
	environment_objects_fix_runtime_references(scenario, structure_index);

	return true;
}

/* Turns a collision bsp into sectors. The sectors of an object that is only cut out are not kept. */

bool create_sectors_from_bsp(scenario *scenario, short environment_object_index, environment_object_reference *object_ref, unsigned long bsp_reference, collision_bsp const *bsp, short node_index, real_matrix4x3 const *matrix, bool cut_out_policy, environment_object_bounds *bounds)
{
	bool result = true;
	long bsp_index = NONE;
	long first_sector_index = global_num_sectors;
	long first_link_index = global_num_links;
	long first_vertex_index = global_num_vertices;
	bool use_machine_projection = environment_object_is_machine(scenario, environment_object_index);
	char projection_axis;
	bool projection_sign;

	match_assert(THIS_FILE, 274, cut_out_policy || (object_ref != NULL));

	if (cut_out_policy)
	{
		use_machine_projection = false;
	}

	if (use_machine_projection)
	{
		environment_object_node_reference *node_ref;
		real_vector3d transformed_up;

		matrix4x3_inverse_transform_normal(matrix, global_up3d, &transformed_up);
		projection_axis = projection_from_vector3d(&transformed_up);
		projection_sign = projection_sign_from_vector3d(&transformed_up, projection_axis);

		match_assert(THIS_FILE, 294, (node_index >= 0) && (node_index < object_ref->nodes.count));

		node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);
		node_ref->projection_axis = projection_axis;
		node_ref->projection_sign = projection_sign;
	}

	if (cut_out_policy || (bsp_index = tag_block_add_element(&object_ref->bsps)) != NONE)
	{
		environment_object_bsp_reference *bsp_ref = NULL;

		if (!cut_out_policy)
		{
			bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);
			bsp_ref->bsp_reference = bsp_reference;
			bsp_ref->first_sector_index = NONE;
			bsp_ref->last_sector_index = NONE;
			bsp_ref->node_index = node_index;
		}

		if (cut_out_policy || bsp_ref != NULL)
		{
			bounds->valid = true;

			for (short vertex_index = 0; vertex_index < bsp->vertices.count; vertex_index++)
			{
				long new_vertex_index = create_vertex();
				sector_vertex *new_vertex = vertex_constructor_get(new_vertex_index);

				if (!use_machine_projection)
				{
					matrix4x3_transform_point(matrix, &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, collision_vertex)->point, &new_vertex->point);
				}
				else
				{
					project_point3d(&TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, collision_vertex)->point, projection_axis, projection_sign, &new_vertex->point);
				}

				if (new_vertex->point.x < bounds->bounds.x0)
				{
					bounds->bounds.x0 = new_vertex->point.x;
				}
				if (new_vertex->point.x > bounds->bounds.x1)
				{
					bounds->bounds.x1 = new_vertex->point.x;
				}
				if (new_vertex->point.y < bounds->bounds.y0)
				{
					bounds->bounds.y0 = new_vertex->point.y;
				}
				if (new_vertex->point.y > bounds->bounds.y1)
				{
					bounds->bounds.y1 = new_vertex->point.y;
				}
				if (new_vertex->point.z < bounds->bounds.z0)
				{
					bounds->bounds.z0 = new_vertex->point.z;
				}
				if (new_vertex->point.z > bounds->bounds.z1)
				{
					bounds->bounds.z1 = new_vertex->point.z;
				}
			}

			for (short edge_index = 0; edge_index < bsp->edges.count; edge_index++)
			{
				long new_link_index = create_link(edge_index);
				link_constructor *new_link = link_constructor_get(new_link_index);
				collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);

				new_link->index = edge->vertex_indices[0] + first_vertex_index;
				new_link->index2 = edge->vertex_indices[1] + first_vertex_index;
				new_link->sectors[0] = edge->surface_indices[0] + first_sector_index;
				new_link->sectors[1] = edge->surface_indices[1] + first_sector_index;
				new_link->links[0] = edge->edge_indices[0] + first_link_index;
				new_link->links[1] = edge->edge_indices[1] + first_link_index;
				new_link->hint_index = NONE;
				new_link->flags = 0;
				SET_FLAG(new_link->flags, _sector_link_environment_edge, false);
				if (cut_out_policy)
				{
					new_link->deleted = true;
				}
			}

			for (short surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
			{
				collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
				sector_constructor *new_sector;
				long sector_index;

				match_assert(THIS_FILE, 376, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));

				sector_index = create_sector(surface_index);
				if (sector_index != NONE)
				{
					real_plane3d collision_plane;

					new_sector = sector_constructor_get(sector_index);
					if (g_environment_object_first_sector_index[environment_object_index] == NONE)
					{
						g_environment_object_first_sector_index[environment_object_index] = sector_index;
					}
					g_environment_object_last_sector_index[environment_object_index] = sector_index;

					if (bsp_ref)
					{
						if (bsp_ref->first_sector_index == NONE)
						{
							bsp_ref->first_sector_index = sector_index;
						}
						bsp_ref->last_sector_index = sector_index;
					}

					new_sector->first_link_index = surface->first_edge_index + first_link_index;
					new_sector->source_object = environment_object_index;
					new_sector->flags = 0;
					SET_FLAG(new_sector->flags, _sector_source_environment, false);
					SET_FLAG(new_sector->flags, _sector_mobile, use_machine_projection);

					bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &collision_plane);
					matrix4x3_transform_normal(matrix, &collision_plane.n, &new_sector->normal);
					characterize_sector_constructor(new_sector, &new_sector->normal);
					new_sector->two_sided_ceiling = TEST_BIT(surface->flags, _collision_surface_two_sided_bit) && new_sector->normal.k <= 0.0f;

					if (cut_out_policy)
					{
						new_sector->deleted = true;
					}
				}
			}
		}
	}

	return result;
}

bool quick_sphere_sector_intersection(real_point3d const *center, real radius, long sector_index)
{
	bool result;
	sector_link_iterator iterator;
	real x0 = REAL_MAX;
	real x1 = REAL_MIN;
	real y0 = REAL_MAX;
	real y1 = REAL_MIN;
	real z0 = REAL_MAX;
	real z1 = REAL_MIN;
	real epsilon = 0.1f;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while (sector_link_iterator_next(&iterator))
	{
		long vertex_index = iterator.vertex_index;
		real_point3d *point = &vertex_constructor_get(vertex_index)->point;

		x0 = MIN(x0, point->x);
		x1 = MAX(x1, point->x);
		y0 = MIN(y0, point->y);
		y1 = MAX(y1, point->y);
		z0 = MIN(z0, point->z);
		z1 = MAX(z1, point->z);
	}

	if (center->x + radius + epsilon < x0 || center->x - radius - epsilon > x1 ||
		center->y + radius + epsilon < y0 || center->y - radius - epsilon > y1 ||
		center->z + radius + epsilon < z0 || center->z - radius - epsilon > z1)
	{
		result = false;
	}
	else
	{
		result = true;
	}

	return result;
}

bool generate_intersection_links(scenario *scenario, short structure_bsp_index, long const *object_indices, long object_count)
{
	long first_sector;
	long last_sector;
	long sector_count;
	wchar_t buffer[70];

	/* "PATHFINDING: Bsp %i: Stitching in pathfindable environment objects" in 2004 */
	progress_new(csnzprintf(buffer, NUMBEROF(buffer), c_string_resource(5022).c_str(), structure_bsp_index));

	for (short environment_object_index = 0; environment_object_index < object_count; environment_object_index++)
	{
		progress_update(environment_object_index, object_count);

		first_sector = g_environment_object_first_sector_index[environment_object_index];
		last_sector = g_environment_object_last_sector_index[environment_object_index];

		if (first_sector == NONE || last_sector == NONE || !g_environment_object_used[environment_object_index] ||
			environment_object_is_machine(scenario, environment_object_index))
		{
			continue;
		}

		sector_count = global_num_sectors;
		match_assert(THIS_FILE, 699, g_sector_array.count == global_num_sectors);

		for (long sector_index = 0; sector_index < sector_count; sector_index++)
		{
			long first_new_sector_index;
			sector_constructor *sector2 = sector_constructor_get(sector_index);
			real_point3d center;
			real radius;

			if (sector_index >= first_sector && !TEST_BIT(sector2->flags, _sector_source_environment))
			{
				continue;
			}

			if (environment_object_get_bounding_sphere(scenario, environment_object_index, object_indices, &center, &radius))
			{
				if (!quick_sphere_sector_intersection(&center, radius, sector_index))
				{
					continue;
				}
			}
			else
			{
				continue;
			}

			if (g_ignore_two_sided_ceilings && sector2->two_sided_ceiling)
			{
				continue;
			}

			first_new_sector_index = global_num_sectors;

			for (long object_sector_index = first_sector; object_sector_index <= last_sector; object_sector_index++)
			{
				sector_constructor *sector1 = sector_constructor_get(object_sector_index);

				sector2 = sector_constructor_get(sector_index);
				match_assert(THIS_FILE, 750, !TEST_BIT(sector1->flags, _sector_source_environment));

				if (TEST_BIT(sector1->flags, _sector_floor) || TEST_BIT(sector2->flags, _sector_floor))
				{
					long new_sector_count;
					bool make_hints;

					if (g_ignore_two_sided_ceilings && sector1->two_sided_ceiling)
					{
						continue;
					}

					/* hints lead only from and to what is walked on */
					make_hints = g_environment_object_pathfinding_policy[environment_object_index] == _pathfinding_policy_static;
					if (make_hints)
					{
						if (sector2->source_object != NONE)
						{
							make_hints &= g_environment_object_pathfinding_policy[sector2->source_object] == _pathfinding_policy_static;
						}
						else if (TEST_BIT(sector2->flags, _sector_source_environment) && !TEST_BIT(sector1->flags, _sector_walkable))
						{
							make_hints = false;
						}
					}

					new_sector_count = global_num_sectors;
					match_assert(THIS_FILE, 785, g_sector_array.count == global_num_sectors);

					/* the sector itself, then the sectors that were cut from it */
					for (long new_sector_index = sector_index; new_sector_index < new_sector_count; new_sector_index++)
					{
						sectors_generate_intersection(object_sector_index, new_sector_index, environment_object_index, make_hints, false);

						if (stop_generating_intersections)
						{
							goto done;
						}

						if (new_sector_index == sector_index)
						{
							new_sector_index = first_new_sector_index - 1;
						}
					}
				}
			}
		}
	}

done:
	progress_done();

	return true;
}

bool sectors_generate_intersection(long sector1_index, long sector2_index, short object_index, bool make_hints, bool crouchable)
{
	bool result = false;
	real_point3d intersection_point1;
	real_point3d intersection_point2;
	long incident_link_sector1_index;
	long incident_link_sector2_index;
	short incident_link_count_sector1;
	short incident_link_count_sector2;
	real_vector3d vector;
	long new_link_index2;
	real_plane3d cutting_plane;
	real_vector3d cutting_normal;
	real_vector3d normal_vector1;
	real_vector3d normal_vector2;
	real_vector3d const *normal1;
	real_vector3d const *normal2;
	bool sector1_edge1 = false;
	bool sector1_edge2 = false;
	bool sector2_edge1 = false;
	bool sector2_edge2 = false;
	sector_constructor *sector1;
	sector_constructor *sector2;

	if (g_debug_intersection_sector1_index != NONE && g_debug_intersection_sector2_index != NONE &&
		g_debug_intersection_sector1_index == sector1_index && g_debug_intersection_sector2_index == sector2_index)
	{
		debug_break();
	}

	sector1 = sector_constructor_get(sector1_index);
	sector2 = sector_constructor_get(sector2_index);
	normal_vector1 = sector1->normal;
	normal_vector2 = sector2->normal;
	normal1 = &normal_vector1;
	normal2 = &normal_vector2;
	result = intersect_sectors(
		sector1_index,
		sector2_index,
		normal1,
		normal2,
		&intersection_point1,
		&intersection_point2,
		&sector1_edge1,
		&sector1_edge2,
		&sector2_edge1,
		&sector2_edge2,
		&incident_link_sector1_index,
		&incident_link_count_sector1,
		&incident_link_sector2_index,
		&incident_link_count_sector2);

	if (!result)
	{
		return false;
	}

	if (incident_link_sector2_index == NONE)
	{
		sector_constructor *sector = sector_constructor_get(sector2_index);

		if (TEST_BIT(sector->flags, _sector_source_environment))
		{
			vector_from_points3d(&intersection_point1, &intersection_point2, &vector);
			cross_product3d(normal2, &vector, &cutting_normal);
			normalize3d(&cutting_normal);
			if (dot_product3d(&cutting_normal, normal1) < 0.0f)
			{
				scale_vector3d(&cutting_normal, -1.0f, &cutting_normal);
			}

			plane3d_from_point_and_normal(&cutting_plane, &intersection_point1, &cutting_normal);

			result = split_sector2(sector2_index, normal2, &cutting_plane, &new_link_index2, sector2_edge1, sector2_edge2, &intersection_point1, &intersection_point2);
			if (result)
			{
				result = mark_intersection_link(new_link_index2, sector2_index, sector1_index, object_index, 1.0f, make_hints, crouchable);
			}
		}
		else if (make_hints)
		{
			/* a link that hangs in the air: it belongs to both sectors, but no other link leads to it */
			long vertex1_index = create_vertex();
			long vertex2_index = create_vertex();
			bool reversed;
			real_vector3d link_direction;
			sector_vertex *vertex1 = vertex_constructor_get(vertex1_index);
			sector_vertex *vertex2 = vertex_constructor_get(vertex2_index);
			link_constructor *link;
			real_vector3d left_vector;
			real cross_size;
			real direction;

			vertex1->point = intersection_point1;
			vertex2->point = intersection_point2;

			new_link_index2 = create_link(vertex1_index);
			link = link_constructor_get(new_link_index2);
			link->index = vertex1_index;
			link->index2 = vertex2_index;
			link->links[0] = NONE;
			link->links[1] = NONE;
			SET_FLAG(link->flags, _sector_link_intersection_edge, true);
			SET_FLAG(link->flags, _sector_link_environment_edge, false);
			SET_FLAG(link->flags, _sector_link_both_sectors_walkable, true);
			SET_FLAG(link->flags, _sector_link_magic_hanging_link, true);

			reversed = false;
			vector_from_points3d(&intersection_point1, &intersection_point2, &link_direction);
			normalize3d(&link_direction);
			cross_product3d(normal1, &link_direction, &left_vector);
			cross_size = normalize3d(&left_vector);
			match_assert(THIS_FILE, 980, cross_size > 1.0e-4);

			direction = dot_product3d(&left_vector, normal2);
			if (fabs(direction) < 0.0001)
			{
				real_point3d centroid1;
				real_point3d centroid2;
				real dot1;
				real dot2;

				sector_centroid(sector1_index, &centroid1);
				sector_centroid(sector2_index, &centroid2);
				dot1 = dot_product3d(&left_vector, (real_vector3d *)&centroid1);
				dot2 = dot_product3d(&left_vector, (real_vector3d *)&centroid2);
				reversed = dot2 > dot1;
			}
			else
			{
				reversed = direction < 0.0f;
			}

			link_constructor *new_link = link_constructor_get(new_link_index2);
			if (!reversed)
			{
				new_link->sectors[0] = sector1_index;
				new_link->sectors[1] = sector2_index;
			}
			else
			{
				new_link->sectors[0] = sector2_index;
				new_link->sectors[1] = sector1_index;
			}

			long hint_index = create_hint();
			if (hint_index != NONE)
			{
				hint_constructor *hint = hint_constructor_get(hint_index);

				hint->type = _hint_type_intersection;
				hint->intersection.links.link_index = new_link->sectors[1];
				hint->intersection.link_vector = link_direction;
				hint->next_hint_index = NONE;
				new_link->hint_index = hint_index;
			}
		}
	}
	else
	{
		link_constructor *link;
		short link_count;
		long this_link_index;
		long next_link_index = incident_link_sector2_index;
		real best_dot = -1.0f;

		match_assert(THIS_FILE, 1045, incident_link_count_sector2 > 0);

		for (link_count = 0; link_count < incident_link_count_sector2; link_count++)
		{
			real_vector3d left_vector;
			bool reversed;
			bool link_reversed;
			real direction;

			this_link_index = next_link_index;
			link = link_constructor_get(this_link_index);
			link_reversed = link->sectors[1] == sector2_index;
			next_link_index = link->links[link_reversed];
			match_assert(THIS_FILE, 1058, (link_count==0) || (this_link_index != incident_link_sector2_index));

			vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &vector);
			cross_product3d(normal2, &vector, &left_vector);
			normalize3d(&left_vector);

			if (incident_link_sector1_index != NONE)
			{
				real_vector3d internal_vector1;
				real_vector3d internal_vector2;
				real_vector3d other_vector;
				link_constructor *incident_link;
				real dot;
				bool incident_reversed;

				if (link_reversed)
				{
					cross_product3d(&vector, normal2, &internal_vector2);
				}
				else
				{
					cross_product3d(normal2, &vector, &internal_vector2);
				}
				normalize3d(&internal_vector2);

				incident_link = link_constructor_get(incident_link_sector1_index);
				vector_from_points3d(&vertex_constructor_get(incident_link->index)->point, &vertex_constructor_get(incident_link->index2)->point, &other_vector);
				incident_reversed = incident_link->sectors[1] == sector1_index;
				if (incident_reversed)
				{
					cross_product3d(&other_vector, normal1, &internal_vector1);
				}
				else
				{
					cross_product3d(normal1, &other_vector, &internal_vector1);
				}
				normalize3d(&internal_vector1);

				dot = dot_product3d(&internal_vector1, &internal_vector2);
				if (dot > best_dot)
				{
					best_dot = dot;
				}
			}
			else
			{
				best_dot = 1.0f;
			}

			reversed = false;
			direction = dot_product3d(&left_vector, normal1);
			if (fabs(direction) < 0.0001 || incident_link_sector1_index != NONE)
			{
				reversed = link->sectors[1] == sector2_index;
				SET_FLAG(link->flags, _sector_link_both_sectors_walkable, true);
			}
			else
			{
				reversed = direction < 0.0f;
			}

			if (reversed && (!TEST_BIT(link->flags, _sector_link_intersection_edge) || link->intersection_dot < best_dot))
			{
				reverse_link(link);
			}
		}

		result = break_intersection_links(sector2_index, object_index, best_dot, normal2, incident_link_sector2_index, incident_link_count_sector2, &intersection_point1, &intersection_point2, sector2_edge1, sector2_edge2, sector1_index, incident_link_sector1_index != NONE, make_hints, crouchable);
	}

	return result;
}

bool mark_intersection_link(long link_index, long sector_index, long other_sector_index, short object_index, real dot, bool make_hint, bool crouchable)
{
	link_constructor *link = link_constructor_get(link_index);
	real_vector3d link_direction;

	if (link->sectors[1] != sector_index)
	{
		vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
	}
	else
	{
		vector_from_points3d(&vertex_constructor_get(link->index2)->point, &vertex_constructor_get(link->index)->point, &link_direction);
	}
	normalize3d(&link_direction);

	SET_FLAG(link->flags, _sector_link_intersection_edge, true);
	link->intersection_object_index = object_index;
	link->intersection_dot = dot;
	if (crouchable)
	{
		SET_FLAG(link->flags, _sector_link_crouchable, true);
	}
	else
	{
		SET_FLAG(link->flags, _sector_link_crouchable, false);
	}
	SET_FLAG(link->flags, _sector_link_both_sectors_walkable, false);

	if (make_hint)
	{
		long hint_index = create_hint();

		if (hint_index != NONE)
		{
			hint_constructor *hint = hint_constructor_get(hint_index);

			hint->type = _hint_type_intersection;
			hint->intersection.links.link_index = other_sector_index;
			hint->intersection.link_vector = link_direction;
			hint->next_hint_index = link->hint_index;
			link->hint_index = hint_index;
		}
	}

	link->intersection_sector_index = other_sector_index;

	return true;
}

/* Marks the links of a sector between two points as intersections with another sector, and breaks the first and the last where
   the points are inside of them. */
bool break_intersection_links(long sector_index, short object_index, real dot, real_vector3d const *normal, long link_index, short link_count, real_point3d *intersection_point1, real_point3d *intersection_point2, bool point1_bounded, bool point2_bounded, long other_sector_index, bool other_sector_incident, bool make_hints, bool crouchable)
{
	link_constructor *link = link_constructor_get(link_index);
	real_vector3d link_direction;
	real_vector3d intersection_direction;
	long first_broken_link_index = NONE;
	long last_broken_link_index = NONE;
	bool reversed;
	bool success = true;
	real dot1;
	real dot2;
	short link_number = 0;

	reversed = link->sectors[1] == sector_index;
	if (!reversed)
	{
		vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
	}
	else
	{
		vector_from_points3d(&vertex_constructor_get(link->index2)->point, &vertex_constructor_get(link->index)->point, &link_direction);
	}

	dot1 = dot_product3d(&link_direction, (real_vector3d *)intersection_point1);
	dot2 = dot_product3d(&link_direction, (real_vector3d *)intersection_point2);
	sector_link_iterator iterator;

	if (dot1 > dot2)
	{
		real_point3d *temp_point = intersection_point1;
		intersection_point1 = intersection_point2;
		intersection_point2 = temp_point;

		bool temp_bounded = point1_bounded;
		point1_bounded = point2_bounded;
		point2_bounded = temp_bounded;

		real temp_dot = dot1;
		dot1 = dot2;
		dot2 = temp_dot;
	}

	vector_from_points3d(intersection_point1, intersection_point2, &intersection_direction);
	link_number = 0;
	sector_link_iterator_new(&iterator, sector_index, link_index);
	for (link_number = 0; link_number < link_count; link_number++)
	{
		real_plane3d plane;
		real length;
		real t1;
		real t2;

		link = sector_link_iterator_next(&iterator);
		if (!link)
		{
			break;
		}

		link_index = iterator.link_index;
		reversed = link->sectors[1] == sector_index;

		if (!reversed)
		{
			vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
		}
		else
		{
			vector_from_points3d(&vertex_constructor_get(link->index2)->point, &vertex_constructor_get(link->index)->point, &link_direction);
		}

		length = normalize3d(&link_direction);
		if (!reversed)
		{
			plane3d_from_point_and_normal(&plane, &vertex_constructor_get(link->index)->point, &link_direction);
		}
		else
		{
			plane3d_from_point_and_normal(&plane, &vertex_constructor_get(link->index2)->point, &link_direction);
		}
		t1 = plane3d_distance_to_point(&plane, intersection_point1);
		t2 = plane3d_distance_to_point(&plane, intersection_point2);

		if (first_broken_link_index == NONE)
		{
			if (point1_bounded)
			{
				first_broken_link_index = link_index;
			}
			else if (fabs(t1) < VERTEX_WELD_DISTANCE)
			{
				first_broken_link_index = link_index;
			}
			else if (fabs(t1 - length) < VERTEX_WELD_DISTANCE)
			{
				continue;
			}
			else if (t1 < length && t1 > -VERTEX_WELD_DISTANCE)
			{
				if (!test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point1, &vertex_constructor_get(link->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point1, &vertex_constructor_get(link->index2)->point);
				}
				else
				{
					long new_new_link_index;

					break_link(link_index, intersection_point1, &new_new_link_index);
					if (!reversed)
					{
						link_index = new_new_link_index;
					}
					else
					{
						/* the hint stays with the part that lies on after the link was broken */
						link_constructor *old_link = link_constructor_get(link_index);

						if (old_link->hint_index != NONE)
						{
							link_constructor *new_link = link_constructor_get(new_new_link_index);

							new_link->hint_index = old_link->hint_index;
							old_link->hint_index = NONE;
						}
					}
					first_broken_link_index = link_index;
				}
			}
			else
			{
				continue;
			}
		}

		link = link_constructor_get(link_index);

		if (!point2_bounded)
		{
			if (fabs(length - t2) < VERTEX_WELD_DISTANCE)
			{
				last_broken_link_index = link_index;
			}
			else if (t2 < length && t2 > -VERTEX_WELD_DISTANCE)
			{
				if (!test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point2, &vertex_constructor_get(link->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point2, &vertex_constructor_get(link->index2)->point);
				}
				else
				{
					long new_new_link_index;

					break_link(link_index, intersection_point2, &new_new_link_index);
					if (reversed)
					{
						link_index = new_new_link_index;
					}
					else
					{
						/* the hint stays with the part that lies on after the link was broken */
						link_constructor *old_link = link_constructor_get(link_index);

						if (old_link->hint_index != NONE)
						{
							link_constructor *new_link = link_constructor_get(new_new_link_index);

							new_link->hint_index = old_link->hint_index;
							old_link->hint_index = NONE;
						}
					}
					last_broken_link_index = link_index;
				}
			}
		}
		else if (t2 + VERTEX_WELD_DISTANCE < length)
		{
			success = false;
			break;
		}

		link = link_constructor_get(link_index);

		real distance1 = point_to_line_segment_distance_squared3d(&vertex_constructor_get(link->index)->point, intersection_point1, &intersection_direction);
		real distance2 = point_to_line_segment_distance_squared3d(&vertex_constructor_get(link->index2)->point, intersection_point1, &intersection_direction);

		if (distance1 < 0.1f && distance2 < 0.1f)
		{
			mark_intersection_link(link_index, sector_index, other_sector_index, object_index, dot, make_hints, crouchable);
		}

		if (last_broken_link_index != NONE)
		{
			break;
		}
	}

	return success;
}

real point_to_line_segment_distance_squared3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height)
{
	real result;

	if (magnitude_squared3d(height) > k_real_epsilon)
	{
		real_vector3d v;
		real t;

		match_assert(THIS_FILE, 3608, magnitude_squared3d(height) > 0.f);

		vector_from_points3d(base, point, &v);
		t = dot_product3d(&v, height) / magnitude_squared3d(height);

		if (t < 0.0f)
		{
			result = distance_squared3d(point, base);
		}
		else if (t > 1.0f)
		{
			real_point3d end;

			point_from_line3d(base, height, 1.0f, &end);
			result = distance_squared3d(point, &end);
		}
		else
		{
			point_from_line3d((real_point3d *)&v, height, -PIN(t, 0.0f, 1.0f), (real_point3d *)&v);
			result = magnitude_squared3d(&v);
		}
	}
	else
	{
		result = distance_squared3d(point, base);
	}

	return result;
}

/* Whether all vertices of a sector lie in the bounds of an environment object. */
bool sector_inside_environment_object(short object_index, long sector_index)
{
	bool inside = true;
	environment_object_bounds *bounds = &g_environment_object_bounds[object_index];
	sector_link_iterator iterator;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while (sector_link_iterator_next(&iterator))
	{
		real_point3d *point = &vertex_constructor_get(iterator.vertex_index)->point;

		if (point->x > bounds->bounds.x1 + 0.1 || point->x < bounds->bounds.x0 - 0.1 ||
			point->y > bounds->bounds.y1 + 0.1 || point->y < bounds->bounds.y0 - 0.1 ||
			point->z > bounds->bounds.z1 + 0.1 || point->z < bounds->bounds.z0 - 0.1)
		{
			inside = false;
			break;
		}
	}

	return inside;
}

/* Sectors of the structure behind intersections with environment objects are inside of the objects. */
void mark_interior_sectors(void)
{
	long link_index;

	for (link_index = 0; link_index < global_num_links; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);

		if (TEST_FLAG(link->flags, _sector_link_intersection_edge) && !TEST_FLAG(link->flags, _sector_link_both_sectors_walkable) && link->sectors[1] != NONE)
		{
			sector_constructor *sector = sector_constructor_get(link->sectors[1]);

			if (TEST_FLAG(sector->flags, _sector_source_environment))
			{
				bool inside = true;

				if (link->intersection_object_index != NONE)
				{
					inside = sector_inside_environment_object(link->intersection_object_index, link->sectors[1]);
				}

				if (inside)
				{
					if (TEST_FLAG(link->flags, _sector_link_crouchable))
					{
						SET_FLAG(sector->flags, _sector_crouchable, true);
					}
					else
					{
						SET_FLAG(sector->flags, _sector_walkable, false);
						SET_FLAG(sector->flags, _sector_interior, true);
						sector->interior_object_index = link->intersection_object_index;
					}
				}
			}
		}
	}
}

/* Splits each hint of an intersection into two, one for each of the sectors that meet there, and finds the links beside it. */
void generate_pathfinding_hints(pathfinding_data *pf_data)
{
	long link_count = global_num_links;

	for (long link_index = 0; link_index < link_count; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);
		long hint_index;
		long next_hint_index = link->hint_index;

		while (next_hint_index != NONE)
		{
			hint_constructor *hint0 = hint_constructor_get(next_hint_index);

			hint_index = next_hint_index;
			next_hint_index = hint0->next_hint_index;

			if (TEST_FLAG(link->flags, _sector_link_intersection_edge))
			{
				bool reversed = false;
				real_vector3d link_direction;
				hint_constructor *hint1;
				long new_link_index;
				long new_hint_index;
				link_constructor *new_link;
				long sector_index0;
				long sector_index1;
				sector_constructor *sector0;
				sector_constructor *sector1;

				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				normalize3d(&link_direction);
				if (dot_product3d(&link_direction, &hint0->intersection.link_vector) < 0.0f)
				{
					reverse_link(link);
					reversed = true;
				}

				sector_index0 = link->sectors[0];
				sector_index1 = hint0->intersection.links.link_index;
				sector0 = sector_constructor_get(sector_index0);
				sector1 = sector_constructor_get(sector_index1);

				match_assert(THIS_FILE, 1605, _hint_type_intersection == hint0->type);

				new_hint_index = create_hint();

				if (new_hint_index != NONE)
				{
					real_vector3d normal;
					real_vector3d temp;
					real_vector3d internal_vector;
					real_plane3d plane;
					real_plane3d special_plane;
					long vertex_index1;
					long vertex_index0;
					real distance1;
					real distance0;
					sector_link_iterator iterator;
					link_constructor *other_link;

					hint0 = hint_constructor_get(hint_index);
					hint1 = hint_constructor_get(new_hint_index);

					if (!TEST_FLAG(link->flags, _sector_link_magic_hanging_link))
					{
						new_link_index = create_link(link->index);
						link = link_constructor_get(link_index);
						new_link = link_constructor_get(new_link_index);
						*new_link = *link;
						new_link->sectors[1] = sector_index1;
					}
					else
					{
						new_link_index = link_index;
						new_link = link;
					}

					match_assert(THIS_FILE, 1637, new_link->sectors[0] == sector_index0);
					new_link->hint_index = NONE;
					new_link->links[0] = link_index;
					new_link->links[1] = NONE;
					SET_FLAG(new_link->flags, _sector_link_environment_edge, false);

					hint0->intersection.links.link_index = new_link_index;
					*hint1 = *hint0;
					if (!TEST_FLAG(link->flags, _sector_link_magic_hanging_link))
					{
						hint1->intersection.links.environment_link_index = link_index;
					}
					else
					{
						hint1->intersection.links.environment_link_index = NONE;
					}

					hint0->next_hint_index = sector0->hint_index;
					sector0->hint_index = hint_index;
					hint1->next_hint_index = sector1->hint_index;
					sector1->hint_index = new_hint_index;

					if (!TEST_FLAG(link->flags, _sector_link_magic_hanging_link))
					{
						sector_constructor *sector = sector_constructor_get(sector_index1);

						normal = sector->normal;
						vertex_index1 = new_link->index2;
						vertex_index0 = new_link->index;
						distance1 = 0.01f;
						distance0 = 0.01f;

						vector_from_points3d(&vertex_constructor_get(vertex_index1)->point, &vertex_constructor_get(vertex_index0)->point, &temp);
						cross_product3d(&normal, &temp, &internal_vector);
						plane3d_from_point_and_normal(&special_plane, &vertex_constructor_get(vertex_index1)->point, &internal_vector);

						hint1->intersection.links.adjacent_object_links[0] = NONE;
						hint1->intersection.links.adjacent_object_links[1] = NONE;

						sector_link_iterator_new(&iterator, sector_index1, NONE);
						while ((other_link = sector_link_iterator_next(&iterator)) != NULL)
						{
							real_point3d *start;
							real_point3d *end;
							real start_distance;
							real end_distance;

							if (iterator.reversed)
							{
								start = &vertex_constructor_get(other_link->index2)->point;
								end = &vertex_constructor_get(other_link->index)->point;
							}
							else
							{
								start = &vertex_constructor_get(other_link->index)->point;
								end = &vertex_constructor_get(other_link->index2)->point;
							}

							start_distance = plane3d_distance_to_point(&special_plane, start);
							end_distance = plane3d_distance_to_point(&special_plane, end);

							if (start_distance * end_distance < 0.0f ||
								(fabs(start_distance) < 0.0001f && fabs(end_distance) > 0.0001f) ||
								(fabs(end_distance) < 0.0001f && fabs(start_distance) > 0.0001f))
							{
								vector_from_points3d(start, end, &temp);
								cross_product3d(&normal, &temp, &internal_vector);
								normalize3d(&internal_vector);
								plane3d_from_point_and_normal(&plane, start, &internal_vector);

								real distance = fabs(plane3d_distance_to_point(&plane, &vertex_constructor_get(vertex_index1)->point));
								if (distance < distance1)
								{
									distance1 = distance;
									hint1->intersection.links.adjacent_object_links[1] = iterator.link_index;
								}

								real other_distance = fabs(plane3d_distance_to_point(&plane, &vertex_constructor_get(vertex_index0)->point));
								if (other_distance < distance0)
								{
									distance0 = other_distance;
									hint1->intersection.links.adjacent_object_links[0] = iterator.link_index;
								}
							}
						}
					}
					else
					{
						hint1->intersection.links.adjacent_object_links[0] = NONE;
						hint1->intersection.links.adjacent_object_links[1] = NONE;
					}
				}

				if (reversed)
				{
					reverse_link(link);
				}
			}
		}
	}
}

/* Gives the references of the environment objects the final indices of the sectors. */
void environment_objects_fix_sector_indices(pathfinding_data *pf_data, long *sector_indices)
{
	short object_ref_index;

	for (object_ref_index = 0; object_ref_index < pf_data->object_refs.count; object_ref_index++)
	{
		environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);
		short bsp_index;

		object_ref->first_sector_index = sector_indices[object_ref->first_sector_index];
		object_ref->last_sector_index = sector_indices[object_ref->last_sector_index];

		for (bsp_index = 0; bsp_index < object_ref->bsps.count; bsp_index++)
		{
			environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);

			bsp_ref->first_sector_index = sector_indices[bsp_ref->first_sector_index];
			bsp_ref->last_sector_index = sector_indices[bsp_ref->last_sector_index];
		}
	}
}

/* Creates the objects that the structure bsp needs but that do not exist now. */
void environment_objects_initialize_pathfinding(scenario *scenario, short bsp_index, long const *object_indices, long object_count)
{
	for (long index = 0; index < object_count; index++)
	{
		if (ENVIRONMENT_OBJECT_IS_OBJECT(scenario, (short)index) && object_indices[index] == NONE &&
			environment_object_placed_in_bsp(scenario, index, bsp_index))
		{
			object_placement_data placement_data;
			e_object_type type = environment_object_get_type(scenario, (short)index);
			short placement_index = environment_object_get_placement_index(scenario, (short)index);
			s_scenario_object *scenario_object = environment_object_get_scenario_object(scenario, index);
			tag_block *palette = NULL;

			switch (type)
			{
			case _object_type_scenery:
				palette = &scenario->scenery_palette;
				break;
			case _object_type_machine:
				palette = &scenario->machine_palette;
				break;
			}

			if (scenario_object && palette)
			{
				long object_index = object_new_from_scenario(type, placement_index, scenario_object, palette, false);

				if (object_index != NONE)
				{
					((long *)object_indices)[index] = object_index;
				}
				else
				{
					/* "AI ERROR: Failed to create new object %s for pathfinding generation" in 2004 */
					error(_error_silent, c_string_resource(2231).c_str(), c_string_converter(environment_object_get_name(scenario, index)).get_wide());
				}
			}
		}
	}
}

/* Machines are stitched into the sectors only at the start of their path. */
bool environment_objects_pathfinding_possible(scenario *scenario, short bsp_index)
{
	long runtime_environment_object_indices[k_maximum_runtime_environment_objects];
	short object_count = (short)find_runtime_environment_objects(scenario, runtime_environment_object_indices, k_maximum_runtime_environment_objects);
	bool possible = true;

	for (short environment_object_index = 0; environment_object_index < object_count; environment_object_index++)
	{
		long object_index = runtime_environment_object_indices[environment_object_index];

		if (object_index != NONE && object_get_type(object_index) == _object_type_machine &&
			environment_object_placed_in_bsp(scenario, environment_object_index, bsp_index))
		{
			machine_datum *machine = (machine_datum *)object_get_and_verify_type(object_index, _object_mask_machine);

			if (machine->device.position != 0.0f)
			{
				/* "AI ERROR: Pathfindable machine must be in 0 position to generate pathfinding! (try resetting your map)" in 2004 */
				error(_error_silent, c_string_resource(2232).c_str());
				possible = false;
				break;
			}
		}
	}

	return possible;
}

bool environment_object_bsp_iterator_new(long definition_index, collision_model_bsp_iterator *iterator)
{
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, definition_index);
	bool success = false;

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model->collision_model.index != NONE)
		{
			collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.index);

			collision_model_bsp_iterator_new(iterator, model, collision_model, NULL);
			success = true;
		}
	}

	return success;
}

/* Whether an environment object gets sectors, and how. */
bool test_environment_object(scenario *scenario, long index, long runtime_object_index, long bsp_index, short *policy_out, collision_model_bsp_iterator *iterator)
{
	bool valid = false;
	short policy = _pathfinding_policy_none;
	short type = environment_object_get_type(scenario, (short)index);
	short placement_index = environment_object_get_placement_index(scenario, (short)index);

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, (short)index))
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		collision_bsp const *bsp;
		structure_instanced_geometry_instance *poop;
		structure_instanced_geometry_definition *poop_definition;

		valid = true;
		match_assert(THIS_FILE, 2072, (placement_index >= 0) && (placement_index < structure_bsp->instanced_geometry_instances.count));

		poop = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, placement_index, structure_instanced_geometry_instance);

		match_assert(THIS_FILE, 2075, (poop->definition_block_index >= 0) && (poop->definition_block_index < structure_bsp->instanced_geometry_definitions.count));

		poop_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, poop->definition_block_index, structure_instanced_geometry_definition);
		bsp = &poop_definition->bsp;

		switch (poop->pathfinding_policy)
		{
		case _pathfinding_policy_cut_out:
			policy = _pathfinding_policy_cut_out;
			break;
		case _pathfinding_policy_static:
			policy = _pathfinding_policy_static;
			break;
		default:
			valid = false;
			break;
		}

		if (valid)
		{
			if (bsp->surfaces.count > 0)
			{
				for (short surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
				{
					collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

					if (TEST_BIT(surface->flags, _collision_surface_invalid_bit))
					{
						valid = false;
						break;
					}
				}
			}
			else
			{
				valid = false;
			}
		}
	}
	else if (runtime_object_index != NONE)
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(runtime_object_index, _object_mask_all);

		if (type == _object_type_scenery)
		{
			s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2121, scenario)->scenery, placement_index, s_scenario_scenery);

			policy = scenery_pathfinding_policy(object->definition_index, scenery);
		}
		else if (type == _object_type_machine)
		{
			s_scenario_machine *machine = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2126, scenario)->machines, placement_index, s_scenario_machine);

			policy = machine_pathfinding_policy(object->definition_index, machine);
		}

		if ((policy == _pathfinding_policy_static || policy == _pathfinding_policy_cut_out) &&
			environment_object_bsp_iterator_new(object->definition_index, iterator))
		{
			if (!TEST_FLAG(iterator->collision_model->flags, 0))
			{
				valid = true;
			}
			else
			{
				/* "AI WARNING: %s has open edges and will NOT GENERATE PATHFINDING" in 2004 */
				error(_error_category_design, _error_silent, c_string_resource(2238).c_str(), c_string_converter(environment_object_get_name(scenario, index)).get_wide());
			}
		}
	}

	if (policy_out)
	{
		*policy_out = policy;
	}

	return valid;
}

/* Whether an object of the scenario exists when a structure bsp is loaded, and actors walk on it or around it. */
bool environment_object_placed_in_bsp(scenario *scenario, long index, short bsp_index)
{
	bool placed = false;
	s_scenario_object *scenario_object = environment_object_get_scenario_object(scenario, index);

	if (scenario_object && scenario_object->header.palette_entry_index != NONE)
	{
		long placement_policy = get_runtime_object_placement_policy(scenario_object);

		switch (placement_policy)
		{
		case _object_bsp_placement_policy_always:
			placed = true;
			break;
		case _object_bsp_placement_policy_only_on_origin_bsp:
			placed = bsp_index == scenario_object->object.object_identifier.get_origin_bsp();
			break;
		case _object_bsp_placement_policy_manual_bsp_flags:
			placed = TEST_BIT(scenario_object->object.manual_bsp_flags, bsp_index);
			break;
		}
	}

	if (placed)
	{
		short policy = _pathfinding_policy_none;
		scenario_object_palette_entry *palette_entry = NULL;
		short placement_index = environment_object_get_placement_index(scenario, (short)index);

		switch (environment_object_get_type(scenario, (short)index))
		{
		case _object_type_scenery:
		{
			s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2303, scenario)->scenery, placement_index, s_scenario_scenery);

			if (scenario_object->header.palette_entry_index >= 0 && scenario_object->header.palette_entry_index < scenario->scenery_palette.count)
			{
				palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);
				policy = scenery_pathfinding_policy(palette_entry->reference.index, scenery);
			}
			break;
		}
		case _object_type_machine:
		{
			s_scenario_machine *machine = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2314, scenario)->machines, placement_index, s_scenario_machine);

			if (scenario_object->header.palette_entry_index >= 0 && scenario_object->header.palette_entry_index < scenario->machine_palette.count)
			{
				palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->machine_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);
				policy = machine_pathfinding_policy(palette_entry->reference.index, machine);
			}
			break;
		}
		}

		placed = policy == _pathfinding_policy_cut_out || policy == _pathfinding_policy_static;
	}

	return placed;
}

bool environment_object_get_bounding_sphere(scenario *scenario, short eo_index, long const *object_indices, real_point3d *center, real *radius)
{
	bool result = false;

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, eo_index))
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		short placement_index = environment_object_get_placement_index(scenario, eo_index);
		structure_instanced_geometry_instance *poop = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, placement_index, structure_instanced_geometry_instance);

		*center = poop->world_bounding_sphere_center;
		*radius = poop->world_bounding_sphere_radius;
		result = true;
	}
	else
	{
		long object_index;

		match_assert(THIS_FILE, 2415, ENVIRONMENT_OBJECT_IS_OBJECT(scenario, eo_index));

		object_index = object_indices[eo_index];
		if (object_index != NONE)
		{
			result = true;

			if (center && radius)
			{
				object_get_bounding_sphere(object_index, center, radius);
			}
		}
	}

	return result;
}

void environment_object_set_pathfinding_ref_index(pathfinding_data *pf_data, scenario *scenario, long index, short object_ref_index)
{
	short placement_index = environment_object_get_placement_index(scenario, (short)index);

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, (short)index))
	{
		instanced_geometry_reference *geometry_ref;

		match_assert(THIS_FILE, 2169, (placement_index >= 0) && (placement_index < pf_data->instanced_geometry_refs.count));
		geometry_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->instanced_geometry_refs, placement_index, instanced_geometry_reference);
		geometry_ref->environment_object_index = object_ref_index;
	}
	else
	{
		short type = environment_object_get_type(scenario, (short)index);

		if (type == _object_type_scenery)
		{
			s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2178, scenario)->scenery, placement_index, s_scenario_scenery);
			bool success = false;

			if (scenery->scenery.pathfinding_object_indices.count <= global_structure_bsp_index)
			{
				if (object_ref_index != NONE)
				{
					short old_count = scenery->scenery.pathfinding_object_indices.count;

					success = tag_block_resize(&scenery->scenery.pathfinding_object_indices, global_structure_bsp_index + 1);
					if (success)
					{
						for (short bsp_index = old_count; bsp_index < scenery->scenery.pathfinding_object_indices.count; bsp_index++)
						{
							pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&scenery->scenery.pathfinding_object_indices, bsp_index, pathfinding_object_index_list);

							element->bsp_index = NONE;
							element->pathfinding_object_index = NONE;
						}
					}
				}
			}
			else
			{
				success = true;
			}

			if (success)
			{
				pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&scenery->scenery.pathfinding_object_indices, global_structure_bsp_index, pathfinding_object_index_list);

				element->bsp_index = global_structure_bsp_index;
				element->pathfinding_object_index = object_ref_index;
			}
		}
		else if (type == _object_type_machine)
		{
			bool success = false;
			s_scenario_machine *machine = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2212, scenario)->machines, placement_index, s_scenario_machine);

			if (machine->machine.pathfinding_object_indices.count <= global_structure_bsp_index)
			{
				if (object_ref_index != NONE)
				{
					short old_count = machine->machine.pathfinding_object_indices.count;

					success = tag_block_resize(&machine->machine.pathfinding_object_indices, global_structure_bsp_index + 1);
					if (success)
					{
						for (short bsp_index = old_count; bsp_index < machine->machine.pathfinding_object_indices.count; bsp_index++)
						{
							pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&machine->machine.pathfinding_object_indices, bsp_index, pathfinding_object_index_list);

							element->bsp_index = NONE;
							element->pathfinding_object_index = NONE;
						}
					}
				}
			}
			else
			{
				success = true;
			}

			if (success)
			{
				pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&machine->machine.pathfinding_object_indices, global_structure_bsp_index, pathfinding_object_index_list);

				element->bsp_index = global_structure_bsp_index;
				element->pathfinding_object_index = object_ref_index;
			}
		}
	}
}

s_scenario_object *environment_object_get_scenario_object(scenario *scenario, long index)
{
	short placement_index = environment_object_get_placement_index(scenario, (short)index);
	s_scenario_object *scenario_object = NULL;

	switch (environment_object_get_type(scenario, (short)index))
	{
	case _object_type_scenery:
		scenario_object = (s_scenario_object *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2254, scenario)->scenery, placement_index, s_scenario_scenery);
		break;
	case _object_type_machine:
		scenario_object = (s_scenario_object *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2257, scenario)->machines, placement_index, s_scenario_machine);
		break;
	}

	return scenario_object;
}

/* The result stays unset for instanced geometry, as in the original. */
char const *environment_object_get_name(scenario *scenario, long index)
{
	short placement_index = environment_object_get_placement_index(scenario, (short)index);
	scenario_object_palette_entry *palette_entry = NULL;
	char const *result;
	s_scenario_scenery *scenery;
	s_scenario_machine *machine;

	switch (environment_object_get_type(scenario, (short)index))
	{
	case _object_type_scenery:
		scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2346, scenario)->scenery, placement_index, s_scenario_scenery);
		palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, scenery->header.palette_entry_index, scenario_object_palette_entry);
		break;
	case _object_type_machine:
		machine = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2352, scenario)->machines, placement_index, s_scenario_machine);
		palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->machine_palette, machine->header.palette_entry_index, scenario_object_palette_entry);
		break;
	}

	if (palette_entry)
	{
		result = palette_entry->reference.name;
	}

	return result;
}

void test_link(pathfinding_data *pf_data, long link_index)
{
	link_constructor *link = link_constructor_get(link_index);
	real_point3d *point0 = &vertex_constructor_get(link->index)->point;
	real_point3d *point1 = &vertex_constructor_get(link->index2)->point;
	real_vector3d vect;

	vector_from_points3d(point0, point1, &vect);

	real length = magnitude3d(&vect);
	if (length < VERTEX_WELD_DISTANCE)
	{
		/* a place to stop at in the debugger */
		long count = 0;

		count++;
	}
}

bool test_collinearity(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2)
{
	real_vector3d v1;
	real_vector3d v2;
	real_vector3d cross;
	real cross_size;
	bool collinear = false;

	vector_from_points3d(point0, point1, &v1);
	vector_from_points3d(point1, point2, &v2);
	normalize3d(&v1);
	normalize3d(&v2);
	cross_product3d(&v1, &v2, &cross);
	cross_size = magnitude3d(&cross);

	if (cross_size < 0.06)
	{
		real dot = dot_product3d(&v1, &v2);

		if (dot > 0.0f)
		{
			collinear = true;
		}
	}

	return collinear;
}

/* Cuts a triangle from a sector: the first vertex of the link is connected with a new vertex inside of the sector. */
bool create_sector_cap(long sector_index, long link_index, real_point3d *point, long *new_vertex_index, long *new_link_index)
{
	sector_constructor *sector = sector_constructor_get(sector_index);
	long vertex_index = create_vertex();
	long cap_sector_index = create_sector(sector->surface_index);
	long link1_index = create_link(0);
	long link2_index = create_link(0);
	long ccw_vertex_index;
	long cw_vertex_index;
	long previous_link_index;
	long next_link_index;
	sector_vertex *vertex;
	sector_constructor *cap_sector;
	link_constructor *previous_link;
	link_constructor *link;
	link_constructor *link1;
	link_constructor *link2;
	bool reversed;
	bool previous_reversed;

	sector = sector_constructor_get(sector_index);
	link = link_constructor_get(link_index);
	reversed = link->sectors[1] == sector_index;
	ccw_vertex_index = get_ccw_vertex(link_index, sector);
	cw_vertex_index = get_cw_vertex(link_index, sector);
	previous_link_index = cw_link(link_index, sector_index);
	previous_link = link_constructor_get(previous_link_index);
	next_link_index = get_ccw_link(link_index, sector_index);
	vertex = vertex_constructor_get(vertex_index);
	cap_sector = sector_constructor_get(cap_sector_index);
	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);

	vertex->point = *point;

	link2->index = vertex_index;
	link2->index2 = ccw_vertex_index;
	link2->links[0] = next_link_index;
	link2->links[1] = link1_index;
	link2->sectors[0] = sector_index;
	link2->sectors[1] = cap_sector_index;
	link2->flags = 0;
	SET_FLAG(link2->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));
	link->links[reversed] = link2_index;

	link1->index = cw_vertex_index;
	link1->index2 = vertex_index;
	link1->links[0] = link2_index;
	link1->links[1] = link_index;
	link1->sectors[0] = sector_index;
	link1->sectors[1] = cap_sector_index;
	link1->flags = 0;
	SET_FLAG(link1->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));

	previous_reversed = previous_link->sectors[1] == sector_index;
	previous_link->links[previous_reversed] = link1_index;
	link->sectors[reversed] = cap_sector_index;

	cap_sector->flags = sector->flags;
	cap_sector->first_link_index = link_index;
	cap_sector->normal = sector->normal;
	sector->first_link_index = link2_index;

	if (new_vertex_index)
	{
		*new_vertex_index = vertex_index;
	}
	if (new_link_index)
	{
		*new_link_index = link1_index;
	}

	return true;
}

/* Cuts a sector in two along a plane. Where a point does not lie on the border of the sector, a cap connects it with the border. */
bool split_sector2(long sector_index, real_vector3d const *normal, real_plane3d const *cutting_plane, long *new_link_index, bool point1_bounded, bool point2_bounded, real_point3d *intersection_point1, real_point3d *intersection_point2)
{
	long start_vertex_index = NONE;
	long end_vertex_index = NONE;
	real_point3d start_intersection;
	real_point3d end_intersection;
	long link1_index = NONE;
	long link2_index = NONE;
	long post_link1_index;
	long post_link2_index;
	sector_constructor *sector;
	sector_constructor *new_sector;
	link_constructor *link1;
	link_constructor *link2;
	link_constructor *link;
	link_constructor *split_link;
	real_point3d anchor;
	real_vector3d vector;
	real_vector3d direction;
	real old_t_start;
	real old_t_end;
	real min_extent = REAL_MIN;
	real max_extent = REAL_MAX;
	sector_link_iterator iterator;
	bool temptemp;
	bool break_start = false;
	bool break_end = false;
	long split_link_index;
	long new_sector_index;

	sector = sector_constructor_get(sector_index);
	anchor = *intersection_point1;
	vector_from_points3d(intersection_point1, intersection_point2, &vector);
	normalize3d(&vector);

	link1_index = NONE;
	link2_index = NONE;
	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		old_t_start = min_extent;
		old_t_end = max_extent;

		short clip = clip_line_against_link(&anchor, &vector, sector, link, normal, &min_extent, &max_extent, &temptemp);

		if (clip == _clip_line_start || clip == _clip_line_touches_start)
		{
			if (min_extent > old_t_start || link1_index == NONE)
			{
				real_vector3d link_direction;
				real_point3d intersection_point;
				real length;
				real distance;

				point_from_line3d(&anchor, &vector, min_extent, &intersection_point);
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				length = normalize3d(&link_direction);
				distance = dot_product3d(&link_direction, (real_vector3d *)&intersection_point);
				distance -= dot_product3d(&link_direction, (real_vector3d *)&vertex_constructor_get(link->index)->point);
				if (distance > -POINT_ON_LINK_EPSILON && distance < length + POINT_ON_LINK_EPSILON)
				{
					link1_index = iterator.link_index;
				}
				else
				{
					min_extent = old_t_start;
				}
			}
		}
		else if (clip == _clip_line_end || clip == _clip_line_touches_end)
		{
			if (max_extent < old_t_end || link2_index == NONE)
			{
				real_vector3d link_direction;
				real_point3d intersection_point;
				real length;
				real distance;

				point_from_line3d(&anchor, &vector, max_extent, &intersection_point);
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				length = normalize3d(&link_direction);
				distance = dot_product3d(&link_direction, (real_vector3d *)&intersection_point);
				distance -= dot_product3d(&link_direction, (real_vector3d *)&vertex_constructor_get(link->index)->point);
				if (distance > -POINT_ON_LINK_EPSILON && distance < length + POINT_ON_LINK_EPSILON)
				{
					link2_index = iterator.link_index;
				}
				else
				{
					max_extent = old_t_end;
				}
			}
		}
	}

	point_from_line3d(&anchor, &vector, min_extent, &start_intersection);
	point_from_line3d(&anchor, &vector, max_extent, &end_intersection);

	link1 = link_constructor_get(link1_index);
	if (distance3d(&start_intersection, &vertex_constructor_get(link1->index)->point) < VERTEX_WELD_DISTANCE)
	{
		start_vertex_index = link1->index;
	}
	else if (distance3d(&start_intersection, &vertex_constructor_get(link1->index2)->point) < VERTEX_WELD_DISTANCE)
	{
		start_vertex_index = link1->index2;
	}

	link2 = link_constructor_get(link2_index);
	if (distance3d(&end_intersection, &vertex_constructor_get(link2->index)->point) < VERTEX_WELD_DISTANCE)
	{
		end_vertex_index = link2->index;
	}
	else if (distance3d(&end_intersection, &vertex_constructor_get(link2->index2)->point) < VERTEX_WELD_DISTANCE)
	{
		end_vertex_index = link2->index2;
	}

	match_assert(THIS_FILE, 2697, fabs(plane3d_distance_to_point(cutting_plane, &start_intersection)) < POINT_ON_PLANE_EPSILON);
	match_assert(THIS_FILE, 2698, fabs(plane3d_distance_to_point(cutting_plane, &end_intersection)) < POINT_ON_PLANE_EPSILON);

	if (start_vertex_index != NONE && get_ccw_vertex(link1_index, sector) != start_vertex_index)
	{
		link1_index = cw_link(link1_index, sector_index);
	}
	if (end_vertex_index != NONE && get_ccw_vertex(link2_index, sector) != end_vertex_index)
	{
		link2_index = cw_link(link2_index, sector_index);
	}

	real_vector3d left_vector;

	vector_from_points3d(&start_intersection, &end_intersection, &direction);
	normalize3d(&direction);

	/* the new sector is on the front of the cutting plane */
	cross_product3d(normal, &direction, &left_vector);
	if (dot_product3d(&left_vector, &cutting_plane->n) < 0.0f)
	{
		real_point3d temp_point = start_intersection;
		start_intersection = end_intersection;
		end_intersection = temp_point;

		long temp_link_index = link1_index;
		link1_index = link2_index;
		link2_index = temp_link_index;

		long temp_vertex_index = start_vertex_index;
		start_vertex_index = end_vertex_index;
		end_vertex_index = temp_vertex_index;

		scale_vector3d(&direction, -1.0f, &direction);
	}

	real dot1 = dot_product3d((real_vector3d *)intersection_point1, &direction);
	real dot2 = dot_product3d((real_vector3d *)intersection_point2, &direction);

	if (dot1 > dot2)
	{
		bool temp_bounded = point1_bounded;
		point1_bounded = point2_bounded;
		point2_bounded = temp_bounded;

		real_point3d *temp_intersection_point = intersection_point1;
		intersection_point1 = intersection_point2;
		intersection_point2 = temp_intersection_point;
	}

	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);

	/* 2004 refused to split a sector along a link that exists already; 2007 has the test, but does nothing about it */
	if (link1_index == link2_index ||
		(start_vertex_index != NONE && end_vertex_index != NONE &&
			((link1->index == start_vertex_index && link1->index2 == end_vertex_index) ||
				(link1->index2 == start_vertex_index && link1->index == end_vertex_index) ||
				(link2->index == start_vertex_index && link2->index2 == end_vertex_index) ||
				(link2->index2 == start_vertex_index && link2->index == end_vertex_index))))
	{
	}

	if (!point1_bounded)
	{
		real_vector3d vtemp;
		real_vector3d internal_vector;

		if (link1->sectors[1] == sector_index)
		{
			vector_from_points3d(&vertex_constructor_get(link1->index2)->point, &vertex_constructor_get(link1->index)->point, &vtemp);
		}
		else
		{
			vector_from_points3d(&vertex_constructor_get(link1->index)->point, &vertex_constructor_get(link1->index2)->point, &vtemp);
		}

		cross_product3d(normal, &vtemp, &internal_vector);
		if (magnitude3d(&internal_vector) > 0.001)
		{
			real_plane3d internal_plane;

			plane3d_from_point_and_normal(&internal_plane, &vertex_constructor_get(link1->index)->point, &internal_vector);

			real distance1 = plane3d_distance_to_point(&internal_plane, intersection_point1);
			real distance2 = plane3d_distance_to_point(&internal_plane, intersection_point2);
		}
	}
	else
	{
		real distance = distance3d(&start_intersection, intersection_point1);

		if (distance > MAXIMUM_INTERSECTION_ERROR)
		{
			point1_bounded = false;
		}
	}

	if (start_vertex_index == NONE)
	{
		if (point1_bounded)
		{
			if (!test_collinearity(&vertex_constructor_get(link1->index)->point, &start_intersection, &vertex_constructor_get(link1->index2)->point))
			{
				test_collinearity(&vertex_constructor_get(link1->index)->point, &start_intersection, &vertex_constructor_get(link1->index2)->point);

				return false;
			}
			else
			{
				start_vertex_index = break_link(link1_index, &start_intersection, NULL);
				if (get_ccw_vertex(link1_index, sector) != start_vertex_index)
				{
					match_assert(THIS_FILE, 2854, get_cw_vertex(link1_index, sector) == start_vertex_index);
					link1_index = cw_link(link1_index, sector_index);
				}
			}
		}
		else
		{
			create_sector_cap(sector_index, link1_index, intersection_point1, &start_vertex_index, &link1_index);
		}
	}
	else if (!point1_bounded)
	{
		break_start = true;
	}

	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);
	sector = sector_constructor_get(sector_index);
	match_assert(THIS_FILE, 2880, start_vertex_index != NONE);
	match_assert(THIS_FILE, 2881, get_ccw_vertex(link1_index, sector) == start_vertex_index);

	if (!point2_bounded)
	{
	}
	else
	{
		real distance = distance3d(&end_intersection, intersection_point2);

		if (distance > MAXIMUM_INTERSECTION_ERROR)
		{
			point2_bounded = false;
		}
	}

	if (end_vertex_index == NONE)
	{
		if (point2_bounded)
		{
			if (!test_collinearity(&vertex_constructor_get(link2->index)->point, &end_intersection, &vertex_constructor_get(link2->index2)->point))
			{
				test_collinearity(&vertex_constructor_get(link2->index)->point, &end_intersection, &vertex_constructor_get(link2->index2)->point);

				return false;
			}
			else
			{
				end_vertex_index = break_link(link2_index, &end_intersection, NULL);
				if (get_ccw_vertex(link2_index, sector) != end_vertex_index)
				{
					match_assert(THIS_FILE, 2949, get_cw_vertex(link2_index, sector) == end_vertex_index);
					link2_index = cw_link(link2_index, sector_index);
				}
			}
		}
		else
		{
			create_sector_cap(sector_index, link2_index, intersection_point2, &end_vertex_index, &link2_index);
		}
	}
	else if (!point2_bounded)
	{
		break_end = true;
	}

	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);
	sector = sector_constructor_get(sector_index);
	match_assert(THIS_FILE, 2974, end_vertex_index != NONE);
	match_assert(THIS_FILE, 2975, get_ccw_vertex(link2_index, sector) == end_vertex_index);

	split_link_index = create_link(0);
	new_sector_index = create_sector(sector->surface_index);

	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);
	sector = sector_constructor_get(sector_index);
	new_sector = sector_constructor_get(new_sector_index);
	new_sector->flags = sector->flags;
	new_sector->first_link_index = split_link_index;
	new_sector->surface_index = sector->surface_index;
	new_sector->normal = sector->normal;

	split_link = link_constructor_get(split_link_index);
	split_link->flags = 0;
	SET_FLAG(split_link->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));
	split_link->sectors[0] = sector_index;
	split_link->sectors[1] = new_sector_index;
	split_link->index = start_vertex_index;
	split_link->index2 = end_vertex_index;

	post_link1_index = get_ccw_link(link1_index, sector_index);
	post_link2_index = get_ccw_link(link2_index, sector_index);
	match_assert(THIS_FILE, 3009, get_cw_vertex(post_link1_index, sector) == start_vertex_index);
	match_assert(THIS_FILE, 3010, get_cw_vertex(post_link2_index, sector) == end_vertex_index);

	set_ccw_link(link1_index, sector, split_link_index);
	split_link->links[1] = post_link1_index;
	split_link->links[0] = post_link2_index;
	set_ccw_link(link2_index, sector, split_link_index);
	sector->first_link_index = post_link2_index;

	long cur_link_index = post_link1_index;
	link_constructor *cur_link = NULL;
	while (true)
	{
		cur_link = link_constructor_get(cur_link_index);
		bool rev = cur_link->sectors[1] == sector_index;

		match_assert(THIS_FILE, 3032, cur_link->sectors[rev]== sector_index);
		cur_link->sectors[rev] = new_sector_index;
		cur_link_index = cur_link->links[rev];
		if (cur_link_index == split_link_index)
		{
			break;
		}
	}

	if (break_start)
	{
		break_link(split_link_index, intersection_point1, NULL);
		split_link_index = get_ccw_link(split_link_index, sector_index);
	}
	if (break_end)
	{
		break_link(split_link_index, intersection_point2, NULL);
	}

	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);
	split_link = link_constructor_get(split_link_index);

	if (new_link_index)
	{
		*new_link_index = split_link_index;
	}

	return true;
}
#endif
