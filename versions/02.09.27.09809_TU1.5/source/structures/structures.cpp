/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\structures\\structures.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3,
	MAXIMUM_STRUCTURE_TEST_VECTOR_COUNT = 3,
	k_prt_collision_warning_interval = 5000
};

#define STRUCTURE_TEST_VECTOR_STEP 0.02f

/* ---------- prototypes */

static short structure_clusters_in_sphere_recursive(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices);
static bool structure_render_surface_from_object_collision(collision_result const *collision, long render_model_index, geometry_lightmap_lookup *geometry);

/* ---------- globals */

bool debug_fog_planes;

static struct
{
	bool initialized;
	bool cluster_marker_initialized;
	long cluster_marker;
	long cluster_magic_numbers[MAXIMUM_CLUSTERS_PER_STRUCTURE];
	bool instanced_geometry_marker_initialized;
	long instanced_geometry_marker;
	long instanced_geometry_magic_numbers[k_maximum_instance_geometry_instances_per_structure_bsp];
} structure_globals;

bool debug_structure_sampling;

/* ---------- code */

void structures_initialize(void)
{
	structure_detail_objects_initialize();
	structure_decals_initialize();
}

void structures_initialize_for_new_map(void)
{
	structure_detail_objects_initialize_for_new_map();
	structure_decals_initialize_for_new_map();
}

void structures_dispose_from_old_map(void)
{
	structure_decals_dispose_from_old_map();
	structure_detail_objects_dispose_from_old_map();
}

void structures_dispose(void)
{
	structure_decals_dispose();
	structure_detail_objects_dispose();
}

bool sphere_intersects_cluster_portal(structure_bsp *structure, short portal_index, real_point3d const *point, real radius)
{
	cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
	real distance = plane3d_distance_to_point(
		TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d),
		point);

	if (fabs(distance) < radius)
	{
		if (distance_squared3d(point, &portal->centroid) < (radius + portal->bounding_radius) * (radius + portal->bounding_radius))
		{
			real_point2d projected_points[MAXIMUM_VERTICES_PER_CLUSTER_PORTAL];
			real_point3d projected_centroid3d;
			real_point2d projected_centroid2d;
			short vertex_index;
			real_plane3d *cluster_portal_plane = TAG_BLOCK_GET_ELEMENT(&global_bsp3d_get()->planes, portal->plane_index, real_plane3d);
			short projection = projection_from_vector3d(&cluster_portal_plane->n);
			bool sign = projection_sign_from_vector3d(&cluster_portal_plane->n, projection);
			real projected_radius;

			point_from_line3d(point, &cluster_portal_plane->n, -distance, &projected_centroid3d);
			project_point3d(&projected_centroid3d, projection, sign, &projected_centroid2d);

			for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
			{
				project_point3d(TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d), projection, sign, &projected_points[vertex_index]);
			}

			projected_radius = square_root(radius * radius - distance * distance);

			if (convex_hull2d_test_circle((short)portal->vertices.count, projected_points, &projected_centroid2d, projected_radius))
			{
				return true;
			}
		}
	}

	return false;
}

short structure_clusters_in_bitvector(unsigned long const *cluster_bitvector, short maximum_count, short *intersected_indices, short *out_actual_cluster_count)
{
	structure_bsp *structure = global_structure_bsp_get();
	short intersected_count = 0;
	long cluster_index;

	match_assert(THIS_FILE, 155, cluster_bitvector);
	match_assert(THIS_FILE, 156, intersected_indices);
	match_assert(THIS_FILE, 157, out_actual_cluster_count);

	*out_actual_cluster_count = 0;
	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(cluster_bitvector, cluster_index))
		{
			if (intersected_count < maximum_count)
			{
				intersected_indices[intersected_count] = (short)cluster_index;
				intersected_count++;
			}

			*out_actual_cluster_count += 1;
		}
	}

	return intersected_count;
}

#ifdef OPENH2_NATIVE
/* port: a query may start outside the active BSP. Its portal links were checked on load. */
static bool structure_cluster_index_valid(short cluster_index)
{
	return global_structure_bsp && global_structure_bsp->clusters.count <= MAXIMUM_CLUSTERS_PER_STRUCTURE &&
		VALID_INDEX(cluster_index, global_structure_bsp->clusters.count);
}

/* port: collision and visibility share the current instance markers. */
static bool structure_instanced_geometry_index_valid(short instanced_geometry_index)
{
	return global_structure_bsp &&
		global_structure_bsp->instanced_geometry_instances.count <= k_maximum_instance_geometry_instances_per_structure_bsp &&
		VALID_INDEX(instanced_geometry_index, global_structure_bsp->instanced_geometry_instances.count);
}
#endif

short structure_clusters_in_sphere(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices, short *out_actual_cluster_count)
{
	short intersected_count = 0;

	match_assert(THIS_FILE, 186, position);
	match_assert(THIS_FILE, 187, radius>=0.f);
	match_assert(THIS_FILE, 188, maximum_count>0);
	match_assert(THIS_FILE, 189, intersected_indices);

#ifdef OPENH2_NATIVE
	/* port: follow the empty query path for a missing cluster. */
	if (!structure_cluster_index_valid(cluster_index))
		cluster_index = NONE;
#endif

	if (cluster_index != NONE)
	{
		if (radius > 0.0f)
		{
			structure_cluster_marker_begin();
			intersected_count = structure_clusters_in_sphere_recursive(cluster_index, position, radius, maximum_count, intersected_indices);
			structure_cluster_marker_end();
		}
		else
		{
			intersected_count = 1;

			if (maximum_count > 0)
			{
				intersected_indices[0] = cluster_index;
			}
		}
	}

	if (out_actual_cluster_count)
	{
		*out_actual_cluster_count = intersected_count;
	}

	intersected_count = MIN(intersected_count, maximum_count);

	return intersected_count;
}

static short structure_clusters_in_sphere_recursive(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices)
{
	short portal_index_index;
	short result_count = 0;
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

	if (maximum_count-- > 0)
	{
		*intersected_indices++ = cluster_index;
	}

	structure_cluster_mark(cluster_index);
	result_count++;

	for (portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
	{
		short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
		short next_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

		if (structure_cluster_unmarked(next_cluster_index) && sphere_intersects_cluster_portal(structure, portal_index, position, radius))
		{
			short count = structure_clusters_in_sphere_recursive(next_cluster_index, position, radius, maximum_count, intersected_indices);

			result_count += count;
			maximum_count -= count;
			intersected_indices += count;
		}
	}

	return result_count;
}

short structure_clusters_in_cone(short position_cluster_index, real_point3d const *position, real_vector3d const *direction, real distance, real sine, real cosine, short maximum_cluster_count, short *cluster_indices, short *out_actual_cluster_count)
{
	short cluster_count = 0;

#ifdef OPENH2_NATIVE
	/* port: only mark and push a seed in this structure. */
	if (!structure_cluster_index_valid(position_cluster_index))
	{
		if (out_actual_cluster_count)
			*out_actual_cluster_count = 0;
		return 0;
	}
#endif
	structure_cluster_marker_begin();

	{
		structure_bsp *structure = global_structure_bsp_get();
		short cluster_stack[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		short stack_depth = 0;

		structure_cluster_mark(position_cluster_index);
		match_assert(THIS_FILE, 282, stack_depth<MAXIMUM_CLUSTERS_PER_STRUCTURE);
		cluster_stack[stack_depth++] = position_cluster_index;

		while (stack_depth > 0)
		{
			short portal_index_index;
			short cluster_index = cluster_stack[--stack_depth];
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (cluster_count < maximum_cluster_count)
			{
				cluster_indices[cluster_count] = cluster_index;
			}

			cluster_count++;

			for (portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
			{
				short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
				cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
				short next_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

				if (structure_cluster_unmarked(next_cluster_index)
					&& sphere_intersects_cone3d(&portal->centroid, portal->bounding_radius, position, direction, distance, sine, cosine))
				{
					structure_cluster_mark(next_cluster_index);
					match_assert(THIS_FILE, 307, stack_depth<MAXIMUM_CLUSTERS_PER_STRUCTURE);
					cluster_stack[stack_depth++] = next_cluster_index;
				}
			}
		}
	}

	structure_cluster_marker_end();

	if (out_actual_cluster_count)
	{
		*out_actual_cluster_count = cluster_count;
	}

	cluster_count = MIN(cluster_count, maximum_cluster_count);

	return cluster_count;
}

void structure_cluster_marker_begin(void)
{
	match_assert(THIS_FILE, 326, !structure_globals.cluster_marker_initialized);

	structure_globals.cluster_marker++;
	structure_globals.cluster_marker_initialized = true;
}

bool structure_cluster_unmarked(short cluster_index)
{
#ifdef OPENH2_NATIVE
	/* port: reject a marker outside the current structure. */
	if (!structure_cluster_index_valid(cluster_index))
		return false;
#endif
	match_assert(THIS_FILE, 337, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 338, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index] != structure_globals.cluster_marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool structure_cluster_mark(short cluster_index)
{
#ifdef OPENH2_NATIVE
	/* port: reject a marker outside the current structure. */
	if (!structure_cluster_index_valid(cluster_index))
		return false;
#endif
	match_assert(THIS_FILE, 353, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 354, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index] != structure_globals.cluster_marker)
	{
		structure_globals.cluster_magic_numbers[cluster_index] = structure_globals.cluster_marker;
		return true;
	}
	else
	{
		return false;
	}
}

void structure_cluster_marker_end(void)
{
	match_assert(THIS_FILE, 371, structure_globals.cluster_marker_initialized);

	structure_globals.cluster_marker_initialized = false;
}

void structure_instanced_geometry_marker_begin(void)
{
	match_assert(THIS_FILE, 381, !structure_globals.instanced_geometry_marker_initialized);

	structure_globals.instanced_geometry_marker++;
	structure_globals.instanced_geometry_marker_initialized = true;
}

bool structure_instanced_geometry_unmarked(short instanced_geometry_index)
{
#ifdef OPENH2_NATIVE
	/* port: reject a marker outside the current structure. */
	if (!structure_instanced_geometry_index_valid(instanced_geometry_index))
		return false;
#endif
	match_assert(THIS_FILE, 392, structure_globals.instanced_geometry_marker_initialized);
	match_assert(THIS_FILE, 393, instanced_geometry_index>=0 && instanced_geometry_index<k_maximum_instance_geometry_instances_per_structure_bsp);

	if (structure_globals.instanced_geometry_magic_numbers[instanced_geometry_index] != structure_globals.instanced_geometry_marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool structure_instanced_geometry_mark(short instanced_geometry_index)
{
#ifdef OPENH2_NATIVE
	/* port: reject a marker outside the current structure. */
	if (!structure_instanced_geometry_index_valid(instanced_geometry_index))
		return false;
#endif
	match_assert(THIS_FILE, 408, structure_globals.instanced_geometry_marker_initialized);
	match_assert(THIS_FILE, 409, instanced_geometry_index>=0 && instanced_geometry_index<k_maximum_instance_geometry_instances_per_structure_bsp);

	if (structure_globals.instanced_geometry_magic_numbers[instanced_geometry_index] != structure_globals.instanced_geometry_marker)
	{
		structure_globals.instanced_geometry_magic_numbers[instanced_geometry_index] = structure_globals.instanced_geometry_marker;
		return true;
	}
	else
	{
		return false;
	}
}

void structure_instanced_geometry_marker_end(void)
{
	match_assert(THIS_FILE, 426, structure_globals.instanced_geometry_marker_initialized);

	structure_globals.instanced_geometry_marker_initialized = false;
}

bool structure_render_surface_from_point_and_leaf(collision_result const *collision, geometry_lightmap_lookup *geometry, bool blocking)
{
	long surface_reference_index;
	bool success = false;
	structure_leaf *leaf;
	structure_bsp *structure = global_structure_bsp_get();
	structure_instanced_geometry_definition *definition = NULL;
	structure_instanced_geometry_instance *instance = NULL;
	real_point3d modified_point = collision->point;
	structure_cluster_data *cluster_data = NULL;
	long leaf_index = collision->leaf_index;
	long plane_index = collision->plane_designator & k_bsp3d_plane_designator_index_mask;
	long instance_index = collision->instanced_geometry_instance_index;

	if (collision->type == _collision_result_structure)
	{
		structure_cluster *cluster;

		leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);
		cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, leaf->cluster_index, structure_cluster);

		if (geometry_cache_block_load(&cluster->block_info))
		{
			cluster_data = TAG_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);
		}
	}
	else if (collision->type == _collision_result_instanced_geometry)
	{
		instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
		definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

		if (definition->render_leaves.count == 0)
		{
			return false;
		}

		leaf = TAG_BLOCK_GET_ELEMENT(&definition->render_leaves, leaf_index, structure_leaf);
		matrix4x3_inverse_transform_point(&instance->world_transform, &modified_point, &modified_point);

		if (geometry_cache_block_load(&definition->block_info))
		{
			cluster_data = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, structure_cluster_data);
		}
	}
	else
	{
		match_vassert(THIS_FILE, 731, false, "someone called structure_render_surface_from_point_and_leaf() with an unsupported collision result type");
	}

	geometry->lightmap_group_index = 0;

	if (cluster_data)
	{
		if (debug_structure_sampling)
		{
			render_debug_point(false, &collision->point, 0.1f, global_real_argb_cyan);
		}

		for (surface_reference_index = leaf->first_surface_reference_index;
			surface_reference_index < leaf->surface_reference_count + leaf->first_surface_reference_index;
			surface_reference_index++)
		{
			structure_surface_reference *surface_reference;

			if (instance_index == NONE)
			{
				surface_reference = TAG_BLOCK_GET_ELEMENT(&structure->surface_references, surface_reference_index, structure_surface_reference);
			}
			else
			{
				surface_reference = TAG_BLOCK_GET_ELEMENT(&definition->surface_references, surface_reference_index, structure_surface_reference);
			}

			if (surface_reference->bsp3d_node_index != NONE)
			{
				bsp3d_node *node;

				if (instance_index == NONE)
				{
					node = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.nodes, surface_reference->bsp3d_node_index, bsp3d_node);
				}
				else
				{
					node = TAG_BLOCK_GET_ELEMENT(&definition->bsp.bsp3d.nodes, surface_reference->bsp3d_node_index, bsp3d_node);
				}

				if (node->plane_index == plane_index || debug_structure_sampling)
				{
					long lightmap_index;
					long local_part_index;
					long vertex_index;
					real_point3d points[NUMBER_OF_VERTICES_PER_TRIANGLE];
					long strip_triangle_index;
					word *triangle_strip_indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.indices, surface_reference->strip_index, word);
					bool triangle_is_valid = false;

					structure_bsp_find_material_for_strip_index(cluster_data, surface_reference->strip_index, &lightmap_index, &local_part_index, &strip_triangle_index);
					triangle_is_valid = true;

					for (vertex_index = 0; vertex_index < NUMBER_OF_VERTICES_PER_TRIANGLE; vertex_index++)
					{
						triangle_is_valid = triangle_is_valid && rasterizer_debug_get_cluster_vertex_position(cluster_data, triangle_strip_indices[vertex_index], &points[vertex_index]);
					}

					if (triangle_is_valid)
					{
						if (!success && point_in_triangle3d(&modified_point, &points[0], &points[1], &points[2], &geometry->s, &geometry->t))
						{
							geometry->strip_index = strip_triangle_index;
							geometry->triangle_index = surface_reference->lightmap_triangle_index;
							geometry->lightmap_group_index = lightmap_index;
							geometry->part_index = local_part_index;
							geometry->cluster_index = leaf->cluster_index;
							geometry->instance_index = collision->instanced_geometry_instance_index;
							success = true;

							if (debug_structure_sampling)
							{
								render_debug_triangle(true, &points[0], &points[1], &points[2], node->plane_index == plane_index ? global_real_argb_green : global_real_argb_blue);
							}
							else
							{
								break;
							}
						}
						else if (debug_structure_sampling)
						{
							render_debug_triangle(true, &points[0], &points[1], &points[2], node->plane_index == plane_index ? global_real_argb_yellow : global_real_argb_red);
						}
					}
				}
			}
		}
	}

	return success;
}

bool structure_test_vector(real_point3d const *p, real_vector3d const *v, real_point3d *collision_point, long ignore_object_index, bool blocking, bool ignore_non_prt_objects, geometry_lightmap_lookup *geometry)
{
	unsigned long structure_test_flags = _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);
	collision_result new_collision;
	bool success = false;
	long pass_count;
	bool done;

	match_assert(THIS_FILE, 869, p);
	match_assert(THIS_FILE, 870, v);
	match_assert(THIS_FILE, 871, geometry);

	*collision_point = *p;

	if (!ignore_non_prt_objects)
	{
		structure_test_flags |= FLAG(_collision_test_objects_bit) | FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_objects_machines_bit);
	}
	else
	{
		structure_test_flags |= FLAG(_collision_test_objects_bit) | FLAG(_collision_test_ignore_non_prt_objects_bit);
	}

	if (!rasterizer_lightmaps_available())
	{
		return false;
	}

	geometry->cluster_index = NONE;
	geometry->instance_index = NONE;
	geometry->object_index = NONE;
	pass_count = 0;

	do
	{
		done = true;

		collision_log_begin_user(THIS_FILE, 896, _collision_user_structure_lighting);

		if (collision_test_vector(structure_test_flags, collision_point, v, ignore_object_index, NONE, &new_collision))
		{
			bool use_prt = false;
			bool use_structure = true;

			if (new_collision.object_index != NONE)
			{
				object_datum *object = object_get(new_collision.object_index);
				long object_type = object->object.object_identifier.get_type();
				bool lightmapped_scenery = object_type == _object_type_scenery && scenery_lightmapping_policy(new_collision.object_index) != _scenery_lightmapping_policy_dynamic;

				use_prt = !lightmapped_scenery && object_is_prt_and_lightmapped(new_collision.object_index, &geometry->render_model_index, &geometry->collision_model_index);
				use_structure = false;

				if (!use_prt && !lightmapped_scenery)
				{
					structure_test_flags = _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);
					use_structure = collision_test_vector(structure_test_flags, collision_point, v, NONE, NONE, &new_collision);
				}
			}

			if (use_prt)
			{
				success = structure_render_surface_from_object_collision(&new_collision, geometry->render_model_index, geometry);
			}
			else if (use_structure)
			{
				success = structure_render_surface_from_point_and_leaf(&new_collision, geometry, blocking);
			}

			if (!success && TEST_FLAG(new_collision.flags, _collision_surface_two_sided_bit))
			{
				if (++pass_count < MAXIMUM_STRUCTURE_TEST_VECTOR_COUNT)
				{
					point_from_line3d(collision_point, v, STRUCTURE_TEST_VECTOR_STEP, collision_point);
					done = false;
				}
			}
		}

		collision_log_end_user(THIS_FILE, 943);
	}
	while (!done);

	return success;
}

static bool structure_render_surface_from_object_collision(collision_result const *collision, long render_model_index, geometry_lightmap_lookup *geometry)
{
	bool success = false;
	bool leaves_mismatch = false;
	collision_model_instance instance;
	render_model_definition *render_model;
	char desired_detail_level;
	long region_count;
	char *desired_permutation_indices;
	char *last_rendered_permutation_indices;
	render_model_region *region;

	match_assert(THIS_FILE, 445, collision && geometry);
	match_assert(THIS_FILE, 446, collision->object_index!=NONE);
	match_assert(THIS_FILE, 447, geometry->render_model_index!=NONE && geometry->collision_model_index!=NONE);

	geometry->lightmap_group_index = NONE;
	geometry->object_index = NONE;
	geometry->section_index = NONE;
	geometry->part_index = NONE;
	geometry->strip_index = NONE;
	geometry->triangle_index = NONE;
	geometry->render_model_index = NONE;
	geometry->collision_model_index = NONE;

	render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	desired_detail_level = _geometry_detail_super_high;
	object_get_region_information(collision->object_index, &region_count, &desired_permutation_indices, &last_rendered_permutation_indices, NULL);
	region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, collision->region_index, render_model_region);

	if (desired_permutation_indices[collision->region_index] != NONE && desired_detail_level != NONE)
	{
		render_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, desired_permutation_indices[collision->region_index], render_model_permutation);

		geometry->section_index = permutation->section_indices[desired_detail_level];
	}
	else
	{
		geometry->section_index = UNSIGNED_CHAR_MAX;
	}

	if (geometry->section_index != UNSIGNED_CHAR_MAX)
	{
		render_model_section *render_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, geometry->section_index, render_model_section);
		geometry_compression_info *section_compression_info = TAG_BLOCK_GET_ELEMENT(&render_model->compression_info, 0, geometry_compression_info);

		if (geometry_cache_block_load(&render_section->block_info))
		{
			long node_count = 0;
			real_matrix4x3 *node_matrices = object_get_node_matrices(collision->object_index, &node_count);
			real_point3d local_point = collision->point;

			if (node_count > 0)
			{
				render_model_node *node;

				matrix4x3_inverse_transform_point(&node_matrices[collision->node_index], &collision->point, &local_point);
				node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, collision->node_index, render_model_node);
				matrix4x3_inverse_transform_point(&node->default_inverse_matrix, &local_point, &local_point);
			}

			if (collision_model_instance_new(&instance, collision->object_index))
			{
				collision_bsp const *collision_bsp = collision_model_get_bsp(&instance, collision->bsp_reference);
				render_model_section_render_leaves *section_render_leaves;
				render_model_section_data *section_data;
				long node_map_index;

				match_assert(THIS_FILE, 508, collision_model_get_bsp_node_index(&instance, collision->bsp_reference)==collision->node_index);

				section_render_leaves = TAG_BLOCK_GET_ELEMENT(&render_model->section_render_leaves, geometry->section_index, render_model_section_render_leaves);
				section_data = TAG_BLOCK_GET_ELEMENT(&render_section->section_data, 0, render_model_section_data);
				node_map_index = NONE;

				if (section_data->node_map.count > 0)
				{
					byte *node_map = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, 0, byte);

					for (long index = 0; index < section_data->node_map.count; index++)
					{
						if (node_map[index] == collision->node_index)
						{
							node_map_index = index;
							break;
						}
					}
				}

				if (node_map_index != NONE)
				{
					render_model_node_render_leaves *node_render_leaves = TAG_BLOCK_GET_ELEMENT(&section_render_leaves->node_render_leaves, node_map_index, render_model_node_render_leaves);

					if (node_render_leaves->leaves.count == collision_bsp->leaves.count)
					{
						structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&node_render_leaves->leaves, collision->leaf_index, structure_leaf);

						for (long surface_reference_index = leaf->first_surface_reference_index;
							surface_reference_index < leaf->surface_reference_count + leaf->first_surface_reference_index && !success;
							surface_reference_index++)
						{
							if (surface_reference_index < 0 || surface_reference_index >= node_render_leaves->surface_references.count)
							{
								continue;
							}

							structure_surface_reference *surface_reference = TAG_BLOCK_GET_ELEMENT(&node_render_leaves->surface_references, surface_reference_index, structure_surface_reference);

							if (surface_reference->bsp3d_node_index != NONE)
							{
								if (surface_reference->bsp3d_node_index < collision_bsp->bsp3d.nodes.count)
								{
									bsp3d_node *bsp_node = TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.nodes, surface_reference->bsp3d_node_index, bsp3d_node);

									if (bsp_node->plane_index == (collision->plane_designator & k_bsp3d_plane_designator_index_mask))
									{
										render_model_section_data *render_section_data = TAG_BLOCK_GET_ELEMENT(&render_section->section_data, 0, render_model_section_data);
										geometry_section *section = &render_section_data->section;
										word *strip_indices = TAG_BLOCK_GET_ELEMENT(&section->indices, surface_reference->strip_index, word);
										real_point3d local_triangle_points[NUMBER_OF_VERTICES_PER_TRIANGLE];
										long vertex_node_index;

										for (long vertex_index = 0; vertex_index < NUMBER_OF_VERTICES_PER_TRIANGLE; vertex_index++)
										{
											rasterizer_get_geometry_section_vertex(section, section_compression_info, strip_indices[vertex_index], &local_triangle_points[vertex_index], &vertex_node_index);
										}

										if (point_in_triangle3d(&local_point, &local_triangle_points[0], &local_triangle_points[1], &local_triangle_points[2], &geometry->s, &geometry->t))
										{
											success = true;
											geometry->lightmap_group_index = NONE;
											geometry->object_index = collision->object_index;
											geometry->part_index = 0;

											/* strip_index is not set yet, so the part is always the first */
											for (long part_index = 0; part_index < section->parts.count; part_index++)
											{
												geometry_part *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part);

												if (geometry->strip_index >= part->indices_start_index && geometry->strip_index < part->indices_start_index + part->indices_length)
												{
													geometry->part_index = part_index;
													break;
												}
											}

											geometry->strip_index = surface_reference->strip_index;
											geometry->triangle_index = surface_reference->lightmap_triangle_index;
											geometry->render_model_index = render_model_index;
											geometry->region_index = collision->region_index;
											geometry->node_index = vertex_node_index;

											if (debug_structure_sampling)
											{
												real_point3d temp[NUMBER_OF_VERTICES_PER_TRIANGLE];
												render_model_node *model_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, collision->node_index, render_model_node);

												matrix4x3_transform_point(&model_node->default_inverse_matrix, &local_triangle_points[0], &local_triangle_points[0]);
												matrix4x3_transform_point(&model_node->default_inverse_matrix, &local_triangle_points[1], &local_triangle_points[1]);
												matrix4x3_transform_point(&model_node->default_inverse_matrix, &local_triangle_points[2], &local_triangle_points[2]);
												matrix4x3_transform_point(&node_matrices[collision->node_index], &local_triangle_points[0], &temp[0]);
												matrix4x3_transform_point(&node_matrices[collision->node_index], &local_triangle_points[1], &temp[1]);
												matrix4x3_transform_point(&node_matrices[collision->node_index], &local_triangle_points[2], &temp[2]);
												render_debug_triangle(true, &temp[0], &temp[1], &temp[2], global_real_argb_blue);
											}

											break;
										}
										else if (debug_structure_sampling)
										{
											real_point3d temp[NUMBER_OF_VERTICES_PER_TRIANGLE];
											render_model_node *model_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, collision->node_index, render_model_node);

											matrix4x3_transform_point(&model_node->default_inverse_matrix, &local_triangle_points[0], &local_triangle_points[0]);
											matrix4x3_transform_point(&model_node->default_inverse_matrix, &local_triangle_points[1], &local_triangle_points[1]);
											matrix4x3_transform_point(&model_node->default_inverse_matrix, &local_triangle_points[2], &local_triangle_points[2]);
											matrix4x3_transform_point(&node_matrices[collision->node_index], &local_triangle_points[0], &temp[0]);
											matrix4x3_transform_point(&node_matrices[collision->node_index], &local_triangle_points[1], &temp[1]);
											matrix4x3_transform_point(&node_matrices[collision->node_index], &local_triangle_points[2], &temp[2]);
											render_debug_triangle(true, &temp[0], &temp[1], &temp[2], global_real_argb_yellow);
										}
									}
								}
							}
							else
							{
								leaves_mismatch = true;
								break;
							}
						}
					}
					else
					{
						leaves_mismatch = true;
					}
				}
				else
				{
					leaves_mismatch = true;
				}
			}
		}
	}

	if (leaves_mismatch)
	{
		static bool warned = false;
		static long warning_countdown = k_prt_collision_warning_interval;

		success = false;

		if (!warned)
		{
			warned = true;
			error(_error_silent, "PRT object %s collision does not match render model. YOU WILL NOT BE ABLE TO SAMPLE LIGHTING", tag_name_strip_path(tag_get_name(render_model_index)));
			warning_countdown = k_prt_collision_warning_interval;
		}
		else if (warning_countdown-- == 0)
		{
			warned = false;
		}
	}

	return success;
}

bool structure_get_geometry(collision_result const *collision, geometry_lightmap_lookup *geometry)
{
	bool success = false;
	collision_result temp_collision;
	bool use_prt;
	bool use_structure;

	match_assert(THIS_FILE, 957, collision);
	match_assert(THIS_FILE, 958, geometry);

	if (!rasterizer_lightmaps_available())
	{
		return false;
	}

	geometry->cluster_index = NONE;
	geometry->instance_index = NONE;
	geometry->object_index = NONE;

	use_prt = false;
	use_structure = collision->type == _collision_result_structure || collision->type == _collision_result_instanced_geometry;

	if (collision->object_index != NONE)
	{
		object_datum *object = object_get(collision->object_index);
		long type = object->object.object_identifier.get_type();
		bool lightmapped_scenery = type == _object_type_scenery && scenery_lightmapping_policy(collision->object_index) != _scenery_lightmapping_policy_dynamic;

		use_prt = !lightmapped_scenery && object_is_prt_and_lightmapped(collision->object_index, &geometry->render_model_index, &geometry->collision_model_index);
		use_structure = false;

		if (!use_prt && !lightmapped_scenery)
		{
			unsigned long flags = _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);

			use_structure = collision_test_vector(flags, &collision->point, global_down3d, NONE, NONE, &temp_collision);
			collision = &temp_collision;
		}
	}

	if (use_prt)
	{
		success = structure_render_surface_from_object_collision(collision, geometry->render_model_index, geometry);
	}
	else if (use_structure)
	{
		success = structure_render_surface_from_point_and_leaf(collision, geometry, true);
	}

	return success;
}

real structure_distance_to_portal(structure_bsp const *structure, cluster_portal const *portal, real_point3d const *point)
{
	real distance_from_plane;
	real distance_from_portal_normal_sq;
	real_plane3d *portal_plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
	real distance;
	real_vector3d parallel_distance_vector;
	real_vector3d perpendicular_distance_vector;
	real_vector3d distance_vector;

	vector_from_points3d(&portal->centroid, point, &distance_vector);
	component_vectors_from_normal3d(&distance_vector, &portal_plane->n, &parallel_distance_vector, &perpendicular_distance_vector);

	distance_from_plane = dot_product3d(&parallel_distance_vector, &portal_plane->n);
	distance_from_portal_normal_sq = magnitude_squared3d(&perpendicular_distance_vector);

	if (distance_from_portal_normal_sq <= SQR(portal->bounding_radius))
	{
		distance = fabs(distance_from_plane);
	}
	else
	{
		distance = square_root(SQR(distance_from_plane) + SQR(square_root(distance_from_portal_normal_sq) - portal->bounding_radius));
	}

	return distance;
}

bool structure_get_sky(long cluster_index, long *visible_sky_index, real_rgb_color *clear_color, bool *clear_color_active)
{
	scenario *scenario = global_scenario_get();
	structure_bsp *structure = global_structure_bsp_get();
	bool success = false;

	match_assert(THIS_FILE, 1110, visible_sky_index);
	match_assert(THIS_FILE, 1111, clear_color);
	match_assert(THIS_FILE, 1112, clear_color_active);

	*clear_color_active = false;
	*visible_sky_index = NONE;

	if (cluster_index != NONE)
	{
		s_sky_definition *sky;

		*visible_sky_index = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster)->scenario_visible_sky_index;

		if (*visible_sky_index == NONE && TEST_FLAG(scenario->flags, _scenario_always_draw_sky_bit) && scenario->sky_references.count > 0)
		{
			*visible_sky_index = 0;
		}

		sky = scenario_get_sky_definition((short)*visible_sky_index, NULL);

		if (sky && sky->render_model.index != NONE)
		{
			success = true;

			if (TEST_FLAG(sky->flags, _sky_clear_color_bit))
			{
				*clear_color = sky->clear_color;
				*clear_color_active = true;
			}
		}
	}

	return success;
}

void structure_cluster_get_bounding_sphere(long cluster_index, real_point3d *center, real *radius)
{
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, structure_cluster);
	real_point3d box_max;

	center->x = (cluster->bounds.x1 + cluster->bounds.x0) / 2.0f;
	center->y = (cluster->bounds.y1 + cluster->bounds.y0) / 2.0f;
	center->z = (cluster->bounds.z1 + cluster->bounds.z0) / 2.0f;
	box_max.x = cluster->bounds.x1;
	box_max.y = cluster->bounds.y1;
	box_max.z = cluster->bounds.z1;
	*radius = distance3d(center, &box_max);
}

void render_debug_fog_planes(void)
{
}
