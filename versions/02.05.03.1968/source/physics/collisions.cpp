/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\collisions.cpp"

#define M_SQRT1_2 0.70710678118654752440f
#define M_SQRT1_3 0.57735026918962576451f

/* 40 degrees */
#define MINIMUM_FIXED_PILL_GROUND_NORMAL_K 0.76604444f

enum
{
	k_vertices_per_triangle_count = 3
};

/* ---------- prototypes */

static bool object_test_point(long object_index, unsigned long flags, real_point3d const *point, long ignore_object_index);
static bool object_test_vector(long object_index, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, long ignore_object_index, collision_result *collision);
static void object_get_features_in_sphere(unsigned long flags, long object_index, real_point3d const *center, real radius, real height, real width, long ignore_object_index, collision_feature_list *features);
static void clip_position_to_plane(real_point3d *position, real_plane3d const *plane, real_point3d *result);
static void clip_velocity_to_plane(real_vector3d const *velocity, real_plane3d const *plane, real_vector3d *result);
static void clip_position_to_line(real_point3d const *position, real_point3d const *point, real_vector3d const *vector, real_point3d *result);
static void clip_velocity_to_line(real_vector3d const *velocity, real_point3d const *point, real_vector3d const *vector, real_vector3d *result);
static void collision_fix_pill_nudge_collision(unsigned long flags, real_point3d const *point, real_vector3d const *vector, long ignore_object_index, collision_plane *collision);

/* ---------- globals */

bool debug_collision_skip_objects = false;
bool debug_collision_skip_vectors = false;

/* ---------- code */

bool collision_test_point(
	unsigned long flags,
	real_point3d const *point,
	long ignore_object_index)
{
	if (TEST_BIT(flags, _collision_test_structure_bit) || TEST_BIT(flags, _collision_test_media_bit) || TEST_BIT(flags, _collision_test_objects_bit))
	{
		long leaf_index = small_bsp3d_test_point(global_bsp3d_get(), 0, point);
		bool test_objects = TEST_BIT(flags, _collision_test_objects_bit);

		if (debug_collision_skip_objects)
		{
			test_objects = false;
		}

		if (leaf_index == NONE)
		{
			return true;
		}

		if (test_objects)
		{
			short cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, leaf_index, structure_leaf)->cluster_index;
			long state;
			long object_index;

			for (object_index = cluster_get_first_collideable_object(&state, cluster_index);
				object_index != NONE;
				object_index = cluster_get_next_collideable_object(&state))
			{
				if (object_test_point(object_index, flags, point, ignore_object_index))
				{
					return true;
				}
			}
		}
	}

	return false;
}

static bool object_test_point(
	long object_index,
	unsigned long flags,
	real_point3d const *point,
	long ignore_object_index)
{
	do
	{
		object_datum const *object = object_get(object_index);

		if (object_index != ignore_object_index &&
			!TEST_BIT(object->object.flags, _object_hidden_bit) &&
			TEST_BIT(flags, _collision_test_objects_first_type_bit + object->object.type) &&
			point_in_sphere(point, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius))
		{
			if (!(FLAG(object->object.type) & _object_mask_vehicle) || !TEST_BIT(flags, _collision_test_use_vehicle_physics_bit))
			{
				collision_model_instance instance;

				if (collision_model_instance_new(&instance, object_index) && collision_model_test_point(&instance, point))
				{
					return true;
				}
			}
			else
			{
				physics_instance instance;

				if (physics_instance_new(&instance, object_index) && physics_test_point(&instance, point))
				{
					return true;
				}
			}

			if (object->object.first_child_object_index != NONE &&
				object_test_point(object->object.first_child_object_index, flags, point, ignore_object_index))
			{
				return true;
			}
		}

		object_index = object->object.next_object_index;
	} while (object_index != NONE);

	return false;
}

bool collision_test_sphere(
	real_point3d const *center,
	real radius,
	long ignore_object_index)
{
	collision_bsp_test_sphere_result result;

	if (small_bsp3d_test_point(global_bsp3d_get(), 0, center) == NONE ||
		collision_bsp_test_sphere(global_collision_bsp_get(), MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), center, radius, &result))
	{
		return true;
	}

	return false;
}

bool collision_test_vector(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long ignore_object_index,
	collision_result *collision)
{
	bool hit = false;
	bool test_anything = TEST_BIT(flags, _collision_test_structure_bit) || TEST_BIT(flags, _collision_test_media_bit) || TEST_BIT(flags, _collision_test_objects_bit);

	if (debug_collision_skip_vectors)
	{
		test_anything = false;
	}

	collision->type = NONE;
	collision->start_location.leaf_index = NONE;
	collision->start_location.cluster_index = NONE;
	collision->location.leaf_index = NONE;
	collision->location.cluster_index = NONE;
	collision->t = 1.0f;
	collision->object_index = NONE;
	collision->node_index = NONE;
	collision->bsp_reference = NONE;

	if (test_anything)
	{
		structure_bsp *structure;
		unsigned long bsp_flags = 0;
		bool test_objects = TEST_BIT(flags, _collision_test_objects_bit);
		bool early_out = TEST_BIT(flags, _collision_test_allow_early_out_bit);
		collision_bsp_test_vector_result structure_result;

		if (debug_collision_skip_objects)
		{
			test_objects = false;
		}

		if (!TEST_BIT(flags, _collision_test_front_facing_surfaces_bit) && !TEST_BIT(flags, _collision_test_back_facing_surfaces_bit))
		{
			SET_BIT(flags, _collision_test_front_facing_surfaces_bit, true);
			SET_BIT(flags, _collision_test_back_facing_surfaces_bit, true);
		}

		SET_BIT(bsp_flags, _collision_bsp_test_front_facing_surfaces_bit, TEST_BIT(flags, _collision_test_front_facing_surfaces_bit));
		SET_BIT(bsp_flags, _collision_bsp_test_back_facing_surfaces_bit, TEST_BIT(flags, _collision_test_back_facing_surfaces_bit));
		SET_BIT(bsp_flags, _collision_bsp_test_ignore_two_sided_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_two_sided_surfaces_bit));
		SET_BIT(bsp_flags, _collision_bsp_test_ignore_invisible_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_invisible_surfaces_bit));
		SET_BIT(bsp_flags, _collision_bsp_test_ignore_breakable_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_breakable_surfaces_bit));

		structure = global_structure_bsp_get();

		collision_log_begin_function(_collision_function_vector_structure);
		{
			byte const *breakable_surface_flags = NULL;
			collision_bsp const *collision_bsp;

			if (global_structure_bsp_index != NONE)
			{
				breakable_surface_flags = breakable_surface_flags_get();
			}

			collision_bsp = global_collision_bsp_get();
			if (collision_bsp_test_vector(bsp_flags, collision_bsp, MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags, point, vector, REAL_MAX, &structure_result) &&
				TEST_BIT(flags, _collision_test_structure_bit))
			{
				collision->type = _collision_result_structure;
				collision->t = structure_result.t;
				collision->plane = *structure_result.plane;
				if (structure_result.plane_designator & k_bsp3d_plane_designator_back_flag)
				{
					plane3d_negate(&collision->plane, &collision->plane);
				}
				if (structure_result.material_index != NONE)
				{
					structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, structure_result.material_index, structure_collision_material);

					collision->global_material_index = material->runtime_global_material_type;
				}
				else
				{
					collision->global_material_index = k_global_material_index_none;
				}
				collision->surface_index = structure_result.surface_index;
				collision->plane_designator = structure_result.plane_designator;
				collision->flags = structure_result.flags;
				collision->breakable_surface_index = structure_result.breakable_surface_index;
				collision->material_index = structure_result.material_index;
				hit = true;
			}

			if (structure_result.leaf_count > 0)
			{
				collision->start_location.leaf_index = structure_result.leaf_indices[0];
				collision->start_location.cluster_index = scenario_cluster_index_from_leaf_index(collision->start_location.leaf_index);
				collision->location.leaf_index = structure_result.leaf_indices[structure_result.leaf_count - 1];
				collision->location.cluster_index = scenario_cluster_index_from_leaf_index(collision->location.leaf_index);
			}
		}
		collision_log_end_function(_collision_function_vector_structure);

		if (hit && early_out)
		{
			goto done;
		}

		if (TEST_BIT(flags, _collision_test_media_bit) && collision->location.cluster_index != NONE)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, collision->location.cluster_index, structure_cluster);

			if (cluster->fog_designator != NONE && TEST_BIT(cluster->fog_designator, _cluster_fog_designator_plane_bit))
			{
				structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator & SHORT_MAX, structure_fog_plane);

				if (fog_plane->runtime_material_type != NONE)
				{
					structure_fog_region *region = TAG_BLOCK_GET_ELEMENT(&structure->fog_regions, fog_plane->region_index, structure_fog_region);
					structure_fog_palette_entry *palette = TAG_BLOCK_GET_ELEMENT(&structure->fog_palette, region->fog_palette_index, structure_fog_palette_entry);
					fog_definition *fog = fog_definition_get(palette->fog.index);
					real distance_from_plane;
					real vector_along_normal;
					real_plane3d plane = fog_plane->plane;

					plane.d -= fog->distance_to_water_plane;
					distance_from_plane = plane3d_distance_to_point(&plane, point);
					vector_along_normal = dot_product3d(vector, &plane.n);

					if ((distance_from_plane > 0.0f) != (vector_along_normal > 0.0f) && fabs(distance_from_plane) < fabs(vector_along_normal) && fabs(vector_along_normal) >= _real_epsilon)
					{
						real t = -distance_from_plane / vector_along_normal;

						if (collision->t > t)
						{
							bool below_plane = distance_from_plane < 0.0f;

							collision->type = _collision_result_media;
							collision->t = t;
							collision->plane = plane;
							if (below_plane)
							{
								plane3d_negate(&collision->plane, &collision->plane);
							}
							collision->global_material_index = below_plane ? global_material_name_resolve(_string_id_liquid_thin_water) : k_global_material_index_none;
							hit = true;

							if (early_out)
							{
								goto done;
							}
						}
					}
				}
			}
		}

		if (test_objects && structure_result.leaf_count > 0)
		{
			collision_log_begin_function(_collision_function_vector_objects);
			{
				long leaf_index_index;

				if (!(flags & _collision_test_objects_all_types_flags))
				{
					flags |= _collision_test_objects_all_types_flags;
				}

				structure_cluster_marker_begin();
				object_marker_begin();

				for (leaf_index_index = 0; leaf_index_index < structure_result.leaf_count; leaf_index_index++)
				{
					long cluster_index = scenario_cluster_index_from_leaf_index(structure_result.leaf_indices[leaf_index_index]);

					if (structure_cluster_mark(cluster_index))
					{
						long state;
						long object_index;

						for (object_index = cluster_get_first_collideable_object(&state, cluster_index);
							object_index != NONE;
							object_index = cluster_get_next_collideable_object(&state))
						{
							if (object_mark_function(object_index) &&
								object_test_vector(object_index, flags, bsp_flags, point, vector, ignore_object_index, collision))
							{
								hit = true;
								if (early_out)
								{
									goto done_with_objects;
								}
							}
						}
					}
				}

			done_with_objects:
				object_marker_end();
				structure_cluster_marker_end();
			}
			collision_log_end_function(_collision_function_vector_objects);
		}

	done:
		if (!hit)
		{
			collision->t = 1.0f;
		}

		point_from_line3d(point, vector, collision->t, &collision->point);

		if (TEST_BIT(flags, _collision_test_try_to_keep_location_valid_bit) && hit && collision->location.leaf_index != NONE &&
			scenario_leaf_index_from_point(&collision->point) != collision->location.leaf_index)
		{
			point_from_line3d(&collision->point, &collision->plane.n, 1.0f / 4096.0f, &collision->point);
			scenario_location_from_point(&collision->location, &collision->point);
			if (collision->location.leaf_index == NONE)
			{
				real projection = dot_product3d(vector, &collision->plane.n);
				real dt = projection != 0.0f ? (1.0f / 4096.0f) / fabs(projection) : 1.0f / 32.0f;

				do
				{
					collision->t = MAX(collision->t - dt, 0.0f);
					point_from_line3d(point, vector, collision->t, &collision->point);
					scenario_location_from_point(&collision->location, &collision->point);
					if (collision->t <= 0.0f)
					{
						break;
					}
				} while (collision->location.leaf_index == NONE);
			}
		}
	}
	else
	{
		collision->t = 1.0f;
		point_from_line3d(point, vector, collision->t, &collision->point);
		scenario_location_from_point(&collision->location, &collision->point);
	}

	return hit;
}

static bool object_test_vector(
	long object_index,
	unsigned long flags,
	unsigned long bsp_flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long ignore_object_index,
	collision_result *collision)
{
	bool hit = false;

	do
	{
		object_datum const *object = object_get(object_index);

		if (object_index != ignore_object_index &&
			!TEST_BIT(object->object.flags, _object_hidden_bit) &&
			TEST_BIT(flags, _collision_test_objects_first_type_bit + object->object.type) &&
			(!TEST_BIT(flags, _collision_test_ignore_nonpathfindable_objects_bit) || TEST_BIT(object->object.flags, _object_static_pathfinding_bit)) &&
			fast_vector_intersects_sphere(point, vector, &object->object.bounding_sphere_center, (object->object.bounding_sphere_radius)))
		{
			if (!(FLAG(object->object.type) & _object_mask_vehicle) || !TEST_BIT(flags, _collision_test_use_vehicle_physics_bit))
			{
				collision_model_instance instance;

				if (collision_model_instance_new(&instance, object_index))
				{
					collision_model_test_vector_result result;

					if (collision_model_test_vector(&instance, bsp_flags, point, vector, &result) && collision->t > result.bsp_result.t)
					{
						collision->type = _collision_result_object;
						collision->t = result.bsp_result.t;
						matrix4x3_transform_plane(&instance.matrices[result.node_index], result.bsp_result.plane, &collision->plane);
						if (result.bsp_result.plane_designator & k_bsp3d_plane_designator_back_flag)
						{
							plane3d_negate(&collision->plane, &collision->plane);
						}
						collision->object_index = object_index;
						collision->region_index = result.region_index;
						collision->node_index = result.node_index;
						collision->bsp_reference = result.bsp_reference;
						collision->surface_index = result.bsp_result.surface_index;
						collision->plane_designator = result.bsp_result.plane_designator;
						collision->flags = result.bsp_result.flags;
						collision->breakable_surface_index = result.bsp_result.breakable_surface_index;
						object_get_material(instance.object_index, result.bsp_result.material_index, &collision->material_index, &collision->global_material_index);
						hit = true;
					}
				}
			}
			else
			{
				physics_instance instance;

				if (physics_instance_new(&instance, object_index))
				{
					physics_test_vector_result result;

					if (physics_test_vector(&instance, point, vector, &result) && collision->t > result.t)
					{
						collision->type = _collision_result_object;
						collision->t = result.t;
						collision->plane = result.plane;
						collision->global_material_index = k_global_material_index_none;
						collision->object_index = object_index;
						collision->region_index = NONE;
						collision->node_index = NONE;
						collision->bsp_reference = NONE;
						collision->surface_index = NONE;
						collision->plane_designator = NONE;
						collision->flags = 0;
						collision->breakable_surface_index = 0;
						collision->material_index = NONE;
						hit = true;
					}
				}
			}

			if (object->object.first_child_object_index != NONE &&
				object_test_vector(object->object.first_child_object_index, flags, bsp_flags, point, vector, ignore_object_index, collision))
			{
				hit = true;
			}
		}

		object_index = object->object.next_object_index;
	} while (object_index != NONE);

	return hit;
}

bool collision_test_vector_exit(
	collision_result const *previous_collision,
	real_point3d const *point,
	real_vector3d const *vector,
	collision_result *exit_collision)
{
	bool hit = false;

	exit_collision->type = NONE;
	exit_collision->t = REAL_MAX;

	switch (previous_collision->type)
	{
	case _collision_result_object:
	{
		collision_model_instance instance;
		real_point3d p;
		real_vector3d v;

		set_real_point3d(&p, point->x + vector->i, point->y + vector->j, point->z + vector->k);
		negate_vector3d(vector, &v);

		if (collision_model_instance_new(&instance, previous_collision->object_index))
		{
			collision_model_test_vector_result result;

			if (collision_model_test_vector(&instance, FLAG(_collision_bsp_test_front_facing_surfaces_bit), &p, &v, &result))
			{
				exit_collision->type = _collision_result_object;
				exit_collision->t = 1.0f - result.bsp_result.t;
				matrix4x3_transform_plane(&instance.matrices[result.node_index], result.bsp_result.plane, &exit_collision->plane);
				if (result.bsp_result.plane_designator & k_bsp3d_plane_designator_back_flag)
				{
					plane3d_negate(&exit_collision->plane, &exit_collision->plane);
				}
				exit_collision->object_index = previous_collision->object_index;
				exit_collision->region_index = result.region_index;
				exit_collision->node_index = result.node_index;
				exit_collision->bsp_reference = result.bsp_reference;
				exit_collision->surface_index = result.bsp_result.surface_index;
				exit_collision->plane_designator = result.bsp_result.plane_designator;
				exit_collision->flags = result.bsp_result.flags;
				exit_collision->breakable_surface_index = result.bsp_result.breakable_surface_index;
				object_get_material(instance.object_index, result.bsp_result.material_index, &exit_collision->material_index, &exit_collision->global_material_index);
				hit = true;
			}
		}
		break;
	}
	}

	if (hit)
	{
		point_from_line3d(point, vector, exit_collision->t, &exit_collision->point);
	}

	return hit;
}

bool collision_test_pill(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	real radius,
	long ignore_object_index,
	collision_result *collision)
{
	collision_bsp_test_pill_result structure_result;
	bool hit = false;

	collision->type = NONE;
	collision->t = REAL_MAX;

	if (collision_bsp_test_pill(global_collision_bsp_get(), point, vector, radius, REAL_MAX, &structure_result))
	{
		collision->t = structure_result.t;
		if (TEST_BIT(flags, _collision_test_structure_bit))
		{
			collision->type = _collision_result_structure;
			collision->plane = structure_result.plane;
			collision->global_material_index = global_material_name_resolve(_string_id_soft_terrain_dirt);
			collision->surface_index = structure_result.surface_index;
			collision->plane_designator = NONE;
			collision->flags = 0;
			collision->breakable_surface_index = 0;
			collision->material_index = structure_result.material_index;
			hit = true;
		}
	}

	if (structure_result.leaf_count > 0)
	{
		collision->start_location.leaf_index = structure_result.leaf_indices[0];
		collision->start_location.cluster_index = scenario_cluster_index_from_leaf_index(collision->start_location.leaf_index);
		collision->location.leaf_index = structure_result.leaf_indices[structure_result.leaf_count - 1];
		collision->location.cluster_index = scenario_cluster_index_from_leaf_index(collision->location.leaf_index);
	}

	if (!hit)
	{
		collision->t = 1.0f;
	}

	point_from_line3d(point, vector, collision->t, &collision->point);
	scenario_location_from_point(&collision->location, &collision->point);

	return hit;
}

bool collision_test_pill_new(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	real radius,
	long ignore_object_index,
	collision_result *collision)
{
	bool hit = false;
	real t;
	real_vector3d normal;

	collision->type = NONE;
	collision->start_location.leaf_index = NONE;
	collision->start_location.cluster_index = NONE;
	collision->location.leaf_index = NONE;
	collision->location.cluster_index = NONE;
	collision->t = 1.0f;

	if (collision_bsp_test_pill_new(global_collision_bsp_get(), 0, NULL, point, vector, radius, &t, &normal))
	{
		collision->type = _collision_result_structure;
		collision->t = t;
		collision->plane.n = normal;
		collision->plane.d = REAL_MAX;
		collision->global_material_index = k_global_material_index_none;
		collision->surface_index = NONE;
		collision->plane_designator = NONE;
		collision->flags = 0;
		collision->breakable_surface_index = 0;
		collision->material_index = NONE;
		hit = true;
	}

	point_from_line3d(point, vector, collision->t, &collision->point);
	set_real_vector3d(&collision->plane.n, 0.0f, 0.0f, 0.0f);

	return hit;
}

bool collision_get_features_in_sphere(
	unsigned long flags,
	real_point3d const *center,
	real radius,
	real height,
	real width,
	long ignore_object_index,
	collision_feature_list *features)
{
	collision_features_new(features);

	if (TEST_BIT(flags, _collision_test_structure_bit) || TEST_BIT(flags, _collision_test_media_bit) || TEST_BIT(flags, _collision_test_objects_bit))
	{
		collision_bsp_test_sphere_result structure_result;
		structure_bsp *structure = global_structure_bsp_get();
		collision_bsp const *bsp = global_collision_bsp_get();
		bool test_objects = TEST_BIT(flags, _collision_test_objects_bit);

		if (debug_collision_skip_objects)
		{
			test_objects = false;
		}

		collision_log_begin_function(_collision_function_features_in_sphere);
		radius += 1.0f / 16.0f;

		if (collision_bsp_test_sphere(bsp, MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), center, radius, &structure_result) &&
			TEST_BIT(flags, _collision_test_structure_bit))
		{
			collision_bsp_get_features_in_sphere(bsp, &structure_result, NULL, height, width, NONE, NONE, features);
		}

		if (test_objects && structure_result.leaf_count > 0)
		{
			short leaf_index_index;

			if (!(flags & _collision_test_objects_all_types_flags))
			{
				flags |= _collision_test_objects_all_types_flags;
			}

			if (ignore_object_index != NONE && TEST_BIT(object_get(ignore_object_index)->object.flags, _object_cinematic_collision_bit))
			{
				SET_BIT(flags, _collision_test_ignore_cinematic_objects_bit, true);
			}

			structure_cluster_marker_begin();
			object_marker_begin();

			for (leaf_index_index = 0; leaf_index_index < structure_result.leaf_count; leaf_index_index++)
			{
				long leaf_index = structure_result.leaf_indices[leaf_index_index];
				structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);

				if (structure_cluster_mark(leaf->cluster_index))
				{
					long state;
					long object_index;

					for (object_index = cluster_get_first_collideable_object(&state, leaf->cluster_index);
						object_index != NONE;
						object_index = cluster_get_next_collideable_object(&state))
					{
						if (object_mark_function(object_index))
						{
							object_get_features_in_sphere(flags, object_index, center, radius, height, width, ignore_object_index, features);
						}
					}
				}
			}

			object_marker_end();
			structure_cluster_marker_end();
		}
		collision_log_end_function(_collision_function_features_in_sphere);
	}

	return features->count[_collision_feature_sphere] || features->count[_collision_feature_cylinder] || features->count[_collision_feature_prism];
}

static void object_get_features_in_sphere(
	unsigned long flags,
	long object_index,
	real_point3d const *center,
	real radius,
	real height,
	real width,
	long ignore_object_index,
	collision_feature_list *features)
{
	do
	{
		object_datum const *object = object_get(object_index);

		if (object_index != ignore_object_index &&
			!TEST_BIT(object->object.flags, _object_hidden_bit) &&
			!TEST_BIT(object->object.flags, _object_no_collisions_bit) &&
			(!TEST_BIT(object->object.flags, _object_cinematic_collision_bit) || !TEST_BIT(flags, _collision_test_ignore_cinematic_objects_bit)) &&
			(!TEST_BIT(object->object.damage_flags, _object_dead_bit) || object->object.type != _object_type_biped) &&
			point_in_sphere(center, &object->object.bounding_sphere_center, radius + (object->object.bounding_sphere_radius)))
		{
			if (TEST_BIT(flags, _collision_test_objects_first_type_bit + object->object.type))
			{
				switch (object->object.type)
				{
				case _object_type_biped:
				{
					real_point3d biped_base;
					real biped_height;
					real biped_width;

					if (TEST_BIT(flags, _collision_test_skip_passthrough_bipeds_bit) && TEST_BIT(((biped_datum const *)object)->biped.flags, _biped_movement_passes_through_bipeds_bit))
					{
						/* others walk through it */
					}
					else if (object->object.parent_object_index != NONE && ((biped_datum const *)object)->unit.parent_seat_index != NONE)
					{
						/* it is in a seat */
					}
					else
					{
						biped_get_physics_pill(object_index, &biped_base, &biped_height, &biped_width);
						biped_base.z += biped_height;
						collision_features_from_point(&biped_base, height + biped_height, width + biped_width, object_index, NONE, NONE, 0, NONE, NONE, features);
					}
					break;
				}
				case _object_type_vehicle:
				case _object_type_scenery:
				case _object_type_machine:
				case _object_type_control:
					if (!(FLAG(object->object.type) & _object_mask_vehicle) || !TEST_BIT(flags, _collision_test_use_vehicle_physics_bit))
					{
						collision_model_instance instance;

						if (collision_model_instance_new(&instance, object_index))
						{
							collision_model_get_features_in_sphere(&instance, center, radius, height, width, features);
						}
					}
					else
					{
						physics_instance instance;

						if (physics_instance_new(&instance, object_index))
						{
							physics_get_features_in_sphere(&instance, center, radius, height, width, features);
						}
					}
					break;
				}
			}

			if (object->object.first_child_object_index != NONE)
			{
				object_get_features_in_sphere(flags, object->object.first_child_object_index, center, radius, height, width, ignore_object_index, features);
			}
		}

		object_index = object->object.next_object_index;
	} while (object_index != NONE);
}

short collision_move_point(
	real_point3d const *old_position,
	real_vector3d const *old_velocity,
	collision_feature_list const *features,
	real_point3d *new_position,
	real_vector3d *new_velocity,
	short maximum_collision_count,
	collision_plane *collisions)
{
	short clip_collisions[3];
	real_plane3d clip_plane;
	real_point3d clip_line_point;
	real_point3d clip_point;

	short collision_count = 0;

	real_point3d position = *old_position;
	real_vector3d velocity = *old_velocity;
	real_point3d clipped_position = position;
	real_vector3d clipped_velocity = velocity;

	short clip_count = 0;
	real_vector3d clip_line_vector;

	match_assert_valid_real_point3d(THIS_FILE, 984, old_position);
	match_assert_valid_real_vector3d(THIS_FILE, 985, old_velocity);
	match_assert(THIS_FILE, 986, features->count[_collision_feature_sphere]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 987, features->count[_collision_feature_cylinder]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 988, features->count[_collision_feature_prism]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);

	while (!(realcmp(clipped_velocity.i, 0.0f) && realcmp(clipped_velocity.j, 0.0f) && realcmp(clipped_velocity.k, 0.0f)))
	{
		collision_plane *collision = &collisions[collision_count];

		match_assert(THIS_FILE, 1001, collision_count<maximum_collision_count);
		match_assert_valid_real_point3d(THIS_FILE, 1002, &clipped_position);
		match_assert_valid_real_vector3d(THIS_FILE, 1003, &clipped_velocity);

		if (collision_features_test_vector(features, &clipped_position, &clipped_velocity, collision))
		{
			collision_count += 1;
			position = collision->point;
			scale_vector3d(&velocity, 1.0f - collision->t, &velocity);

			match_assert_valid_real_point3d(THIS_FILE, 1014, &position);
			match_assert_valid_real_vector3d(THIS_FILE, 1015, &velocity);
			match_assert_valid_real_plane3d(THIS_FILE, 1016, &collision->plane);

			match_assert(THIS_FILE, 1019, clip_count<3);

			{
				short new_clip_collisions[3];
				short new_clip_count;

				new_clip_count = 1;
				new_clip_collisions[0] = collision_count - 1;
				clip_plane = collisions[new_clip_collisions[0]].plane;
				clip_velocity_to_plane(&velocity, &clip_plane, &clipped_velocity);
				clip_position_to_plane(&position, &clip_plane, &clipped_position);

				if (clip_count > 0)
				{
					if (dot_product3d(&clipped_velocity, &collisions[clip_collisions[0]].plane.n) < -_real_epsilon &&
						line_from_planes3d(&collisions[new_clip_collisions[0]].plane, &collisions[clip_collisions[0]].plane, &clip_line_point, &clip_line_vector))
					{
						match_assert_valid_real_point3d(THIS_FILE, 1035, &clip_line_point);
						match_assert_valid_real_vector3d(THIS_FILE, 1036, &clip_line_vector);

						new_clip_count = 2;
						new_clip_collisions[1] = clip_collisions[0];
						clip_velocity_to_line(&velocity, &clip_line_point, &clip_line_vector, &clipped_velocity);
						clip_position_to_line(&position, &clip_line_point, &clip_line_vector, &clipped_position);

						if (clip_count > 1)
						{
							if (dot_product3d(&clipped_velocity, &collisions[clip_collisions[1]].plane.n) < -_real_epsilon &&
								point_from_planes3d(&collisions[new_clip_collisions[0]].plane, &collisions[new_clip_collisions[1]].plane, &collisions[clip_collisions[1]].plane, &clip_point))
							{
								match_assert_valid_real_point3d(THIS_FILE, 1048, &clip_point);

								new_clip_count = 3;
								new_clip_collisions[2] = clip_collisions[1];
								set_real_vector3d(&clipped_velocity, 0.0f, 0.0f, 0.0f);
								clipped_position = clip_point;
							}
						}
					}
					else if (clip_count > 1 &&
						dot_product3d(&clipped_velocity, &collisions[clip_collisions[1]].plane.n) < -_real_epsilon &&
						line_from_planes3d(&collisions[new_clip_collisions[0]].plane, &collisions[clip_collisions[1]].plane, &clip_line_point, &clip_line_vector))
					{
						match_assert_valid_real_point3d(THIS_FILE, 1064, &clip_line_point);
						match_assert_valid_real_vector3d(THIS_FILE, 1065, &clip_line_vector);

						new_clip_count = 2;
						new_clip_collisions[1] = clip_collisions[1];
						clip_velocity_to_line(&velocity, &clip_line_point, &clip_line_vector, &clipped_velocity);
						clip_position_to_line(&position, &clip_line_point, &clip_line_vector, &clipped_position);
					}
				}

				match_assert_valid_real_point3d(THIS_FILE, 1076, &clipped_position);
				match_assert_valid_real_vector3d(THIS_FILE, 1077, &clipped_velocity);

				clip_count = new_clip_count;
				csmemcpy(clip_collisions, new_clip_collisions, new_clip_count * sizeof(short));
			}

			if (collision_count >= maximum_collision_count)
			{
				break;
			}
		}
		else
		{
			clipped_position = collision->point;
			match_assert_valid_real_point3d(THIS_FILE, 1090, &clipped_position);
			break;
		}
	}

	*new_position = clipped_position;
	switch (clip_count)
	{
	case 0:
		*new_velocity = *old_velocity;
		break;
	case 1:
		match_assert_valid_real_plane3d(THIS_FILE, 1106, &clip_plane);
		clip_velocity_to_plane(old_velocity, &clip_plane, new_velocity);
		break;
	case 2:
		match_assert_valid_real_point3d(THIS_FILE, 1111, &clip_line_point);
		match_assert_valid_real_vector3d(THIS_FILE, 1112, &clip_line_vector);
		clip_velocity_to_line(old_velocity, &clip_line_point, &clip_line_vector, new_velocity);
		break;
	case 3:
		match_assert_valid_real_point3d(THIS_FILE, 1117, &clip_point);
		set_real_vector3d(new_velocity, 0.0f, 0.0f, 0.0f);
		break;
	default:
		match_unreachable(THIS_FILE, 1122);
		break;
	}

	match_assert_valid_real_point3d(THIS_FILE, 1125, new_position);
	match_assert_valid_real_vector3d(THIS_FILE, 1126, new_velocity);

	if (clip_count > 1 && collision_count < maximum_collision_count)
	{
		real downmost_clip_k;
		short downmost_clip_index;
		short clip_index;

		collision_plane *composite = &collisions[collision_count++];

		composite->t = collisions[clip_collisions[clip_count - 1]].t;
		composite->point = collisions[clip_collisions[clip_count - 1]].point;
		composite->object_index = NONE;
		composite->surface_index = NONE;
		composite->flags = 0;
		composite->breakable_surface_index = 0;
		composite->material_index = NONE;

		downmost_clip_k = 0.0f;
		downmost_clip_index = NONE;
		for (clip_index = 0; clip_index < clip_count; clip_index++)
		{
			collision_plane const *clip_collision = &collisions[clip_collisions[clip_index]];

			if (downmost_clip_k > clip_collision->plane.n.k)
			{
				downmost_clip_k = clip_collision->plane.n.k;
				downmost_clip_index = clip_index;
			}
		}

		if (clip_count == 2)
		{
			if (downmost_clip_index != NONE)
			{
				collision_plane const *downmost_clip_collision = &collisions[clip_collisions[downmost_clip_index]];

				if (downmost_clip_index == 0)
				{
					cross_product3d(&clip_line_vector, &downmost_clip_collision->plane.n, &composite->plane.n);
				}
				else
				{
					cross_product3d(&downmost_clip_collision->plane.n, &clip_line_vector, &composite->plane.n);
				}
			}
			else
			{
				point_from_line3d((real_point3d const *)global_up3d, &clip_line_vector, -clip_line_vector.k / magnitude_squared3d(&clip_line_vector), (real_point3d *)&composite->plane.n);
			}

			if (normalize3d(&composite->plane.n) != 0.0f)
			{
				composite->plane.d = dot_product3d((real_vector3d const *)&clip_line_point, &composite->plane.n);
			}
			else
			{
				collision_count -= 1;
			}
		}
		else if (downmost_clip_index != NONE)
		{
			collision_plane *downmost_clip_collision = &collisions[clip_collisions[downmost_clip_index]];

			point_from_line3d((real_point3d const *)global_up3d, &downmost_clip_collision->plane.n, -downmost_clip_collision->plane.n.k, (real_point3d *)&composite->plane.n);

			if (normalize3d(&composite->plane.n) != 0.0f)
			{
				composite->plane.d = dot_product3d((real_vector3d const *)&clip_point, &composite->plane.n);
			}
			else
			{
				collision_count -= 1;
			}
		}
		else
		{
			composite->plane.n = *global_up3d;
			composite->plane.d = dot_product3d((real_vector3d const *)&clip_point, &composite->plane.n);
		}
	}

	match_assert_valid_real_point3d(THIS_FILE, 1217, new_position);
	match_assert_valid_real_vector3d(THIS_FILE, 1218, new_velocity);

	return collision_count;
}

static void clip_position_to_plane(
	real_point3d *position,
	real_plane3d const *plane,
	real_point3d *result)
{
	point_from_line3d(position, &plane->n, -(plane3d_distance_to_point(plane, position)), result);
}

static void clip_velocity_to_plane(
	real_vector3d const *velocity,
	real_plane3d const *plane,
	real_vector3d *result)
{
	point_from_line3d((real_point3d const *)velocity, &plane->n, -(dot_product3d(velocity, &plane->n)), (real_point3d *)result);
}

static void clip_position_to_line(
	real_point3d const *position,
	real_point3d const *point,
	real_vector3d const *vector,
	real_point3d *result)
{
	real_vector3d offset;

	vector_from_points3d(point, position, &offset);
	point_from_line3d(point, vector, dot_product3d(&offset, vector) / magnitude_squared3d(vector), result);
}

static void clip_velocity_to_line(
	real_vector3d const *velocity,
	real_point3d const *point,
	real_vector3d const *vector,
	real_vector3d *result)
{
	scale_vector3d(vector, dot_product3d(velocity, vector) / magnitude_squared3d(vector), result);
}

short collision_move_sphere(
	unsigned long flags,
	real_point3d const *old_position,
	real_vector3d const *old_velocity,
	real radius,
	long ignore_object_index,
	real_point3d *new_position,
	real_vector3d *new_velocity,
	short maximum_collision_count,
	collision_plane *collisions)
{
	return collision_move_pill(flags, old_position, old_velocity, 0.0f, radius, ignore_object_index, new_position, new_velocity, maximum_collision_count, collisions);
}

short collision_move_pill(
	unsigned long flags,
	real_point3d const *old_position,
	real_vector3d const *old_velocity,
	real height,
	real width,
	long ignore_object_index,
	real_point3d *new_position,
	real_vector3d *new_velocity,
	short maximum_collision_count,
	collision_plane *collisions)
{
	short collision_count = 0;
	collision_feature_list features;
	real_point3d test_center;
	real test_radius;

	collision_log_begin_user(THIS_FILE, 1256, _collision_user_bipeds);

	point_from_line3d(old_position, old_velocity, 0.5f, &test_center);
	test_center.z += 0.5f * height;
	test_radius = magnitude3d(old_velocity) * 0.5f + 0.5f * height + width;

	if (collision_get_features_in_sphere(flags, &test_center, test_radius, height, width, ignore_object_index, &features))
	{
		collision_count = collision_move_point(old_position, old_velocity, &features, new_position, new_velocity, maximum_collision_count, collisions);
	}
	else
	{
		add_vectors3d((real_vector3d const *)old_position, old_velocity, (real_vector3d *)new_position);
		*new_velocity = *old_velocity;
	}

	collision_log_end_user(THIS_FILE, 1272);

	return collision_count;
}

bool collision_fix_pill(
	unsigned long flags,
	real_point3d const *old_position,
	real distance,
	real height,
	real width,
	long ignore_object_index,
	real_point3d *new_position)
{
	collision_feature_list features;
	collision_plane collision;
	bool result = false;

	collision_log_begin_user(THIS_FILE, 1314, _collision_user_bipeds);

	{
		real_point3d test_center;
		real test_radius;

		set_real_point3d(&test_center, old_position->x, old_position->y, old_position->z + 0.5f * height);
		test_radius = 0.5f * height + width + distance;
		collision_get_features_in_sphere(flags, &test_center, test_radius, height, width, ignore_object_index, &features);
	}

	if (collision_features_test_point(&features, old_position, &collision) || collision_test_point(flags, old_position, ignore_object_index))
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
			collision_plane collision;

			point_from_line3d(old_position, &offsets[offset_index], distance, &position);

			if (!collision_features_test_point(&features, &position, &collision) && !collision_test_point(flags, &position, ignore_object_index))
			{
				real_vector3d vector;

				scale_vector3d(global_down3d, distance, &vector);

				if (collision_features_test_vector(&features, &position, &vector, &collision) && collision.plane.n.k > MINIMUM_FIXED_PILL_GROUND_NORMAL_K)
				{
					collision_fix_pill_nudge_collision(flags, &position, &vector, ignore_object_index, &collision);
					*new_position = collision.point;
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
			real_vector3d vector;
			collision_plane collision;

			vector_from_points3d(&valid_air_position, old_position, &vector);
			collision_features_test_vector(&features, &valid_air_position, &vector, &collision);
			collision_fix_pill_nudge_collision(flags, &valid_air_position, &vector, ignore_object_index, &collision);
			*new_position = collision.point;
			result = true;
		}
	}
	else
	{
		*new_position = *old_position;
		result = true;
	}

	collision_log_end_user(THIS_FILE, 1419);

	return result;
}

static void collision_fix_pill_nudge_collision(
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	long ignore_object_index,
	collision_plane *collision)
{
	while (collision->t > 0.0f && collision_test_point(flags, &collision->point, ignore_object_index))
	{
		collision->t -= 1.0f / 32.0f;
		point_from_line3d(point, vector, collision->t, &collision->point);
	}

	if (collision->t <= 0.0f)
	{
		collision->point = *point;
	}
}

bool collision_get_unobstructed_point(
	unsigned long flags,
	real_point3d const *center,
	real radius,
	long ignore_object_index,
	real_point3d *new_center,
	real *new_radius)
{
	collision_feature_list features;
	long found_clear_count = 0;
	real found_clear_radius = radius;
	real_point3d found_clear_accum = *global_origin3d;
	long found_surface_count = 0;
	real found_surface_radius = radius;
	real_point3d found_surface_accum = *global_origin3d;

	match_assert(THIS_FILE, 1442, center);
	match_assert_valid_real_point3d(THIS_FILE, 1443, center);
	match_assert(THIS_FILE, 1444, radius > 0.0f);
	match_assert(THIS_FILE, 1445, new_center);
	match_assert(THIS_FILE, 1446, new_radius);

	collision_log_begin_user(THIS_FILE, 1448, _collision_user_effects);

	collision_get_features_in_sphere(flags, center, radius, 0.0f, 0.0f, ignore_object_index, &features);

	for (long feature_index = 0; feature_index < features.count[_collision_feature_prism]; feature_index++)
	{
		real_point3d closest_point;
		collision_prism const *prism = &features.prisms[feature_index];
		bool test_point_inside = true;
		real_point3d test_point;
		real plane_distance = plane3d_distance_to_point(&prism->plane, center);
		real closest_distance_squared = REAL_MAX;

		point_from_line3d(center, &prism->plane.n, (-plane_distance), &test_point);

		match_assert(THIS_FILE, 1470, prism->point_count >= k_vertices_per_triangle_count);

		for (long point_index = 0; point_index < prism->point_count; point_index++)
		{
			real_point3d prism_point;
			real_vector3d edge_vector;
			real_point3d prism_other_point;
			long other_point_index = (point_index + 1) % prism->point_count;
			real_vector3d vector_to_point;

			project_point2d(&prism->points[point_index], &prism->plane, prism->projection_axis, prism->projection_sign, &prism_point);
			project_point2d(&prism->points[other_point_index], &prism->plane, prism->projection_axis, prism->projection_sign, &prism_other_point);
			vector_from_points3d(&prism_point, &test_point, &vector_to_point);
			vector_from_points3d(&prism_point, &prism_other_point, &edge_vector);

			if (triple_product3d(&edge_vector, &vector_to_point, &prism->plane.n) < 0.0f)
			{
				test_point_inside = false;
			}
			else
			{
				real_point3d possible_closest_point;
				real edge_length_squared;
				real_vector3d vector_along_edge;
				real distance_squared;
				real_point3d edge_point;
				real_vector3d perpendicular_edge_vector;
				real distance_along_edge;

				cross_product3d(&edge_vector, &prism->plane.n, &perpendicular_edge_vector);
				point_from_line3d(&test_point, &perpendicular_edge_vector, -(dot_product3d(&vector_to_point, &perpendicular_edge_vector)), &edge_point);
				vector_from_points3d(&prism_point, &edge_point, &vector_along_edge);
				distance_along_edge = dot_product3d(&vector_along_edge, &edge_vector);
				edge_length_squared = dot_product3d(&edge_vector, &edge_vector);
				if (distance_along_edge <= 0.0f)
				{
					possible_closest_point = prism_point;
				}
				else if (distance_along_edge >= edge_length_squared)
				{
					possible_closest_point = prism_other_point;
				}
				else
				{
					possible_closest_point = edge_point;
				}
				distance_squared = distance_squared3d(&test_point, &possible_closest_point);
				if (distance_squared < closest_distance_squared)
				{
					closest_distance_squared = distance_squared;
					closest_point = possible_closest_point;
				}
			}
		}

		if (test_point_inside)
		{
			closest_distance_squared = 0.0f;
			closest_point = test_point;
		}

		if (closest_distance_squared < SQR(radius))
		{
			real_vector3d ray_direction;
			real const k_obstructed_by_plane_tolerance = 0.01f;
			bool point_on_surface = true;

			if (fabs(plane_distance) < k_obstructed_by_plane_tolerance && test_point_inside)
			{
			}
			else
			{
				vector_from_points3d(center, &closest_point, &ray_direction);
				if (normalize3d(&ray_direction) > k_obstructed_by_plane_tolerance)
				{
					point_on_surface = false;
				}
			}

			{
				real_point3d midpoint;
				real_point3d bracket_point0;
				real midpoint_radius;
				real_point3d bracket_point1;

				if (point_on_surface)
				{
					collision_plane result;
					bool hit_feature;
					real_vector3d ray_vector;

					scale_vector3d(&prism->plane.n, radius, &ray_vector);
					hit_feature = collision_features_test_vector(&features, center, &ray_vector, &result);
					if (hit_feature)
					{
						bracket_point0 = result.point;
					}
					else
					{
						point_from_line3d(center, &ray_vector, 1.0f, &bracket_point0);
					}
					bracket_point1 = *center;
				}
				else
				{
					collision_plane result;
					bool hit_feature;
					real_vector3d ray_vector;

					scale_vector3d(&ray_direction, radius, &ray_vector);
					hit_feature = collision_features_test_vector(&features, center, &ray_vector, &result);
					if (hit_feature)
					{
						bracket_point0 = result.point;
					}
					else
					{
						point_from_line3d(center, &ray_vector, 1.0f, &bracket_point0);
					}

					scale_vector3d(&ray_direction, -radius, &ray_vector);
					hit_feature = collision_features_test_vector(&features, center, &ray_vector, &result);
					if (hit_feature)
					{
						bracket_point1 = result.point;
					}
					else
					{
						point_from_line3d(center, &ray_vector, 1.0f, &bracket_point1);
					}
				}

				midpoint3d(&bracket_point0, &bracket_point1, &midpoint);
				midpoint_radius = distance3d(&bracket_point0, &midpoint);
				if (point_on_surface)
				{
					point_from_line3d(&found_surface_accum, (real_vector3d const *)&midpoint, 1.0f, &found_surface_accum);
					found_surface_radius = MIN(found_surface_radius, midpoint_radius);
					found_surface_count++;
				}
				else
				{
					point_from_line3d(&found_clear_accum, (real_vector3d const *)&midpoint, 1.0f, &found_clear_accum);
					found_clear_radius = MIN(found_clear_radius, midpoint_radius);
					found_clear_count++;
				}
			}
		}
	}

	if (found_surface_count > 0)
	{
		scale_vector3d((real_vector3d const *)&found_surface_accum, 1.0f / found_surface_count, (real_vector3d *)new_center);
		*new_radius = found_surface_radius;
	}
	else if (found_clear_count > 0)
	{
		scale_vector3d((real_vector3d const *)&found_clear_accum, 1.0f / found_clear_count, (real_vector3d *)new_center);
		*new_radius = found_clear_radius;
	}
	else
	{
		*new_center = *center;
		*new_radius = radius;
	}

	collision_log_end_user(THIS_FILE, 1683);

	return found_surface_count == 0 && found_clear_count == 0;
}
