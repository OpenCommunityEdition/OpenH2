/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/import_render_model.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/render_geometry/prt_simulation.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\import_render_model.cpp"

enum
{
	_import_render_model_verbose_bit = 0,
	_import_render_model_accurate_bit,
	_import_render_model_prt_bit
};

enum
{
	MAXIMUM_SECTIONS_PER_RENDER_MODEL = 255,
	MAXIMUM_NODES_PER_MODEL_RENDER_LEAF_REGION = 6
};

/* ---------- types */

struct model_render_leaf_triangle
{
	long connected_triangle_index;
	long node_index;
};

struct model_render_leaf
{
	long section_index;
	long unused;
	array_template<model_render_leaf_triangle> triangles;
};

/* the leaves of one node of a section */
typedef array_template<model_render_leaf> model_render_leaves;

struct model_render_leaves_reference
{
	long section_index;
	long region_node_index;
	long render_leaves_index;
};

struct region_node
{
	long node_index;
	long section_index;
};

/* Drops the triangles of a render model into the leaves of the bsp of one node. */
class model_render_leaf_builder : public bsp_polygon_chopper
{
public:
	model_render_leaf_builder(collision_geometry &collision, connected_geometry const *geometry, model_render_leaves *render_leaves) :
		bsp_polygon_chopper(collision.bsp3d_nodes.count, collision.bsp3d_nodes.get_elements(), collision.planes.count, collision.planes.get_elements(), 3.0f / 4096.0f, true, false),
		model_collision_geometry(collision),
		geometry(geometry),
		render_leaves(render_leaves)
	{
	}

	bool add_triangle(long triangle_index);

protected:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index != NONE)
		{
			large_collision_leaf const *collision_leaf = model_collision_geometry.leaves.get_element(leaf_index);
			model_render_leaf *render_leaf = render_leaves->get_element(leaf_index);

			render_leaf->section_index = section_index;

			model_render_leaf_triangle *triangle = render_leaf->triangles.get_new_element();
			triangle->connected_triangle_index = triangle_index;
			triangle->node_index = on_node_index;
		}
	}

private:
	long unknown[4]; /* nothing here uses them */
	collision_geometry &model_collision_geometry;
	connected_geometry const *geometry;
	model_render_leaves *render_leaves;
	long triangle_index;
	long section_index;
};

/* ---------- prototypes */

static bool import_single_render_model(char const *name, unsigned long flags);
static bool bulk_import_render_model(char const *directory, char const *name, char const *object_directory);
static bool import_render_model_from_directory(unsigned long flags, long tag_index, char const *directory_name, s_file_reference const *directory);
static void write_render_leaves_to_tag(render_model_definition *render_model, model_render_leaves const *render_leaves, array_template<connected_triangle_render_mapping> const *connected_to_render_triangle_mapping);
static void find_region_nodes(long region_index, connected_geometry const *geometry, array_template<region_node> *nodes_per_region);
static bool build_render_leaves(connected_geometry const *geometry, connected_geometry *lod_geometry, model_render_leaves *render_leaves);
static void initialize_process_parameters(connected_geometry_process_parameters *parameters, bool accurate, real size, error_report_state *report_state);
static void initialize_prt_process_parameters(connected_geometry_process_parameters *parameters, bool transform_points_node_relative);

/* ---------- globals */

/* ---------- code */

void import_render_model(char **arguments)
{
	import_single_render_model(arguments[0], 0);
}

void import_render_model_verbose(char **arguments)
{
	import_single_render_model(arguments[0], FLAG(_import_render_model_verbose_bit));
}

void import_render_model_accurate(char **arguments)
{
	import_single_render_model(arguments[0], FLAG(_import_render_model_accurate_bit));
}

void import_render_model_prt(char **arguments)
{
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];

	import_single_render_model(arguments[0], FLAG(_import_render_model_prt_bit));
	if (tool_build_paths(arguments[0], "render", &data_directory, tag_path, tag_name))
	{
		simulate_render_model_prt(tag_name);
	}
}

void bulk_render(char **arguments)
{
	bulk_import(arguments[0], bulk_import_render_model);
}

static bool bulk_import_render_model(char const *directory, char const *name, char const *object_directory)
{
	char object_name[512];

	csnzprintf(object_name, sizeof(object_name), "%s\\%s", directory, name);
	import_single_render_model(object_name, 0);

	return true;
}

static bool import_single_render_model(char const *name, unsigned long flags)
{
	bool success = true;
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];

	if (tool_build_paths(name, "render", &data_directory, tag_path, tag_name))
	{
		long tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, tag_name, 7);

		if (tag_index != NONE)
		{
			render_model_definition *render_model = render_model_definition_get(tag_index);

			if (!tag_import_check_previous_version(&render_model->import_info) ||
				!tool_import_files_needed(&render_model->import_info, intermediate_geometry_import_definitions, k_intermediate_geometry_import_definition_count, &data_directory))
			{
				success = false;
			}

			tag_unload(tag_index);
		}

		if (success)
		{
			tag_index = tag_new(RENDER_MODEL_DEFINITION_TAG, tag_name);
			if (tag_index != NONE)
			{
				if (tool_can_save_tag(tag_index, false))
				{
					if (import_render_model_from_directory(flags, tag_index, tag_path, &data_directory))
					{
						success = true;
						tag_save(tag_index);
					}
					else
					{
						error(_error_silent, "### ERROR unable to import render model '%s'", tag_name);
						success = false;
					}
				}
				else
				{
					error(_error_silent, "### ERROR render model '%s' is not writable (is it checked out from sourcesafe?)", tag_name);
					success = false;
				}

				tag_unload(tag_index);
			}
			else
			{
				error(_error_silent, "### ERROR unable to create render model '%s'", tag_name);
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR unable to find 'render' data directory for '%s'", name);
		success = false;
	}

	return success;
}

static bool import_render_model_from_directory(unsigned long flags, long tag_index, char const *directory_name, s_file_reference const *directory)
{
	bool success = true;
	bool verbose = TEST_FLAG(flags, _import_render_model_verbose_bit);
	render_model_definition *render_model = render_model_definition_get(tag_index);
	error_report_state report_state(verbose);
	connected_geometry geometry;
	connected_geometry lod_geometry;
	render_geometry render_geometry;
	bool prt = TEST_FLAG(flags, _import_render_model_prt_bit);
	model_render_leaves render_leaves[MAXIMUM_SECTIONS_PER_RENDER_MODEL * MAXIMUM_NODES_PER_MODEL_RENDER_LEAF_REGION];
	connected_geometry_process_parameters process_parameters;
	char name[256];

	tool_progress_set_persistent(verbose);

	success = success && tag_import_begin(&render_model->import_info);

	if (success)
	{
		geometry.setup(tag_get_name(tag_index), directory_name, global_identity_orientation, &report_state, verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0);
		render_geometry.setup(&geometry, NULL, NULL, NULL, &report_state);
		if (prt)
		{
			lod_geometry.setup(tag_get_name(tag_index), directory_name, global_identity_orientation, &report_state,
				(verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) | FLAG(_connected_geometry_parameter_ignore_LODs_bit));
		}

		{
			connected_geometry_load_parameters load_parameters;

			csmemset(&load_parameters, 0, sizeof(load_parameters));
			load_parameters.flags = FLAG(_connected_geometry_load_sections_bit) |
				FLAG(_connected_geometry_load_shaders_bit) |
				FLAG(_connected_geometry_load_shaders_using_collections_bit) |
				FLAG(_connected_geometry_load_shaders_using_directories_bit);
			load_parameters.forced_geometry_classification = NONE;
			intermediate_geometry_load_directory(directory, &geometry, verbose, &load_parameters, &render_model->import_info);

			if (prt)
			{
				load_parameters.forced_geometry_classification = 1;
				load_parameters.flags = FLAG(_connected_geometry_load_sections_bit) |
					FLAG(_connected_geometry_load_sections_by_node_bit) |
					FLAG(_connected_geometry_load_collision_bit) |
					FLAG(_connected_geometry_load_only_last_file_bit);
				intermediate_geometry_load_directory(directory, &lod_geometry, verbose, &load_parameters, &render_model->import_info);
				match_vassert(THIS_FILE, 150, lod_geometry.intermediate_geometry_count > 0, "PRT no lod connected: some JMS files failed to load");
			}
		}

		if (geometry.intermediate_geometry_failed_count > 0)
		{
			error(_error_silent, "### ERROR some JMS files failed to load");
		}

		if (geometry.intermediate_geometry_count == 0)
		{
			file_reference_get_name(directory, FLAG(_name_directory_bit), name);
			error(_error_silent, "### ERROR couldn't load any JMS files from directory '%s'", name);
			success = false;
		}
	}

	if (success)
	{
		success = success && geometry.build();
		if (prt)
		{
			success = success && lod_geometry.build();
		}
	}

	if (success)
	{
		if (!prt)
		{
			real size = MAX(geometry.world_bounds.x1 - geometry.world_bounds.x0,
				MAX(geometry.world_bounds.y1 - geometry.world_bounds.y0, geometry.world_bounds.z1 - geometry.world_bounds.z0));
			bool accurate = TEST_FLAG(flags, _import_render_model_accurate_bit);

			initialize_process_parameters(&process_parameters, accurate, size, &report_state);
		}
		else
		{
			initialize_prt_process_parameters(&process_parameters, false);
		}
	}

	if (success)
	{
		success = success && geometry.process(&process_parameters);

		if (prt)
		{
			initialize_prt_process_parameters(&process_parameters, true);
			success = success && lod_geometry.process(&process_parameters);
		}
	}

	if (success && !geometry.organize(FLAG(_connected_geometry_organize_sort_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_material_bit), NULL, NULL, NULL, NULL))
	{
		success = false;
	}

	if (success)
	{
		bool is_stripified = !TEST_FLAG(flags, _import_render_model_prt_bit);
		bool split_subparts_by_rigid_node = TEST_FLAG(flags, _import_render_model_prt_bit);

		success = success && render_geometry.process(RENDER_MODEL_DEFINITION_TAG, is_stripified, true, split_subparts_by_rigid_node, TEST_FLAG(flags, _import_render_model_prt_bit) ? 2 : 0);
	}

	if (success)
	{
		connected_geometry_summary summary;
		render_geometry_summary render_summary;

		if (prt)
		{
			build_render_leaves(&geometry, &lod_geometry, render_leaves);
		}

		geometry.report_summary(&summary);
		render_geometry.report_summary(&render_summary);

		printf("\n=== writing out render model '%s':\n", tag_get_name(tag_index));
		printf("    %d materials, %d nodes and %d markers,\n", summary.material_count, summary.node_count, summary.marker_count);
		printf("    %d vertices, %d points and %d triangles.\n", summary.vertex_count, summary.point_count, summary.triangle_count);
		printf("    %d regions, %d permutations at %d LOD levels.\n", summary.region_count, summary.permutation_count, summary.LOD_count);
		printf("    %d sections, %d will cast shadows.\n", render_summary.section_count, render_summary.valid_shadow_manifold_count);
		if (render_summary.invalid_shadow_manifold_count > 0)
		{
			printf("    (%d sections had shadow manifold errors!)\n", render_summary.invalid_shadow_manifold_count);
		}

		tag_import_end(&render_model->import_info);
		render_geometry.write_to_render_model_tag(render_model);

		if (prt)
		{
			write_render_leaves_to_tag(render_model, render_leaves, &render_geometry.connected_triangle_mappings);
		}
	}

	csstrnzcpy(name, tag_name_strip_path(directory_name), sizeof(name));
	csstrnzcat(name, " render", sizeof(name));
	report_state.write_to_vrml_file(name);
	if (success)
	{
		report_state.write_to_tag(false, &render_model->errors);
	}

	return success;
}

void import_render_model_overwrite(char **arguments)
{
	match_vassert(THIS_FILE, 594, false, "this command is only supported in the symbols build");
}

void extract_render_model_data(char **arguments)
{
	long tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, arguments[0], 3);

	if (tag_index != NONE)
	{
		render_model_definition *render_model = render_model_definition_get(tag_index);
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(&render_model->import_info, 0, tag_import_info);

		printf("name.......... \"%s\"\n", render_model->name);
		printf("build number.. %d\n", import_info->build);
		printf("version....... %s\n", import_info->version);
		printf("date.......... %s\n", import_info->import_date);
		printf("user.......... %s\n", import_info->culprit);
		printf("time.......... %s\n", import_info->import_time);
		printf("files......... %d\n", import_info->files.count);

		for (long file_index = 0; file_index < import_info->files.count; file_index++)
		{
			tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
			char path[256];
			s_file_reference file;
			unsigned long error_code;

			printf("\n");
			printf("extracting \"%s\"\n", import_file->path);
			printf("    modification date.. %s\n", import_file->modification_date);
			printf("    checksum (CRC32)... %d\n", import_file->checksum);
			printf("    size............... %d bytes\n", import_file->size);
			printf("    compressed size.... %d bytes\n", import_file->zipped_data.size);

			csnzprintf(path, sizeof(path), "temp\\%s", tag_name_strip_path(import_file->path));
			file_reference_create_from_path(&file, path, false);
			if (file_create(&file) &&
				file_open(&file, FLAG(_permission_write_bit), &error_code) &&
				tag_import_extract_to_file(&render_model->import_info, file_index, &file))
			{
				printf("    done.\n");
			}
			else
			{
				printf("    FAILED!!\n");
			}
			file_close(&file);
		}
	}
	else
	{
		printf("can't find \"%s\"\n", arguments[0]);
	}
}

static void write_render_leaves_to_tag(render_model_definition *render_model, model_render_leaves const *render_leaves, array_template<connected_triangle_render_mapping> const *connected_to_render_triangle_mapping)
{
	match_assert(THIS_FILE, 320, render_model && render_leaves && connected_to_render_triangle_mapping);

	array_template<model_render_leaves_reference> references;
	array_template<long> section_reference_counts;
	bool success = true;

	section_reference_counts.resize_fill(render_model->sections.count, 0);

	if (tag_block_resize(&render_model->section_render_leaves, render_model->sections.count))
	{
		for (long section_index = 0; section_index < render_model->sections.count && success; section_index++)
		{
			for (long region_node_index = 0; region_node_index < MAXIMUM_NODES_PER_MODEL_RENDER_LEAF_REGION; region_node_index++)
			{
				long render_leaves_index = section_index * MAXIMUM_NODES_PER_MODEL_RENDER_LEAF_REGION + region_node_index;

				bool has_leaves = render_leaves[render_leaves_index].count > 0;

				if (has_leaves)
				{
					model_render_leaves_reference *reference = &references.new_element();

					reference->section_index = section_index;
					reference->region_node_index = region_node_index;
					reference->render_leaves_index = render_leaves_index;
					(*section_reference_counts.get_element(section_index))++;
				}
			}

			render_model_section_render_leaves *section_render_leaves = TAG_BLOCK_GET_ELEMENT(&render_model->section_render_leaves, section_index, render_model_section_render_leaves);
			if (!tag_block_resize(&section_render_leaves->node_render_leaves, *section_reference_counts.get_element(section_index)))
			{
				success = false;
				error(_error_silent, "couldn't create section node render leaf tag block - out of memory?");
			}
		}

		if (success)
		{
			for (long reference_index = 0; reference_index < references.count; reference_index++)
			{
				model_render_leaves_reference const *reference = references.get_element(reference_index);
				render_model_section_render_leaves *section_render_leaves = TAG_BLOCK_GET_ELEMENT(&render_model->section_render_leaves, reference->section_index, render_model_section_render_leaves);
				render_model_node_render_leaves *node_render_leaves = TAG_BLOCK_GET_ELEMENT(&section_render_leaves->node_render_leaves, reference->region_node_index, render_model_node_render_leaves);
				model_render_leaves const *leaves = &render_leaves[reference->render_leaves_index];

				if (tag_block_resize(&node_render_leaves->leaves, leaves->count))
				{
					long triangle_count = 0;

					for (long leaf_index = 0; leaf_index < leaves->count; leaf_index++)
					{
						model_render_leaf const *render_leaf = leaves->get_element(leaf_index);

						triangle_count += render_leaf->triangles.count;
					}

					long surface_count = triangle_count * NUMBER_OF_RENDER_SIDES;

					if (tag_block_resize(&node_render_leaves->surface_references, surface_count))
					{
						long surface_reference_count = 0;

						for (long leaf_index = 0; leaf_index < leaves->count; leaf_index++)
						{
							model_render_leaf const *render_leaf = leaves->get_element(leaf_index);
							structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&node_render_leaves->leaves, leaf_index, structure_leaf);

							leaf->first_surface_reference_index = surface_reference_count;
							leaf->surface_reference_count = (short)render_leaf->triangles.count;

							for (long triangle_index = 0; triangle_index < render_leaf->triangles.count; triangle_index++)
							{
								model_render_leaf_triangle const *triangle = render_leaf->triangles.get_element(triangle_index);
								structure_surface_reference *surface_reference = TAG_BLOCK_GET_ELEMENT(&node_render_leaves->surface_references, surface_reference_count, structure_surface_reference);

								for (long side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
								{
									long render_triangle_index = connected_to_render_triangle_mapping->get_element(triangle->connected_triangle_index)->triangle_indices[side];


									if (render_triangle_index != NONE)
									{
										long node_index = triangle->node_index;

										if (node_index != NONE)
										{
											surface_reference->lightmap_triangle_index = (word)render_triangle_index;
											surface_reference->bsp3d_node_index = node_index;
											surface_reference->strip_index = (word)(render_triangle_index * 3);
											surface_reference_count++;
										}
									}
								}
							}
						}

						tag_block_resize(&node_render_leaves->surface_references, surface_reference_count);
					}
					else
					{
						error(_error_silent, "failed to write render model render leaves 1");
					}
				}
				else
				{
					error(_error_silent, "failed to write render model render leaves 2");
				}
			}
		}
	}
	else
	{
		error(_error_silent, "couldn't create section render leaf tag block - out of memory?");
	}
}

bool model_render_leaf_builder::add_triangle(long triangle_index)
{
	connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
	connected_material const *material = geometry->materials.get_element(triangle->material_index);
	connected_section const *node_section = model_collision_geometry.geometry->sections.get_element(model_collision_geometry.geometry_section_index);
	connected_node const *node = model_collision_geometry.geometry->nodes.get_element(node_section->node_index);

	real_rectangle3d bounds = *global_null_rectangle3d;

	for (long vertex_index = 0; vertex_index < model_collision_geometry.vertices.count; vertex_index++)
	{
		real_rectangle3d_enclose_point(&bounds, &model_collision_geometry.vertices.get_element(vertex_index)->point);
	}

	if (TEST_FLAG(material->flags, _connected_material_render_bit))
	{
		real_polygon3d polygon;

		polygon.resize(k_vertices_per_triangle_count);
		for (long vertex = 0; vertex < k_vertices_per_triangle_count; vertex++)
		{
			real_point3d point = geometry->points.get_element(geometry->vertices.get_element(triangle->vertex_indices[vertex])->point_index)->position;

			matrix4x3_inverse_transform_point(&node->default_transformation_from_root, &point, &point);
			*polygon.get_element(vertex) = point;
		}

		{
			real_vector3d normal;
			long nearest_plane_designator = 0;
			real nearest_distance = REAL_MAX;

			polygon.normal(normal);

			for (long bsp_plane_index = 0; bsp_plane_index < model_collision_geometry.bsp_to_connected_plane_indices.count; bsp_plane_index++)
			{
				long connected_plane_index = *model_collision_geometry.bsp_to_connected_plane_indices.get_element(bsp_plane_index);

				if (connected_plane_index != NONE)
				{
					real_plane3d const *plane = &model_collision_geometry.geometry->planes.get_element(connected_plane_index)->plane;
					real maximum_distance = 0.0f;

					for (long vertex = 0; vertex < polygon.count; vertex++)
					{
						real distance = (real)fabs(plane3d_distance_to_point(plane, polygon.get_element(vertex)));

						maximum_distance = MAX(distance, maximum_distance);
					}

					if (maximum_distance < nearest_distance)
					{
						bool reversed = dot_product3d(&normal, &plane->n) < 0.0f;

						nearest_plane_designator = TRIANGLE_PLANE_DESIGNATOR(connected_plane_index, reversed);
						nearest_distance = maximum_distance;
					}
				}
			}

			polygon_plane_designator = model_collision_geometry.get_bsp_plane(nearest_plane_designator);
		}

		match_assert(THIS_FILE, 829, TRIANGLE_PLANE_DESIGNATOR_INDEX(polygon_plane_designator)>=0 && TRIANGLE_PLANE_DESIGNATOR_INDEX(polygon_plane_designator)<model_collision_geometry.planes.count);

		this->section_index = triangle->section_index;
		this->triangle_index = triangle_index;
		current_depth = 0;
		chop(polygon, polygon_plane_designator);
	}

	return true;
}

static void find_region_nodes(long region_index, connected_geometry const *geometry, array_template<region_node> *nodes_per_region)
{
	for (long section_index = 0; section_index < geometry->sections.count; section_index++)
	{
		connected_section const *section = geometry->sections.get_element(section_index);

		if (section->region_index == region_index)
		{
			region_node *node = &nodes_per_region->new_element();

			node->node_index = section->node_index;
			node->section_index = section_index;
		}
	}
}

static bool build_render_leaves(connected_geometry const *geometry, connected_geometry *lod_geometry, model_render_leaves *render_leaves)
{
	collision_geometry unused_collision;
	error_report_state unused_report_state(false);
	error_report_state report_state(false);
	bool success = true;
	array_template<collision_geometry> collisions;

	collisions.resize(lod_geometry->sections.count);
	for (long section_index = 0; section_index < lod_geometry->sections.count && success; section_index++)
	{
		collision_geometry *collision = collisions.get_element(section_index);

		collision->setup(lod_geometry, section_index, &report_state, 0);
		if (!collision->build_bsp3d() ||
			!collision->build_collision_geometry() ||
			!collision->reduce_collision_geometry() ||
			!collision->build_collision_bsp())
		{
			success = false;
		}
	}

	progress_new("Building render leaves");

	if (success)
	{
		for (long section_index = 0; section_index < geometry->sections.count; section_index++)
		{
			array_template<region_node> nodes_per_region;
			connected_section const *section = geometry->sections.get_element(section_index);

			/* only the most detailed sections */
			if (section->highest_LOD_index == 4)
			{
				find_region_nodes(section->region_index, lod_geometry, &nodes_per_region);

				for (long node_index = 1; node_index < nodes_per_region.count; node_index++)
				{
					region_node const *node1 = nodes_per_region.get_element(node_index);
					region_node const *node2 = nodes_per_region.get_element(node_index - 1);
					connected_section const *node_section1 = lod_geometry->sections.get_element(node1->section_index);
					connected_section const *node_section2 = lod_geometry->sections.get_element(node2->section_index);

					match_assert(THIS_FILE, 902, node_section1->node_index != node_section2->node_index);
				}

				match_assert(THIS_FILE, 906, nodes_per_region.count> 0 && nodes_per_region.count<=MAXIMUM_NODES_PER_MODEL_RENDER_LEAF_REGION);

				for (long region_node_index = 0; region_node_index < nodes_per_region.count; region_node_index++)
				{
					region_node const *node = nodes_per_region.get_element(region_node_index);
					collision_geometry *collision = collisions.get_element(node->section_index);
					model_render_leaves *node_render_leaves = &render_leaves[section_index * MAXIMUM_NODES_PER_MODEL_RENDER_LEAF_REGION + region_node_index];
					model_render_leaf_builder builder(*collision, geometry, node_render_leaves);

					node_render_leaves->resize(collision->leaves.count);

					for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
					{
						connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
						connected_section const *section = geometry->sections.get_element(triangle->section_index);

						if (triangle->section_index == section_index && triangle->most_influential_node_index == node->node_index)
						{
							builder.add_triangle(triangle_index);
						}
					}
				}
			}

			progress_update(section_index, geometry->sections.count);
		}
	}

	progress_done();

	return success;
}

static void initialize_process_parameters(connected_geometry_process_parameters *parameters, bool accurate, real size, error_report_state *report_state)
{
	real tolerance;

	match_assert(THIS_FILE, 970, parameters);

	csmemset(parameters, 0, sizeof(*parameters));
	tolerance = size / 512.0f;
	parameters->flags = FLAG(_connected_geometry_process_weld_points_bit) |
		FLAG(_connected_geometry_process_weld_vertices_bit) |
		FLAG(_connected_geometry_process_build_tangent_space_bit) |
		FLAG(_connected_geometry_process_build_edges_bit) |
		FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
		FLAG(_connected_geometry_process_compute_world_bounds_bit) |
		FLAG(_connected_geometry_process_remove_duplicate_markers_bit);
	parameters->point_precise_position_tolerance = 1.0f / 32768.0f;
	parameters->point_coarse_position_tolerance = PIN(tolerance, 1.0f / 16384.0f, 1.0f / 1024.0f);
	parameters->point_node_weight_tolerance = 1.0f / 64.0f;
	parameters->vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
	parameters->vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
	parameters->vertex_normal_tolerance = 1.0f;
	parameters->triangle_tangent_space_tolerance = 60.0f;
	parameters->vertex_tangent_space_tolerance = 60.0f;

	if (accurate)
	{
		match_report_warning(THIS_FILE, 995)(report_state, "plane builder is disabled for debugging purposes", "this model will have unoptimized planes");
		parameters->plane_builder_flags = 0;
		parameters->tiny_geometry_size = 1.0f / 256.0f;
		parameters->tiny_add_point_distance_tolerance = 1.0f / 131072.0f;
		parameters->tiny_move_point_distance_tolerance = 1.0f / 131072.0f;
		parameters->large_geometry_size = 1.0f / 16.0f;
		parameters->large_add_point_distance_tolerance = 1.0f / 65536.0f;
		parameters->large_move_point_distance_tolerance = 1.0f / 65536.0f;
		parameters->add_triangle_normal_angle_tolerance = 1.0f / 256.0f;
		parameters->merge_plane_normal_angle_tolerance = 1.0f / 256.0f;
		parameters->merge_plane_tolerance_scale = 1.0f;
		parameters->node_weight_epsilon = 1.0f / 256.0f;
	}
	else
	{
		tolerance = MIN(tolerance, 1.0f / 2048.0f);
		parameters->plane_builder_flags = 0;
		parameters->tiny_geometry_size = 1.0f / 256.0f;
		parameters->tiny_add_point_distance_tolerance = 0.5f * tolerance;
		parameters->tiny_move_point_distance_tolerance = tolerance;
		parameters->large_geometry_size = 1.0f / 16.0f;
		parameters->large_add_point_distance_tolerance = 2.0f * tolerance;
		parameters->large_move_point_distance_tolerance = 4.0f * tolerance;
		parameters->add_triangle_normal_angle_tolerance = 1.0f / 8.0f;
		parameters->merge_plane_normal_angle_tolerance = 1.0f / 4.0f;
		parameters->merge_plane_tolerance_scale = 1.0f;
		parameters->node_weight_epsilon = 1.0f / 64.0f;
	}
}

static void initialize_prt_process_parameters(connected_geometry_process_parameters *parameters, bool transform_points_node_relative)
{
	match_assert(THIS_FILE, 1039, parameters);

	csmemset(parameters, 0, sizeof(*parameters));
	parameters->flags = (transform_points_node_relative ? FLAG(_connected_geometry_process_transform_points_node_relative_bit) : 0) |
		FLAG(_connected_geometry_process_weld_points_bit) |
		FLAG(_connected_geometry_process_weld_vertices_bit) |
		FLAG(_connected_geometry_process_build_tangent_space_bit) |
		FLAG(_connected_geometry_process_build_edges_bit) |
		FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
		FLAG(_connected_geometry_process_build_planes_bit) |
		FLAG(_connected_geometry_process_compute_world_bounds_bit) |
		FLAG(_connected_geometry_process_remove_duplicate_markers_bit);
	parameters->point_precise_position_tolerance = 1.0f / 4096.0f;
	parameters->point_coarse_position_tolerance = 1.0f / 1024.0f;
	parameters->point_node_weight_tolerance = 1.0f / 256.0f;
	parameters->vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
	parameters->vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
	parameters->vertex_normal_tolerance = 1.0f;
	parameters->triangle_tangent_space_tolerance = 60.0f;
	parameters->vertex_tangent_space_tolerance = 60.0f;
	parameters->plane_builder_flags = 3;
	parameters->tiny_geometry_size = 1.0f / 256.0f;
	parameters->tiny_add_point_distance_tolerance = 1.0f / 2048.0f;
	parameters->tiny_move_point_distance_tolerance = 1.0f / 1024.0f;
	parameters->large_geometry_size = 1.0f / 16.0f;
	parameters->large_add_point_distance_tolerance = 1.0f / 512.0f;
	parameters->large_move_point_distance_tolerance = 1.0f / 128.0f;
	parameters->add_triangle_normal_angle_tolerance = 0.5f;
	parameters->merge_plane_normal_angle_tolerance = 1.0f;
	parameters->merge_plane_tolerance_scale = 1.0f;
	parameters->node_weight_epsilon = 1.0f / 64.0f;
}
