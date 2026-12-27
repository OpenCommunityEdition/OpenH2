/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/geometry_subclusterizer.h"
#include "tool/geometry/import_structure.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/geometry/structure_geometry/structure_scene.h"

#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_build_instanced_geometries.cpp"

enum
{
	MAXIMUM_POOP_CLUSTER_BITS = 512
};

/* ---------- types */

struct poop_render_clusters
{
	array_template<structure_builder_cluster> clusters;
	array_template<long> connected_triangle_subcluster_indices;
};

/* Marks the clusters that the polygons lie in. */
class poop_triangle_thrower : public bsp_polygon_chopper
{
public:
	poop_triangle_thrower(structure_builder *builder, long *hit_cluster_bitvector) :
		bsp_polygon_chopper(builder->collision->bsp3d_nodes.count, builder->collision->bsp3d_nodes.get_elements(), builder->collision->planes.count, builder->collision->planes.get_elements(), _bsp3d_epsilon, true, false),
		builder(builder),
		hit_cluster_bitvector(hit_cluster_bitvector)
	{
	}

	bool chop_triangle(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_plane3d const *plane);

protected:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index);

	structure_builder *builder;
	long *hit_cluster_bitvector;
};

/* Finds the triangles in the leaves of the collision bsp of a poop. */
class c_poop_render_triangle_thrower : public bsp_polygon_chopper
{
public:
	c_poop_render_triangle_thrower(collision_geometry *collision, connected_geometry *connected, array_template<structure_builder_leaf> *leaves) :
		bsp_polygon_chopper(collision->bsp3d_nodes.count, collision->bsp3d_nodes.get_elements(), collision->planes.count, collision->planes.get_elements(), _bsp3d_epsilon, true, false),
		collision(collision),
		connected(connected),
		leaves(leaves)
	{
	}

	bool chop_triangle(long triangle_index)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);

		connected_material const *material = connected->materials.get_element(triangle->material_index);

		if (TEST_BIT(material->flags, _connected_material_render_bit))
		{
			real_polygon3d polygon;
			long i;

			polygon.resize(k_vertices_per_triangle_count);
			for (i = 0; i < k_vertices_per_triangle_count; i++)
			{
				long point_index = connected->vertices.get_element(triangle->vertex_indices[i])->point_index;

				polygon.element(i) = connected->points.get_element(point_index)->position;
			}

			if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator))
			{
				plane3d_negate(&connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator)).plane, &triangle_plane);
			}
			else
			{
				triangle_plane = connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator)).plane;
			}

			polygon_plane_designator = collision->get_bsp_plane(triangle->plane_designator);
			this->triangle_index = triangle_index;
			current_depth = 0;
			chop(polygon, polygon_plane_designator);
		}

		return true;
	}

protected:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index != NONE)
		{
			large_collision_leaf const *collision_leaf = collision->leaves.get_element(leaf_index);
			structure_builder_leaf *leaf = leaves->get_element(leaf_index);

			leaf->cluster_index = 0;

			leaf_surface_reference *surface_reference = leaf->surface_references.get_new_element();

			surface_reference->connected_triangle_index = triangle_index;
			surface_reference->bsp3d_node_index = on_node_index;
		}
	}

	real_plane3d triangle_plane;
	collision_geometry *collision;
	connected_geometry *connected;
	array_template<structure_builder_leaf> *leaves;
	long triangle_index;
};

/* ---------- prototypes */

static bool build_poop_connected_geometry(long poop_definition_index, structure_poop_definition const *poop_definition, intermediate_geometry const *geometry, connected_geometry *poop_connected_geometry, error_report_state *poop_error_state, bool legacy_shader_names, bool verbose);
static bool build_poop_render_leaves(array_template<structure_poop_definition> const *poop_definitions, collision_geometry *collision, connected_geometry *connected, long poop_definition_index, array_template<structure_builder_leaf> *leaves);
static bool find_poop_instance_clusters(long structure_bsp_index, structure_builder *builder, structure_scene const *scene);

static void initialize_poop_process_parameters(connected_geometry_process_parameters *process_parameters);

/* ---------- globals */

long g_maximum_instanced_geometry_subcluster_volume = 2;

/* ---------- code */

bool structure_builder::build_instanced_geometries(long structure_bsp_index, structure_scene const *scene, render_geometry *structure_render_geometry, bool legacy_shader_names)
{
	bool success = true;
	bool verbose = TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit);
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	connected_geometry_process_parameters parameters;

	initialize_poop_process_parameters(&parameters);

	long poop_definition_index;

	for (poop_definition_index = 0; poop_definition_index < scene->poop_definitions.count; poop_definition_index++)
	{
		connected_geometry poop_connected_geometry;
		render_geometry poop_render_geometry;
		poop_render_clusters poop_cluster;
		connected_geometry poop_collision_connected_geometry;
		collision_geometry poop_collision_geometry;
		array_template<structure_builder_leaf> render_leaves;
		structure_poop_definition const *poop_definition = scene->poop_definitions.get_element(poop_definition_index);

		wprintf(c_string_resource(3769).c_str(), c_string_converter(poop_definition->name).get_wide());
		error_state->set_transform(&poop_definition->orientation);

		success = success && build_poop_connected_geometry(poop_definition_index, poop_definition, poop_definition->render_geometry, &poop_connected_geometry, error_state, legacy_shader_names, verbose);
		success = success && poop_connected_geometry.process(&parameters);

		if (success)
		{
			long section_count = poop_connected_geometry.sections.count;

			poop_cluster.clusters.resize(section_count);
			success = success && build_geometry_subclusters(&poop_cluster.clusters, &poop_cluster.connected_triangle_subcluster_indices, &poop_connected_geometry, g_maximum_instanced_geometry_subcluster_volume, NONE, false, verbose);
			success = success && ::divide_geometry_by_subclusters(&poop_cluster.clusters, &poop_cluster.connected_triangle_subcluster_indices, &poop_connected_geometry);
		}

		if (success)
		{
			array_template<long> point_map;
			array_template<long> vertex_map;
			array_template<long> edge_map;
			array_template<long> triangle_map;
			unsigned long organize_flags = FLAG(_connected_geometry_organize_sort_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_material_bit);

			success = success && poop_connected_geometry.organize(organize_flags, &point_map, &vertex_map, &edge_map, &triangle_map);
			success = success && remap_connected_indices(&poop_cluster.clusters, &poop_cluster.connected_triangle_subcluster_indices, NULL, NULL, &poop_connected_geometry, &point_map, &vertex_map, &edge_map, &triangle_map, FLAG(_structure_builder_status_built_subclusters_bit));
		}

		if (success)
		{
			poop_render_geometry.setup(&poop_connected_geometry, NULL, &poop_cluster.clusters, &structure_render_geometry->materials, error_state);
			success = success && poop_render_geometry.process(NONE, false, false, true, 1);
		}

		if (success)
		{
			if (poop_definition->collision_geometry)
			{
				connected_geometry_process_parameters local_parameters;

				initialize_poop_process_parameters(&local_parameters);
				SET_FLAG(local_parameters.flags, _connected_geometry_process_weld_vertices_bit, false);
				SET_FLAG(local_parameters.flags, _connected_geometry_process_build_tangent_space_bit, false);
				success = success && build_poop_connected_geometry(poop_definition_index, poop_definition, poop_definition->collision_geometry, &poop_collision_connected_geometry, error_state, legacy_shader_names, verbose);
				success = success && poop_collision_connected_geometry.process(&local_parameters);
				poop_collision_geometry.setup(&poop_collision_connected_geometry, NONE, error_state, verbose ? FLAG(_collision_geometry_verbose_bit) : 0);
			}
			else
			{
				poop_collision_geometry.setup(&poop_connected_geometry, NONE, error_state, verbose ? FLAG(_collision_geometry_verbose_bit) : 0);
			}

			if (poop_collision_geometry.has_collision_triangles())
			{
				success = success && poop_collision_geometry.build_bsp3d();
				success = success && poop_collision_geometry.build_collision_geometry();
				success = success && poop_collision_geometry.reduce_collision_geometry();
				success = success && poop_collision_geometry.build_collision_bsp();
				success = success && poop_collision_geometry.valid_for_tag();
			}
		}

		render_leaves.resize(0);
		if (TEST_BIT(poop_collision_geometry.status_flags, _collision_geometry_status_built_collision_geometry_bit) && !poop_definition->collision_geometry)
		{
			success = success && build_poop_render_leaves(&scene->poop_definitions, &poop_collision_geometry, &poop_connected_geometry, poop_definition_index, &render_leaves);
		}

		if (success)
		{
			write_poop_definition(structure, &scene->poop_definitions, poop_definition_index, &poop_connected_geometry, &poop_render_geometry, &poop_cluster.clusters, poop_definition->collision_geometry ? &poop_collision_connected_geometry : &poop_connected_geometry, &poop_collision_geometry, &render_leaves);
		}
	}

	error_state->set_transform(global_identity_orientation);
	find_poop_instance_clusters(structure_bsp_index, this, scene);

	if (success)
	{
		long poop_instance_index;

		for (poop_instance_index = 0; poop_instance_index < scene->poop_instances.count; poop_instance_index++)
		{
			write_poop_instance(structure, scene, poop_instance_index);
		}
	}

	return success;
}

static void initialize_poop_process_parameters(connected_geometry_process_parameters *process_parameters)
{
	csmemset(process_parameters, 0, sizeof(*process_parameters));
	process_parameters->flags = FLAG(_connected_geometry_process_weld_points_bit) |
		FLAG(_connected_geometry_process_weld_vertices_bit) |
		FLAG(_connected_geometry_process_build_tangent_space_bit) |
		FLAG(_connected_geometry_process_build_edges_bit) |
		FLAG(_connected_geometry_process_remove_seam_sealers_bit) |
		FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
		FLAG(_connected_geometry_process_build_breakable_surfaces_bit) |
		FLAG(_connected_geometry_process_build_planes_bit) |
		FLAG(_connected_geometry_process_compute_world_bounds_bit) |
		FLAG(_connected_geometry_process_remove_duplicate_markers_bit);
	process_parameters->point_precise_position_tolerance = 1.0f / 2048.0f;
	process_parameters->point_coarse_position_tolerance = 1.0f / 256.0f;
	process_parameters->point_node_weight_tolerance = 0.0f;
	process_parameters->vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
	process_parameters->vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
	process_parameters->vertex_normal_tolerance = 1.0f;
	process_parameters->triangle_tangent_space_tolerance = 60.0f;
	process_parameters->vertex_tangent_space_tolerance = 60.0f;
	process_parameters->plane_builder_flags = 3;
	process_parameters->tiny_geometry_size = 1.0f / 128.0f;
	process_parameters->tiny_add_point_distance_tolerance = 1.0f / 1024.0f;
	process_parameters->tiny_move_point_distance_tolerance = 1.0f / 512.0f;
	process_parameters->large_geometry_size = 1.0f / 8.0f;
	process_parameters->large_add_point_distance_tolerance = 1.0f / 256.0f;
	process_parameters->large_move_point_distance_tolerance = 1.0f / 64.0f;
	process_parameters->add_triangle_normal_angle_tolerance = 2.0f;
	process_parameters->merge_plane_normal_angle_tolerance = 3.0f;
	process_parameters->merge_plane_tolerance_scale = 1.0f;
	process_parameters->node_weight_epsilon = 1.0f / 64.0f;
}

static bool build_poop_connected_geometry(long poop_definition_index, structure_poop_definition const *poop_definition, intermediate_geometry const *geometry, connected_geometry *poop_connected_geometry, error_report_state *poop_error_state, bool legacy_shader_names, bool verbose)
{
	bool success = true;
	connected_geometry_load_parameters poop_connected_parameters;
	real_orientation inverse_applied_orientation;

	match_assert(THIS_FILE, 249, poop_definition && poop_connected_geometry && poop_error_state);

	csmemset(&poop_connected_parameters, 0, sizeof(poop_connected_parameters));
	poop_connected_parameters.flags = FLAG(_connected_geometry_load_collision_bit) |
		FLAG(_connected_geometry_load_shaders_bit) |
		FLAG(_connected_geometry_load_environment_shaders_bit) |
		FLAG(_connected_geometry_load_shaders_using_collections_bit) |
		(legacy_shader_names ? FLAG(_connected_geometry_load_legacy_shader_names_bit) : 0);
	poop_connected_parameters.forced_geometry_classification = 1;

	orientation_inverse(&poop_definition->orientation, &inverse_applied_orientation);
	poop_connected_geometry->setup(poop_definition->name, L"", &inverse_applied_orientation, poop_error_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) | FLAG(_connected_geometry_parameter_ignore_regions_bit) | FLAG(_connected_geometry_parameter_ignore_LODs_bit));

	success = success && poop_connected_geometry->add_intermediate_geometry(geometry, &poop_connected_parameters);
	success = success && poop_connected_geometry->build();

	return success;
}

static bool build_poop_render_leaves(array_template<structure_poop_definition> const *poop_definitions, collision_geometry *collision, connected_geometry *connected, long poop_definition_index, array_template<structure_builder_leaf> *leaves)
{
	structure_poop_definition const *poop_definition = poop_definitions->get_element(poop_definition_index);
	c_poop_render_triangle_thrower thrower(collision, connected, leaves);
	long triangle_index;

	leaves->resize(collision->leaves.count);
	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		thrower.chop_triangle(triangle_index);
	}

	return true;
}

static bool find_poop_instance_clusters(long structure_bsp_index, structure_builder *builder, structure_scene const *scene)
{
	long poop_instance_index;

	for (poop_instance_index = 0; poop_instance_index < scene->poop_instances.count; poop_instance_index++)
	{
		long hit_cluster_bitvector[MAXIMUM_POOP_CLUSTER_BITS / LONG_BITS];
		long poop_cluster_count = 0;
		poop_triangle_thrower thrower(builder, hit_cluster_bitvector);
		structure_poop_instance const *poop_instance = scene->poop_instances.get_element(poop_instance_index);
		structure_poop_definition const *poop_definition = scene->poop_definitions.get_element(poop_instance->definition_index);
		real_matrix4x3 inverse_default_transform;
		real_matrix4x3 instance_transform;
		long triangle_index;

		csmemset(hit_cluster_bitvector, 0, sizeof(hit_cluster_bitvector));
		matrix4x3_from_orientation(&inverse_default_transform, &poop_definition->orientation);
		matrix4x3_inverse(&inverse_default_transform, &inverse_default_transform);
		matrix4x3_from_orientation(&instance_transform, &poop_instance->orientation);
		matrix4x3_multiply(&instance_transform, &inverse_default_transform, &instance_transform);

		for (triangle_index = 0; triangle_index < poop_definition->render_geometry->triangles.count; triangle_index++)
		{
			intermediate_triangle const *triangle = poop_definition->render_geometry->triangles.get_element(triangle_index);
			real_point3d transformed_vertices[NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE];
			real_plane3d plane;
			long i;

			for (i = 0; i < NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE; i++)
			{
				intermediate_vertex const *vertex = poop_definition->render_geometry->vertices.get_element(triangle->vertex_indices[i]);

				matrix4x3_transform_point(&instance_transform, &vertex->position, &transformed_vertices[i]);
			}

			plane3d_from_points(&plane, &transformed_vertices[0], &transformed_vertices[1], &transformed_vertices[2]);
			thrower.chop_triangle(&transformed_vertices[0], &transformed_vertices[1], &transformed_vertices[2], &plane);
		}

		long cluster_index;

		for (cluster_index = 0; cluster_index < builder->clusters.count; cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 367, hit_cluster_bitvector), cluster_index))
			{
				structure_builder_cluster *cluster = builder->clusters.get_element(cluster_index);

				cluster->instanced_geometry_indices.new_element() = poop_instance_index;
				poop_cluster_count++;
			}
		}

		if (poop_cluster_count == 0)
		{
			error(_error_silent, c_string_resource(3770).c_str(), c_string_converter(poop_instance->name).get_wide());
		}
	}

	return true;
}

bool poop_triangle_thrower::chop_triangle(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_plane3d const *plane)
{
	real_polygon3d polygon;

	polygon_plane_designator = NONE;
	polygon_plane = *plane;
	polygon.resize(3);
	polygon.element(0) = *point0;
	polygon.element(1) = *point1;
	polygon.element(2) = *point2;
	current_depth = 0;
	chop(polygon, NONE);

	return true;
}

void poop_triangle_thrower::leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
{
	if (leaf_index != NONE)
	{
		structure_builder_leaf const *leaf = builder->leaves.get_element(leaf_index);

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 288, hit_cluster_bitvector), leaf->cluster_index, true);
	}
}
