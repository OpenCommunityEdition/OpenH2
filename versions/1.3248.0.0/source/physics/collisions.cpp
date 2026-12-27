#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/crates.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_instanced_geometry.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\collisions.cpp"

#define M_SQRT1_2 0.70710678118654752440f
#define M_SQRT1_3 0.57735026918962576451f

/* 40 degrees */
#define MINIMUM_FIXED_PILL_GROUND_NORMAL_K 0.76604444f

/* s_object_cluster_payload.object_collision_cull_flags */
enum
{
	_object_collision_cull_hidden_bit = 0,
	_object_collision_cull_cinematic_bit,
	_object_collision_cull_non_pathfindable_bit,
	_object_collision_cull_non_prt_bit,
	_object_collision_cull_dead_bipeds_bit,
	_object_collision_cull_passthrough_bipeds_bit,
	_object_collision_cull_non_aoe_blocking_crates_bit,

	k_object_collision_cull_flags_count
};

/* ---------- macros */

#define vector_intersects_sphere(point, vector, center, radius) fast_vector_intersects_sphere(point, vector, center, (radius))

#define COLLISION_LOG_USAGE(function) \
	do \
	{ \
		if (global_collision_log_enable) \
		{ \
			collision_log_usage(function); \
		} \
	} while (0)
#define COLLISION_LOG_START_TIME() \
	if (global_collision_log_enable) \
	{ \
		collision_log_start_time(&collision_start_time); \
	}
#define COLLISION_LOG_END_TIME(function) \
	if (global_collision_log_enable) \
	{ \
		collision_log_end_time(function, collision_start_time); \
	}

/* ---------- prototypes */

bool instanced_geometry_test_point(long instanced_geometry_instance_index, unsigned long flags, real_point3d const *point);
bool test_instanced_geometry(long instanced_geometry_instance_index, structure_instanced_geometry_instance const *instanced_geometry_instance, structure_instanced_geometry_definition const *instanced_geometry_definition, unsigned long flags);
bool object_test_point(long object_index, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index);
bool test_object(long object_index, object_header_datum const *object_header, object_datum const *object, unsigned long flags, long first_ignore_object_index, long second_ignore_object_index);
bool object_test_point_internal(long object_index, bool early_rejection_success, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index);
void build_collision_result_from_bsp_result(collision_result *collision, collision_bsp_test_vector_result const *result, real_matrix4x3 const *transform);
void initialize_collision_result(collision_result *collision);
unsigned long build_bsp_flags_from_collision_flags(unsigned long flags);
void instanced_geometry_get_features_in_sphere(long instanced_geometry_instance_index, unsigned long flags, real_point3d const *center, real radius, real height, real width, collision_feature_list *features);
void object_get_features_in_sphere(long object_index, unsigned long flags, real_point3d const *center, real radius, real height, real width, long first_ignore_object_index, long second_ignore_object_index, collision_feature_list *features);
void collision_fix_pill_nudge_collision(unsigned long flags, real_point3d const *point, real_vector3d const *vector, long first_ignore_object_index, long second_ignore_object_index, collision_plane *collision);
word collision_compute_cull_flags(unsigned long flags);

bool object_test_vector_internal(long object_index, bool early_rejection_success, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, long first_ignore_object_index, long second_ignore_object_index, collision_result *collision);
__declspec(noinline) real normalize3d(real_vector3d *v);

/* ---------- globals */

bool debug_collision_object_payload_collision = true;
bool debug_collision_skip_instanced_geometry = false;
bool debug_collision_skip_objects = false;
bool debug_collision_skip_vectors = false;

/* ---------- code */

void initialize_collision_result(
	collision_result *collision)
{
	collision->type = _collision_result_none;
	collision->t = 1.0f;
	scenario_location_clear(&collision->start_location);
	scenario_location_clear(&collision->location);
	collision->fog_plane_index = NONE;
	collision->instanced_geometry_instance_index = NONE;
	collision->object_index = NONE;
	collision->bsp_reference = 0xCDCDCDCD;
}

void build_collision_result_from_bsp_result(
	collision_result *collision,
	collision_bsp_test_vector_result const *result,
	real_matrix4x3 const *transform)
{
	collision->t = result->t;

	if (transform)
	{
		matrix4x3_transform_plane(transform, result->plane, &collision->plane);
		if (result->plane_designator & k_bsp3d_plane_designator_back_flag)
		{
			plane3d_negate(&collision->plane, &collision->plane);
		}
	}
	else if (result->plane_designator & k_bsp3d_plane_designator_back_flag)
	{
		plane3d_negate(result->plane, &collision->plane);
	}
	else
	{
		collision->plane = *result->plane;
	}

	collision->leaf_index = result->leaf_index;
	collision->surface_index = result->surface_index;
	collision->plane_designator = result->plane_designator;
	collision->flags = result->flags;
	collision->breakable_surface_index = result->breakable_surface_index;
	collision->material_index = result->material_index;
}

unsigned long build_bsp_flags_from_collision_flags(
	unsigned long flags)
{
	unsigned long bsp_flags = 0;

	SET_FLAG(bsp_flags, _collision_bsp_test_front_facing_surfaces_bit, TEST_BIT(flags, _collision_test_front_facing_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_back_facing_surfaces_bit, TEST_BIT(flags, _collision_test_back_facing_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_two_sided_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_two_sided_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_invisible_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_invisible_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_breakable_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_breakable_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_allow_early_out_bit, TEST_BIT(flags, _collision_test_allow_early_out_bit));

	return bsp_flags;
}

bool instanced_geometry_test_point(long instanced_geometry_instance_index, unsigned long flags, real_point3d const *point)
{
	bool hit = false;
	structure_bsp *structure = global_structure_bsp_get();
	structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance const);
	structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition const);

	if (test_instanced_geometry(instanced_geometry_instance_index, instanced_geometry_instance, instanced_geometry_definition, flags) &&
		point_in_sphere(point, &instanced_geometry_instance->world_bounding_sphere_center, instanced_geometry_instance->world_bounding_sphere_radius))
	{
		real_point3d transformed_point;

		matrix4x3_inverse_transform_point(&instanced_geometry_instance->world_transform, point, &transformed_point);
		if (bsp3d_test_point(&instanced_geometry_definition->bsp.bsp3d, 0, &transformed_point) == NONE)
		{
			hit = true;
		}
	}

	return hit;
}

bool object_test_point(long object_index, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index)
{
	bool hit = false;

	if (!object_is_hidden(object_index) &&
		object_test_point_internal(object_index, false, flags, point, first_ignore_object_index, second_ignore_object_index))
	{
		hit = true;
	}

	return hit;
}

bool collision_test_point(unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index)
{
	bool collision = false;

	if (debug_collision_skip_instanced_geometry)
	{
		SET_BIT(flags, _collision_test_instanced_geometry_bit, false);
	}
	if (debug_collision_skip_objects)
	{
		SET_BIT(flags, _collision_test_objects_bit, false);
	}

	match_assert(THIS_FILE, 408, TEST_BIT(flags, _collision_test_structure_bit));

	long leaf_index = bsp3d_test_point(global_bsp3d_get(), 0, point);

	if (leaf_index == NONE)
	{
		collision = true;
	}
	else if (TEST_BIT(flags, _collision_test_media_bit) || TEST_BIT(flags, _collision_test_instanced_geometry_bit) || TEST_BIT(flags, _collision_test_objects_bit))
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 423, structure)->leaves, leaf_index, structure_leaf)->cluster_index;

		if (TEST_BIT(flags, _collision_test_media_bit) && !collision)
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 428, structure)->clusters, cluster_index, structure_cluster const);

			if (cluster->planar_fog_designator != NONE)
			{
				if (cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag)
				{
					s_structure_fog_plane const *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 434, structure)->fog_planes, cluster->planar_fog_designator & k_planar_fog_designator_index_mask, s_structure_fog_plane const);

					if (fog_plane->runtime_global_material_type.valid() && plane3d_distance_to_point(&fog_plane->plane, point) < 0.0f)
					{
						collision = true;
					}
				}
				else
				{
					s_scenario_planar_fog_palette_entry const *planar_fog = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 444, global_scenario_get())->planar_fog_palette, cluster->planar_fog_designator & k_planar_fog_designator_index_mask, s_scenario_planar_fog_palette_entry const);

					if (planar_fog->runtime_global_material_type.valid())
					{
						collision = true;
					}
				}
			}
		}

		if (TEST_BIT(flags, _collision_test_instanced_geometry_bit) && !collision)
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 457, structure)->clusters, cluster_index, structure_cluster const);

			for (long instance_bucket_index = 0; instance_bucket_index < cluster->instanced_geometry_indices.count; instance_bucket_index++)
			{
				long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 458, cluster)->instanced_geometry_indices, instance_bucket_index, short const);

				if (instanced_geometry_test_point(instance_index, flags, point))
				{
					collision = true;
					break;
				}
			}
		}

		if (TEST_BIT(flags, _collision_test_objects_bit) && !collision)
		{
			if (debug_collision_object_payload_collision)
			{
				s_object_cluster_payload const *payload = NULL;
				word cull_flags = collision_compute_cull_flags(flags);
				word type_flags = (flags & MASK(_collision_test_objects_last_type_bit + 1)) >> _collision_test_objects_first_type_bit;

				for (long state, object_index = cluster_get_first_collideable_object_and_payload(&state, cluster_index, &payload);
					object_index != NONE;
					object_index = cluster_get_next_collideable_object_and_payload(&state, &payload))
				{
					match_assert(THIS_FILE, 482, payload!=NULL);

					if (TEST_BIT(type_flags, payload->object_type) &&
						!(cull_flags & payload->object_collision_cull_flags) &&
						point_in_sphere(point, &payload->bounding_sphere_center, payload->bounding_sphere_radius) &&
						object_index != first_ignore_object_index &&
						object_index != second_ignore_object_index &&
						object_test_point_internal(object_index, true, flags, point, first_ignore_object_index, second_ignore_object_index))
					{
						collision = true;
						break;
					}
				}
			}
			else
			{
				for (long state, object_index = cluster_get_first_collideable_object(&state, cluster_index);
					object_index != NONE;
					object_index = cluster_get_next_collideable_object(&state))
				{
					if (object_test_point_internal(object_index, false, flags, point, first_ignore_object_index, second_ignore_object_index))
					{
						collision = true;
						break;
					}
				}
			}
		}
	}

	return collision;
}

bool collision_test_sphere(unsigned long flags, real_point3d const *center, real radius, long first_ignore_object_index, long second_ignore_object_index)
{
	collision_bsp_test_sphere_result result;

	if (bsp3d_test_point(global_bsp3d_get(), 0, center) == NONE ||
		collision_bsp_test_sphere(global_collision_bsp_get(), k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE), center, radius, &result))
	{
		return true;
	}

	return false;
}

bool instanced_geometry_test_vector_internal(
	long instanced_geometry_instance_index,
	unsigned long flags,
	unsigned long bsp_flags,
	real_point3d const *point,
	real_vector3d const *vector,
	collision_result *collision)
{
	bool hit = false;
	structure_bsp const *structure = global_structure_bsp_get();
	structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
	structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

	if (test_instanced_geometry(instanced_geometry_instance_index, instanced_geometry_instance, instanced_geometry_definition, flags) &&
		vector_intersects_sphere(point, vector, &instanced_geometry_instance->world_bounding_sphere_center, instanced_geometry_instance->world_bounding_sphere_radius))
	{
		real_matrix4x3 inverse_world_transform;
		real_point3d transformed_point;
		real_vector3d transformed_vector;
		collision_bsp_test_vector_result instance_result;

		matrix4x3_inverse(&instanced_geometry_instance->world_transform, &inverse_world_transform);
		matrix4x3_transform_point(&inverse_world_transform, point, &transformed_point);
		matrix4x3_transform_vector(&inverse_world_transform, vector, &transformed_vector);

		if (collision_bsp_test_vector(bsp_flags, &instanced_geometry_definition->bsp, k_maximum_breakable_surfaces_per_instanced_geometry_instance, breakable_surface_flags_get(instanced_geometry_instance_index), &transformed_point, &transformed_vector, collision->t, &instance_result))
		{
			collision->type = _collision_result_instanced_geometry;
			collision->global_material_type = instance_result.material_index != NONE ?
				TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 575, structure)->collision_materials, instance_result.material_index, structure_collision_material)->runtime_global_material_type :
				k_global_material_type_invalid;
			collision->fog_plane_index = NONE;
			collision->instanced_geometry_instance_index = instanced_geometry_instance_index;
			collision->object_index = NONE;
			build_collision_result_from_bsp_result(collision, &instance_result, &instanced_geometry_instance->world_transform);
			hit = true;
		}
	}

	return hit;
}

bool collision_test_vector_exit(
	collision_result const *previous_collision,
	real_point3d const *point,
	real_vector3d const *vector,
	collision_result *exit_collision)
{
	bool hit = false;

	initialize_collision_result(exit_collision);

	switch (previous_collision->type)
	{
	case _collision_result_structure:
		break;
	case _collision_result_media:
		break;
	case _collision_result_instanced_geometry:
		break;
	case _collision_result_object:
		{
			real_point3d p;
			real_vector3d v;
			collision_model_instance instance;
			collision_model_test_vector_result result;

			set_real_point3d(&p, point->x + vector->i, point->y + vector->j, point->z + vector->k);
			negate_vector3d(vector, &v);
			if (collision_model_instance_new(&instance, previous_collision->object_index) &&
				collision_model_test_vector(&instance, FLAG(_collision_bsp_test_front_facing_surfaces_bit), &p, &v, &result))
			{
				exit_collision->type = _collision_result_object;
				exit_collision->t = 1.0f - result.bsp_result.t;
				matrix4x3_transform_plane(&instance.matrices[result.node_index], result.bsp_result.plane, &exit_collision->plane);
				if (result.bsp_result.plane_designator & k_bsp3d_plane_designator_back_flag)
				{
					plane3d_negate(&exit_collision->plane, &exit_collision->plane);
				}
				exit_collision->global_material_type = object_get_material(instance.object_index, result.bsp_result.material_index);
				exit_collision->fog_plane_index = NONE;
				exit_collision->instanced_geometry_instance_index = NONE;
				exit_collision->object_index = previous_collision->object_index;
				exit_collision->region_index = result.region_index;
				exit_collision->node_index = result.node_index;
				exit_collision->bsp_reference = result.bsp_reference;
				exit_collision->surface_index = result.bsp_result.surface_index;
				exit_collision->plane_designator = result.bsp_result.plane_designator;
				exit_collision->flags = result.bsp_result.flags;
				exit_collision->breakable_surface_index = result.bsp_result.breakable_surface_index;
				exit_collision->material_index = result.bsp_result.material_index;
				hit = true;
			}
		}
		break;
	}

	point_from_line3d(point, vector, exit_collision->t, &exit_collision->point);
	scenario_location_from_point(&exit_collision->location, &exit_collision->point);

	return hit;
}

bool collision_test_line_exit(
	collision_result const *previous_collision,
	real_point3d const *point0,
	real_point3d const *point1,
	collision_result *exit_collision)
{
	real_vector3d vector;

	vector_from_points3d(point0, point1, &vector);

	return collision_test_vector_exit(previous_collision, point0, &vector, exit_collision);
}

bool collision_get_features_in_sphere(
	unsigned long flags,
	real_point3d const *center,
	real radius,
	real height,
	real width,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_feature_list *features)
{
	if (debug_collision_skip_instanced_geometry)
	{
		SET_BIT(flags, _collision_test_instanced_geometry_bit, false);
	}
	if (debug_collision_skip_objects)
	{
		SET_BIT(flags, _collision_test_objects_bit, false);
	}

	collision_features_new(features);

	if (TEST_BIT(flags, _collision_test_structure_bit) ||
		TEST_BIT(flags, _collision_test_instanced_geometry_bit) ||
		TEST_BIT(flags, _collision_test_objects_bit))
	{
		structure_bsp const *structure = global_structure_bsp_get();
		collision_bsp *bsp = global_collision_bsp_get();
		collision_bsp_test_sphere_result structure_result;

		radius += 0.0625f;

		if (collision_bsp_test_sphere(bsp, k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE), center, radius, &structure_result) &&
			TEST_BIT(flags, _collision_test_structure_bit))
		{
			collision_bsp_get_features_in_sphere(bsp, &structure_result, NULL, height, width, NONE, NONE, features);
		}

		if (structure_result.leaf_count > 0 && TEST_BIT(flags, _collision_test_instanced_geometry_bit) ||
			TEST_BIT(flags, _collision_test_objects_bit))
		{
			structure_cluster_marker_begin();
			if (TEST_BIT(flags, _collision_test_instanced_geometry_bit))
			{
				structure_instanced_geometry_marker_begin();
			}
			if (TEST_BIT(flags, _collision_test_objects_bit))
			{
				object_marker_begin();
				if (!(flags & _collision_test_objects_all_types_flags))
				{
					flags |= _collision_test_objects_all_types_flags;
				}
			}

			for (long leaf_index_index = 0; leaf_index_index < structure_result.leaf_count; leaf_index_index++)
			{
				long cluster_index = scenario_cluster_index_from_leaf_index(structure_result.leaf_indices[leaf_index_index]);

				if (structure_cluster_mark(cluster_index))
				{
					if (TEST_BIT(flags, _collision_test_instanced_geometry_bit))
					{
						structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1409, structure)->clusters, cluster_index, structure_cluster);

						for (long instance_bucket_index = 0; instance_bucket_index < cluster->instanced_geometry_indices.count; instance_bucket_index++)
						{
							long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1364, cluster)->instanced_geometry_indices, instance_bucket_index, short);

							if (structure_instanced_geometry_mark(instance_index))
							{
								instanced_geometry_get_features_in_sphere(instance_index, flags, center, radius, height, width, features);
							}
						}
					}

					if (TEST_BIT(flags, _collision_test_objects_bit))
					{
						for (long state, object_index = cluster_get_first_collideable_object(&state, cluster_index);
							object_index != NONE;
							object_index = cluster_get_next_collideable_object(&state))
						{
							if (object_mark(object_index))
							{
								object_get_features_in_sphere(object_index, flags, center, radius, height, width, first_ignore_object_index, second_ignore_object_index, features);
							}
						}
					}
				}
			}

			if (TEST_BIT(flags, _collision_test_objects_bit))
			{
				object_marker_end();
			}
			if (TEST_BIT(flags, _collision_test_instanced_geometry_bit))
			{
				structure_instanced_geometry_marker_end();
			}
			structure_cluster_marker_end();
		}
	}

	return features->count[_collision_feature_sphere] || features->count[_collision_feature_cylinder] || features->count[_collision_feature_prism];
}

void instanced_geometry_get_features_in_sphere(
	long instanced_geometry_instance_index,
	unsigned long flags,
	real_point3d const *center,
	real radius,
	real height,
	real width,
	collision_feature_list *features)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
	structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

	if (test_instanced_geometry(instanced_geometry_instance_index, instanced_geometry_instance, instanced_geometry_definition, flags) &&
		point_in_sphere(center, &instanced_geometry_instance->world_bounding_sphere_center, instanced_geometry_instance->world_bounding_sphere_radius + radius))
	{
		real_matrix4x3 inverse_world_transform;
		real_point3d transformed_center;
		real transformed_radius;
		collision_bsp_test_sphere_result result;

		matrix4x3_inverse(&instanced_geometry_instance->world_transform, &inverse_world_transform);
		matrix4x3_transform_point(&inverse_world_transform, center, &transformed_center);
		transformed_radius = inverse_world_transform.scale * radius;

		if (collision_bsp_test_sphere(&instanced_geometry_definition->bsp, k_maximum_breakable_surfaces_per_instanced_geometry_instance, breakable_surface_flags_get(instanced_geometry_instance_index), &transformed_center, transformed_radius, &result))
		{
			collision_bsp_get_features_in_sphere(&instanced_geometry_definition->bsp, &result, &instanced_geometry_instance->world_transform, height, width, NONE, NONE, features);
		}
	}
}

short collision_move_sphere(
	unsigned long flags,
	real_point3d const *old_position,
	real_vector3d const *old_velocity,
	real radius,
	long first_ignore_object_index,
	long second_ignore_object_index,
	real_point3d *new_position,
	real_vector3d *new_velocity,
	short maximum_collision_count,
	collision_plane *collisions)
{
	return collision_move_pill(flags, old_position, old_velocity, 0.0f, radius, first_ignore_object_index, second_ignore_object_index, new_position, new_velocity, maximum_collision_count, collisions);
}

bool collision_fix_pill(
	unsigned long flags,
	real_point3d const *old_position,
	real distance,
	real height,
	real width,
	long first_ignore_object_index,
	long second_ignore_object_index,
	real_point3d *new_position)
{
	bool result = false;
	collision_feature_list features;
	collision_plane collision;

	collision_log_begin_user(THIS_FILE, 1869, _collision_user_bipeds);

	{
		real_point3d test_center;
		real test_radius;

		set_real_point3d(&test_center, old_position->x, old_position->y, old_position->z + 0.5f * height);
		test_radius = 0.5f * height + width + distance;
		collision_get_features_in_sphere(flags, &test_center, test_radius, height, width, first_ignore_object_index, second_ignore_object_index, &features);
	}

	if (collision_features_test_point(&features, old_position, &collision) || collision_test_point(flags, old_position, first_ignore_object_index, second_ignore_object_index))
	{
		static real_vector3d const offsets[] =
		{
			{ -1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, -1.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ -M_SQRT1_2, -M_SQRT1_2, 0.0f },
			{ M_SQRT1_2, M_SQRT1_2, 0.0f },
			{ M_SQRT1_2, -M_SQRT1_2, 0.0f },
			{ -M_SQRT1_2, M_SQRT1_2, 0.0f },
			{ 0.0f, 0.0f, 1.0f },
			{ -M_SQRT1_2, 0.0f, M_SQRT1_2 },
			{ M_SQRT1_2, 0.0f, M_SQRT1_2 },
			{ 0.0f, -M_SQRT1_2, M_SQRT1_2 },
			{ 0.0f, M_SQRT1_2, M_SQRT1_2 },
			{ -M_SQRT1_3, -M_SQRT1_3, M_SQRT1_3 },
			{ M_SQRT1_3, M_SQRT1_3, M_SQRT1_3 },
			{ M_SQRT1_3, -M_SQRT1_3, M_SQRT1_3 },
			{ -M_SQRT1_3, M_SQRT1_3, M_SQRT1_3 }
		};
		bool found_valid_air_position = false;
		real_point3d valid_air_position;
		short offset_index;

		for (offset_index = 0; offset_index < NUMBEROF(offsets); offset_index++)
		{
			real_point3d position;
			collision_plane local_collision;

			point_from_line3d(old_position, &offsets[offset_index], distance, &position);

			if (!collision_features_test_point(&features, &position, &local_collision) && !collision_test_point(flags, &position, first_ignore_object_index, second_ignore_object_index))
			{
				real_vector3d vector;

				scale_vector3d(global_down3d, distance, &vector);

				if (collision_features_test_vector(&features, &position, &vector, &local_collision) && local_collision.plane.n.k > MINIMUM_FIXED_PILL_GROUND_NORMAL_K)
				{
					collision_fix_pill_nudge_collision(flags, &position, &vector, first_ignore_object_index, second_ignore_object_index, &local_collision);
					*new_position = local_collision.point;
					result = true;
					break;
				}

				if (!found_valid_air_position)
				{
					valid_air_position = position;
					found_valid_air_position = true;
				}
			}
		}

		if (!result && found_valid_air_position)
		{
			collision_plane local_collision;
			real_vector3d vector;

			vector_from_points3d(&valid_air_position, old_position, &vector);
			collision_features_test_vector(&features, &valid_air_position, &vector, &local_collision);
			collision_fix_pill_nudge_collision(flags, &valid_air_position, &vector, first_ignore_object_index, second_ignore_object_index, &local_collision);
			*new_position = local_collision.point;
			result = true;
		}
	}
	else
	{
		*new_position = *old_position;
		result = true;
	}

	collision_log_end_user(THIS_FILE, 1974);

	return result;
}

void collision_fix_pill_nudge_collision(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_plane *collision)
{
	while (collision->t > 0.0f && collision_test_point(flags, &collision->point, first_ignore_object_index, second_ignore_object_index))
	{
		collision->t -= 1.0f / 32.0f;
		point_from_line3d(point, vector, collision->t, &collision->point);
	}

	if (collision->t <= 0.0f)
	{
		collision->point = *point;
	}
}

word collision_compute_object_cull_flags(long object_index)
{
	object_datum const *object = object_get(object_index);
	long object_type = object->object.object_identifier.get_type();
	word cull_flags = 0;

	match_assert(THIS_FILE, 2311, object->object.parent_object_index==NONE);

	if (object_is_hidden_non_recursive(object_index))
	{
		SET_BIT(cull_flags, _object_collision_cull_hidden_bit, true);
	}
	SET_BIT(cull_flags, _object_collision_cull_cinematic_bit, object->object.flags.test(_object_cinematic_collision_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_pathfindable_bit, !object->object.flags.test(_object_static_pathfinding_bit));
	if (!object->object.flags.test(_object_is_prt_and_lightmapped_bit))
	{
		SET_BIT(cull_flags, _object_collision_cull_non_prt_bit, true);
	}

	if (object_type == _object_type_biped)
	{
		biped_datum const *biped = (biped_datum const *)object;

		SET_BIT(cull_flags, _object_collision_cull_dead_bipeds_bit, biped->object.damage_flags.test(_object_dead_bit));
		SET_BIT(cull_flags, _object_collision_cull_passthrough_bipeds_bit, biped->biped.flags.test(_biped_movement_passes_through_bipeds_bit));
	}
	else if (object_type == _object_type_crate)
	{
		crate_datum const *crate = (crate_datum const *)object;

		SET_BIT(cull_flags, _object_collision_cull_non_aoe_blocking_crates_bit, crate->crate.flags.test(_crate_does_not_block_aoe_bit));
	}

	return cull_flags;
}

word collision_compute_cull_flags(unsigned long flags)
{
	word cull_flags = 0;

	SET_BIT(cull_flags, _object_collision_cull_hidden_bit, true);
	SET_BIT(cull_flags, _object_collision_cull_cinematic_bit, TEST_BIT(flags, _collision_test_ignore_cinematic_objects_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_pathfindable_bit, TEST_BIT(flags, _collision_test_ignore_nonpathfindable_objects_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_prt_bit, TEST_BIT(flags, _collision_test_ignore_non_prt_objects_bit));
	SET_BIT(cull_flags, _object_collision_cull_dead_bipeds_bit, TEST_BIT(flags, _collision_test_ignore_dead_bipeds_bit));
	SET_BIT(cull_flags, _object_collision_cull_passthrough_bipeds_bit, TEST_BIT(flags, _collision_test_ignore_passthrough_bipeds_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_aoe_blocking_crates_bit, TEST_BIT(flags, _collision_test_ignore_geometry_that_ignores_aoe_bit));

	return cull_flags;
}

bool test_instanced_geometry(long instanced_geometry_instance_index, structure_instanced_geometry_instance const *instanced_geometry_instance, structure_instanced_geometry_definition const *instanced_geometry_definition, unsigned long flags)
{
	bool hit = true;

	match_assert(THIS_FILE, 83, instanced_geometry_definition);

	if (instanced_geometry_definition->bsp.surfaces.count > 0 &&
		!TEST_BIT(TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, instanced_geometry_definition->bsp.surfaces.count - 1, collision_surface)->flags, _collision_surface_invalid_bit))
	{
		if (TEST_BIT(flags, _collision_test_ignore_nonpathfindable_objects_bit))
		{
			pathfinding_data const *pf_data = global_pathfinding_data_get();

			if (pf_data)
			{
				if (instanced_geometry_instance_index >= 0 && instanced_geometry_instance_index < pf_data->instanced_geometry_refs.count)
				{
					instanced_geometry_reference const *instanced_geometry_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->instanced_geometry_refs, instanced_geometry_instance_index, instanced_geometry_reference const);

					if (instanced_geometry_ref->environment_object_index == NONE)
					{
						hit = false;
					}
				}
				else
				{
					hit = false;
				}
			}
		}
	}
	else
	{
		hit = false;
	}

	return hit;
}

bool object_test_point_internal(long object_index, bool early_rejection_success, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index)
{
	bool hit = false;

	do
	{
		object_header_datum const *object_header = DATUM_GET(object_header_data, object_index, object_header_datum const);
		object_datum const *object = object_header->datum;

		if (early_rejection_success)
		{
			match_assert(THIS_FILE, 337, test_object(object_index, object_header, object, flags, first_ignore_object_index, second_ignore_object_index));
			match_assert(THIS_FILE, 338, point_in_sphere(point, &object->object.attached_bounds_center, object->object.attached_bounds_radius));
		}

		if (early_rejection_success ||
			(test_object(object_index, object_header, object, flags, first_ignore_object_index, second_ignore_object_index) &&
			point_in_sphere(point, &object->object.attached_bounds_center, object->object.attached_bounds_radius)))
		{
			collision_model_instance instance;

			if (collision_model_instance_new(&instance, object_index) &&
				collision_model_test_point(&instance, point))
			{
				hit = true;
				break;
			}

			if (!TEST_BIT(flags, _collision_test_ignore_child_objects_bit) &&
				object->object.first_child_object_index != NONE &&
				object_test_point(object->object.first_child_object_index, flags, point, first_ignore_object_index, second_ignore_object_index))
			{
				hit = true;
				break;
			}
		}

		object_index = object->object.next_object_index;
	}
	while (object_index != NONE);

	return hit;
}

collision_bsp const *get_bsp_from_collision_result(
	collision_result *collision)
{
	collision_bsp const *bsp = NULL;

	switch (collision->type)
	{
	case _collision_result_structure:
		bsp = global_collision_bsp_get();
		break;
	case _collision_result_instanced_geometry:
		{
			structure_bsp *structure = global_structure_bsp_get();
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, collision->instanced_geometry_instance_index, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 262, instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
			match_assert(THIS_FILE, 264, instanced_geometry_definition);

			bsp = &instanced_geometry_definition->bsp;
		}
		break;
	case _collision_result_object:
		{
			collision_model_instance instance;

			if (collision_model_instance_new(&instance, collision->object_index))
			{
				bsp = collision_model_get_bsp(&instance, collision->bsp_reference);
			}
			else
			{
				match_vassert(THIS_FILE, 280, false, "couldn't get get a bsp from an object collision result");
			}
		}
		break;
	}

	return bsp;
}

bool instanced_geometry_test_vector(
	long instanced_geometry_instance_index,
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	collision_result *collision)
{
	bool hit = false;

	initialize_collision_result(collision);

	if (TEST_BIT(flags, _collision_test_objects_bit) && !(flags & _collision_test_objects_all_types_flags))
	{
		flags |= _collision_test_objects_all_types_flags;
	}

	if (!debug_collision_skip_vectors &&
		!debug_collision_skip_instanced_geometry &&
		instanced_geometry_test_vector_internal(instanced_geometry_instance_index, flags, build_bsp_flags_from_collision_flags(flags), point, vector, collision))
	{
		hit = true;
	}

	point_from_line3d(point, vector, collision->t, &collision->point);
	scenario_location_from_point(&collision->location, &collision->point);

	return hit;
}

bool object_test_vector_internal(
	long object_index,
	bool early_rejection_success,
	unsigned long flags,
	unsigned long bsp_flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_result *collision)
{
	bool hit = false;

	do
	{
		object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);
		object_datum *object = object_header->datum;

		if (early_rejection_success)
		{
			match_assert(THIS_FILE, 642, test_object(object_index, object_header, object, flags, first_ignore_object_index, second_ignore_object_index));
			match_assert(THIS_FILE, 643, vector_intersects_sphere(point, vector, &object->object.attached_bounds_center, object->object.attached_bounds_radius));
		}

		if (early_rejection_success ||
			test_object(object_index, object_header, object, flags, first_ignore_object_index, second_ignore_object_index) &&
			vector_intersects_sphere(point, vector, &object->object.attached_bounds_center, object->object.attached_bounds_radius))
		{
			collision_model_instance instance;
			collision_model_test_vector_result object_result;

			if (collision_model_instance_new(&instance, object_index) &&
				collision_model_test_vector(&instance, bsp_flags, point, vector, &object_result) &&
				collision->t > object_result.bsp_result.t)
			{
				collision->type = _collision_result_object;
				collision->global_material_type = object_get_material(instance.object_index, object_result.bsp_result.material_index);
				collision->fog_plane_index = NONE;
				collision->instanced_geometry_instance_index = NONE;
				collision->object_index = object_index;
				collision->region_index = object_result.region_index;
				collision->node_index = object_result.node_index;
				collision->bsp_reference = object_result.bsp_reference;
				build_collision_result_from_bsp_result(collision, &object_result.bsp_result, &instance.matrices[object_result.node_index]);
				hit = true;

				if (TEST_BIT(flags, _collision_test_allow_early_out_bit))
				{
					break;
				}
			}

			if (!TEST_BIT(flags, _collision_test_ignore_child_objects_bit) &&
				object->object.first_child_object_index != NONE &&
				object_test_vector_internal(object->object.first_child_object_index, false, flags, bsp_flags, point, vector, first_ignore_object_index, second_ignore_object_index, collision))
			{
				hit = true;

				if (TEST_BIT(flags, _collision_test_allow_early_out_bit))
				{
					break;
				}
			}
		}

		object_index = object->object.next_object_index;
	}
	while (object_index != NONE);

	return hit;
}

bool object_test_vector(
	long object_index,
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_result *collision)
{
	bool hit = false;

	match_assert(THIS_FILE, 717, !TEST_BIT(flags, _collision_test_try_to_keep_location_valid_bit));

	initialize_collision_result(collision);

	if (TEST_BIT(flags, _collision_test_objects_bit) && !(flags & _collision_test_objects_all_types_flags))
	{
		flags |= _collision_test_objects_all_types_flags;
	}

	if (!debug_collision_skip_vectors &&
		!debug_collision_skip_objects &&
		!object_is_hidden(object_index) &&
		object_test_vector_internal(object_index, false, flags, build_bsp_flags_from_collision_flags(flags), point, vector, first_ignore_object_index, second_ignore_object_index, collision))
	{
		hit = true;
	}

	point_from_line3d(point, vector, collision->t, &collision->point);
	scenario_location_from_point(&collision->location, &collision->point);

	return hit;
}

bool collision_test_vector(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_result *collision)
{
	bool hit = false;

	match_assert(THIS_FILE, 760, TEST_BIT(flags, _collision_test_structure_bit) || TEST_BIT(flags, _collision_test_media_bit) || TEST_BIT(flags, _collision_test_instanced_geometry_bit) || TEST_BIT(flags, _collision_test_objects_bit));

	if (debug_collision_skip_vectors)
	{
		flags = 0;
	}
	if (debug_collision_skip_instanced_geometry)
	{
		SET_BIT(flags, _collision_test_instanced_geometry_bit, false);
	}
	if (debug_collision_skip_objects)
	{
		SET_BIT(flags, _collision_test_objects_bit, false);
	}

	collision_log_begin_function(_collision_function_vector);
	{
		structure_bsp const *structure;
		unsigned long bsp_flags;
		collision_bsp_test_vector_result structure_result;

		if (TEST_BIT(flags, _collision_test_allow_early_out_bit))
		{
			COLLISION_LOG_USAGE(_collision_function_vector_early_out);
		}

		structure = global_structure_bsp_get();

		if (!TEST_BIT(flags, _collision_test_front_facing_surfaces_bit) && !TEST_BIT(flags, _collision_test_back_facing_surfaces_bit))
		{
			SET_BIT(flags, _collision_test_front_facing_surfaces_bit, true);
			SET_BIT(flags, _collision_test_back_facing_surfaces_bit, true);
		}

		initialize_collision_result(collision);
		bsp_flags = build_bsp_flags_from_collision_flags(flags);

		collision_log_begin_function(_collision_function_vector_structure);
		if (collision_bsp_test_vector(bsp_flags, global_collision_bsp_get(), k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE), point, vector, k_real_max, &structure_result) &&
			TEST_BIT(flags, _collision_test_structure_bit))
		{
			collision->type = _collision_result_structure;
			collision->global_material_type = structure_result.material_index != NONE ?
				TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 811, structure)->collision_materials, structure_result.material_index, structure_collision_material)->runtime_global_material_type :
				k_global_material_type_invalid;
			collision->fog_plane_index = NONE;
			collision->instanced_geometry_instance_index = NONE;
			collision->object_index = NONE;
			build_collision_result_from_bsp_result(collision, &structure_result, NULL);
			hit = true;
		}
		if (structure_result.leaf_count > 0)
		{
			scenario_location_from_leaf(&collision->start_location, structure_result.leaf_indices[0]);
			scenario_location_from_leaf(&collision->location, structure_result.leaf_indices[structure_result.leaf_count - 1]);
		}
		collision_log_end_function(_collision_function_vector_structure);

		if (structure_result.leaf_count > 0 &&
			(TEST_BIT(flags, _collision_test_media_bit) || TEST_BIT(flags, _collision_test_instanced_geometry_bit) || TEST_BIT(flags, _collision_test_objects_bit)) &&
			!(hit && TEST_BIT(flags, _collision_test_allow_early_out_bit)))
		{
			long leaf_index_index;

			structure_cluster_marker_begin();
			if (TEST_BIT(flags, _collision_test_media_bit))
			{
				COLLISION_LOG_USAGE(_collision_function_vector_media);
			}
			if (TEST_BIT(flags, _collision_test_instanced_geometry_bit))
			{
				COLLISION_LOG_USAGE(_collision_function_vector_instanced_geometry);
				structure_instanced_geometry_marker_begin();
			}
			if (TEST_BIT(flags, _collision_test_objects_bit))
			{
				COLLISION_LOG_USAGE(_collision_function_vector_objects);
				object_marker_begin();
				if (!(flags & _collision_test_objects_all_types_flags))
				{
					flags |= _collision_test_objects_all_types_flags;
				}
			}

			for (leaf_index_index = 0; leaf_index_index < structure_result.leaf_count; leaf_index_index++)
			{
				long cluster_index = scenario_cluster_index_from_leaf_index(structure_result.leaf_indices[leaf_index_index]);

				if (structure_cluster_mark(cluster_index))
				{
					structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 865, structure)->clusters, cluster_index, structure_cluster);

					if (TEST_BIT(flags, _collision_test_media_bit))
					{
						if (cluster->planar_fog_designator != NONE && (cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag))
						{
							long fog_plane_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
							s_structure_fog_plane const *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 874, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

							if (fog_plane->runtime_global_material_type.valid())
							{
								real distance = plane3d_distance_to_point(&fog_plane->plane, point);
								real projection = dot_product3d(&fog_plane->plane.n, vector);

								if ((distance > 0.0f) != (projection > 0.0f) && (real)fabs(distance) < (real)fabs(projection) && (real)fabs(projection) >= _real_epsilon)
								{
									real t = -distance / projection;

									if (collision->t > t)
									{
										bool below_plane = distance < 0.0f;

										collision->type = _collision_result_media;
										collision->t = t;
										collision->global_material_type = fog_plane->runtime_global_material_type;
										collision->plane = fog_plane->plane;
										if (below_plane)
										{
											plane3d_negate(&collision->plane, &collision->plane);
										}
										collision->fog_plane_index = fog_plane_index;
										collision->instanced_geometry_instance_index = NONE;
										collision->object_index = NONE;
										hit = true;
									}
								}
							}
						}
						if (hit && TEST_BIT(flags, _collision_test_allow_early_out_bit))
						{
							break;
						}
					}

					if (TEST_BIT(flags, _collision_test_instanced_geometry_bit))
					{
						static __int64 collision_start_time;

						COLLISION_LOG_START_TIME()
						if (collision_instanced_geometry_cluster_test_vector(cluster_index, flags, bsp_flags, point, vector, collision))
						{
							hit = true;
						}
						COLLISION_LOG_END_TIME(_collision_function_vector_instanced_geometry)
						if (hit && TEST_BIT(flags, _collision_test_allow_early_out_bit))
						{
							break;
						}
					}

					if (TEST_BIT(flags, _collision_test_objects_bit))
					{
						static __int64 collision_start_time;

						COLLISION_LOG_START_TIME()
						if (debug_collision_object_payload_collision)
						{
							s_object_cluster_payload const *payload = NULL;
							word cull_flags = collision_compute_cull_flags(flags);
							word type_mask = (flags & MASK(_collision_test_objects_last_type_bit + 1)) >> _collision_test_objects_first_type_bit;

							for (long state, object_index = cluster_get_first_collideable_object_and_payload(&state, cluster_index, &payload);
								object_index != NONE;
								object_index = cluster_get_next_collideable_object_and_payload(&state, &payload))
							{
								match_assert(THIS_FILE, 936, payload!=NULL);

								if (object_mark(object_index))
								{
									COLLISION_LOG_USAGE(_collision_function_vector_bounds_object);
									{
										static __int64 collision_start_time;

										COLLISION_LOG_START_TIME()
										if (TEST_BIT(type_mask, payload->object_type) &&
											!(cull_flags & payload->object_collision_cull_flags) &&
											vector_intersects_sphere(point, vector, &payload->bounding_sphere_center, payload->bounding_sphere_radius) &&
											object_index != first_ignore_object_index &&
											object_index != second_ignore_object_index &&
											object_test_vector_internal(object_index, true, flags, bsp_flags, point, vector, first_ignore_object_index, second_ignore_object_index, collision))
										{
											hit = true;
										}
										COLLISION_LOG_END_TIME(_collision_function_vector_bounds_object)
									}
									if (hit && TEST_BIT(flags, _collision_test_allow_early_out_bit))
									{
										break;
									}
								}
							}
						}
						else
						{
							for (long state, object_index = cluster_get_first_collideable_object(&state, cluster_index);
								object_index != NONE;
								object_index = cluster_get_next_collideable_object(&state))
							{
								if (object_mark(object_index))
								{
									COLLISION_LOG_USAGE(_collision_function_vector_bounds_object);
									{
										static __int64 collision_start_time;

										COLLISION_LOG_START_TIME()
										if (object_test_vector_internal(object_index, false, flags, bsp_flags, point, vector, first_ignore_object_index, second_ignore_object_index, collision))
										{
											hit = true;
										}
										COLLISION_LOG_END_TIME(_collision_function_vector_bounds_object)
									}
									if (hit && TEST_BIT(flags, _collision_test_allow_early_out_bit))
									{
										break;
									}
								}
							}
						}
						COLLISION_LOG_END_TIME(_collision_function_vector_objects)
						if (hit && TEST_BIT(flags, _collision_test_allow_early_out_bit))
						{
							break;
						}
					}
				}
			}

			if (TEST_BIT(flags, _collision_test_objects_bit))
			{
				object_marker_end();
			}
			if (TEST_BIT(flags, _collision_test_instanced_geometry_bit))
			{
				structure_instanced_geometry_marker_end();
			}
			structure_cluster_marker_end();
		}

		point_from_line3d(point, vector, collision->t, &collision->point);

		if (hit && TEST_BIT(flags, _collision_test_try_to_keep_location_valid_bit))
		{
			collision_bsp const *bsp = collision->type != _collision_result_structure ? get_bsp_from_collision_result(collision) : NULL;

			if ((collision->location.leaf_index != NONE && scenario_leaf_index_from_point(&collision->point) != collision->location.leaf_index) ||
				(bsp != NULL && collision->leaf_index != NONE && bsp3d_test_point(&bsp->bsp3d, 0, &collision->point) != collision->leaf_index))
			{
				point_from_line3d(&collision->point, &collision->plane.n, 1.0f / 4096.0f, &collision->point);
				scenario_location_from_point(&collision->location, &collision->point);
				if (collision->location.leaf_index == NONE || (bsp != NULL && bsp3d_test_point(&bsp->bsp3d, 0, &collision->point) == NONE))
				{
					real projection = dot_product3d(&collision->plane.n, vector);
					real dt = projection != 0.0f ? (1.0f / 4096.0f) / (real)fabs(projection) : 1.0f / 32.0f;

					do
					{
						collision->t = MAX(collision->t - dt, 0.0f);
						point_from_line3d(point, vector, collision->t, &collision->point);
						scenario_location_from_point(&collision->location, &collision->point);
						if (collision->t <= 0.0f)
						{
							break;
						}
					} while (collision->location.leaf_index == NONE || (bsp != NULL && bsp3d_test_point(&bsp->bsp3d, 0, &collision->point) == NONE));
				}
			}
		}
	}
	collision_log_end_function(_collision_function_vector);

	match_assert(THIS_FILE, 1046, collision->type==_collision_result_instanced_geometry || collision->instanced_geometry_instance_index==NONE);
	match_assert(THIS_FILE, 1047, collision->type==_collision_result_object || collision->object_index==NONE);
	if (collision->type != _collision_result_object)
	{
		collision->bsp_reference = NONE;
	}

	return hit;
}

bool collision_test_line(
	unsigned long flags,
	real_point3d const *point0,
	real_point3d const *point1,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_result *collision)
{
	real_vector3d vector;

	vector_from_points3d(point0, point1, &vector);

	return collision_test_vector(flags, point0, &vector, first_ignore_object_index, second_ignore_object_index, collision);
}

bool collision_test_pill(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	real radius,
	long first_ignore_object_index,
	long second_ignore_object_index,
	collision_result *collision)
{
	bool hit = false;
	collision_bsp_test_pill_result structure_result;

	initialize_collision_result(collision);

	if (collision_bsp_test_pill(global_collision_bsp_get(), point, vector, radius, k_real_max, &structure_result) &&
		TEST_BIT(flags, _collision_test_structure_bit))
	{
		collision->type = _collision_result_structure;
		collision->t = structure_result.t;
		collision->plane = structure_result.plane;
		collision->global_material_type = structure_result.material_index != NONE ?
			TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1206, global_structure_bsp_get())->collision_materials, structure_result.material_index, structure_collision_material)->runtime_global_material_type :
			k_global_material_type_invalid;
		collision->fog_plane_index = NONE;
		collision->instanced_geometry_instance_index = NONE;
		collision->object_index = NONE;
		/* an original bug: this overwrites the material found above, so that every surface counts as dirt (nobody calls the function) */
		collision->global_material_type = global_material_name_resolve(_string_id_soft_terrain_dirt);
		collision->surface_index = structure_result.surface_index;
		collision->plane_designator = NONE;
		collision->flags = 0;
		collision->breakable_surface_index = 0;
		collision->material_index = structure_result.material_index;
		hit = true;
	}

	if (structure_result.leaf_count > 0)
	{
		scenario_location_from_leaf(&collision->start_location, structure_result.leaf_indices[0]);
		scenario_location_from_leaf(&collision->location, structure_result.leaf_indices[structure_result.leaf_count - 1]);
	}

	point_from_line3d(point, vector, collision->t, &collision->point);
	scenario_location_from_point(&collision->location, &collision->point);

	return hit;
}

bool collision_find_good_projectile_point(
	real_point3d const *known_good_point,
	real_point3d const *desired_point,
	real_point3d *good_point,
	long first_ignore_object_index,
	long second_ignore_object_index)
{
	collision_result collision;
	bool success = false;

	match_assert(THIS_FILE, 1989, known_good_point);
	match_assert(THIS_FILE, 1990, desired_point);
	match_assert(THIS_FILE, 1991, good_point);

	collision_log_begin_user(THIS_FILE, 1993, _collision_user_projectiles);

	if (collision_test_line(_collision_test_for_projectiles_flags | FLAG(_collision_test_ignore_dead_bipeds_bit), known_good_point, desired_point, first_ignore_object_index, second_ignore_object_index, &collision))
	{
		if (collision.location.cluster_index != NONE)
		{
			real_vector3d good_to_known;

			vector_from_points3d(&collision.point, known_good_point, &good_to_known);
			normalize3d(&good_to_known);
			point_from_line3d(&collision.point, &good_to_known, 0.01f, good_point);
			success = true;
		}
	}
	else
	{
		success = true;
		*good_point = *desired_point;
	}

	collision_log_end_user(THIS_FILE, 2016);

	return success;
}

short collision_move_pill(
	unsigned long flags,
	real_point3d const *old_position,
	real_vector3d const *old_velocity,
	real height,
	real width,
	long first_ignore_object_index,
	long second_ignore_object_index,
	real_point3d *new_position,
	real_vector3d *new_velocity,
	short maximum_collision_count,
	collision_plane *collisions)
{
	short collision_count = 0;
	collision_feature_list features;
	real_point3d test_center;
	real test_radius;

	collision_log_begin_user(THIS_FILE, 1809, _collision_user_bipeds);

	point_from_line3d(old_position, old_velocity, 0.5f, &test_center);
	test_center.z += 0.5f * height;
	test_radius = magnitude3d(old_velocity) * 0.5f + 0.5f * height + width;

	if (collision_get_features_in_sphere(flags, &test_center, test_radius, height, width, first_ignore_object_index, second_ignore_object_index, &features))
	{
		collision_count = collision_move_point(old_position, old_velocity, &features, new_position, new_velocity, maximum_collision_count, collisions);
	}
	else
	{
		new_position->x = old_position->x + old_velocity->i;
		new_position->y = old_position->y + old_velocity->j;
		new_position->z = old_position->z + old_velocity->k;
		*new_velocity = *old_velocity;
	}

	collision_log_end_user(THIS_FILE, 1825);

	return collision_count;
}
