/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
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

#define THIS_FILE "..\\ai\\sector_environment_objects.cpp"

#define POINT_ON_PLANE_EPSILON 0.005
#define POINT_ON_LINK_EPSILON 0.001
#define VERTEX_WELD_DISTANCE 0.002f
#define MAXIMUM_INTERSECTION_ERROR 0.006f

#ifdef TAG_BUILD
/* ---------- macros */

/* The indices of environment objects count the scenery first, then the machines, then the instanced geometry. */
#define ENVIRONMENT_OBJECT_IS_SCENERY(scenario, index) ((index) < (scenario)->scenery.count)
#define ENVIRONMENT_OBJECT_IS_MACHINE(scenario, index) ((index) >= (scenario)->scenery.count && (index) < (scenario)->machines.count + (scenario)->scenery.count)
#define ENVIRONMENT_OBJECT_IS_OBJECT(scenario, index) (ENVIRONMENT_OBJECT_IS_SCENERY(scenario, index) || ENVIRONMENT_OBJECT_IS_MACHINE(scenario, index))
#define ENVIRONMENT_OBJECT_IS_POOP(scenario, index) (!ENVIRONMENT_OBJECT_IS_OBJECT(scenario, index))
#define ENVIRONMENT_OBJECT_TYPE(scenario, index) (ENVIRONMENT_OBJECT_IS_SCENERY(scenario, index) ? _object_type_scenery : ENVIRONMENT_OBJECT_IS_MACHINE(scenario, index) ? _object_type_machine : (e_object_type)NONE)
#endif

/* ---------- prototypes */

short environment_object_get_node_count(long runtime_object_index);
#ifdef TAG_BUILD
static void environment_object_set_pathfinding_ref_index(scenario *scenario, short index, pathfinding_data *pf_data, short object_ref_index);
bool environment_object_is_machine(scenario *scenario, short index);
s_scenario_object *environment_object_get_scenario_object(scenario *scenario, short index);
char const *environment_object_get_name(scenario *scenario, short index);
static bool environment_object_bsp_iterator_new(long definition_index, collision_model_bsp_iterator *iterator);
static bool environment_object_get_bounding_sphere(scenario *scenario, short index, long const *object_indices, real_point3d *center, real *radius);
bool environment_object_placed_in_bsp(scenario *scenario, short index, short bsp_index);
bool test_environment_object(scenario *scenario, short index, long runtime_object_index, long bsp_index, short *policy_out, collision_model_bsp_iterator *iterator);
static bool create_sectors_from_bsp(scenario *scenario, short environment_object_index, environment_object_reference *object_ref, unsigned long bsp_reference, short node_index, collision_bsp const *bsp, real_matrix4x3 const *matrix, bool cut_out_policy, environment_object_bounds *bounds);
static bool quick_sphere_sector_intersection(real_point3d const *center, real radius, long sector_index);
static real point_to_line_segment_distance_squared3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height);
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
								environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, machine->machine.pathfinding_object_index, environment_object_reference);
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

	match_assert(THIS_FILE, 1909, out_runtime_object_indices);
	match_assert(THIS_FILE, 1910, scenario && scenario->scenery.count<=maximum_object_count);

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
				match_assert(THIS_FILE, 1927, placement_index!=NONE);
				match_assert(THIS_FILE, 1928, IN_RANGE(placement_index, 0, scenario->scenery.count-1));

				short eo_index = (short)placement_index;
				if (eo_index < maximum_object_count)
				{
					match_assert(THIS_FILE, 1933, out_runtime_object_indices[eo_index]==NONE);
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
				match_assert(THIS_FILE, 1958, placement_index!=NONE);
				match_assert(THIS_FILE, 1959, IN_RANGE(placement_index, 0, scenario->machines.count-1));

				short eo_index = (short)(placement_index + scenario->scenery.count);
				if (eo_index < maximum_object_count)
				{
					match_assert(THIS_FILE, 1964, out_runtime_object_indices[eo_index]==NONE);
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
			short eo_index = (short)(index + scenario->machines.count + scenario->scenery.count);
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

	if (match_assert_return(THIS_FILE, 2003, object_definition)->object.model.index != NONE)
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
	if (ENVIRONMENT_OBJECT_IS_SCENERY(scenario, index))
	{
		return _object_type_scenery;
	}

	return index < scenario->machines.count + scenario->scenery.count ? _object_type_machine : (e_object_type)NONE;
}

static inline bool environment_object_is_object(scenario *scenario, long index)
{
	return ENVIRONMENT_OBJECT_IS_OBJECT(scenario, index);
}

bool environment_object_is_machine(scenario *scenario, short index)
{
	bool result = false;

	if (ENVIRONMENT_OBJECT_IS_MACHINE(scenario, index))
	{
		result = true;
	}

	return result;
}

short environment_object_get_placement_index(scenario *scenario, short index)
{
	short result = index;

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, index))
	{
		result = (short)(result - scenario->machines.count);
		result = (short)(result - scenario->scenery.count);
		match_assert(THIS_FILE, 147, result >= 0);
	}
	else
	{
		match_assert(THIS_FILE, 151, ENVIRONMENT_OBJECT_IS_OBJECT(scenario, index));

		if (!ENVIRONMENT_OBJECT_IS_SCENERY(scenario, index))
		{
			result = (short)(result - scenario->scenery.count);
		}
	}

	return result;
}

/* Makes sectors, links and vertices from the collision models of the objects that actors can walk on. */
bool generate_sectors_from_environment_objects(scenario *scenario, short structure_index, long const *object_indices, long object_count)
{
	short object_ref_count = 0;
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_index, pathfinding_data);
	short index;

	match_assert(THIS_FILE, 434, structure_index == global_structure_bsp_index);

	structure_bsp *bsp = global_structure_bsp_get();

	tag_block_resize(&pf_data->object_refs, object_count);
	tag_block_resize(&pf_data->instanced_geometry_refs, bsp->instanced_geometry_instances.count);

	for (index = 0; index < object_count; index++)
	{
		long environment_object_index = index;
		long runtime_object_index = object_indices[environment_object_index];
		collision_model_bsp_iterator iterator;
		collision_model_instance instance;
		short policy;

		g_environment_object_first_sector_index[environment_object_index] = NONE;
		g_environment_object_last_sector_index[environment_object_index] = NONE;
		g_environment_object_used[index] = false;
		g_environment_object_pathfinding_policy[environment_object_index] = _pathfinding_policy_none;

		environment_object_bounds *bounds = &g_environment_object_bounds[environment_object_index];

		bounds->valid = false;
		bounds->bounds.x0 = k_real_max;
		bounds->bounds.x1 = -k_real_max;
		bounds->bounds.y0 = k_real_max;
		bounds->bounds.y1 = -k_real_max;
		bounds->bounds.z0 = k_real_max;
		bounds->bounds.z1 = -k_real_max;

		if (environment_object_is_object(scenario, environment_object_index))
		{
			object_datum *object;

			if (runtime_object_index != NONE)
			{
				object = (object_datum *)object_get_and_verify_type(runtime_object_index, _object_mask_all);
			}

			if (runtime_object_index == NONE || object->object.location.cluster_index == NONE)
			{
				if (environment_object_placed_in_bsp(scenario, environment_object_index, structure_index))
				{
					if (runtime_object_index != NONE)
					{
						error(_error_category_design, _error_silent, "AI ERROR: object %s on bsp %i has INVALID LOCATION (%f, %f, %f)",
							environment_object_get_name(scenario, environment_object_index), global_structure_bsp_index,
							object->object.bounding_sphere_center.x, object->object.bounding_sphere_center.y, object->object.bounding_sphere_center.z);
					}
					else
					{
						error(_error_silent, "AI ERROR: object %s on bsp %i not placed when it SHOULD be",
							environment_object_get_name(scenario, environment_object_index), global_structure_bsp_index);
						match_vassert(THIS_FILE, 504, false, "Pathfinding error: object should exist in current bsp, but it doesn't");
					}
				}

				((long *)object_indices)[environment_object_index] = NONE;
				environment_object_set_pathfinding_ref_index(scenario, environment_object_index, pf_data, NONE);
				continue;
			}
		}
		else
		{
			match_assert(THIS_FILE, 517, runtime_object_index == NONE);
		}

		if (test_environment_object(scenario, environment_object_index, runtime_object_index, structure_index, &policy, &iterator) &&
			(ENVIRONMENT_OBJECT_IS_POOP(scenario, environment_object_index) || collision_model_instance_new(&instance, runtime_object_index)))
		{
			environment_object_reference *object_ref = NULL;
			bool is_machine = environment_object_is_machine(scenario, environment_object_index);

			match_vassert(THIS_FILE, 527, object_ref_count < k_maximum_runtime_environment_objects, "###AI ERROR: Too many pathfindable environment objects on bsp. Tell damian to increase the max allowable!");

			bool cut_out_policy = policy == _pathfinding_policy_cut_out;

			if (!cut_out_policy)
			{
				object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_count, environment_object_reference);
				object_ref->first_sector_index = NONE;
				object_ref->last_sector_index = NONE;
				object_ref->flags = 0;
				environment_object_set_pathfinding_ref_index(scenario, environment_object_index, pf_data, object_ref_count);
				object_ref_count++;
				tag_block_resize(&object_ref->bsps, 0);
				tag_block_resize(&object_ref->nodes, 0);

				if (is_machine)
				{
					match_assert(THIS_FILE, 546, ENVIRONMENT_OBJECT_IS_OBJECT(scenario, environment_object_index));
					match_assert(THIS_FILE, 547, runtime_object_index != NONE);

					short node_count = environment_object_get_node_count(runtime_object_index);

					tag_block_resize(&object_ref->nodes, node_count);
					for (short node_index = 0; node_index < node_count; node_index++)
					{
						TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference)->reference_frame_index = NONE;
					}
					SET_FLAG(object_ref->flags, _pathfinding_object_mobile_bit, true);
				}
			}
			else
			{
				environment_object_set_pathfinding_ref_index(scenario, environment_object_index, pf_data, NONE);
			}

			g_environment_object_used[index] = true;
			g_environment_object_pathfinding_policy[environment_object_index] = policy;

			if (environment_object_is_object(scenario, environment_object_index))
			{
				while (collision_model_bsp_iterator_next(&iterator))
				{
					collision_bsp const *bsp = iterator.bsp;
					long node_index = collision_model_get_bsp_node_index(&instance, iterator.bsp_reference);
					real_matrix4x3 const *matrix = &instance.matrices[node_index];

					match_assert(THIS_FILE, 576, node_index>=0 && node_index<instance.collision_model->nodes.count);

					create_sectors_from_bsp(scenario, index, object_ref, iterator.bsp_reference, (short)node_index, bsp, matrix, cut_out_policy, bounds);
				}
			}
			else
			{
				structure_bsp *structure_bsp = global_structure_bsp_get();

				match_assert(THIS_FILE, 600, global_structure_bsp_index == structure_index);
				match_assert(THIS_FILE, 601, ENVIRONMENT_OBJECT_IS_POOP(scenario, environment_object_index));

				short poop_index = environment_object_get_placement_index(scenario, index);

				match_assert(THIS_FILE, 604, (poop_index >= 0) && (poop_index < structure_bsp->instanced_geometry_instances.count));

				structure_instanced_geometry_instance *poop = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, poop_index, structure_instanced_geometry_instance);

				match_assert(THIS_FILE, 607, (poop->definition_block_index >= 0) && (poop->definition_block_index < structure_bsp->instanced_geometry_definitions.count));

				structure_instanced_geometry_definition *poop_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, poop->definition_block_index, structure_instanced_geometry_definition);

				create_sectors_from_bsp(scenario, index, object_ref, 0, 0, &poop_definition->bsp, &poop->world_transform, cut_out_policy, bounds);
			}

			if (object_ref)
			{
				object_ref->first_sector_index = g_environment_object_first_sector_index[environment_object_index];
				object_ref->last_sector_index = g_environment_object_last_sector_index[environment_object_index];
			}
		}
		else
		{
			environment_object_set_pathfinding_ref_index(scenario, environment_object_index, pf_data, NONE);
		}
	}

	tag_block_resize(&pf_data->object_refs, object_ref_count);
	environment_objects_fix_runtime_references(scenario, structure_index);

	return true;
}

/* Turns a collision bsp into sectors. The sectors of an object that is only cut out are not kept. */

static bool create_sectors_from_bsp(scenario *scenario, short environment_object_index, environment_object_reference *object_ref, unsigned long bsp_reference, short node_index, collision_bsp const *bsp, real_matrix4x3 const *matrix, bool cut_out_policy, environment_object_bounds *bounds)
{
	long bsp_index = NONE;
	long first_sector_index = global_num_sectors;
	long first_link_index = global_num_links;
	long first_vertex_index = global_num_vertices;
	long index = environment_object_index;
	bool use_machine_projection = environment_object_is_machine(scenario, index);
	char projection_axis;
	bool projection_sign;
	environment_object_bsp_reference *bsp_ref;
	short vertex_index;
	short edge_index;
	short surface_index;

	match_assert(THIS_FILE, 267, cut_out_policy || (object_ref != NULL));

	if (cut_out_policy)
	{
		use_machine_projection = false;
	}
	else
	{
		if (use_machine_projection)
		{
			real_vector3d transformed_up;

			matrix4x3_inverse_transform_normal(matrix, global_up3d, &transformed_up);
			projection_axis = (char)projection_from_vector3d(&transformed_up);
			projection_sign = projection_sign_from_vector3d(&transformed_up, projection_axis);

			match_assert(THIS_FILE, 287, (node_index >= 0) && (node_index < object_ref->nodes.count));

			environment_object_node_reference *node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);

			node_ref->projection_axis = projection_axis;
			node_ref->projection_sign = projection_sign;
		}

		bsp_index = tag_block_add_element(&object_ref->bsps);
		if (bsp_index == NONE)
		{
			if (ai_debug.pathfinding_generation_verbose)
			{
				error(_error_silent, "### ERROR unable to add bsp to environment object's pathfinding data (too many bsps?)");
			}

			return false;
		}
	}

	bsp_ref = NULL;
	if (!cut_out_policy)
	{
		bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);
		bsp_ref->bsp_reference = bsp_reference;
		bsp_ref->first_sector_index = NONE;
		bsp_ref->last_sector_index = NONE;
		bsp_ref->node_index = node_index;
	}

	bounds->valid = true;

	for (vertex_index = 0; vertex_index < bsp->vertices.count; vertex_index++)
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

	for (edge_index = 0; edge_index < bsp->edges.count; edge_index++)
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
		if (cut_out_policy)
		{
			new_link->deleted = true;
		}
	}

	for (surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
		long sector_index;

		match_assert(THIS_FILE, 369, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));

		sector_index = create_sector(surface_index);
		if (sector_index != NONE)
		{
			sector_constructor *new_sector = sector_constructor_get(sector_index);
			real_plane3d collision_plane;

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

	return true;
}

/* Tests the sphere against the bounding box of the sector. */
static bool quick_sphere_sector_intersection(real_point3d const *center, real radius, long sector_index)
{
	sector_link_iterator iterator;
	real x0 = k_real_max;
	real x1 = -k_real_max;
	real y0 = k_real_max;
	real y1 = -k_real_max;
	real z0 = k_real_max;
	real z1 = -k_real_max;

	sector_link_iterator_new(&iterator, sector_index, NONE);

	while (sector_link_iterator_next(&iterator))
	{
		sector_vertex *vertex = vertex_constructor_get(iterator.vertex_index);

		x0 = MIN(x0, vertex->point.x);
		x1 = MAX(x1, vertex->point.x);
		y0 = MIN(y0, vertex->point.y);
		y1 = MAX(y1, vertex->point.y);
		z0 = MIN(z0, vertex->point.z);
		z1 = MAX(z1, vertex->point.z);
	}

	if (center->x + radius + 0.1f < x0 || center->x - radius - 0.1f > x1 ||
		center->y + radius + 0.1f < y0 || center->y - radius - 0.1f > y1 ||
		center->z + radius + 0.1f < z0 || center->z - radius - 0.1f > z1)
	{
		return false;
	}

	return true;
}

/* Cuts the sectors of the structure where the sectors of environment objects go through them. */
bool generate_intersection_links(scenario *scenario, short structure_bsp_index, long const *object_indices, long object_count)
{
	char buffer[70];
	short index;

	progress_new(csnzprintf(buffer, sizeof(buffer), "PATHFINDING: Bsp %i: Stitching in pathfindable environment objects", structure_bsp_index));

	for (index = 0; index < object_count; index++)
	{
		long environment_object_index = index;
		long first_sector;
		long last_sector;

		progress_update(environment_object_index, object_count);

		first_sector = g_environment_object_first_sector_index[environment_object_index];
		last_sector = g_environment_object_last_sector_index[environment_object_index];

		if (first_sector != NONE && last_sector != NONE && g_environment_object_used[index] &&
			!environment_object_is_machine(scenario, environment_object_index))
		{
			long sector_count = global_num_sectors;
			long sector_index;

			match_assert(THIS_FILE, 686, g_sector_array.count == global_num_sectors);

			for (sector_index = 0; sector_index < sector_count; sector_index++)
			{
				sector_constructor *sector = sector_constructor_get(sector_index);
				real_point3d center;
				real radius;

				if ((sector_index < first_sector || TEST_BIT(sector->flags, _sector_source_environment)) &&
					environment_object_get_bounding_sphere(scenario, index, object_indices, &center, &radius) &&
					quick_sphere_sector_intersection(&center, radius, sector_index) &&
					(!g_ignore_two_sided_ceilings || !sector->two_sided_ceiling))
				{
					long first_new_sector_index = global_num_sectors;
					long object_sector_index;

					for (object_sector_index = first_sector; object_sector_index <= last_sector; object_sector_index++)
					{
						sector_constructor *sector1 = sector_constructor_get(object_sector_index);
						sector_constructor *sector2 = sector_constructor_get(sector_index);
						bool make_hints;
						long new_sector_count;
						long new_sector_index;

						match_assert(THIS_FILE, 737, !TEST_BIT(sector1->flags, _sector_source_environment));

						if ((!TEST_BIT(sector1->flags, _sector_floor) && !TEST_BIT(sector2->flags, _sector_floor)) || (g_ignore_two_sided_ceilings && sector1->two_sided_ceiling))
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
						match_assert(THIS_FILE, 772, g_sector_array.count == global_num_sectors);

						/* the sector itself, then the sectors that were cut from it */
						for (new_sector_index = sector_index; new_sector_index < new_sector_count; new_sector_index++)
						{
							sectors_generate_intersection(object_sector_index, new_sector_index, index, make_hints, false);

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
	}

done:
	progress_done();

	return true;
}

bool sectors_generate_intersection(long sector1_index, long sector2_index, short object_index, bool make_hints, bool crouchable)
{
	real_point3d intersection_point1;
	real_point3d intersection_point2;
	bool sector1_edge1 = false;
	bool sector1_edge2 = false;
	bool sector2_edge1 = false;
	bool sector2_edge2 = false;
	long incident_link_sector1_index;
	long incident_link_sector2_index;
	short incident_link_count_sector1;
	short incident_link_count_sector2;
	sector_constructor *sector1;
	sector_constructor *sector2;
	real_vector3d normal_vector1;
	real_vector3d normal_vector2;
	real_vector3d const *normal1 = &normal_vector1;
	real_vector3d const *normal2 = &normal_vector2;
	bool result;

	if (g_debug_intersection_sector1_index != NONE && g_debug_intersection_sector2_index != NONE &&
		g_debug_intersection_sector1_index == sector1_index && g_debug_intersection_sector2_index == sector2_index)
	{
		debug_break();
	}

	sector1 = sector_constructor_get(sector1_index);
	sector2 = sector_constructor_get(sector2_index);
	normal_vector1 = sector1->normal;
	normal_vector2 = sector2->normal;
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
		if (TEST_BIT(sector_constructor_get(sector2_index)->flags, _sector_source_environment))
		{
			real_vector3d cutting_normal;
			real_vector3d vector;
			real_plane3d cutting_plane;
			long new_link_index2;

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
			sector_vertex *vertex1 = vertex_constructor_get(vertex1_index);
			sector_vertex *vertex2 = vertex_constructor_get(vertex2_index);
			long new_link_index2;
			link_constructor *link;
			real_vector3d left_vector;
			real_vector3d link_direction;
			real cross_size;
			real direction;
			bool reversed;
			long hint_index;

			vertex1->point = intersection_point1;
			vertex2->point = intersection_point2;

			new_link_index2 = create_link(vertex1_index);
			link = link_constructor_get(new_link_index2);
			link->index = vertex1_index;
			link->index2 = vertex2_index;
			link->links[0] = NONE;
			link->links[1] = NONE;
			SET_FLAG(link->flags, _sector_link_environment_edge, false);
			SET_FLAG(link->flags, _sector_link_intersection_edge, true);
			SET_FLAG(link->flags, _sector_link_both_sectors_walkable, true);
			SET_FLAG(link->flags, _sector_link_magic_hanging_link, true);

			vector_from_points3d(&intersection_point1, &intersection_point2, &link_direction);
			normalize3d(&link_direction);
			cross_product3d(normal1, &link_direction, &left_vector);
			cross_size = normalize3d(&left_vector);
			match_assert(THIS_FILE, 967, cross_size > 1.0e-4);

			direction = dot_product3d(&left_vector, normal2);
			if (fabs(direction) < 0.0001)
			{
				real_point3d centroid1;
				real_point3d centroid2;

				sector_centroid(sector1_index, &centroid1);
				sector_centroid(sector2_index, &centroid2);
				reversed = dot_product3d(&left_vector, (real_vector3d *)&centroid2) > dot_product3d(&left_vector, (real_vector3d *)&centroid1);
			}
			else
			{
				reversed = direction < 0.0f;
			}

			link = link_constructor_get(new_link_index2);
			if (!reversed)
			{
				link->sectors[0] = sector1_index;
				link->sectors[1] = sector2_index;
			}
			else
			{
				link->sectors[0] = sector2_index;
				link->sectors[1] = sector1_index;
			}

			hint_index = create_hint();
			if (hint_index != NONE)
			{
				hint_constructor *hint = hint_constructor_get(hint_index);

				hint->type = _hint_type_intersection;
				hint->intersection.links.link_index = link->sectors[1];
				hint->intersection.link_vector = link_direction;
				hint->next_hint_index = NONE;
				link->hint_index = hint_index;
			}
		}
	}
	else
	{
		real best_dot = -1.0f;
		long next_link_index = incident_link_sector2_index;
		short link_count;

		match_assert(THIS_FILE, 1032, incident_link_count_sector2 > 0);

		for (link_count = 0; link_count < incident_link_count_sector2; link_count++)
		{
			long this_link_index = next_link_index;
			link_constructor *link = link_constructor_get(this_link_index);
			bool link_reversed = link->sectors[1] == sector2_index;
			real_vector3d vector;
			real_vector3d left_vector;
			real direction;
			bool reversed;

			next_link_index = link->links[link_reversed];
			match_assert(THIS_FILE, 1045, (link_count==0) || (this_link_index != incident_link_sector2_index));

			vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &vector);
			cross_product3d(normal2, &vector, &left_vector);
			normalize3d(&left_vector);

			if (incident_link_sector1_index != NONE)
			{
				link_constructor *incident_link;
				real_vector3d other_vector;
				real_vector3d internal_vector1;
				real_vector3d internal_vector2;
				real dot;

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
				if (incident_link->sectors[1] == sector1_index)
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
	SET_FLAG(link->flags, _sector_link_crouchable, crouchable);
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
	link_constructor *first_link = link_constructor_get(link_index);
	long first_broken_link_index = NONE;
	long last_broken_link_index = NONE;
	bool success = true;
	sector_link_iterator iterator;
	real_vector3d link_direction;
	real_vector3d intersection_direction;
	short link_number;

	if (first_link->sectors[1] != sector_index)
	{
		vector_from_points3d(&vertex_constructor_get(first_link->index)->point, &vertex_constructor_get(first_link->index2)->point, &link_direction);
	}
	else
	{
		vector_from_points3d(&vertex_constructor_get(first_link->index2)->point, &vertex_constructor_get(first_link->index)->point, &link_direction);
	}

	if (dot_product3d(&link_direction, (real_vector3d *)intersection_point1) > dot_product3d(&link_direction, (real_vector3d *)intersection_point2))
	{
		real_point3d *temp_point;
		bool temp_bounded;

		temp_point = intersection_point1;
		intersection_point1 = intersection_point2;
		intersection_point2 = temp_point;

		temp_bounded = point1_bounded;
		point1_bounded = point2_bounded;
		point2_bounded = temp_bounded;
	}

	vector_from_points3d(intersection_point1, intersection_point2, &intersection_direction);

	sector_link_iterator_new(&iterator, sector_index, link_index);
	for (link_number = 0; link_number < link_count; link_number++)
	{
		link_constructor *link = sector_link_iterator_next(&iterator);
		bool reversed;
		real_plane3d plane;
		real length;
		real t1;
		real t2;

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
						link = link_constructor_get(link_index);
						if (link->hint_index != NONE)
						{
							link_constructor_get(new_new_link_index)->hint_index = link->hint_index;
							link->hint_index = NONE;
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
						link = link_constructor_get(link_index);
						if (link->hint_index != NONE)
						{
							link_constructor_get(new_new_link_index)->hint_index = link->hint_index;
							link->hint_index = NONE;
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

static real point_to_line_segment_distance_squared3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height)
{
	if (magnitude_squared3d(height) > k_real_epsilon)
	{
		real_vector3d v;
		real t;

		match_assert(THIS_FILE, 3580, magnitude_squared3d(height) > 0.f);

		vector_from_points3d(base, point, &v);
		t = dot_product3d(&v, height) / magnitude_squared3d(height);

		if (t < 0.0f)
		{
			return distance_squared3d(point, base);
		}
		if (t > 1.0f)
		{
			real_point3d end;

			add_vectors3d((real_vector3d *)base, height, (real_vector3d *)&end);
			return distance_squared3d(point, &end);
		}

		point_from_line3d((real_point3d *)&v, height, -PIN(t, 0.0f, 1.0f), (real_point3d *)&v);
		return magnitude_squared3d(&v);
	}

	return distance_squared3d(point, base);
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
	long link_index;

	for (link_index = 0; link_index < link_count; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);
		long next_hint_index = link->hint_index;

		while (next_hint_index != NONE)
		{
			hint_constructor *hint0 = hint_constructor_get(next_hint_index);
			long hint_index = next_hint_index;

			next_hint_index = hint0->next_hint_index;

			if (TEST_FLAG(link->flags, _sector_link_intersection_edge))
			{
				bool reversed = false;
				real_vector3d link_direction;

				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				normalize3d(&link_direction);
				if (dot_product3d(&link_direction, &hint0->intersection.link_vector) < 0.0f)
				{
					reverse_link(link);
					reversed = true;
				}

				long sector_index0 = link->sectors[0];
				long sector_index1 = hint0->intersection.links.link_index;
				sector_constructor *sector0 = sector_constructor_get(sector_index0);
				sector_constructor *sector1 = sector_constructor_get(sector_index1);

				match_assert(THIS_FILE, 1592, _hint_type_intersection == hint0->type);

				long new_hint_index = create_hint();

				if (new_hint_index != NONE)
				{
					hint_constructor *hint1;
					long new_link_index;
					link_constructor *new_link;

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

					match_assert(THIS_FILE, 1624, new_link->sectors[0] == sector_index0);
					SET_FLAG(new_link->flags, _sector_link_environment_edge, false);
					new_link->hint_index = NONE;
					new_link->links[0] = link_index;
					new_link->links[1] = NONE;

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
						real_vector3d normal = sector_constructor_get(sector_index1)->normal;
						real_vector3d temp;
						real_vector3d internal_vector;
						real_plane3d special_plane;
						sector_link_iterator iterator;
						link_constructor *other_link;
						long vertex_index1 = new_link->index2;
						long vertex_index0 = new_link->index;
						real distance1 = 0.01f;
						real distance0 = 0.01f;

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

							if (end_distance * start_distance < 0.0f ||
								(fabs(start_distance) < k_real_epsilon && fabs(end_distance) > k_real_epsilon) ||
								(fabs(end_distance) < k_real_epsilon && fabs(start_distance) > k_real_epsilon))
							{
								real_plane3d plane;
								real_plane3d *link_plane = &plane;
								real distance;

								vector_from_points3d(start, end, &temp);
								cross_product3d(&normal, &temp, &internal_vector);
								normalize3d(&internal_vector);
								plane3d_from_point_and_normal(link_plane, start, &internal_vector);

								distance = fabs(plane3d_distance_to_point(link_plane, &vertex_constructor_get(vertex_index1)->point));
								if (distance < distance1)
								{
									distance1 = distance;
									hint1->intersection.links.adjacent_object_links[1] = iterator.link_index;
								}

								distance = fabs(plane3d_distance_to_point(link_plane, &vertex_constructor_get(vertex_index0)->point));
								if (distance < distance0)
								{
									distance0 = distance;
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
			environment_object_placed_in_bsp(scenario, (short)index, bsp_index))
		{
			e_object_type type = environment_object_get_type(scenario, (short)index);
			short placement_index = environment_object_get_placement_index(scenario, (short)index);
			s_scenario_object *scenario_object = environment_object_get_scenario_object(scenario, (short)index);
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
					error(_error_silent, "AI ERROR: Failed to create new object %s for pathfinding generation", environment_object_get_name(scenario, (short)index));
				}
			}
		}
	}
}

/* Machines are stitched into the sectors only at the start of their path. */
bool environment_objects_pathfinding_possible(scenario *scenario, short bsp_index)
{
	long object_indices[k_maximum_runtime_environment_objects];
	short object_count = (short)find_runtime_environment_objects(scenario, object_indices, k_maximum_runtime_environment_objects);

	bool possible = true;

	for (short environment_object_index = 0; environment_object_index < object_count; environment_object_index++)
	{
		long index = environment_object_index;
		long object_index = object_indices[index];

		if (object_index != NONE && object_get_type(object_index) == _object_type_machine &&
			environment_object_placed_in_bsp(scenario, index, bsp_index))
		{
			machine_datum *machine = (machine_datum *)object_get_and_verify_type(object_index, _object_mask_machine);

			if (machine->device.position != 0.0f)
			{
				error(_error_silent, "AI ERROR: Pathfindable machine must be in 0 position to generate pathfinding! (try resetting your map)");
				possible = false;
				break;
			}
		}
	}

	return possible;
}

static bool environment_object_bsp_iterator_new(long definition_index, collision_model_bsp_iterator *iterator)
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
bool test_environment_object(scenario *scenario, short index, long runtime_object_index, long bsp_index, short *policy_out, collision_model_bsp_iterator *iterator)
{
	bool valid = false;
	short policy = _pathfinding_policy_none;
	short type = environment_object_get_type(scenario, index);
	short placement_index = environment_object_get_placement_index(scenario, index);

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, index))
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();

		valid = true;
		match_assert(THIS_FILE, 2059, (placement_index >= 0) && (placement_index < structure_bsp->instanced_geometry_instances.count));

		structure_instanced_geometry_instance *poop = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, placement_index, structure_instanced_geometry_instance);

		match_assert(THIS_FILE, 2062, (poop->definition_block_index >= 0) && (poop->definition_block_index < structure_bsp->instanced_geometry_definitions.count));

		collision_bsp *bsp = &TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, poop->definition_block_index, structure_instanced_geometry_definition)->bsp;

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
					if (TEST_BIT(TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface)->flags, _collision_surface_invalid_bit))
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
			policy = scenery_pathfinding_policy(object->definition_index, TAG_BLOCK_GET_ELEMENT(&scenario->scenery, placement_index, s_scenario_scenery));
		}
		else if (type == _object_type_machine)
		{
			policy = machine_pathfinding_policy(object->definition_index, TAG_BLOCK_GET_ELEMENT(&scenario->machines, placement_index, s_scenario_machine));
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
				error(_error_category_design, _error_silent, "AI WARNING: %s has open edges and will NOT GENERATE PATHFINDING", environment_object_get_name(scenario, index));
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
bool environment_object_placed_in_bsp(scenario *scenario, short index, short bsp_index)
{
	bool placed = false;
	s_scenario_object *scenario_object = environment_object_get_scenario_object(scenario, index);

	if (scenario_object && scenario_object->header.palette_entry_index != NONE)
	{
		switch (get_runtime_object_placement_policy(scenario_object))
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
		short placement_index = environment_object_get_placement_index(scenario, index);
		short policy = _pathfinding_policy_none;

		switch (environment_object_get_type(scenario, index))
		{
		case _object_type_scenery:
		{
			s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, placement_index, s_scenario_scenery);

			if (scenario_object->header.palette_entry_index >= 0 && scenario_object->header.palette_entry_index < scenario->scenery_palette.count)
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

				policy = scenery_pathfinding_policy(palette_entry->reference.index, scenery);
			}
			break;
		}
		case _object_type_machine:
		{
			s_scenario_machine *machine = TAG_BLOCK_GET_ELEMENT(&scenario->machines, placement_index, s_scenario_machine);

			if (scenario_object->header.palette_entry_index >= 0 && scenario_object->header.palette_entry_index < scenario->machine_palette.count)
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->machine_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

				policy = machine_pathfinding_policy(palette_entry->reference.index, machine);
			}
			break;
		}
		}

		placed = policy == _pathfinding_policy_cut_out || policy == _pathfinding_policy_static;
	}

	return placed;
}

static bool environment_object_get_bounding_sphere(scenario *scenario, short index, long const *object_indices, real_point3d *center, real *radius)
{
	bool success;

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, index))
	{
		structure_bsp *bsp = global_structure_bsp_get();
		short placement_index = environment_object_get_placement_index(scenario, index);
		structure_instanced_geometry_instance *poop = TAG_BLOCK_GET_ELEMENT(&bsp->instanced_geometry_instances, placement_index, structure_instanced_geometry_instance);

		*center = poop->world_bounding_sphere_center;
		*radius = poop->world_bounding_sphere_radius;
		success = true;
	}
	else
	{
		short eo_index = index;
		long object_index;

		match_assert(THIS_FILE, 2402, ENVIRONMENT_OBJECT_IS_OBJECT(scenario, eo_index));

		object_index = object_indices[eo_index];
		if (object_index != NONE)
		{
			success = true;

			if (center && radius)
			{
				object_get_bounding_sphere(object_index, center, radius);
			}
		}
		else
		{
			success = false;
		}
	}

	return success;
}

static inline bool environment_object_index_is_machine(scenario *scenario, short index)
{
	long scenery_count = scenario->scenery.count;

	return index >= scenery_count && index < scenario->machines.count + scenery_count;
}

/* Stores in the scenario, or for instanced geometry in the pathfinding data, which reference belongs to an environment object. */
static void environment_object_set_pathfinding_ref_index(scenario *scenario, short index, pathfinding_data *pf_data, short object_ref_index)
{
	short placement_index = environment_object_get_placement_index(scenario, index);

	if (ENVIRONMENT_OBJECT_IS_POOP(scenario, index))
	{
		match_assert(THIS_FILE, 2156, (placement_index >= 0) && (placement_index < pf_data->instanced_geometry_refs.count));
		TAG_BLOCK_GET_ELEMENT(&pf_data->instanced_geometry_refs, placement_index, instanced_geometry_reference)->environment_object_index = object_ref_index;
	}
	else if (ENVIRONMENT_OBJECT_TYPE(scenario, index) == _object_type_scenery)
	{
		s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, placement_index, s_scenario_scenery);

		if (scenery->scenery.pathfinding_object_indices.count <= global_structure_bsp_index)
		{
			if (object_ref_index == NONE)
			{
				return;
			}

			short bsp_index = (short)scenery->scenery.pathfinding_object_indices.count;

			if (!tag_block_resize(&scenery->scenery.pathfinding_object_indices, global_structure_bsp_index + 1))
			{
				return;
			}

			for (; bsp_index < scenery->scenery.pathfinding_object_indices.count; bsp_index++)
			{
				pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&scenery->scenery.pathfinding_object_indices, bsp_index, pathfinding_object_index_list);

				element->bsp_index = NONE;
				element->pathfinding_object_index = NONE;
			}
		}

		pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&scenery->scenery.pathfinding_object_indices, global_structure_bsp_index, pathfinding_object_index_list);

		element->bsp_index = global_structure_bsp_index;
		element->pathfinding_object_index = object_ref_index;
	}
	else if (environment_object_index_is_machine(scenario, index))
	{
		s_scenario_machine *machine = TAG_BLOCK_GET_ELEMENT(&scenario->machines, placement_index, s_scenario_machine);

		if (machine->machine.pathfinding_object_indices.count <= global_structure_bsp_index)
		{
			if (object_ref_index == NONE)
			{
				return;
			}

			short bsp_index = (short)machine->machine.pathfinding_object_indices.count;

			if (!tag_block_resize(&machine->machine.pathfinding_object_indices, global_structure_bsp_index + 1))
			{
				return;
			}

			for (; bsp_index < machine->machine.pathfinding_object_indices.count; bsp_index++)
			{
				pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&machine->machine.pathfinding_object_indices, bsp_index, pathfinding_object_index_list);

				element->bsp_index = NONE;
				element->pathfinding_object_index = NONE;
			}
		}

		pathfinding_object_index_list *element = TAG_BLOCK_GET_ELEMENT(&machine->machine.pathfinding_object_indices, global_structure_bsp_index, pathfinding_object_index_list);

		element->bsp_index = global_structure_bsp_index;
		element->pathfinding_object_index = object_ref_index;
	}
}

s_scenario_object *environment_object_get_scenario_object(scenario *scenario, short index)
{
	short placement_index = environment_object_get_placement_index(scenario, index);
	s_scenario_object *scenario_object = NULL;

	switch (environment_object_get_type(scenario, index))
	{
	case _object_type_scenery:
		scenario_object = (s_scenario_object *)TAG_BLOCK_GET_ELEMENT(&scenario->scenery, placement_index, s_scenario_scenery);
		break;
	case _object_type_machine:
		scenario_object = (s_scenario_object *)TAG_BLOCK_GET_ELEMENT(&scenario->machines, placement_index, s_scenario_machine);
		break;
	}

	return scenario_object;
}

/* The name stays unset for instanced geometry, as in the original. */
char const *environment_object_get_name(scenario *scenario, short index)
{
	short placement_index = environment_object_get_placement_index(scenario, index);
	scenario_object_palette_entry *palette_entry = NULL;
	char const *name;

	switch (environment_object_get_type(scenario, index))
	{
	case _object_type_scenery:
		palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, TAG_BLOCK_GET_ELEMENT(&scenario->scenery, placement_index, s_scenario_scenery)->header.palette_entry_index, scenario_object_palette_entry);
		break;
	case _object_type_machine:
		palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->machine_palette, TAG_BLOCK_GET_ELEMENT(&scenario->machines, placement_index, s_scenario_machine)->header.palette_entry_index, scenario_object_palette_entry);
		break;
	}

	if (palette_entry)
	{
		name = palette_entry->reference.name;
	}

	return name;
}

void test_link(pathfinding_data *pf_data, long link_index)
{
	link_constructor *link = link_constructor_get(link_index);
	sector_vertex *vertex0 = vertex_constructor_get(link->index);
	sector_vertex *vertex1 = vertex_constructor_get(link->index2);
}

bool test_collinearity(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2)
{
	bool collinear = false;
	real_vector3d v1;
	real_vector3d v2;
	real_vector3d cross;

	vector_from_points3d(point0, point1, &v1);
	vector_from_points3d(point1, point2, &v2);
	normalize3d(&v1);
	normalize3d(&v2);

	if (magnitude3d(cross_product3d(&v1, &v2, &cross)) < 0.06 && dot_product3d(&v1, &v2) > 0.0f)
	{
		collinear = true;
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
	link_constructor *link;
	bool reversed;
	long ccw_vertex_index;
	long cw_vertex_index;
	long previous_link_index;
	link_constructor *previous_link;
	long next_link_index;
	sector_vertex *vertex;
	sector_constructor *cap_sector;
	link_constructor *link1;
	link_constructor *link2;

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
	link2->sectors[1] = cap_sector_index;
	link2->sectors[0] = sector_index;
	link2->flags = 0;
	SET_FLAG(link2->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));
	link->links[reversed] = link2_index;

	link1->index = cw_vertex_index;
	link1->index2 = vertex_index;
	link1->links[1] = link_index;
	link1->sectors[1] = cap_sector_index;
	link1->links[0] = link2_index;
	link1->sectors[0] = sector_index;
	link1->flags = 0;
	SET_FLAG(link1->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));

	bool previous_reversed = previous_link->sectors[1] == sector_index;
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
	bool temptemp;
	long start_vertex_index = NONE;
	long end_vertex_index = NONE;
	real min_extent = -REAL_MAX;
	real max_extent = REAL_MAX;
	bool break_start = false;
	bool break_end = false;
	real_point3d start_intersection;
	real_point3d end_intersection;
	sector_constructor *sector = sector_constructor_get(sector_index);
	real_point3d anchor = *intersection_point1;
	real_vector3d vector;
	long link1_index;
	long link2_index;
	sector_link_iterator iterator;
	link_constructor *link;

	vector_from_points3d(intersection_point1, intersection_point2, &vector);
	normalize3d(&vector);

	link1_index = NONE;
	link2_index = NONE;
	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		real old_t_start = min_extent;
		real old_t_end = max_extent;
		short clip = clip_line_against_link(&anchor, &vector, sector, link, normal, &min_extent, &max_extent, &temptemp);

		if (clip == _clip_line_start || clip == _clip_line_touches_start)
		{
			if (min_extent > old_t_start || link1_index == NONE)
			{
				real_point3d intersection_point;
				real_vector3d link_direction;
				real length;
				real distance;

				point_from_line3d(&anchor, &vector, min_extent, &intersection_point);
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				length = normalize3d(&link_direction);
				real start = dot_product3d(&link_direction, (real_vector3d *)&vertex_constructor_get(link->index)->point);
				distance = dot_product3d(&link_direction, (real_vector3d *)&intersection_point) - start;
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
				real_point3d intersection_point;
				real_vector3d link_direction;
				real length;
				real distance;

				point_from_line3d(&anchor, &vector, max_extent, &intersection_point);
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				length = normalize3d(&link_direction);
				real start = dot_product3d(&link_direction, (real_vector3d *)&vertex_constructor_get(link->index)->point);
				distance = dot_product3d(&link_direction, (real_vector3d *)&intersection_point) - start;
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

	if (link1_index != NONE && link2_index != NONE)
	{
		real_vector3d direction;
		real_vector3d *split_vector = &direction;
		real_vector3d left_vector;
		link_constructor *links[2];

		point_from_line3d(&anchor, &vector, min_extent, &start_intersection);
		point_from_line3d(&anchor, &vector, max_extent, &end_intersection);

		links[0] = link_constructor_get(link1_index);
		if (distance3d(&start_intersection, &vertex_constructor_get(links[0]->index)->point) < VERTEX_WELD_DISTANCE)
		{
			start_vertex_index = links[0]->index;
		}
		else if (distance3d(&start_intersection, &vertex_constructor_get(links[0]->index2)->point) < VERTEX_WELD_DISTANCE)
		{
			start_vertex_index = links[0]->index2;
		}

		links[1] = link_constructor_get(link2_index);
		if (distance3d(&end_intersection, &vertex_constructor_get(links[1]->index)->point) < VERTEX_WELD_DISTANCE)
		{
			end_vertex_index = links[1]->index;
		}
		else if (distance3d(&end_intersection, &vertex_constructor_get(links[1]->index2)->point) < VERTEX_WELD_DISTANCE)
		{
			end_vertex_index = links[1]->index2;
		}

		match_assert(THIS_FILE, 2681, fabs(plane3d_distance_to_point(cutting_plane, &start_intersection)) < POINT_ON_PLANE_EPSILON);
		match_assert(THIS_FILE, 2682, fabs(plane3d_distance_to_point(cutting_plane, &end_intersection)) < POINT_ON_PLANE_EPSILON);

		if (start_vertex_index != NONE && get_ccw_vertex(link1_index, sector) != start_vertex_index)
		{
			link1_index = cw_link(link1_index, sector_index);
		}
		if (end_vertex_index != NONE && get_ccw_vertex(link2_index, sector) != end_vertex_index)
		{
			link2_index = cw_link(link2_index, sector_index);
		}

		vector_from_points3d(&start_intersection, &end_intersection, split_vector);
		normalize3d(split_vector);

		/* the new sector is on the front of the cutting plane */
		cross_product3d(normal, split_vector, &left_vector);
		real dot = dot_product3d(&left_vector, &cutting_plane->n);
		if (dot < 0.0f)
		{
			real_point3d temp_point;
			long temp_index;

			scale_vector3d(split_vector, -1.0f, split_vector);

			temp_point = start_intersection;
			start_intersection = end_intersection;
			end_intersection = temp_point;

			temp_index = link1_index;
			link1_index = link2_index;
			link2_index = temp_index;

			temp_index = start_vertex_index;
			start_vertex_index = end_vertex_index;
			end_vertex_index = temp_index;
		}

		if (dot_product3d(split_vector, (real_vector3d *)intersection_point1) > dot_product3d(split_vector, (real_vector3d *)intersection_point2))
		{
			real_point3d *temp_point;
			bool temp_bounded;

			temp_bounded = point1_bounded;
			point1_bounded = point2_bounded;
			point2_bounded = temp_bounded;

			temp_point = intersection_point1;
			intersection_point1 = intersection_point2;
			intersection_point2 = temp_point;
		}

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);

		bool exists = link1_index == link2_index ||
			(start_vertex_index != NONE && end_vertex_index != NONE &&
			((links[0]->index == start_vertex_index && links[0]->index2 == end_vertex_index) ||
			(links[0]->index2 == start_vertex_index && links[0]->index == end_vertex_index) ||
			(links[1]->index == start_vertex_index && links[1]->index2 == end_vertex_index) ||
			(links[1]->index2 == start_vertex_index && links[1]->index == end_vertex_index)));
		if (exists)
		{
			if (ai_debug.pathfinding_generation_verbose)
			{
				error(_error_silent, "### ERROR: Tried to split a sector along an already existing link");
			}

			return false;
		}

		if (!point1_bounded)
		{
			real_vector3d vtemp;
			real_vector3d internal_vector;

			if (links[0]->sectors[1] == sector_index)
			{
				vector_from_points3d(&vertex_constructor_get(links[0]->index2)->point, &vertex_constructor_get(links[0]->index)->point, &vtemp);
			}
			else
			{
				vector_from_points3d(&vertex_constructor_get(links[0]->index)->point, &vertex_constructor_get(links[0]->index2)->point, &vtemp);
			}

			cross_product3d(normal, &vtemp, &internal_vector);
			if (magnitude3d(&internal_vector) > 0.001)
			{
				real_plane3d internal_plane;

				plane3d_from_point_and_normal(&internal_plane, &vertex_constructor_get(links[0]->index)->point, &internal_vector);

				if (ai_debug.pathfinding_generation_verbose &&
					(plane3d_distance_to_point(&internal_plane, intersection_point1) <= 0.0f || plane3d_distance_to_point(&internal_plane, intersection_point2) <= 0.0f))
				{
					error(_error_silent, "### Pathfinding generation ERROR: Intersection point outside of bounds of sector!");
				}
			}
		}
		else if (distance3d(&start_intersection, intersection_point1) > MAXIMUM_INTERSECTION_ERROR)
		{
			point1_bounded = false;
		}

		if (start_vertex_index == NONE)
		{
			if (point1_bounded)
			{
				if (!test_collinearity(&vertex_constructor_get(links[0]->index)->point, &start_intersection, &vertex_constructor_get(links[0]->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(links[0]->index)->point, &start_intersection, &vertex_constructor_get(links[0]->index2)->point);

					return false;
				}

				start_vertex_index = break_link(link1_index, &start_intersection, NULL);
				if (get_ccw_vertex(link1_index, sector) != start_vertex_index)
				{
					match_assert(THIS_FILE, 2829, get_cw_vertex(link1_index, sector) == start_vertex_index);
					link1_index = cw_link(link1_index, sector_index);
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

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		sector = sector_constructor_get(sector_index);
		match_assert(THIS_FILE, 2855, start_vertex_index != NONE);
		match_assert(THIS_FILE, 2856, get_ccw_vertex(link1_index, sector) == start_vertex_index);

		if (!point2_bounded)
		{
			real_vector3d vtemp;
			real_vector3d internal_vector;

			if (links[1]->sectors[1] == sector_index)
			{
				vector_from_points3d(&vertex_constructor_get(links[1]->index2)->point, &vertex_constructor_get(links[1]->index)->point, &vtemp);
			}
			else
			{
				vector_from_points3d(&vertex_constructor_get(links[1]->index)->point, &vertex_constructor_get(links[1]->index2)->point, &vtemp);
			}

			cross_product3d(normal, &vtemp, &internal_vector);
			if (magnitude3d(&internal_vector) > 0.001f)
			{
				real_plane3d internal_plane;

				plane3d_from_point_and_normal(&internal_plane, &vertex_constructor_get(links[1]->index)->point, &internal_vector);

				if (ai_debug.pathfinding_generation_verbose &&
					(plane3d_distance_to_point(&internal_plane, intersection_point1) <= 0.0f || plane3d_distance_to_point(&internal_plane, intersection_point2) <= 0.0f))
				{
					error(_error_silent, "### Pathfinding generation ERROR: Intersection point outside of bounds of sector!");
				}
			}
		}
		else if (distance3d(&end_intersection, intersection_point2) > MAXIMUM_INTERSECTION_ERROR)
		{
			point2_bounded = false;
		}

		if (end_vertex_index == NONE)
		{
			if (point2_bounded)
			{
				if (!test_collinearity(&vertex_constructor_get(links[1]->index)->point, &end_intersection, &vertex_constructor_get(links[1]->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(links[1]->index)->point, &end_intersection, &vertex_constructor_get(links[1]->index2)->point);

					return false;
				}

				end_vertex_index = break_link(link2_index, &end_intersection, NULL);
				if (get_ccw_vertex(link2_index, sector) != end_vertex_index)
				{
					match_assert(THIS_FILE, 2921, get_cw_vertex(link2_index, sector) == end_vertex_index);
					link2_index = cw_link(link2_index, sector_index);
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

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		sector = sector_constructor_get(sector_index);
		match_assert(THIS_FILE, 2946, end_vertex_index != NONE);
		match_assert(THIS_FILE, 2947, get_ccw_vertex(link2_index, sector) == end_vertex_index);

		long split_link_index = create_link(0);
		long new_sector_index = create_sector(sector->surface_index);
		link_constructor *split_link;
		sector_constructor *new_sector;
		long post_link1_index;
		long post_link2_index;
		long cur_link_index;

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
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
		match_assert(THIS_FILE, 2981, get_cw_vertex(post_link1_index, sector) == start_vertex_index);
		match_assert(THIS_FILE, 2982, get_cw_vertex(post_link2_index, sector) == end_vertex_index);

		set_ccw_link(link1_index, sector, split_link_index);
		split_link->links[1] = post_link1_index;
		split_link->links[0] = post_link2_index;
		set_ccw_link(link2_index, sector, split_link_index);
		sector->first_link_index = post_link2_index;

		cur_link_index = post_link1_index;
		do
		{
			link_constructor *cur_link = link_constructor_get(cur_link_index);
			bool rev = cur_link->sectors[1] == sector_index;

			match_assert(THIS_FILE, 3004, cur_link->sectors[rev]== sector_index);
			cur_link->sectors[rev] = new_sector_index;
			cur_link_index = cur_link->links[rev];
		}
		while (cur_link_index != split_link_index);

		if (break_start)
		{
			break_link(split_link_index, intersection_point1, NULL);
			split_link_index = get_ccw_link(split_link_index, sector_index);
		}
		if (break_end)
		{
			break_link(split_link_index, intersection_point2, NULL);
		}

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		split_link = link_constructor_get(split_link_index);

		if (new_link_index)
		{
			*new_link_index = split_link_index;
		}

		test_link(global_pathfinding_data, split_link_index);

		return true;
	}
	else if (ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "### WARNING: Was unable to find clip bounds for sector splitting");
	}

	return false;
}
#endif
