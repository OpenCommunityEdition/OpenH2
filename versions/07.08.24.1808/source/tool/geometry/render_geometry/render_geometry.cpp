/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "models/render_model_definitions.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_centroid_builder.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/render_geometry/render_geometry_stripper_wrappers.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

#include <math.h>
#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\render_geometry.cpp"

long const render_triangle_vertex_table[NUMBER_OF_RENDER_SIDES][k_vertices_per_triangle_count] =
{
	{ 0, 1, 2 },
	{ 0, 2, 1 }
};

long const render_triangle_edge_table[NUMBER_OF_RENDER_SIDES][k_edges_per_triangle_count] =
{
	{ 0, 1, 2 },
	{ 2, 1, 0 }
};

/* a vertex of a triangle counted from its first one in the strip */
#define DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, reversed, triangle_vertex, vertex) ((dsq_triangle)->vertex_indices[(render_triangle_vertex_table[reversed][vertex] + (triangle_vertex)) % k_vertices_per_triangle_count])

/* strips keep their triangles like edges do, with a vertex for the edge */
#define STRIP_TRIANGLE_DESIGNATOR_INDEX(designator) EDGE_TRIANGLE_DESIGNATOR_INDEX(designator)
#define STRIP_TRIANGLE_DESIGNATOR_VERTEX(designator) EDGE_TRIANGLE_DESIGNATOR_EDGE(designator)
#define STRIP_TRIANGLE_DESIGNATOR_REVERSED(designator) EDGE_TRIANGLE_DESIGNATOR_REVERSED(designator)

char const *error_name_open_edge = "open edge";
char const *error_name_open_edge_multiple_regions = "open edge - adjacent to multiple regions";
char const *error_name_open_edge_multiple_sections = "open edge - adjacent to two or more triangles from the same section";
char const *error_name_open_edge_inconsistent_windings = "open edge - inconsistent windings";

/* ---------- code */

static void *__cdecl XBStrip_malloc(dword size)
{
	return match_malloc(THIS_FILE, 107, size);
}

render_geometry::render_geometry()
{
	csmemset(name, 0, sizeof(name));
	geometry = NULL;
	builder = NULL;
	error_state = NULL;
	status_flags = 0;
	optimizations.build_compound_nodes = false;
	optimizations.sort_points_by_node = false;
	optimizations.optimize_triangle_strips = false;
	optimizations.node_weight_denominator = 10;
	optimizations.minimum_compound_node_vertex_count = 0;
	optimizations.section_node_maps_include_split_node_indices = true;
	optimizations.prioritize_compound_nodes_by_LOD_count = false;
	optimizations.delete_unneeded_compound_nodes = true;
	optimizations.force_node_maps = true;

	/* switched off, also in the original; the names are those of the original */
	if (false)
	{
		FILE *fuckme = NULL;

		if (fopen_s(&fuckme, "fuckme.txt", "r") == 0)
		{
			fscanf(fuckme, "%d", &optimizations.node_weight_denominator);
			fclose(fuckme);
			optimizations.node_weight_denominator = FLOOR(optimizations.node_weight_denominator, 0);
		}
	}
}

render_geometry::~render_geometry()
{
}

void render_geometry::setup(connected_geometry const *geometry, structure_builder *builder, array_template<structure_builder_cluster> *clusters, array_template<render_material> *auxillary_override_render_materials, error_report_state *error_state)
{
	match_assert(THIS_FILE, 206, this->geometry==NULL && geometry);
	match_assert(THIS_FILE, 207, this->builder==NULL);
	match_assert(THIS_FILE, 208, this->error_state==NULL && error_state);
	match_assert(THIS_FILE, 209, this->name[0]=='\0' && geometry->name[0]!='\0');
	match_assert(THIS_FILE, 210, this->status_flags==0);

	this->geometry = geometry;
	this->builder = builder;
	this->error_state = error_state;
	this->clusters = clusters;
	this->auxillary_override_render_materials = auxillary_override_render_materials;
	if (builder)
	{
		this->clusters = &builder->clusters;
	}
	csstrnzcpy(name, geometry->name, NUMBEROF(name));
}

bool render_geometry::process(unsigned long tag_group, bool is_stripified, bool force_node_maps, bool split_subparts_by_rigid_node, long visibility_type)
{
	bool success = true;
	long section_count = 0;

	match_assert(THIS_FILE, 242, geometry);
	match_assert(THIS_FILE, 243, status_flags==0);
	assert_connected_geometry_is_valid();

	node_relative = false;
	geometry_is_stripified = is_stripified;
	this->force_node_maps = force_node_maps || optimizations.force_node_maps;
	this->split_subparts_by_rigid_node = split_subparts_by_rigid_node;
	this->visibility_type = visibility_type;

	switch (tag_group)
	{
	case STRUCTURE_BSP_TAG:
		match_assert(THIS_FILE, 255, builder);
		match_assert(THIS_FILE, 256, builder->not_in_world_section_index==(geometry->sections.count - 1));
		match_assert(THIS_FILE, 257, builder->sky_section_index==(geometry->sections.count - 2));
		match_assert(THIS_FILE, 258, builder->clusters.count==(geometry->sections.count - 2));
		match_assert(THIS_FILE, 259, geometry->regions.count==geometry->sections.count);
		match_assert(THIS_FILE, 260, geometry->nodes.count==0);
		match_assert(THIS_FILE, 261, geometry->forced_geometry_classification==_geometry_classification_world);
		match_assert(THIS_FILE, 262, TEST_BIT(geometry->parameter_flags, _connected_geometry_parameter_ignore_LODs_bit));

		has_shadow_manifolds = false;
		has_permutations = false;
		has_skinning = false;
		has_LODs = false;
		has_points = false;
		has_subclusters = true;
		has_dsq_info = false;
		has_open_edges = true;
		has_auxillary_override_render_materials = false;
		sky_section_index = builder->sky_section_index;
		has_transparent_planes = true;
		section_count = geometry->sections.count - 2;

		match_assert(THIS_FILE, 275, geometry_is_stripified==false);
		break;

	case RENDER_MODEL_DEFINITION_TAG:
		match_assert(THIS_FILE, 278, builder==NULL);
		match_assert(THIS_FILE, 279, geometry->regions.count<=geometry->sections.count);
		match_assert(THIS_FILE, 280, geometry->nodes.count>0);

		has_shadow_manifolds = true;
		has_permutations = true;
		has_skinning = true;
		has_LODs = !TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_ignore_LODs_bit);
		has_points = true;
		has_subclusters = false;
		has_dsq_info = true;
		has_open_edges = true;
		has_auxillary_override_render_materials = false;
		has_transparent_planes = false;
		sky_section_index = NONE;
		section_count = geometry->sections.count;
		break;

	case NONE:
		match_assert(THIS_FILE, 298, geometry->regions.count==0);
		match_assert(THIS_FILE, 299, geometry->nodes.count>0);
		match_assert(THIS_FILE, 300, geometry->forced_geometry_classification==_geometry_classification_rigid);
		match_assert(THIS_FILE, 301, TEST_BIT(geometry->parameter_flags, _connected_geometry_parameter_ignore_LODs_bit));

		has_shadow_manifolds = true;
		has_permutations = false;
		has_skinning = false;
		has_LODs = false;
		has_points = false;
		has_subclusters = true;
		has_dsq_info = false;
		has_open_edges = true;
		has_auxillary_override_render_materials = true;
		has_transparent_planes = false;
		sky_section_index = NONE;
		section_count = geometry->sections.count;

		match_assert(THIS_FILE, 314, geometry_is_stripified==false);
		match_assert(THIS_FILE, 315, auxillary_override_render_materials);
		break;

	default:
		match_unreachable(THIS_FILE, 318);
	}

	if (connected_geometry_valid_for_tag(tag_group))
	{
		build_geometry(section_count);
		build_section_groups();
		build_node_maps(MAXIMUM_NODES_PER_RENDER_MODEL, MAXIMUM_NODES_PER_RENDER_SECTION);
		build_vertex_info();
		skip_software_transform_flags();
		if (is_stripified)
		{
			build_triangle_strips();
		}
		else
		{
			build_triangle_lists();
		}
		build_centroids_and_bounds();
		build_marker_groups();
		build_edges();
		build_region_adjacencies();
		build_geometry_classifications();
		clean_shadow_manifolds();
		clean_region_adjacencies();
		skip_shared_edge_groups();
		merge_section_geometry();
		build_points();
		build_rigid_plane_groups();
		build_dsq_info();
		build_strip_segments_and_subclusters();
		build_subparts(4.0f);
		build_transparent_planes();

		if (valid_for_tag(tag_group))
		{
			if (TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit))
			{
				print_section_diagnostics();
			}
		}
		else
		{
			success = false;
		}
	}
	else
	{
		success = false;
	}

	return success;
}

void render_geometry::report_summary(render_geometry_summary *out_summary) const
{
	match_assert(THIS_FILE, 8396, out_summary);

	csmemset(out_summary, 0, sizeof(*out_summary));
	out_summary->material_count = materials.count;
	out_summary->section_count = sections.count;

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);

		if (TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
		{
			out_summary->valid_shadow_manifold_count++;
		}
		else if (TEST_FLAG(section->flags, _render_section_open_edges_bit) || TEST_FLAG(section->flags, _render_section_open_shadow_manifold_bit))
		{
			out_summary->invalid_shadow_manifold_count++;
		}
	}
}

/* no one calls this; the name is a guess */
void render_geometry::report_edges_without_manifold_edge(long report_index)
{
	for (long connected_edge_index = 0; connected_edge_index < geometry->edges.count; connected_edge_index++)
	{
		connected_edge_render_mapping const *edge_mapping = connected_edge_mappings.get_element(connected_edge_index);
		connected_edge const *c_edge = geometry->edges.get_element(connected_edge_index);
		bool has_manifold_edge = false;
		bool shadow_casting = false;

		for (long mapping_index = 0; mapping_index < edge_mapping->manifold_edge_references.count; mapping_index++)
		{
			render_manifold_edge_reference const *edge_reference = edge_mapping->manifold_edge_references.get_element(mapping_index);

			if (edge_reference->edge_class == _render_manifold_edge_class_shadow)
			{
				has_manifold_edge = true;
				break;
			}
		}

		for (long index = 0; index < c_edge->adjacent_triangle_designators.count; index++)
		{
			long connected_triangle_designator = c_edge->adjacent_triangle_designators.element(index);
			long connected_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(connected_triangle_designator);
			connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
			connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);
			render_section const *section = sections.get_element(c_triangle->section_index);
			render_part const *part = section->parts.get_element(triangle_mapping->part_index);

			if (geometry_part_type_is_shadow_casting(part->geometry_part_type))
			{
				shadow_casting = true;
				break;
			}
		}

		if (!has_manifold_edge && shadow_casting)
		{
			geometry->error_add_edge(report_index, error_state, connected_edge_index, global_real_argb_red);
		}
	}
}

/* no one calls this; the name is a guess */
void render_geometry::report_section_manifold_edges(long report_index, long coplanar_report_index, long section_index)
{
	render_section const *section = sections.get_element(section_index);

	for (long edge_index = 0; edge_index < section->manifold_edges[_render_manifold_edge_class_shadow].count; edge_index++)
	{
		render_manifold_edge const *edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(edge_index);
		connected_edge const *c_edge = geometry->edges.get_element(edge->connected_edge_index);
		long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
		long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
		render_triangle const *triangle1 = section->triangles.get_element(triangle_index1);
		render_triangle const *triangle2 = section->triangles.get_element(triangle_index2);
		bool coplanar = false;
		real_argb_color const *color = NULL;

		if (triangle1->subcluster_index == triangle2->subcluster_index)
		{
			long connected_triangle_index1 = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle1->connected_triangle_designator);
			long connected_triangle_index2 = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle2->connected_triangle_designator);
			connected_triangle const *c_triangle1 = geometry->triangles.get_element(connected_triangle_index1);
			connected_triangle const *c_triangle2 = geometry->triangles.get_element(connected_triangle_index2);

			if (c_triangle1->plane_designator != c_triangle2->plane_designator)
			{
				long triangle_edge1 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[0].triangle_designator);
				long triangle_edge2 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[1].triangle_designator);

				match_assert(THIS_FILE, 8509, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
				match_assert(THIS_FILE, 8510, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);

				if (edge->triangle_references[0].part_index == edge->triangle_references[1].part_index)
				{
					if (edge->type == _render_manifold_edge_type_implicit)
					{
						color = global_real_argb_lightblue;
					}
					else if (edge->type == _render_manifold_edge_type_explicit)
					{
						color = global_real_argb_blue;
					}
					else
					{
						match_unreachable(THIS_FILE, 8524);
					}
				}
				else
				{
					color = global_real_argb_magenta;
				}
			}
			else
			{
				color = global_real_argb_lightblue;
				coplanar = true;
			}
		}
		else
		{
			color = global_real_argb_magenta;
		}

		match_assert(THIS_FILE, 8546, color);

		geometry->error_add_edge(coplanar ? coplanar_report_index : report_index, error_state, edge->connected_edge_index, color);
	}
}

void render_geometry::build_geometry(long section_count)
{
	match_assert(THIS_FILE, 480, status_flags==0);
	match_assert(THIS_FILE, 481, geometry);

	build_sections(section_count);
	build_regions();
	build_materials();
	assign_subclusters_to_triangles();

	status_update(_render_geometry_status_built_geometry_bit, true);
}

void render_geometry::build_sections(long section_count)
{
	progress_new(c_string_resource(4888).c_str());

	connected_vertex_mappings.resize_fill(geometry->vertices.count, NONE);
	connected_triangle_mappings.resize_fill(geometry->triangles.count, NONE);
	connected_edge_mappings.resize_fill(geometry->edges.count, NONE);
	sections.resize_fill(section_count, NONE);

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section const *c_section = geometry->sections.get_element(section_index);
		render_section *section = sections.get_element(section_index);
		array_template<long> sorted_triangle_indices;

		progress_update(section_index, section_count);

		section->flags = FLAG(_render_section_valid_shadow_manifold_bit);
		section->dsq_info.valid = false;
		section->hardware_node_count = NONE;
		section->section_group_index = NONE;
		section->connected_material_part_indices.resize_fill(geometry->materials.count, NONE);

		sorted_triangle_indices.resize_fill(c_section->triangle_count, NONE);
		for (long index = 0; index < c_section->triangle_count; index++)
		{
			sorted_triangle_indices.element(index) = index + c_section->first_triangle_index;
		}
		sorted_triangle_indices.sort(compare_connected_triangle_indices_by_material, this);

		long part_index = NONE;
		for (long index = 0; index < c_section->triangle_count; index++)
		{
			long connected_triangle_index = sorted_triangle_indices.element(index);

			part_index = process_connected_triangle(section_index, part_index, connected_triangle_index);
		}

		sort_section_parts_by_type(section_index);

		long first_vertex_index = 0;
		long first_triangle_index = 0;

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			part->vertex_count = part->vertices.count;
			part->triangle_count = part->triangles.count;
			part->section_first_vertex_index = first_vertex_index;
			part->section_first_triangle_index = first_triangle_index;
			first_vertex_index += part->vertices.count;
			first_triangle_index += part->triangles.count;
		}

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			assign_part_triangle_rigid_node_indices(section_index, part_index);
		}

		offset_section_vertices(section);
	}

	progress_done();
}

long render_geometry::process_connected_triangle(long section_index, long part_index, long connected_triangle_index)
{
	render_section *section = sections.get_element(section_index);
	connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
	connected_material const *c_material = geometry->materials.get_element(c_triangle->material_index);

	match_assert(THIS_FILE, 618, c_triangle->section_index==section_index);

	if (TEST_FLAG(c_material->flags, _connected_material_render_bit))
	{
		render_part *part = NULL;

		if (section->connected_material_part_indices.element(c_triangle->material_index) == NONE)
		{
			long new_part_index = section->parts.new_element_index();
			render_part *new_part = section->parts.get_element(new_part_index);

			new_part->geometry_part_type = get_part_type_from_connected_material_flags(c_material->flags);
			new_part->connected_material_index = c_triangle->material_index;
			new_part->section_first_vertex_index = NONE;
			new_part->section_first_triangle_index = NONE;
			new_part->section_start_index = NONE;
			new_part->section_first_indices_segment_index = NONE;
			new_part->vertex_count = 0;
			new_part->triangle_count = 0;
			new_part->indices_length = 0;
			new_part->strip_segment_count = 0;
			new_part->vertex_info.software_transform_flags = 0;
			new_part->vertex_info.rigid_node_index = NONE;
			new_part->vertex_info.triangles_are_rigid = false;
			new_part->vertex_info.max_nodes_per_vertex = NONE;
			new_part->contributing_compound_node_count = NONE;
			section->connected_material_part_indices.element(c_triangle->material_index) = new_part_index;

			if (geometry_part_type_is_transparent(new_part->geometry_part_type))
			{
				new_part->flags = FLAG(_render_part_transparent_bit);
			}
			else
			{
				new_part->flags = 0;
			}

			csmemset(&new_part->bounds, 0, sizeof(new_part->bounds));
			csmemset(new_part->centroid_node_indices, NONE, sizeof(new_part->centroid_node_indices));
			csmemset(new_part->centroid_node_weights, 0, sizeof(new_part->centroid_node_weights));

			part_index = new_part_index;
			part = new_part;
		}
		else
		{
			part = section->parts.get_element(part_index);
		}

		match_assert(THIS_FILE, 678, part);

		for (long side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
		{
			if (side == _render_side_front || TEST_FLAG(c_material->flags, _connected_material_render_two_sided_bit))
			{
				long triangle_index = part->triangles.new_element_index();
				render_triangle *triangle = part->triangles.get_element(triangle_index);
				connected_triangle_render_mapping *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

				triangle->connected_triangle_designator = CONNECTED_TRIANGLE_DESIGNATOR(connected_triangle_index, side > _render_side_front);
				csmemset(triangle->vertex_indices, NONE, sizeof(triangle->vertex_indices));
				csmemset(triangle->manifold_edge_designators, NONE, sizeof(triangle->manifold_edge_designators));
				triangle->subcluster_index = NONE;
				triangle->implicit_edge_triangle_index = NONE;
				triangle->indices_start_index = NONE;
				triangle->rigid_node_index = NONE;

				triangle_mapping->part_index = part_index;
				triangle_mapping->triangle_indices[side] = triangle_index;

				for (long vertex_number = 0; vertex_number < k_vertices_per_triangle_count; vertex_number++)
				{
					connected_vertex_render_mapping *vertex_mapping = connected_vertex_mappings.get_element(c_triangle->vertex_indices[vertex_number]);

					if (vertex_mapping->vertex_indices[side] == NONE)
					{
						connected_vertex const *c_vertex = geometry->vertices.get_element(c_triangle->vertex_indices[vertex_number]);
						connected_point const *c_point = geometry->points.get_element(c_vertex->point_index);
						long vertex_index = part->vertices.new_element_index();
						render_vertex *new_vertex = part->vertices.get_element(vertex_index);

						new_vertex->compound_node_index = NONE;
						new_vertex->section_point_index = NONE;

						match_assert(THIS_FILE, 716, NUMBEROF(new_vertex->node_indices)==NUMBEROF(c_point->node_indices));
						match_assert(THIS_FILE, 717, NUMBEROF(new_vertex->node_weights)==NUMBEROF(c_point->node_weights));
						match_assert(THIS_FILE, 718, NUMBEROF(new_vertex->texcoords)==NUMBEROF(c_vertex->texcoords));
						match_assert(THIS_FILE, 719, NUMBEROF(new_vertex->tangent_spaces)==NUMBEROF(c_vertex->tangent_spaces));

						new_vertex->connected_vertex_designator = CONNECTED_VERTEX_DESIGNATOR(c_triangle->vertex_indices[vertex_number], side > _render_side_front);
						new_vertex->position = c_point->position;
						new_vertex->normal = c_vertex->normal;
						csmemcpy(new_vertex->texcoords, c_vertex->texcoords, sizeof(new_vertex->texcoords));
						csmemcpy(new_vertex->tangent_spaces, c_vertex->tangent_spaces, sizeof(new_vertex->tangent_spaces));

						if (has_skinning)
						{
							csmemcpy(new_vertex->node_indices, c_point->node_indices, sizeof(new_vertex->node_indices));
							csmemcpy(new_vertex->node_weights, c_point->node_weights, sizeof(new_vertex->node_weights));
							smash_node_influences(new_vertex->node_indices, new_vertex->node_weights, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX);
						}
						else
						{
							csmemset(new_vertex->node_indices, NONE, sizeof(new_vertex->node_indices));
							csmemset(new_vertex->node_weights, 0, sizeof(new_vertex->node_weights));
						}

						if (side > _render_side_front)
						{
							negate_vector3d(&new_vertex->normal, &new_vertex->normal);
						}

						match_assert(THIS_FILE, 749, vertex_mapping->part_index==NONE || vertex_mapping->part_index==part_index);

						vertex_mapping->part_index = part_index;
						vertex_mapping->vertex_indices[side] = vertex_index;
					}

					triangle->vertex_indices[render_triangle_vertex_table[side][vertex_number]] = vertex_mapping->vertex_indices[side];
				}
			}
		}
	}

	return part_index;
}

void render_geometry::build_node_influences(long const *node_indices, real const *node_weights, long count, array_template<render_compound_node_influence> *out_influences) const
{
	match_assert(THIS_FILE, 777, node_indices);
	match_assert(THIS_FILE, 778, node_weights);
	match_assert(THIS_FILE, 779, count>0 && count<=MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX);
	match_assert(THIS_FILE, 780, out_influences && out_influences->count==0);

	for (long index = 0; index < count; index++)
	{
		if (node_indices[index] != NONE)
		{
			render_compound_node_influence *influence = out_influences->get_new_element();

			influence->node_index = node_indices[index];
			influence->node_weight = node_weights[index];
		}
	}
}

long render_geometry::smash_node_influences(long *node_indices, real *node_weights, long count)
{
	if (optimizations.node_weight_denominator > 0)
	{
		array_template<render_compound_node_influence> temp_influences;

		build_node_influences(node_indices, node_weights, count, &temp_influences);

		long round_up_count;
		real scaled_weight_error_sum = 0.0f;

		for (long influence_index = 0; influence_index < temp_influences.count; influence_index++)
		{
			render_compound_node_influence *influence = temp_influences.get_element(influence_index);
			real scaled_weight = (real)optimizations.node_weight_denominator * influence->node_weight;

			influence->node_weight = floorf(scaled_weight);
			influence->node_weight_error = scaled_weight - influence->node_weight;
			match_assert(THIS_FILE, 822, influence->node_weight_error>=0.0f);

			scaled_weight_error_sum += influence->node_weight_error;
		}

		match_assert(THIS_FILE, 828, fabsf(scaled_weight_error_sum - floorf(scaled_weight_error_sum + 0.5f))<_real_epsilon);
		match_assert(THIS_FILE, 829, scaled_weight_error_sum>=0.0f);

		round_up_count = (long)floorf(scaled_weight_error_sum + 0.5f);

		match_assert(THIS_FILE, 833, temp_influences.count>0);

		temp_influences.sort(compare_compound_node_influences_by_node_weight_error, this);

		real node_weight_sum = 0.0f;

		for (long influence_index = 0; influence_index < temp_influences.count; influence_index++)
		{
			render_compound_node_influence *influence = temp_influences.get_element(influence_index);

			if (influence_index < round_up_count)
			{
				influence->node_weight += 1.0f;
			}

			influence->node_weight /= (real)optimizations.node_weight_denominator;
			node_weight_sum += influence->node_weight;

			match_assert(THIS_FILE, 855, influence->node_weight>=0.0f && influence->node_weight<=1.0f);
		}

		match_assert(THIS_FILE, 858, fabsf(node_weight_sum - 1.0f)<_real_epsilon);

		temp_influences.sort(compare_compound_node_influences_by_node_weight, this);

		csmemset(node_indices, NONE, count * sizeof(long));
		csmemset(node_weights, 0, count * sizeof(real));

		count = 0;

		for (long influence_index = 0; influence_index < temp_influences.count; influence_index++)
		{
			render_compound_node_influence const *influence = temp_influences.get_element(influence_index);

			if (influence->node_weight > 0.0f)
			{
				node_indices[count] = influence->node_index;
				node_weights[count] = influence->node_weight;
				count++;
			}
		}

		match_assert(THIS_FILE, 885, count>0);
	}

	return count;
}

void render_geometry::sort_section_parts_by_type(long section_index)
{
	render_section *section = sections.get_element(section_index);
	connected_section const *c_section = geometry->sections.get_element(section_index);
	array_template<long> inverse_map_table;
	array_template<long> forward_map_table;
	long index;

	section->parts.map_sort(compare_parts_by_type_and_connected_material, this, &inverse_map_table, &forward_map_table);

	for (index = c_section->first_vertex_index; index < c_section->first_vertex_index + c_section->vertex_count; index++)
	{
		connected_vertex_render_mapping *mapping = connected_vertex_mappings.get_element(index);

		if (mapping->part_index != NONE)
		{
			mapping->part_index = forward_map_table.element(mapping->part_index);
		}
	}

	for (index = c_section->first_triangle_index; index < c_section->first_triangle_index + c_section->triangle_count; index++)
	{
		connected_triangle_render_mapping *mapping = connected_triangle_mappings.get_element(index);

		if (mapping->part_index != NONE)
		{
			mapping->part_index = forward_map_table.element(mapping->part_index);
		}
	}

	for (index = 0; index < geometry->materials.count; index++)
	{
		long part_index = section->connected_material_part_indices.element(index);

		if (part_index != NONE)
		{
			section->connected_material_part_indices.element(index) = forward_map_table.element(part_index);
		}
	}
}

/* lifts the vertices of some materials a little along their normals */
void render_geometry::offset_section_vertices(render_section *section)
{
	array_template<render_vertex *> duplicates;

	for (long part_index = 0; part_index < section->parts.count; part_index++)
	{
		render_part *part = section->parts.get_element(part_index);

		long connected_material_index = part->connected_material_index;

		if (connected_material_index != NONE)
		{
			connected_material const *c_material = geometry->materials.get_element(connected_material_index);

			if (TEST_FLAG(c_material->flags, _connected_material_render_offset_bit))
			{
				for (long vertex_index = 0; vertex_index < part->vertex_count; vertex_index++)
				{
					render_vertex *vertex = part->vertices.get_element(vertex_index);
					bool found = false;

					for (long index = 0; index < duplicates.count; index++)
					{
						if (duplicates.element(index) == vertex)
						{
							found = true;
							break;
						}
					}

					if (!found)
					{
						duplicates.add_element(&vertex);
						point_from_line3d(&vertex->position, &vertex->normal, 0.002f, &vertex->position);
					}
				}
			}
		}
	}
}

void render_geometry::assign_part_triangle_rigid_node_indices(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);

	for (long triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
	{
		render_triangle *triangle = part->triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 952, triangle->rigid_node_index==NONE);

		if (has_skinning)
		{
			for (long triangle_vertex = 0; triangle_vertex < 3; triangle_vertex++)
			{
				render_vertex const *vertex = part->vertices.get_element(triangle->vertex_indices[triangle_vertex]);

				if (triangle_vertex == 0)
				{
					triangle->rigid_node_index = vertex->node_indices[0];
				}
				else if (triangle->rigid_node_index != vertex->node_indices[0])
				{
					triangle->rigid_node_index = NONE;
					break;
				}

				if (vertex->node_indices[1] != NONE)
				{
					triangle->rigid_node_index = NONE;
					break;
				}
			}

			match_assert(THIS_FILE, 980, triangle->rigid_node_index==NONE || triangle->rigid_node_index<geometry->nodes.count);
		}
		else
		{
			triangle->rigid_node_index = 0;
		}
	}

	if (has_skinning && optimizations.optimize_triangle_strips)
	{
		array_template<long> inverse_map_table;
		array_template<long> forward_map_table;

		part->triangles.map_sort(compare_triangles_by_rigid_node_index, this, &inverse_map_table, &forward_map_table);
		remap_connected_triangle_mappings(section_index, part_index, &forward_map_table);
	}
}

void render_geometry::build_regions()
{
	long region_index;

	progress_new(c_string_resource(4889).c_str());
	regions.resize_fill(geometry->regions.count, NONE);

	for (region_index = 0; region_index < regions.count; region_index++)
	{
		connected_region const *c_region = geometry->regions.get_element(region_index);
		render_region *region = regions.get_element(region_index);
		long permutation_index;

		for (permutation_index = 0; permutation_index < c_region->permutations.count; permutation_index++)
		{
			connected_permutation const *c_permutation = c_region->permutations.get_element(permutation_index);
			long section_number;

			for (section_number = 0; section_number < c_permutation->section_indices.count; section_number++)
			{
				long section_index = c_permutation->section_indices.element(section_number);

				if (section_index < sections.count)
				{
					region->section_indices.new_element() = section_index;
				}
			}
		}

		region->section_indices.sort(compare_long_indices, this);
	}
}

void render_geometry::build_materials()
{
	long connected_material_index;
	array_template<render_material> *render_materials;

	progress_new(c_string_resource(4890).c_str());

	if (has_auxillary_override_render_materials)
	{
		render_materials = auxillary_override_render_materials;
	}
	else
	{
		render_materials = &materials;
	}

	connected_material_render_material_indices.resize_fill(geometry->materials.count, NONE);

	for (connected_material_index = 0; connected_material_index < geometry->materials.count; connected_material_index++)
	{
		connected_material const *c_material = geometry->materials.get_element(connected_material_index);
		long material_index = NONE;

		progress_update(connected_material_index, geometry->materials.count);

		if (TEST_FLAG(c_material->flags, _connected_material_render_bit) && TEST_FLAG(c_material->flags, _connected_material_has_shader_bit))
		{
			bool found = false;

			for (material_index = 0; material_index < render_materials->count; material_index++)
			{
				render_material const *material = render_materials->get_element(material_index);
				bool equal = true;

				equal = equal && material->shader_group_tag == c_material->shader_group_tag;
				equal = equal && material->permutation_index == c_material->material_permutation_index;
				equal = equal && wcsncmp(material->shader_name, c_material->shader_tag_path, NUMBEROF(material->shader_name)) == 0;
				equal = equal && material->properties.count == c_material->properties.count;
				equal = equal && material->breakable_surface_index == c_material->breakable_surface_index;

				for (long property_index = 0; equal && property_index < material->properties.count; property_index++)
				{
					connected_material_property const *c_property = c_material->properties.get_element(property_index);
					render_material_property const *property = material->properties.get_element(property_index);

					equal = equal && property->type == c_property->property_type;
					equal = equal && property->int_value == c_property->property_integer_value;
					equal = equal && property->real_value == c_property->property_real_value;
				}

				if (equal)
				{
					found = true;
					break;
				}
			}

			if (!found)
			{
				render_material *material;

				material_index = render_materials->new_element_index();
				material = render_materials->get_element(material_index);
				material->shader_group_tag = c_material->shader_group_tag;
				material->permutation_index = c_material->material_permutation_index;
				material->breakable_surface_index = (byte)c_material->breakable_surface_index;
				csstrnzcpy(material->shader_name, c_material->shader_tag_path, NUMBEROF(material->shader_name));

				for (long property_index = 0; property_index < c_material->properties.count; property_index++)
				{
					connected_material_property const *c_property = c_material->properties.get_element(property_index);
					render_material_property *property = material->properties.get_new_element();

					property->type = c_property->property_type;
					property->int_value = c_property->property_integer_value;
					property->real_value = c_property->property_real_value;
				}
			}
		}

		connected_material_render_material_indices.element(connected_material_index) = material_index;
	}

	progress_done();
}

void render_geometry::assign_subclusters_to_triangles()
{
	if (has_subclusters)
	{
		long cluster_index;

		progress_new(c_string_resource(4891).c_str());

		for (cluster_index = 0; cluster_index < clusters->count; cluster_index++)
		{
			structure_builder_cluster const *cluster = clusters->get_element(cluster_index);
			long subcluster_index;

			progress_update(cluster_index, clusters->count);

			for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				structure_builder_subcluster const *subcluster = cluster->subclusters.get_element(subcluster_index);
				long i;

				for (i = 0; i < subcluster->triangle_designators.count; i++)
				{
					long connected_triangle_designator = subcluster->triangle_designators.element(i);
					long connected_triangle_index = connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
					bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(connected_triangle_designator);
					connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
					connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);
					render_section *section = sections.get_element(c_triangle->section_index);
					render_part *part = section->parts.get_element(triangle_mapping->part_index);
					render_triangle *triangle = part->triangles.get_element(triangle_mapping->triangle_indices[backfacing]);

					match_assert(THIS_FILE, 1215, c_triangle->section_index==cluster_index);
					match_assert(THIS_FILE, 1216, triangle->subcluster_index==NONE);

					triangle->subcluster_index = subcluster_index;
				}
			}
		}

		progress_done();
	}
}

void render_geometry::build_section_groups()
{
	unsigned long processed_LOD_flags = 0;

	progress_new(c_string_resource(4892).c_str());

	for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
	{
		progress_update(LOD_index, MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION);

		if (!TEST_FLAG(processed_LOD_flags, LOD_index))
		{
			long section_group_index = section_groups.new_element_index();
			render_section_group *section_group = section_groups.get_element(section_group_index);

			long section_index;
			bool LOD_flags_changed;

			if (has_LODs)
			{
				LOD_flags_changed = true;
				while (LOD_flags_changed)
				{
					LOD_flags_changed = false;

					for (section_index = 0; section_index < sections.count; section_index++)
					{
						connected_section const *c_section = geometry->sections.get_element(section_index);

						match_assert(THIS_FILE, 1260, c_section->valid_LOD_flags);

						if (~section_group->LOD_flags & c_section->valid_LOD_flags)
						{
							unsigned long old_LOD_flags = section_group->LOD_flags;

							section_group->LOD_flags |= c_section->valid_LOD_flags;
							if (section_group->LOD_flags != old_LOD_flags)
							{
								LOD_flags_changed = true;
							}
						}
					}
				}
			}

			for (section_index = 0; section_index < sections.count; section_index++)
			{
				connected_section const *c_section = geometry->sections.get_element(section_index);

				if (!has_LODs || (c_section->valid_LOD_flags & section_group->LOD_flags))
				{
					render_section *section = sections.get_element(section_index);

					section_group->section_indices.new_element() = section_index;
					match_assert(THIS_FILE, 1288, section->section_group_index==NONE);
					section->section_group_index = section_group_index;
				}
			}

			processed_LOD_flags |= section_group->LOD_flags;
		}

		if (!has_LODs)
		{
			break;
		}
	}

	progress_done();

	status_update(_render_geometry_status_built_section_groups_bit, has_LODs);
}

void render_geometry::build_node_maps(long maximum_nodes_per_model, long maximum_nodes_per_section)
{
	long invalid_section_index = NONE;

	if (has_skinning)
	{
		progress_new(c_string_resource(4893).c_str());

		match_assert(THIS_FILE, 1322, geometry->nodes.count<=maximum_nodes_per_model);

		for (long section_group_index = 0; section_group_index < section_groups.count; section_group_index++)
		{
			render_section_group *section_group = section_groups.get_element(section_group_index);

			progress_update(section_group_index, section_groups.count);

			build_compound_nodes(section_group_index);
			prioritize_and_sort_compound_nodes(section_group_index);

			if (geometry->nodes.count + section_group->compound_nodes.count > maximum_nodes_per_section || force_node_maps)
			{
				long compound_node_limit;
				bool dirty = false;
				long iteration = 0;

				for (long section_reference_index = 0; section_reference_index < section_group->section_indices.count; section_reference_index++)
				{
					long section_index = section_group->section_indices.element(section_reference_index);

					build_section_node_map(section_group_index, section_index);
				}

				compound_node_limit = FLOOR(maximum_nodes_per_model - geometry->nodes.count, 0);
				compound_node_limit = split_compound_nodes(section_group_index, compound_node_limit);

				do
				{
					dirty = false;

					for (long section_reference_index = 0; section_reference_index < section_group->section_indices.count; section_reference_index++)
					{
						long section_index = section_group->section_indices.element(section_reference_index);
						render_section *section = sections.get_element(section_index);

						sort_section_node_map(section_group_index, section_index);

						if (section->inverse_node_map.count > 0)
						{
							bool unused = false; // never read, also in the original; the name is a guess
							long last_node_index = section->inverse_node_map.element(section->inverse_node_map.count - 1);

							if (last_node_index < maximum_nodes_per_section && (!force_node_maps || (section->inverse_node_map.count == 1 && false)))
							{
								// all nodes of the section fit without a map
								section->hardware_node_count = last_node_index + 1;
								section->inverse_node_map.clear();
								section->node_map.clear();
							}
							else
							{
								section->hardware_node_count = section->inverse_node_map.count;

								if (section->inverse_node_map.count > maximum_nodes_per_section)
								{
									long node_index = section->inverse_node_map.element(maximum_nodes_per_section);

									if (node_index < geometry->nodes.count)
									{
										node_relative = true;
										invalid_section_index = section_index;
										break;
									}
									else
									{
										long compound_node_index = node_index - geometry->nodes.count;

										match_assert(THIS_FILE, 1410, compound_node_index<section_group->compound_nodes.count);
										compound_node_limit = MIN(compound_node_index, compound_node_limit);
										dirty = true;
									}
								}
							}
						}
					}

					if (node_relative)
					{
						break;
					}
					else
					{
						assert_compound_nodes_are_valid(section_group_index);

						if (dirty)
						{
							match_assert(THIS_FILE, 1432, compound_node_limit>=0 && compound_node_limit<section_group->compound_nodes.count);
							compound_node_limit = split_compound_nodes(section_group_index, compound_node_limit);
						}
					}

					iteration++;
					match_vassert(THIS_FILE, 1440, iteration < maximum_nodes_per_model, "failed to build node maps - infinite loop encountered");

					if (optimizations.section_node_maps_include_split_node_indices)
					{
						match_assert(THIS_FILE, 1445, iteration<=2);
						match_assert(THIS_FILE, 1446, iteration<=1 || !dirty);
					}
				}
				while (dirty);
			}

			if (node_relative)
			{
				break;
			}
		}

		progress_done();
	}

	if (node_relative)
	{
		render_section const *invalid_section = sections.get_element(invalid_section_index);
		connected_section const *c_section = geometry->sections.get_element(invalid_section_index);
		char error_string[4096];

		csnzprintf(error_string, sizeof(error_string), "%s has too many non-splittable nodes - model will not animate:", c_section->name);

		for (long node_map_index = 0; node_map_index < invalid_section->inverse_node_map.count; node_map_index++)
		{
			long node_index = invalid_section->inverse_node_map.element(node_map_index);

			if (node_index < geometry->nodes.count)
			{
				connected_node const *node = geometry->nodes.get_element(node_index);

				csnzappendf(error_string, sizeof(error_string), "\r\n\t'%s'", node->name);
			}
			else
			{
				break;
			}
		}

		match_report_warning(THIS_FILE, 1489)(error_state, error_string, "");

		// all vertices follow the first node
		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			section->hardware_node_count = 0;
			section->node_map.clear();
			section->inverse_node_map.clear();

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part *part = section->parts.get_element(part_index);

				csmemset(part->centroid_node_indices, NONE, sizeof(part->centroid_node_indices));
				csmemset(part->centroid_node_weights, 0, sizeof(part->centroid_node_weights));
				part->centroid_node_indices[0] = 0;
				part->centroid_node_weights[0] = 1.0f;

				for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex *vertex = part->vertices.get_element(vertex_index);

					csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
					csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));
					vertex->node_indices[0] = 0;
					vertex->node_weights[0] = 1.0f;
					vertex->compound_node_index = NONE;
				}

				for (long triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
				{
					render_triangle *triangle = part->triangles.get_element(triangle_index);

					triangle->rigid_node_index = 0;
				}
			}
		}

		for (long section_group_index = 0; section_group_index < section_groups.count; section_group_index++)
		{
			render_section_group *section_group = section_groups.get_element(section_group_index);

			section_group->compound_nodes.clear();
		}
	}

	status_update(_render_geometry_status_built_node_maps_bit, has_skinning);
}

void render_geometry::build_compound_nodes(long section_group_index)
{
	if (optimizations.build_compound_nodes)
	{
		render_section_group *section_group = section_groups.get_element(section_group_index);
		array_template<render_compound_node> temp_compound_nodes;
		array_template<long> inverse_map_table;
		array_template<long> forward_map_table;

		for (long section_reference_index = 0; section_reference_index < section_group->section_indices.count; section_reference_index++)
		{
			long section_index = section_group->section_indices.element(section_reference_index);
			render_section *section = sections.get_element(section_index);

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part *part = section->parts.get_element(part_index);

				for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex *vertex = part->vertices.get_element(vertex_index);

					if (vertex->node_indices[1] != NONE)
					{
						render_compound_node *compound_node = NULL;

						vertex->compound_node_index = temp_compound_nodes.new_element_index();
						compound_node = temp_compound_nodes.get_element(vertex->compound_node_index);
						compound_node->priority = 0.0f;

						for (long influence_index = 0; influence_index < NUMBEROF(vertex->node_indices); influence_index++)
						{
							if (vertex->node_indices[influence_index] != NONE)
							{
								render_compound_node_influence *influence = compound_node->influences.get_new_element();

								influence->node_index = vertex->node_indices[influence_index];
								influence->node_weight = vertex->node_weights[influence_index];
							}
							else
							{
								break;
							}
						}

						compound_node->influences.sort(compare_compound_node_influences_by_node_index, this);
					}
				}
			}
		}

		temp_compound_nodes.map_sort(compare_compound_nodes_by_priority_and_influences, this, &inverse_map_table, &forward_map_table);

		render_compound_node *previous_compound_node = NULL;
		long new_compound_node_index = NONE;

		for (long old_compound_node_index = 0; old_compound_node_index < temp_compound_nodes.count; old_compound_node_index++)
		{
			render_compound_node const *compound_node = temp_compound_nodes.get_element(old_compound_node_index);
			bool different = false;

			if (!previous_compound_node || compound_node->influences.count != previous_compound_node->influences.count)
			{
				different = true;
			}
			else
			{
				for (long influence_index = 0; influence_index < compound_node->influences.count; influence_index++)
				{
					render_compound_node_influence const *influence = compound_node->influences.get_element(influence_index);
					render_compound_node_influence const *previous_influence = previous_compound_node->influences.get_element(influence_index);

					if (influence->node_index != previous_influence->node_index || influence->node_weight != previous_influence->node_weight)
					{
						different = true;
						break;
					}
				}
			}

			if (different)
			{
				new_compound_node_index = section_group->compound_nodes.new_element_index();
				previous_compound_node = section_group->compound_nodes.get_element(new_compound_node_index);
				previous_compound_node->priority = 0.0f;
				previous_compound_node->influences.copy_from(&compound_node->influences);

				long influence_count_index = compound_node->influences.count - 1;

				if (section_group->compound_node_counts.count <= influence_count_index)
				{
					section_group->compound_node_counts.resize_fill(influence_count_index + 1, 0);
				}
				section_group->compound_node_counts.element(influence_count_index)++;
			}

			long remap_index = inverse_map_table.element(old_compound_node_index);

			forward_map_table.element(remap_index) = new_compound_node_index;
		}

		temp_compound_nodes.clear();

		inverse_map_table.clear();
		inverse_map_table.resize_fill(section_group->compound_nodes.count, NONE);

		for (long remap_index = 0; remap_index < forward_map_table.count; remap_index++)
		{
			long compound_node_index = forward_map_table.element(remap_index);

			if (compound_node_index != NONE)
			{
				inverse_map_table.element(compound_node_index) = remap_index;
			}
		}

		remap_vertex_compound_node_indices(section_group_index, &forward_map_table);
	}
}

void render_geometry::remap_vertex_compound_node_indices(long section_group_index, array_template<long> const *forward_map_table)
{
	render_section_group *section_group = section_groups.get_element(section_group_index);

	match_assert(THIS_FILE, 1573, forward_map_table);

	for (long section_group_section_index = 0; section_group_section_index < section_group->section_indices.count; section_group_section_index++)
	{
		long section_index = section_group->section_indices.element(section_group_section_index);
		render_section *section = sections.get_element(section_index);

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
			{
				render_vertex *vertex = part->vertices.get_element(vertex_index);

				if (vertex->compound_node_index != NONE)
				{
					long new_compound_node_index = forward_map_table->element(vertex->compound_node_index);

					vertex->compound_node_index = new_compound_node_index;
				}
			}
		}
	}
}

void render_geometry::prioritize_and_sort_compound_nodes(long section_group_index)
{
	render_section_group *section_group = section_groups.get_element(section_group_index);

	for (long section_reference_index = 0; section_reference_index < section_group->section_indices.count; section_reference_index++)
	{
		long section_index = section_group->section_indices.element(section_reference_index);
		render_section const *section = sections.get_element(section_index);
		connected_section const *c_section = geometry->sections.get_element(section_index);
		connected_region const *c_region = geometry->regions.get_element(c_section->region_index);
		long LOD_count = 0;
		long part_index;
		unsigned long LOD_flags = section_group->LOD_flags & c_section->valid_LOD_flags;

		for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
		{
			if (TEST_FLAG(LOD_flags, LOD_index))
			{
				LOD_count++;
			}
		}

		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part const *part = section->parts.get_element(part_index);

			for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
			{
				render_vertex const *vertex = part->vertices.get_element(vertex_index);

				if (vertex->compound_node_index != NONE)
				{
					render_compound_node *compound_node = section_group->compound_nodes.get_element(vertex->compound_node_index);

					match_assert(THIS_FILE, 1813, c_region->permutations.count>0);

					if (optimizations.prioritize_compound_nodes_by_LOD_count)
					{
						compound_node->priority += (real)LOD_count / (real)(c_region->permutations.count * MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION);
					}
					else
					{
						compound_node->priority = 1.0f;
					}
				}
			}
		}
	}

	for (long compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
	{
		render_compound_node *compound_node = section_group->compound_nodes.get_element(compound_node_index);

		if (compound_node->priority >= (real)optimizations.minimum_compound_node_vertex_count)
		{
			compound_node->priority *= (real)compound_node->influences.count;
		}
		else
		{
			compound_node->priority = 0.0f;
		}
	}

	if (optimizations.delete_unneeded_compound_nodes)
	{
		// only the vertices with more nodes than those without a compound node need theirs
		array_template<unsigned long> contributing_compound_nodes;

		contributing_compound_nodes.bit_vector_resize(section_group->compound_nodes.count);

		for (long section_reference_index = 0; section_reference_index < section_group->section_indices.count; section_reference_index++)
		{
			long section_index = section_group->section_indices.element(section_reference_index);
			render_section *section = sections.get_element(section_index);

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part *part = section->parts.get_element(part_index);
				long maximum_node_count = 0;
				long vertex_index;

				match_vwarn(THIS_FILE, 1871, part->contributing_compound_node_count == NONE, "hey i fucked this up, damn");
				part->contributing_compound_node_count = 0;

				for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex const *vertex = part->vertices.get_element(vertex_index);

					if (vertex->compound_node_index != NONE)
					{
						// has one already
					}
					else
					{
						long node_count = NONE;

						for (long index = 0; index < NUMBEROF(vertex->node_indices); index++)
						{
							if (vertex->node_indices[index] == NONE)
							{
								node_count = index;
								break;
							}
						}

						if (node_count == NONE)
						{
							node_count = NUMBEROF(vertex->node_indices);
						}

						maximum_node_count = MAX(node_count, maximum_node_count);
					}
				}

				for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex const *vertex = part->vertices.get_element(vertex_index);

					if (vertex->compound_node_index != NONE)
					{
						render_compound_node const *compound_node = section_group->compound_nodes.get_element(vertex->compound_node_index);

						if (compound_node->influences.count > maximum_node_count)
						{
							contributing_compound_nodes.bit_vector_set_flag(vertex->compound_node_index, true);
							part->contributing_compound_node_count++;
						}
					}
				}
			}
		}

		for (long compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
		{
			if (!contributing_compound_nodes.bit_vector_test_flag(compound_node_index))
			{
				render_compound_node *compound_node = section_group->compound_nodes.get_element(compound_node_index);

				compound_node->priority = 0.0f;
			}
		}
	}

	array_template<long> inverse_map_table;
	array_template<long> forward_map_table;

	section_group->compound_nodes.map_sort(compare_compound_nodes_by_priority_and_influences, this, &inverse_map_table, &forward_map_table);
	remap_vertex_compound_node_indices(section_group_index, &forward_map_table);
}

long render_geometry::split_compound_nodes(long section_group_index, long maximum_compound_node_count)
{
	render_section_group *section_group = section_groups.get_element(section_group_index);
	array_template<long> forward_map_table;

	forward_map_table.resize_fill(section_group->compound_nodes.count, NONE);
	maximum_compound_node_count = MIN(section_group->compound_nodes.count, maximum_compound_node_count);

	for (long compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
	{
		render_compound_node const *compound_node = section_group->compound_nodes.get_element(compound_node_index);

		if (compound_node_index < maximum_compound_node_count && compound_node->priority > 0.0f)
		{
			forward_map_table.element(compound_node_index) = compound_node_index;
		}
		else
		{
			long node_index = geometry->nodes.count + compound_node_index;

			maximum_compound_node_count = MIN(compound_node_index, maximum_compound_node_count);

			for (long section_number = 0; section_number < section_group->section_indices.count; section_number++)
			{
				long section_index = section_group->section_indices.element(section_number);
				render_section *section = sections.get_element(section_index);

				if (section->inverse_node_map.count > 0 && section->node_map.element(node_index) != NONE)
				{
					render_compound_node const *compound_node = section_group->compound_nodes.get_element(compound_node_index);

					for (long influence_index = 0; influence_index < compound_node->influences.count; influence_index++)
					{
						render_compound_node_influence const *influence = compound_node->influences.get_element(influence_index);

						long node_map_index = section->node_map.element(influence->node_index);

						if (node_map_index == NONE)
						{
							long node_map_index = section->inverse_node_map.new_element_index();

							match_assert(THIS_FILE, 2007, !optimizations.section_node_maps_include_split_node_indices);

							section->node_map.element(influence->node_index) = node_map_index;
							section->inverse_node_map.element(node_map_index) = influence->node_index;
						}
					}
				}
			}
		}
	}

	if (maximum_compound_node_count < section_group->compound_nodes.count)
	{
		for (long section_number = 0; section_number < section_group->section_indices.count; section_number++)
		{
			long section_index = section_group->section_indices.element(section_number);
			render_section *section = sections.get_element(section_index);

			for (long node_map_index = section->inverse_node_map.count - 1; node_map_index >= 0; node_map_index--)
			{
				long node_index = section->inverse_node_map.element(node_map_index);

				if (node_index >= geometry->nodes.count)
				{
					long compound_node_index = node_index - geometry->nodes.count;

					if (compound_node_index >= maximum_compound_node_count)
					{
						section->inverse_node_map.delete_element(node_map_index);
					}
				}
			}

			if (section->inverse_node_map.count > 0)
			{
				section->node_map.clear();
				section->node_map.resize_fill(geometry->nodes.count + maximum_compound_node_count, NONE);

				for (long node_map_index = 0; node_map_index < section->inverse_node_map.count; node_map_index++)
				{
					long node_index = section->inverse_node_map.element(node_map_index);

					section->node_map.element(node_index) = node_map_index;
				}
			}
		}
	}

	remap_vertex_compound_node_indices(section_group_index, &forward_map_table);

	if (maximum_compound_node_count < section_group->compound_nodes.count)
	{
		section_group->compound_nodes.resize(maximum_compound_node_count);
	}

	return maximum_compound_node_count;
}

void render_geometry::build_section_node_map(long section_group_index, long section_index)
{
	render_section_group *section_group = section_groups.get_element(section_group_index);
	render_section *section = sections.get_element(section_index);

	section->node_map.resize_fill(geometry->nodes.count + section_group->compound_nodes.count, NONE);

	for (long part_index = 0; part_index < section->parts.count; part_index++)
	{
		render_part const *part = section->parts.get_element(part_index);

		for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
		{
			render_vertex const *vertex = part->vertices.get_element(vertex_index);

			if (vertex->compound_node_index != NONE)
			{
				long node_index = geometry->nodes.count + vertex->compound_node_index;

				long node_map_index = section->node_map.element(node_index);

				if (node_map_index == NONE)
				{
					long node_map_index = section->inverse_node_map.new_element_index();

					section->node_map.element(node_index) = node_map_index;
					section->inverse_node_map.element(node_map_index) = node_index;
				}
			}

			if (vertex->compound_node_index == NONE || optimizations.section_node_maps_include_split_node_indices)
			{
				for (long i = 0; i < NUMBEROF(vertex->node_indices); i++)
				{
					if (vertex->node_indices[i] != NONE)
					{
						long node_map_index = section->node_map.element(vertex->node_indices[i]);

						if (node_map_index == NONE)
						{
							long node_map_index = section->inverse_node_map.new_element_index();

							section->node_map.element(vertex->node_indices[i]) = node_map_index;
							section->inverse_node_map.element(node_map_index) = vertex->node_indices[i];
						}
					}
					else
					{
						break;
					}
				}
			}
		}
	}
}

void render_geometry::sort_section_node_map(long section_group_index, long section_index)
{
	render_section_group const *section_group = section_groups.get_element(section_group_index);
	render_section *section = sections.get_element(section_index);

	if (section->inverse_node_map.count > 0)
	{
		array_template<long> inverse_map_table;
		array_template<long> forward_map_table;

		section->inverse_node_map.map_sort(compare_long_indices, this, &inverse_map_table, &forward_map_table);

		for (long index = 0; index < section->node_map.count; index++)
		{
			long node_map_index = section->node_map.element(index);

			if (node_map_index != NONE)
			{
				long new_node_map_index = forward_map_table.element(node_map_index);

				section->node_map.element(index) = new_node_map_index;
			}
		}
	}
}

void render_geometry::build_vertex_info()
{
	progress_new(c_string_resource(4894).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			build_part_vertex_info(section_index, part_index);
		}
	}

	progress_done();

	progress_new(c_string_resource(4895).c_str());
	assign_software_transform_flags();
	progress_done();

	progress_new(c_string_resource(4896).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		progress_update(section_index, sections.count);
		build_section_vertex_info(section_index);
	}

	progress_done();

	status_update(_render_geometry_status_built_vertex_info_bit, true);
}

void render_geometry::build_section_vertex_info(long section_index)
{
	render_section *section = sections.get_element(section_index);
	long part_index;

	section->vertex_info.software_transform_flags = 0;
	section->vertex_info.rigid_node_index = 0;
	section->vertex_info.triangles_are_rigid = true;
	section->vertex_info.max_nodes_per_vertex = 0;

	for (part_index = 0; part_index < section->parts.count; part_index++)
	{
		render_part *part = section->parts.get_element(part_index);

		section->vertex_info.software_transform_flags |= part->vertex_info.software_transform_flags;

		if (part_index == 0)
		{
			section->vertex_info.rigid_node_index = part->vertex_info.rigid_node_index;
		}
		else if (section->vertex_info.rigid_node_index != part->vertex_info.rigid_node_index)
		{
			section->vertex_info.rigid_node_index = NONE;
		}

		if (!part->vertex_info.triangles_are_rigid)
		{
			section->vertex_info.triangles_are_rigid = false;
		}

		section->vertex_info.max_nodes_per_vertex = MAX(part->vertex_info.max_nodes_per_vertex, section->vertex_info.max_nodes_per_vertex);
	}

	if (section->vertex_info.rigid_node_index == NONE)
	{
		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			part->vertex_info.rigid_node_index = NONE;
		}
	}
}

void render_geometry::skip_software_transform_flags()
{
	status_update(_render_geometry_status_assigned_software_transform_flags_bit, false);
}

void render_geometry::build_part_vertex_info(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);

	part->vertex_info.software_transform_flags =
		FLAG(_render_part_software_transform_normal_bit) |
		FLAG(_render_part_transparent_bit) |
		FLAG(_render_part_software_transform_tangent_space_bit);
	part->vertex_info.triangles_are_rigid = true;
	part->vertex_info.max_nodes_per_vertex = 0;
	part->vertex_info.rigid_node_index = 0;

	for (long triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
	{
		render_triangle const *triangle = part->triangles.get_element(triangle_index);

		if (triangle->rigid_node_index == NONE)
		{
			part->vertex_info.triangles_are_rigid = false;
			break;
		}
	}

	for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
	{
		render_vertex const *vertex = part->vertices.get_element(vertex_index);

		if (vertex_index == 0)
		{
			part->vertex_info.rigid_node_index = vertex->node_indices[0];
		}

		if (vertex->node_indices[0] != part->vertex_info.rigid_node_index || vertex->node_indices[1] != NONE)
		{
			part->vertex_info.rigid_node_index = NONE;
		}

		for (long i = MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX - 1; i >= 0; i--)
		{
			if (vertex->node_indices[i] != NONE)
			{
				part->vertex_info.max_nodes_per_vertex = MAX(i + 1, part->vertex_info.max_nodes_per_vertex);
				break;
			}
		}
	}

	match_assert(THIS_FILE, 2282, part->vertex_info.rigid_node_index==NONE || part->vertex_info.triangles_are_rigid==true);
	match_assert(THIS_FILE, 2283, !part->vertex_info.triangles_are_rigid || part->vertex_info.max_nodes_per_vertex==1 || !has_skinning);
}

void render_geometry::assign_software_transform_flags()
{
	if (has_skinning)
	{
		array_template<unsigned long> software_transformed_section_flags;
		array_template<unsigned long> visited_section_flags;
		long visited_section_count;
		long first_section_index;

		visited_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);
		visited_section_count = 0;
		software_transformed_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part *part = section->parts.get_element(part_index);

				if (geometry_part_type_is_shadow_casting(part->geometry_part_type) && !part->vertex_info.triangles_are_rigid)
				{
					SET_FLAG(part->vertex_info.software_transform_flags, _render_part_software_transform_position_bit, true);
					software_transformed_section_flags.bit_vector_set_flag(section_index, true);
				}
			}
		}

		for (first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			if (!visited_section_flags.bit_vector_test_flag(first_section_index))
			{
				array_template<long> section_queue;
				long section_reference_index = 0;
				bool software_transform = false;

				section_queue.new_element() = first_section_index;
				visited_section_flags.bit_vector_set_flag(first_section_index, true);
				visited_section_count++;

				while (section_reference_index < section_queue.count)
				{
					long section_index = section_queue.element(section_reference_index++);
					render_section const *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					match_assert(THIS_FILE, 2356, visited_section_flags.bit_vector_test_flag(section_index));
					match_assert(THIS_FILE, 2357, visited_section_count<=sections.count);

					if (software_transformed_section_flags.bit_vector_test_flag(section_index))
					{
						software_transform = true;
					}

					for (long index = 0; index < section->adjacent_section_indices.count; index++)
					{
						long adjacent_section_index = section->adjacent_section_indices.element(index);

						if (!visited_section_flags.bit_vector_test_flag(adjacent_section_index))
						{
							section_queue.new_element() = adjacent_section_index;
							visited_section_flags.bit_vector_set_flag(adjacent_section_index, true);
							visited_section_count++;
						}
					}
				}

				if (software_transform)
				{
					for (section_reference_index = 0; section_reference_index < section_queue.count; section_reference_index++)
					{
						long section_index = section_queue.element(section_reference_index);
						render_section *section = sections.get_element(section_index);

						for (long part_index = 0; part_index < section->parts.count; part_index++)
						{
							render_part *part = section->parts.get_element(part_index);

							if (geometry_part_type_is_opaque(part->geometry_part_type))
							{
								SET_FLAG(part->vertex_info.software_transform_flags, _render_part_software_transform_position_bit, true);
							}
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 2404, visited_section_count==sections.count);
	}
}

void render_geometry::build_triangle_strips()
{
	long section_index;

	progress_new(c_string_resource(4899).c_str());

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);
		long strip_start_index = 0;
		long part_index;

		progress_update(section_index, sections.count);

		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			build_part_triangle_strip(section_index, part_index);
			build_part_strip_triangle_designators(section_index, part_index);
			sort_part_vertices_in_strip_order(section_index, part_index);
			sort_part_triangles_in_strip_order(section_index, part_index);

			part->indices_length = part->indices.count;
			part->section_start_index = strip_start_index;
			strip_start_index += part->indices.count;
		}
	}

	progress_done();
	status_update(_render_geometry_status_built_triangle_strips_bit, true);
}

void render_geometry::build_triangle_lists()
{
	progress_new(c_string_resource(4898).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);
		long start_index = 0;

		progress_update(section_index, sections.count);

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			build_part_triangle_list(section_index, part_index);

			part->indices_length = part->indices.count;
			part->section_start_index = start_index;
			start_index += part->indices.count;
		}
	}

	progress_done();
	status_update(_render_geometry_status_built_triangle_strips_bit, false);
}

void render_geometry::build_part_triangle_list(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long first_triangle_index = 0;

	match_assert(THIS_FILE, 2594, part->triangles.count>0);

	part->indices.resize_fill(part->triangles.count * k_vertices_per_triangle_count, NONE);

	while (first_triangle_index < part->triangles.count)
	{
		long triangle_count = part->triangles.count - first_triangle_index;
		long vertex_count = part->vertices.count;
		long rigid_node_index = NONE;
		long triangle_index;
		long current_triangle_vertex_index = 0;

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			render_triangle *triangle = part->triangles.get_element(triangle_index + first_triangle_index);

			if (optimizations.optimize_triangle_strips)
			{
				if (triangle_index == 0)
				{
					rigid_node_index = triangle->rigid_node_index;
				}
				else if (triangle->rigid_node_index != rigid_node_index)
				{
					triangle_count = triangle_index;
					break;
				}
			}

			triangle->indices_start_index = current_triangle_vertex_index;

			for (long vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
			{
				long vertex_index = triangle->vertex_indices[vertex_num];

				match_assert(THIS_FILE, 2635, triangle_index*k_vertices_per_triangle_count+vertex_num<part->triangle_count*k_vertices_per_triangle_count);
				match_assert(THIS_FILE, 2636, current_triangle_vertex_index<part->triangle_count*k_vertices_per_triangle_count);

				part->indices.element(current_triangle_vertex_index++) = vertex_index;
			}
		}

		first_triangle_index += triangle_count;
	}

	match_assert(THIS_FILE, 2646, part->indices.count==(part->triangles.count*k_vertices_per_triangle_count));
}

void render_geometry::build_part_triangle_strip(long section_index, long part_index)
{
	long const max_indices_per_triangle = 6;
	long const max_triangle_batch_size = 10240;
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long first_triangle_index = 0;

	match_assert(THIS_FILE, 2697, max_triangle_batch_size*max_indices_per_triangle<=(UNSIGNED_SHORT_MAX + 1));
	match_assert(THIS_FILE, 2698, part->triangles.count>0);

	while (first_triangle_index < part->triangles.count)
	{
		array_template<word> triangle_vertex_indices;
		array_template<long> inverse_map_table;
		long triangle_count = MIN(part->triangles.count - first_triangle_index, max_triangle_batch_size);
		long vertex_count = part->vertices.count;
		long rigid_node_index = NONE;

		{
			array_template<long> forward_map_table;

			for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
			{
				render_triangle const *triangle = part->triangles.get_element(triangle_index + first_triangle_index);

				if (optimizations.optimize_triangle_strips)
				{
					if (triangle_index == 0)
					{
						rigid_node_index = triangle->rigid_node_index;
					}
					else if (triangle->rigid_node_index != rigid_node_index)
					{
						triangle_count = triangle_index;
						break;
					}
				}

				for (long triangle_vertex = 0; triangle_vertex < 3; triangle_vertex++)
				{
					long vertex_index = triangle->vertex_indices[triangle_vertex];

					if (triangle_count < part->triangles.count)
					{
						long temp_vertex_index = NONE;

						if (forward_map_table.count == 0)
						{
							forward_map_table.resize_fill(part->vertices.count, NONE);
						}

						temp_vertex_index = forward_map_table.element(vertex_index);

						if (temp_vertex_index == NONE)
						{
							temp_vertex_index = inverse_map_table.new_element_index();
							forward_map_table.element(vertex_index) = temp_vertex_index;
							inverse_map_table.element(temp_vertex_index) = vertex_index;
						}

						vertex_index = temp_vertex_index;
					}

					triangle_vertex_indices.new_element() = (word)vertex_index;
				}
			}

			if (inverse_map_table.count > 0)
			{
				vertex_count = inverse_map_table.count;
			}
		}

		{
			word *temp_strip_indices = NULL;
			long strip_length;
			long (*strippers[])(long triangle_count, word const *triangle_indices, long *strip_index_count, word **strip_indices, void *(__cdecl *allocate)(dword size)) =
			{
				XB_stripify,
				PT_stripify,
				NV_stripify,
				null_stripify
			};
			long const stripper_index = 0;

			match_assert(THIS_FILE, 2788, stripper_index>=0 && stripper_index<NUMBEROF(strippers));

			strippers[stripper_index](triangle_count, triangle_vertex_indices.get_elements(), &strip_length, &temp_strip_indices, XBStrip_malloc);

			match_malloc_assert(THIS_FILE, 2796, temp_strip_indices);
			match_assert(THIS_FILE, 2797, strip_length>=(triangle_count + 2));
			match_assert(THIS_FILE, 2798, strip_length<=triangle_count*max_indices_per_triangle);

			long strip_start_index = part->indices.count;
			long index;
			bool concatenate = strip_start_index > 0;

			if (concatenate)
			{
				long last_vertex_index = part->indices.element(strip_start_index - 1);
				long degenerate_index_count = 2;

				if (strip_start_index & 1)
				{
					degenerate_index_count++;
				}

				part->indices.grow_fill(strip_length + degenerate_index_count, NONE);
				part->indices.element(strip_start_index++) = last_vertex_index;

				if (degenerate_index_count == 3)
				{
					part->indices.element(strip_start_index++) = last_vertex_index;
				}
			}
			else
			{
				part->indices.resize_fill(strip_length, NONE);
			}

			for (index = 0; index < strip_length; index++)
			{
				long vertex_index = temp_strip_indices[index];

				if (inverse_map_table.count > 0)
				{
					vertex_index = inverse_map_table.element(vertex_index);
				}

				if (concatenate && index == 0)
				{
					part->indices.element(strip_start_index++) = vertex_index;
				}

				part->indices.element(strip_start_index++) = vertex_index;
			}

			match_assert(THIS_FILE, 2852, strip_start_index==part->indices.count);

			debug_free(temp_strip_indices, THIS_FILE, 2855);
			temp_strip_indices = NULL;
		}

		first_triangle_index += triangle_count;
	}

	match_assert(THIS_FILE, 2863, geometry->check_indices_are_valid(&part->indices, part->vertices.count, false));
	match_assert(THIS_FILE, 2864, part->indices.count>=(part->triangles.count + 2));
	match_assert(THIS_FILE, 2865, part->indices.count<=part->triangles.count*max_indices_per_triangle);
}

long render_geometry::find_triangle_in_strip(long section_index, long part_index, long strip_index) const
{
	render_section const *section = sections.get_element(section_index);
	render_part const *part = section->parts.get_element(part_index);
	bool reversed = (strip_index & 1) > 0;
	long strip_indices[k_vertices_per_triangle_count];
	long triangle_designator;

	strip_indices[0] = part->indices.element(strip_index - render_triangle_vertex_table[reversed][2]);
	strip_indices[1] = part->indices.element(strip_index - render_triangle_vertex_table[reversed][1]);
	strip_indices[2] = part->indices.element(strip_index - render_triangle_vertex_table[reversed][0]);
	triangle_designator = NONE;

	match_assert(THIS_FILE, 2887, geometry);

	if (strip_indices[0] != strip_indices[1] && strip_indices[1] != strip_indices[2] && strip_indices[2] != strip_indices[0])
	{
		render_vertex const *vertices[k_vertices_per_triangle_count];
		long connected_vertex_indices[k_vertices_per_triangle_count];
		connected_vertex const *c_vertex;
		bool backfacing;
		long i;

		vertices[0] = part->vertices.get_element(strip_indices[0]);
		vertices[1] = part->vertices.get_element(strip_indices[1]);
		vertices[2] = part->vertices.get_element(strip_indices[2]);
		connected_vertex_indices[0] = vertices[0]->connected_vertex_designator & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK;
		connected_vertex_indices[1] = vertices[1]->connected_vertex_designator & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK;
		connected_vertex_indices[2] = vertices[2]->connected_vertex_designator & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK;
		c_vertex = geometry->vertices.get_element(connected_vertex_indices[0]);
		backfacing = CONNECTED_VERTEX_DESIGNATOR_BACKFACING(vertices[0]->connected_vertex_designator);

		match_assert(THIS_FILE, 2909, backfacing==CONNECTED_VERTEX_DESIGNATOR_BACKFACING(vertices[1]->connected_vertex_designator));
		match_assert(THIS_FILE, 2910, backfacing==CONNECTED_VERTEX_DESIGNATOR_BACKFACING(vertices[2]->connected_vertex_designator));

		for (i = 0; i < c_vertex->associated_triangle_designators.count; i++)
		{
			long connected_triangle_designator = c_vertex->associated_triangle_designators.element(i);
			long connected_triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(connected_triangle_designator);
			long connected_triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(connected_triangle_designator);
			connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
			connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

			match_assert(THIS_FILE, 2920, connected_triangle_vertex>=0 && connected_triangle_vertex<k_vertices_per_triangle_count);
			match_assert(THIS_FILE, 2921, c_triangle->vertex_indices[connected_triangle_vertex]==connected_vertex_indices[0]);

			if (c_triangle->vertex_indices[(connected_triangle_vertex + render_triangle_vertex_table[backfacing][1]) % k_vertices_per_triangle_count] == connected_vertex_indices[1] &&
				c_triangle->vertex_indices[(connected_triangle_vertex + render_triangle_vertex_table[backfacing][2]) % k_vertices_per_triangle_count] == connected_vertex_indices[2])
			{
				long triangle_index = triangle_mapping->triangle_indices[backfacing];

				match_assert(THIS_FILE, 2928, triangle_index!=NONE);
				match_vassert(THIS_FILE, 2929, triangle_designator==NONE, "more than one triangle shares the same vertices within a strip");

				triangle_designator = EDGE_TRIANGLE_DESIGNATOR(triangle_index, render_triangle_vertex_table[reversed][connected_triangle_vertex], reversed);
			}
		}

		match_assert(THIS_FILE, 2937, triangle_designator!=NONE);
	}

	return triangle_designator;
}

void render_geometry::sort_part_vertices_in_strip_order(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	array_template<long> forward_map_table;
	long unique_vertex_index = 0;

	forward_map_table.resize_fill(part->vertices.count, NONE);

	for (long index = 0; index < part->indices.count; index++)
	{
		long vertex_index = part->indices.element(index);

		if (forward_map_table.element(vertex_index) == NONE)
		{
			forward_map_table.element(vertex_index) = unique_vertex_index;
			unique_vertex_index++;
		}
	}

	match_assert(THIS_FILE, 2972, unique_vertex_index==part->vertices.count);

	{
		array_template<render_vertex> temp_vertices;

		temp_vertices.copy_from(&part->vertices);

		for (long index = 0; index < part->vertices.count; index++)
		{
			long new_vertex_index = forward_map_table.element(index);

			part->vertices.element(new_vertex_index) = temp_vertices.element(index);
		}
	}

	for (long index = 0; index < part->indices.count; index++)
	{
		long vertex_index = part->indices.element(index);
		long new_vertex_index = forward_map_table.element(vertex_index);

		part->indices.element(index) = new_vertex_index;
	}

	for (long index = 0; index < part->triangles.count; index++)
	{
		render_triangle *triangle = part->triangles.get_element(index);

		for (long vertex_number = 0; vertex_number < k_vertices_per_triangle_count; vertex_number++)
		{
			long new_vertex_index = forward_map_table.element(triangle->vertex_indices[vertex_number]);

			triangle->vertex_indices[vertex_number] = new_vertex_index;
		}
	}

	{
		connected_section const *c_section = geometry->sections.get_element(section_index);

		for (long index = c_section->first_vertex_index; index < c_section->first_vertex_index + c_section->vertex_count; index++)
		{
			connected_vertex_render_mapping *vertex_mapping = connected_vertex_mappings.get_element(index);

			if (vertex_mapping->part_index == part_index)
			{
				for (long side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
				{
					if (vertex_mapping->vertex_indices[side] != NONE)
					{
						long new_vertex_index = forward_map_table.element(vertex_mapping->vertex_indices[side]);

						vertex_mapping->vertex_indices[side] = new_vertex_index;
					}
				}
			}
		}
	}
}

void render_geometry::sort_part_triangles_in_strip_order(long section_index, long part_index)
{
	connected_section const *c_section = geometry->sections.get_element(section_index);
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	array_template<long> inverse_map_table;
	array_template<long> forward_map_table;

	part->triangles.map_sort(compare_triangles_by_strip_start_index, this, &inverse_map_table, &forward_map_table);

	for (long strip_index = 0; strip_index < part->indices.count; strip_index++)
	{
		long triangle_designator = part->strip_triangle_designators.element(strip_index);

		if (triangle_designator != NONE)
		{
			triangle_designator = geometry->remap_designator(triangle_designator, EDGE_TRIANGLE_DESIGNATOR_INDEX_MASK, &forward_map_table);
			part->strip_triangle_designators.element(strip_index) = triangle_designator;
		}
	}

	remap_connected_triangle_mappings(section_index, part_index, &forward_map_table);
}

void render_geometry::remap_connected_triangle_mappings(long section_index, long part_index, array_template<long> const *forward_map_table)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long triangle_index;

	match_assert(THIS_FILE, 3092, forward_map_table && forward_map_table->count==part->triangles.count);

	for (triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
	{
		render_triangle const *triangle = part->triangles.get_element(triangle_index);
		long connected_triangle_index = triangle->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
		bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);
		connected_triangle_render_mapping *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

		match_assert(THIS_FILE, 3101, triangle_mapping->part_index==part_index);

		triangle_mapping->triangle_indices[backfacing] = forward_map_table->element(triangle_mapping->triangle_indices[backfacing]);
	}
}

void render_geometry::build_part_strip_triangle_designators(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long strip_index;

	part->strip_triangle_designators.resize_fill(part->indices.count, NONE);

	for (strip_index = 2; strip_index < part->indices.count; strip_index++)
	{
		long triangle_designator = find_triangle_in_strip(section_index, part_index, strip_index);

		part->strip_triangle_designators.element(strip_index) = triangle_designator;

		if (triangle_designator != NONE)
		{
			long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			render_triangle *triangle = part->triangles.get_element(triangle_index);

			match_assert(THIS_FILE, 3130, triangle->indices_start_index==NONE);

			triangle->indices_start_index = strip_index;
		}
	}
}

void render_geometry::build_centroids_and_bounds()
{
	progress_new(c_string_resource(4900).c_str());

	position_bounds = *global_null_rectangle3d;
	texcoord_bounds = *global_null_rectangle2d;
	secondary_texcoord_bounds = *global_null_rectangle2d;

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		section->bounds = *global_null_rectangle3d;

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			if (node_relative)
			{
				csmemset(part->centroid_node_indices, NONE, sizeof(part->centroid_node_indices));
				csmemset(part->centroid_node_weights, 0, sizeof(part->centroid_node_weights));
				part->centroid_node_indices[0] = 0;
				part->centroid_node_weights[0] = 1.0f;
			}
			else
			{
				connected_centroid_builder centroid_builder;
				array_template<long> connected_point_indices;

				connected_point_indices.resize_fill(part->vertices.count, NONE);

				for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex const *vertex = part->vertices.get_element(vertex_index);
					long connected_vertex_index = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertex->connected_vertex_designator);
					connected_vertex const *c_vertex = geometry->vertices.get_element(connected_vertex_index);

					connected_point_indices.element(vertex_index) = c_vertex->point_index;
				}

				match_assert(THIS_FILE, 3188, MAXIMUM_NODE_INDICES_PER_GEOMETRY_PART_CENTROID<=MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX);

				centroid_builder.build(&geometry->points, &connected_point_indices, geometry->nodes.count > 0 ? MAXIMUM_NODE_INDICES_PER_GEOMETRY_PART_CENTROID : 0, &part->bounds, NULL, part->centroid_node_indices, part->centroid_node_weights);
			}

			for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
			{
				render_vertex const *vertex = part->vertices.get_element(vertex_index);

				real_rectangle3d_enclose_point(&section->bounds, &vertex->position);
				real_rectangle3d_enclose_point(&position_bounds, &vertex->position);
				real_rectangle2d_enclose_point(&texcoord_bounds, &vertex->texcoords[0]);
				real_rectangle2d_enclose_point(&secondary_texcoord_bounds, &vertex->texcoords[1]);
			}
		}
	}

	progress_done();

	status_update(_render_geometry_status_built_centroids_and_bounds_bit, true);
}

void render_geometry::build_marker_groups()
{
	long connected_marker_index;

	progress_new(c_string_resource(4901).c_str());

	for (connected_marker_index = 0; connected_marker_index < geometry->markers.count; connected_marker_index++)
	{
		connected_marker const *c_marker = geometry->markers.get_element(connected_marker_index);
		render_marker_group *marker_group = NULL;
		bool found = false;
		long marker_group_index;
		render_marker *marker;

		progress_update(connected_marker_index, geometry->markers.count);

		for (marker_group_index = 0; marker_group_index < marker_groups.count; marker_group_index++)
		{
			marker_group = marker_groups.get_element(marker_group_index);

			if (_wcsicmp(c_marker->name, marker_group->name) == 0)
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			marker_group = marker_groups.get_new_element();
			csstrnzcpy(marker_group->name, c_marker->name, NUMBEROF(marker_group->name));
		}

		match_assert(THIS_FILE, 3261, marker_group);

		marker = marker_group->markers.get_new_element();
		marker->connected_marker_index = connected_marker_index;
		marker->region_index = c_marker->region_index;
		marker->permutation_index = c_marker->permutation_index;
		marker->node_index = c_marker->node_index;
		marker->orientation = c_marker->orientation;

		if (node_relative)
		{
			connected_node const *c_node = geometry->nodes.get_element(c_marker->node_index);
			real_matrix4x3 inverse_transform;
			real_matrix4x3 rotation;

			matrix4x3_inverse(&c_node->default_transformation_from_root, &inverse_transform);
			matrix4x3_rotation_from_quaternion(&rotation, &marker->orientation.rotation);
			matrix4x3_multiply(&inverse_transform, &rotation, &rotation);
			matrix4x3_rotation_to_quaternion(&rotation, &marker->orientation.rotation);
			matrix4x3_transform_point(&inverse_transform, &marker->orientation.translation, &marker->orientation.translation);
			marker->node_index = 0;
		}
	}

	marker_groups.sort(compare_marker_groups_alphabetically, this);

	progress_done();
	status_update(_render_geometry_status_built_marker_groups_bit, true);
}

void render_geometry::build_edges()
{
	progress_new(c_string_resource(4902).c_str());

	for (long connected_edge_index = 0; connected_edge_index < geometry->edges.count; connected_edge_index++)
	{
		progress_update(connected_edge_index, geometry->edges.count);
		process_connected_edge(connected_edge_index);
	}

	progress_done();

	sort_manifold_edges();
	build_implicit_and_explicit_edges();

	status_update(_render_geometry_status_built_edges_bit, true);
}

void render_geometry::process_connected_edge(long connected_edge_index)
{
}

bool render_geometry::get_edge_triangle_references(long connected_edge_index, array_template<render_triangle_reference> *out_triangle_references) const
{
	connected_edge const *c_edge = geometry->edges.get_element(connected_edge_index);
	bool adjacent_to_sky = false;

	match_assert(THIS_FILE, 3383, out_triangle_references && out_triangle_references->count==0);

	for (long index = 0; index < c_edge->adjacent_triangle_designators.count; index++)
	{
		long connected_triangle_designator = c_edge->adjacent_triangle_designators.element(index);
		long connected_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(connected_triangle_designator);
		long connected_triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(connected_triangle_designator);
		bool connected_triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(connected_triangle_designator);
		connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
		connected_material const *c_material = geometry->materials.get_element(c_triangle->material_index);

		match_assert(THIS_FILE, 3395, connected_triangle_edge>=0 && connected_triangle_edge<k_edges_per_triangle_count);

		if (c_triangle->section_index == sky_section_index)
		{
			adjacent_to_sky = true;
		}
		else if (TEST_FLAG(c_material->flags, _connected_material_render_bit) && c_triangle->section_index < sections.count)
		{
			connected_section const *c_section = geometry->sections.get_element(c_triangle->section_index);
			connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

			for (long side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
			{
				if (triangle_mapping->triangle_indices[side] != NONE)
				{
					render_triangle_reference *triangle_reference = out_triangle_references->get_new_element();

					triangle_reference->connected_triangle_index = connected_triangle_index;
					triangle_reference->part_index = triangle_mapping->part_index;
					triangle_reference->triangle_designator = EDGE_TRIANGLE_DESIGNATOR(triangle_mapping->triangle_indices[side], render_triangle_edge_table[side][connected_triangle_edge], connected_triangle_reversed != (side > _render_side_front));

					render_section const *section = sections.get_element(c_triangle->section_index);
					render_part const *part = section->parts.get_element(triangle_reference->part_index);
					long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_reference->triangle_designator);
					long triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_reference->triangle_designator);
					bool triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference->triangle_designator);
					render_triangle const *triangle = part->triangles.get_element(triangle_index);
					bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);
					long expected_connected_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(c_triangle->edge_designators[render_triangle_edge_table[backfacing][triangle_edge]]);

					match_assert(THIS_FILE, 3429, connected_edge_index==expected_connected_edge_index);
				}
			}
		}
	}

	out_triangle_references->sort(compare_triangle_references_by_region_and_section, this);

	return adjacent_to_sky;
}

void render_geometry::add_adjacent_sections(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, bool shadow_casting)
{
	long index1;
	long index2;

	match_assert(THIS_FILE, 3449, triangle_references);

	for (index1 = 0; index1 < triangle_references->count; index1++)
	{
		render_triangle_reference const *triangle_reference1 = triangle_references->get_element(index1);
		connected_triangle const *c_triangle1 = geometry->triangles.get_element(triangle_reference1->connected_triangle_index);
		render_section *section1 = sections.get_element(c_triangle1->section_index);
		render_part const *part1 = section1->parts.get_element(triangle_reference1->part_index);

		match_assert(THIS_FILE, 3458, section1->section_group_index!=NONE);

		for (index2 = 0; index2 < triangle_references->count; index2++)
		{
			if (index2 != index1)
			{
				render_triangle_reference const *triangle_reference2 = triangle_references->get_element(index2);
				connected_triangle const *c_triangle2 = geometry->triangles.get_element(triangle_reference2->connected_triangle_index);
				render_section const *section2 = sections.get_element(c_triangle2->section_index);
				render_part const *part2 = section2->parts.get_element(triangle_reference2->part_index);

				match_assert(THIS_FILE, 3469, section2->section_group_index!=NONE);

				if (c_triangle2->section_index != c_triangle1->section_index && section2->section_group_index == section1->section_group_index)
				{
					if (shadow_casting)
					{
						match_assert(THIS_FILE, 3477, geometry_part_type_is_shadow_casting(part1->geometry_part_type));
						match_assert(THIS_FILE, 3478, geometry_part_type_is_shadow_casting(part2->geometry_part_type));

						if (!geometry->check_index_reference_exists(&section1->adjacent_shadow_casting_section_indices, c_triangle2->section_index))
						{
							section1->adjacent_shadow_casting_section_indices.new_element() = c_triangle2->section_index;
						}
					}
					else
					{
						if (!geometry->check_index_reference_exists(&section1->adjacent_section_indices, c_triangle2->section_index) &&
							geometry_part_type_is_opaque(part1->geometry_part_type) &&
							geometry_part_type_is_opaque(part2->geometry_part_type))
						{
							section1->adjacent_section_indices.new_element() = c_triangle2->section_index;
						}
					}
				}
			}
		}
	}
}

/* two triangles make an edge, best two of the same material */
void render_geometry::build_edge_manifold_edges(long connected_edge_index, array_template<render_triangle_reference> *triangle_references)
{
	array_template<unsigned long> shadow_casting_triangle_flags;
	array_template<unsigned long> decalable_triangle_flags;

	match_assert(THIS_FILE, 3510, triangle_references);

	shadow_casting_triangle_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(triangle_references->count), 0);
	decalable_triangle_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(triangle_references->count), 0);

	for (long edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
	{
		long pass;
		array_template<unsigned long> *triangle_flags = NULL;
		long connected_material_flag = NONE;

		switch (edge_class)
		{
		case _render_manifold_edge_class_shadow:
			triangle_flags = &shadow_casting_triangle_flags;
			connected_material_flag = _connected_material_render_shadow_casting_bit;
			break;

		case _render_manifold_edge_class_decal:
			triangle_flags = &decalable_triangle_flags;
			connected_material_flag = _connected_material_render_decalable_bit;
			break;

		default:
			match_unreachable(THIS_FILE, 3543);
		}

		for (pass = 0; pass < 3; pass++)
		{
			for (long index1 = 0; index1 < triangle_references->count; index1++)
			{
				if (!triangle_flags->bit_vector_test_flag(index1))
				{
					render_triangle_reference const *triangle_reference1 = triangle_references->get_element(index1);
					connected_triangle const *c_triangle1 = geometry->triangles.get_element(triangle_reference1->connected_triangle_index);
					connected_material const *c_material1 = geometry->materials.get_element(c_triangle1->material_index);

					if (TEST_FLAG(c_material1->flags, connected_material_flag))
					{
						for (long index2 = index1 + 1; index2 < triangle_references->count; index2++)
						{
							if (!triangle_flags->bit_vector_test_flag(index2))
							{
								render_triangle_reference const *triangle_reference2 = triangle_references->get_element(index2);
								connected_triangle const *c_triangle2 = geometry->triangles.get_element(triangle_reference2->connected_triangle_index);
								connected_material const *c_material2 = geometry->materials.get_element(c_triangle2->material_index);

								if (TEST_FLAG(c_material2->flags, connected_material_flag) &&
									EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference1->triangle_designator) != EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference2->triangle_designator) &&
									c_triangle1->section_index == c_triangle2->section_index &&
									(c_triangle1->material_index == c_triangle2->material_index || pass >= 1) &&
									(triangle_reference1->connected_triangle_index != triangle_reference2->connected_triangle_index || pass >= 2))
								{
									render_section *section = sections.get_element(c_triangle1->section_index);
									render_part *part1 = section->parts.get_element(triangle_reference1->part_index);
									render_part *part2 = section->parts.get_element(triangle_reference2->part_index);
									long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_reference1->triangle_designator);
									long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_reference2->triangle_designator);
									long triangle_edge1 = EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_reference1->triangle_designator);
									long triangle_edge2 = EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_reference2->triangle_designator);
									bool triangle_reversed1 = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference1->triangle_designator);
									bool triangle_reversed2 = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference2->triangle_designator);
									render_triangle *triangle1 = part1->triangles.get_element(triangle_index1);
									render_triangle *triangle2 = part2->triangles.get_element(triangle_index2);
									connected_section const *c_section = geometry->sections.get_element(c_triangle1->section_index);
									long manifold_edge_index = section->manifold_edges[edge_class].new_element_index();
									render_manifold_edge *manifold_edge = section->manifold_edges[edge_class].get_element(manifold_edge_index);

									match_assert(THIS_FILE, 3599, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
									match_assert(THIS_FILE, 3600, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);

									match_assert(THIS_FILE, 3602, triangle1->manifold_edge_designators[edge_class][triangle_edge1]==NONE);
									match_assert(THIS_FILE, 3603, triangle2->manifold_edge_designators[edge_class][triangle_edge2]==NONE);
									triangle1->manifold_edge_designators[edge_class][triangle_edge1] = TRIANGLE_EDGE_DESIGNATOR(manifold_edge_index, triangle_reversed1);
									triangle2->manifold_edge_designators[edge_class][triangle_edge2] = TRIANGLE_EDGE_DESIGNATOR(manifold_edge_index, triangle_reversed2);

									if (triangle_reference1->part_index == triangle_reference2->part_index)
									{
										manifold_edge->part_index = triangle_reference1->part_index;
									}
									else
									{
										manifold_edge->part_index = NONE;
									}
									manifold_edge->type = _render_manifold_edge_type_none;
									manifold_edge->connected_edge_index = connected_edge_index;
									manifold_edge->mapping_index = NONE;
									manifold_edge->triangle_references[triangle_reversed1] = *triangle_reference1;
									manifold_edge->triangle_references[!triangle_reversed1] = *triangle_reference2;

									triangle_flags->bit_vector_set_flag(index1, true);
									triangle_flags->bit_vector_set_flag(index2, true);
									break;
								}
							}
						}
					}
				}
			}
		}
	}

	/* what is left are the shadow casting triangles without a neighbor in their section */
	for (long index = triangle_references->count - 1; index >= 0; index--)
	{
		render_triangle_reference const *triangle_reference = triangle_references->get_element(index);
		connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
		render_section const *section = sections.get_element(c_triangle->section_index);
		render_part const *part = section->parts.get_element(triangle_reference->part_index);

		if (shadow_casting_triangle_flags.bit_vector_test_flag(index) || !geometry_part_type_is_shadow_casting(part->geometry_part_type))
		{
			triangle_references->delete_element(index);
		}
	}
}

void render_geometry::build_edge_region_adjacency(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, bool allow_open_edge)
{
	match_assert(THIS_FILE, 3664, triangle_references);

	if (triangle_references->count > 0)
	{
		array_template<long> adjacent_region_indices;
		array_template<render_triangle_reference> open_triangle_references;
		bool inconsistent_windings = false;
		long report_index = NONE;

		get_adjacent_regions(connected_edge_index, triangle_references, &adjacent_region_indices, &open_triangle_references);

		if (open_triangle_references.count > 0)
		{
			for (long index = 0; index < open_triangle_references.count; index++)
			{
				render_triangle_reference const *open_triangle_reference = open_triangle_references.get_element(index);

				if (has_open_edges)
				{
					add_open_edge(connected_edge_index, open_triangle_reference);
				}
				else
				{
					connected_triangle const *c_triangle = geometry->triangles.get_element(open_triangle_reference->connected_triangle_index);
					render_section *section = sections.get_element(c_triangle->section_index);

					SET_FLAG(section->flags, _render_section_valid_shadow_manifold_bit, false);
					SET_FLAG(section->flags, _render_section_open_edges_bit, true);
				}
			}

			render_triangle_reference const *open_triangle_reference = open_triangle_references.get_element(0);
			connected_triangle const *c_triangle = geometry->triangles.get_element(open_triangle_reference->connected_triangle_index);
			connected_section const *c_section = geometry->sections.get_element(c_triangle->section_index);

			error_state->set_category_generation_flags(error_name_open_edge_multiple_sections, FLAG(_error_report_generation_silent_bit));
			report_index = match_report_warning(THIS_FILE, 3710)(error_state, error_name_open_edge_multiple_sections,
				"edge #%d is adjacent to two or more triangles from section '%s'", connected_edge_index, c_section->name);
		}

		if (adjacent_region_indices.count > 1)
		{
			long lower_region_index = adjacent_region_indices.element(0);
			long upper_region_index = adjacent_region_indices.element(1);
			bool lower_region_reversed = false;
			bool upper_region_reversed = false;
			bool lower_region_found = false;
			bool upper_region_found = false;

			for (long index = 0; index < triangle_references->count; index++)
			{
				render_triangle_reference const *triangle_reference = triangle_references->get_element(index);
				connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
				connected_section const *c_section = geometry->sections.get_element(c_triangle->section_index);
				bool triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference->triangle_designator);

				if (c_section->region_index == lower_region_index)
				{
					if (!lower_region_found)
					{
						lower_region_reversed = triangle_reversed;
						lower_region_found = true;
					}
					else if (lower_region_reversed != triangle_reversed)
					{
						inconsistent_windings = true;
						break;
					}
				}

				if (c_section->region_index == upper_region_index)
				{
					if (!upper_region_found)
					{
						upper_region_reversed = triangle_reversed;
						upper_region_found = true;
					}
					else if (upper_region_reversed != triangle_reversed)
					{
						inconsistent_windings = true;
						break;
					}
				}
			}

			match_assert(THIS_FILE, 3767, lower_region_found && upper_region_found);

			if (lower_region_reversed == upper_region_reversed)
			{
				inconsistent_windings = true;
			}
		}

		if (adjacent_region_indices.count == 1 || adjacent_region_indices.count >= 3 || inconsistent_windings)
		{
			for (long index = 0; index < triangle_references->count; index++)
			{
				render_triangle_reference const *triangle_reference = triangle_references->get_element(index);

				if (has_open_edges)
				{
					add_open_edge(connected_edge_index, triangle_reference);
				}
				else
				{
					connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
					render_section *section = sections.get_element(c_triangle->section_index);

					SET_FLAG(section->flags, _render_section_valid_shadow_manifold_bit, false);
					SET_FLAG(section->flags, _render_section_open_edges_bit, true);
				}
			}

			if (adjacent_region_indices.count == 1)
			{
				if (!allow_open_edge)
				{
					long region_index = adjacent_region_indices.element(0);
					wchar_t name[256];

					if (region_index != NONE)
					{
						connected_region const *c_region = geometry->regions.get_element(region_index);

						csstrnzcpy(name, c_region->name, NUMBEROF(name));
					}
					else
					{
						csnzprintf(name, NUMBEROF(name), L"no region");
					}

					error_state->set_category_generation_flags(error_name_open_edge, FLAG(_error_report_generation_silent_bit));
					report_index = match_report_warning(THIS_FILE, 3822)(error_state, error_name_open_edge,
						"edge #%d is open and adjacent to region '%s'", connected_edge_index, name);
				}
			}
			else if (adjacent_region_indices.count >= 3)
			{
				long region_index0 = adjacent_region_indices.element(0);
				long region_index1 = adjacent_region_indices.element(1);
				long region_index2 = adjacent_region_indices.element(2);
				connected_region const *c_region0 = geometry->regions.get_element(region_index0);
				connected_region const *c_region1 = geometry->regions.get_element(region_index1);
				connected_region const *c_region2 = geometry->regions.get_element(region_index2);

				error_state->set_category_generation_flags(error_name_open_edge_multiple_regions, FLAG(_error_report_generation_silent_bit));
				report_index = match_report_warning(THIS_FILE, 3843)(error_state, error_name_open_edge_multiple_regions,
					"edge #%d is adjacent to %d regions ('%s', '%s', '%s', ...)", connected_edge_index, adjacent_region_indices.count, c_region0->name, c_region1->name, c_region2->name);
			}
			else if (inconsistent_windings)
			{
				error_state->set_category_generation_flags(error_name_open_edge_inconsistent_windings, FLAG(_error_report_generation_silent_bit));
				report_index = match_report_warning(THIS_FILE, 3855)(error_state, error_name_open_edge_inconsistent_windings,
					"edge #%d is open because triangles have inconsistent winding order", connected_edge_index);
			}
			else
			{
				match_unreachable(THIS_FILE, 3862);
			}

			triangle_references->clear();
		}
		else if (adjacent_region_indices.count == 2)
		{
			long lower_region_index = adjacent_region_indices.element(0);
			long upper_region_index = adjacent_region_indices.element(1);
			long region_adjacency_index = get_or_add_new_region_adjacency_index(lower_region_index, upper_region_index);
			render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
			render_shared_edge *shared_edge = region_adjacency->shared_edges.get_new_element();

			match_assert(THIS_FILE, 3876, triangle_references->count>1);

			shared_edge->connected_edge_index = connected_edge_index;
			shared_edge->adjacent_triangle_references.copy_from(triangle_references);
			shared_edge->backward_shared_edge_index = NONE;
			shared_edge->forward_shared_edge_index = NONE;
		}
		else
		{
			match_assert(THIS_FILE, 3885, triangle_references->count==0);
		}

		if (report_index != NONE)
		{
			geometry->error_add_edge(report_index, error_state, connected_edge_index, global_real_argb_red);
		}
	}
}

/* the triangle references are sorted by region and section; those of a section that has several go to the open ones */
void render_geometry::get_adjacent_regions(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, array_template<long> *out_adjacent_region_indices, array_template<render_triangle_reference> *out_open_triangle_references) const
{
	match_assert(THIS_FILE, 3906, triangle_references);
	match_assert(THIS_FILE, 3907, out_adjacent_region_indices && out_adjacent_region_indices->count==0);
	match_assert(THIS_FILE, 3908, out_open_triangle_references && out_open_triangle_references->count==0);

	if (triangle_references->count > 0)
	{
		long last_section_index = NONE;
		long index;

		for (index = triangle_references->count - 1; index >= 0; index--)
		{
			render_triangle_reference const *triangle_reference = triangle_references->get_element(index);
			connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);

			if (last_section_index != c_triangle->section_index)
			{
				last_section_index = c_triangle->section_index;
			}
			else
			{
				out_open_triangle_references->append(triangle_reference, 1);
				triangle_references->delete_element(index);
			}
		}

		for (index = 0; index < triangle_references->count; index++)
		{
			render_triangle_reference const *triangle_reference = triangle_references->get_element(index);
			connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
			connected_section const *c_section = geometry->sections.get_element(c_triangle->section_index);

			if (index > 0)
			{
				render_triangle_reference const *last_triangle_reference = triangle_references->get_element(index - 1);
				connected_triangle const *c_last_triangle = geometry->triangles.get_element(last_triangle_reference->connected_triangle_index);
				connected_section const *c_last_section = geometry->sections.get_element(c_last_triangle->section_index);

				match_assert(THIS_FILE, 3947, c_last_section->region_index<=c_section->region_index);
				match_assert(THIS_FILE, 3950, c_last_triangle->section_index!=c_triangle->section_index);

				if (c_last_section->region_index != c_section->region_index)
				{
					out_adjacent_region_indices->new_element() = c_section->region_index;
				}
			}
			else
			{
				out_adjacent_region_indices->new_element() = c_section->region_index;
			}
		}
	}
}

void render_geometry::add_open_edge(long connected_edge_index, render_triangle_reference const *open_triangle_reference)
{
	match_assert(THIS_FILE, 3971, open_triangle_reference);

	connected_triangle const *c_triangle = geometry->triangles.get_element(open_triangle_reference->connected_triangle_index);
	render_section *section = sections.get_element(c_triangle->section_index);
	render_shared_edge *open_edge = section->open_edges.get_new_element();

	open_edge->connected_edge_index = connected_edge_index;
	open_edge->adjacent_triangle_references.append(open_triangle_reference, 1);
	open_edge->backward_shared_edge_index = NONE;
	open_edge->forward_shared_edge_index = NONE;
}

void render_geometry::sort_manifold_edges()
{
	progress_new(c_string_resource(4903).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
		{
			if (section->manifold_edges[edge_class].count > 0)
			{
				array_template<long> inverse_map_table;
				array_template<long> forward_map_table;

				section->manifold_edges[edge_class].map_sort(compare_manifold_edges_by_part, this, &inverse_map_table, &forward_map_table);

				for (long part_index = 0; part_index < section->parts.count; part_index++)
				{
					render_part *part = section->parts.get_element(part_index);

					for (long triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
					{
						render_triangle *triangle = part->triangles.get_element(triangle_index);

						for (long triangle_edge = 0; triangle_edge < 3; triangle_edge++)
						{
							long manifold_edge_designator = triangle->manifold_edge_designators[edge_class][triangle_edge];

							if (manifold_edge_designator != NONE)
							{
								triangle->manifold_edge_designators[edge_class][triangle_edge] = geometry->remap_designator(manifold_edge_designator, TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, &forward_map_table);
							}
						}
					}
				}
			}
		}
	}

	progress_done();
}

void render_geometry::build_implicit_and_explicit_edges()
{
	progress_new(c_string_resource(4904).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		connected_section const *c_section = geometry->sections.get_element(section_index);
		long unused = 0; // never read, also in the original; the name is a guess

		for (long manifold_edge_index = 0; manifold_edge_index < section->manifold_edges[_render_manifold_edge_class_shadow].count; manifold_edge_index++)
		{
			render_manifold_edge const *manifold_edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(manifold_edge_index);
			render_part const *part1 = section->parts.get_element(manifold_edge->triangle_references[0].part_index);
			render_part const *part2 = section->parts.get_element(manifold_edge->triangle_references[1].part_index);
			long triangle1_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(manifold_edge->triangle_references[0].triangle_designator);
			long triangle2_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(manifold_edge->triangle_references[1].triangle_designator);
			render_triangle const *triangle1 = part1->triangles.get_element(triangle1_index);
			render_triangle const *triangle2 = part2->triangles.get_element(triangle2_index);
			long section_triangle1_index = triangle1_index + part1->section_first_triangle_index;
			long section_triangle2_index = triangle2_index + part2->section_first_triangle_index;

			if ((triangle2->implicit_edge_triangle_index == NONE || section_triangle1_index != triangle2->implicit_edge_triangle_index + part2->section_first_triangle_index) &&
				(triangle1->implicit_edge_triangle_index == NONE || section_triangle2_index != triangle1->implicit_edge_triangle_index + part1->section_first_triangle_index))
			{
				add_explicit_edge_to_section(section_index, manifold_edge_index);
			}
		}
	}

	progress_done();
}

void render_geometry::add_explicit_edge_to_section(long section_index, long manifold_edge_index)
{
	render_section *section = sections.get_element(section_index);
	render_manifold_edge *edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(manifold_edge_index);
	long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
	long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
	long triangle_edge1 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[0].triangle_designator);
	long triangle_edge2 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[1].triangle_designator);
	bool triangle_reversed1 = EDGE_TRIANGLE_DESIGNATOR_REVERSED(edge->triangle_references[0].triangle_designator);
	bool triangle_reversed2 = EDGE_TRIANGLE_DESIGNATOR_REVERSED(edge->triangle_references[1].triangle_designator);
	render_part const *part1 = section->parts.get_element(edge->triangle_references[0].part_index);
	render_part const *part2 = section->parts.get_element(edge->triangle_references[1].part_index);
	render_triangle const *triangle1 = part1->triangles.get_element(triangle_index1);
	render_triangle const *triangle2 = part2->triangles.get_element(triangle_index2);
	long c_triangle_index1 = triangle1->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
	long c_triangle_index2 = triangle2->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
	bool backfacing1 = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle1->connected_triangle_designator);
	bool backfacing2 = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle2->connected_triangle_designator);
	connected_triangle const *c_triangle1 = geometry->triangles.get_element(c_triangle_index1);
	connected_triangle const *c_triangle2 = geometry->triangles.get_element(c_triangle_index2);

	match_assert(THIS_FILE, 4164, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
	match_assert(THIS_FILE, 4165, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);
	match_assert(THIS_FILE, 4166, c_triangle1->section_index==section_index);
	match_assert(THIS_FILE, 4167, c_triangle2->section_index==section_index);
	match_assert(THIS_FILE, 4168, !triangle_reversed1 && triangle_reversed2);

	if (c_triangle1->plane_designator != c_triangle2->plane_designator ||
		backfacing1 != backfacing2 ||
		triangle1->subcluster_index != triangle2->subcluster_index ||
		triangle1->rigid_node_index == NONE ||
		triangle2->rigid_node_index == NONE)
	{
		render_explicit_edge *explicit_edge = section->explicit_edges.get_new_element();
		long vertex_index1 = NONE;
		long vertex_index2 = NONE;
		long triangle_vertex1 = render_triangle_vertex_table[backfacing1][triangle_edge1];
		long triangle_vertex2 = render_triangle_vertex_table[backfacing1][(triangle_edge1 + 1) % 3];
		long c_vertex_index1 = c_triangle1->vertex_indices[triangle_vertex1];
		long c_vertex_index2 = c_triangle1->vertex_indices[triangle_vertex2];
		connected_vertex_render_mapping const *mapping1 = connected_vertex_mappings.get_element(c_vertex_index1);
		connected_vertex_render_mapping const *mapping2 = connected_vertex_mappings.get_element(c_vertex_index2);

		vertex_index1 = mapping1->vertex_indices[backfacing1];
		vertex_index2 = mapping2->vertex_indices[backfacing1];

		connected_vertex const *c_vertex1 = geometry->vertices.get_element(c_vertex_index1);
		connected_vertex const *c_vertex2 = geometry->vertices.get_element(c_vertex_index2);
		connected_point const *c_point1 = geometry->points.get_element(c_vertex1->point_index);
		connected_point const *c_point2 = geometry->points.get_element(c_vertex2->point_index);

		match_assert(THIS_FILE, 4204, geometry->check_designator_reference_exists(&c_point1->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, edge->connected_edge_index));
		match_assert(THIS_FILE, 4205, geometry->check_designator_reference_exists(&c_point2->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, edge->connected_edge_index));
		match_assert(THIS_FILE, 4206, c_vertex1->point_index!=c_vertex2->point_index);

		if (triangle1->subcluster_index == triangle2->subcluster_index)
		{
			explicit_edge->subcluster_index = triangle1->subcluster_index;
		}
		else
		{
			explicit_edge->subcluster_index = NONE;
		}

		explicit_edge->vertex_indices[0] = vertex_index1 + part1->section_first_vertex_index;
		explicit_edge->vertex_indices[1] = vertex_index2 + part1->section_first_vertex_index;
		explicit_edge->triangle_indices[0] = triangle_index1 + part1->section_first_triangle_index;
		explicit_edge->triangle_indices[1] = triangle_index2 + part2->section_first_triangle_index;
		explicit_edge->manifold_edge_index = manifold_edge_index;

		match_assert(THIS_FILE, 4227, edge->type==_render_manifold_edge_type_none);
		edge->type = _render_manifold_edge_type_explicit;
	}
}

void render_geometry::build_region_adjacencies()
{
	presort_region_adjacencies();

	if (has_permutations)
	{
		array_template<unsigned long> used_section_pairs;
		array_template<unsigned long> adjacent_section_pairs;

		mark_invalid_section_pairs();

		adjacent_section_pairs.resize_fill(sections.count * (sections.count - 1) / 2, 0);

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *section = sections.get_element(section_index);

			for (long index = 0; index < section->adjacent_shadow_casting_section_indices.count; index++)
			{
				long adjacent_section_index = section->adjacent_shadow_casting_section_indices.element(index);
				render_section const *adjacent_section = sections.get_element(adjacent_section_index);

				section_pair_set_flag(&adjacent_section_pairs, section_index, adjacent_section_index, true);
				match_assert(THIS_FILE, 4265, geometry->check_index_reference_exists(&adjacent_section->adjacent_shadow_casting_section_indices, section_index));
			}
		}

		progress_new(c_string_resource(4905).c_str());

		used_section_pairs.copy_from(&invalid_section_pairs);

		for (long region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
		{
			progress_update(region_adjacency_index, region_adjacencies.count);
			build_region_adjacency_invalid_permutation_pairs(region_adjacency_index);
			build_region_adjacency_shared_edge_section_sets(region_adjacency_index, &used_section_pairs, &adjacent_section_pairs);
		}

		progress_done();
	}

	status_update(_render_geometry_status_built_region_adjacencies_bit, true);
}

void render_geometry::presort_region_adjacencies()
{
	array_template<long> inverse_map_table;
	array_template<long> forward_map_table;

	progress_new(c_string_resource(4906).c_str());
	region_adjacencies.map_sort(compare_region_adjacencies_by_upper_and_lower_region, this, &inverse_map_table, &forward_map_table);
	progress_done();

	progress_new(c_string_resource(4907).c_str());

	for (long region_index = 0; region_index < regions.count; region_index++)
	{
		render_region *region = regions.get_element(region_index);
		long index;

		progress_update(region_index, regions.count);

		for (index = 0; index < region->lower_region_adjacency_indices.count; index++)
		{
			long region_adjacency_index = region->lower_region_adjacency_indices.element(index);

			region_adjacency_index = forward_map_table.element(region_adjacency_index);
			region->lower_region_adjacency_indices.element(index) = region_adjacency_index;
		}

		for (index = 0; index < region->upper_region_adjacency_indices.count; index++)
		{
			long region_adjacency_index = region->upper_region_adjacency_indices.element(index);

			region_adjacency_index = forward_map_table.element(region_adjacency_index);
			region->upper_region_adjacency_indices.element(index) = region_adjacency_index;
		}

		region->lower_region_adjacency_indices.sort(compare_long_indices, this);
		region->upper_region_adjacency_indices.sort(compare_long_indices, this);
	}

	progress_done();
}

void render_geometry::mark_invalid_section_pairs()
{
	progress_new(c_string_resource(4908).c_str());

	invalid_section_pairs.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count * (sections.count - 1) / 2), 0);

	for (long region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
	{
		render_region_adjacency const *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
		render_region const *lower_region = regions.get_element(region_adjacency->lower_region_index);
		render_region const *upper_region = regions.get_element(region_adjacency->upper_region_index);

		progress_update(region_adjacency_index, region_adjacencies.count);

		for (long lower_index = 0; lower_index < lower_region->section_indices.count; lower_index++)
		{
			for (long upper_index = 0; upper_index < upper_region->section_indices.count; upper_index++)
			{
				long lower_section_index = lower_region->section_indices.element(lower_index);
				long upper_section_index = upper_region->section_indices.element(upper_index);

				for (long shared_edge_index = 0; shared_edge_index < region_adjacency->shared_edges.count; shared_edge_index++)
				{
					render_shared_edge const *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);
					long lower_triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, lower_section_index, true);
					long upper_triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, upper_section_index, true);

					bool adjacent_to_lower_section = lower_triangle_reference_index != NONE;
					bool adjacent_to_upper_section = upper_triangle_reference_index != NONE;

					if (adjacent_to_lower_section != adjacent_to_upper_section)
					{
						section_pair_set_flag(&invalid_section_pairs, lower_section_index, upper_section_index, true);
					}
				}
			}
		}
	}

	progress_done();
}

void render_geometry::build_region_adjacency_invalid_permutation_pairs(long region_adjacency_index)
{
	render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
	connected_region const *lower_c_region = geometry->regions.get_element(region_adjacency->lower_region_index);
	connected_region const *upper_c_region = geometry->regions.get_element(region_adjacency->upper_region_index);

	long invalid_permutation_pair_count = 0; // never read, also in the original

	region_adjacency->invalid_permutation_pairs.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(lower_c_region->permutations.count * upper_c_region->permutations.count), 0);

	for (long lower_permutation_index = 0; lower_permutation_index < lower_c_region->permutations.count; lower_permutation_index++)
	{
		for (long upper_permutation_index = 0; upper_permutation_index < upper_c_region->permutations.count; upper_permutation_index++)
		{
			connected_permutation const *lower_c_permutation = lower_c_region->permutations.get_element(lower_permutation_index);
			connected_permutation const *upper_c_permutation = upper_c_region->permutations.get_element(upper_permutation_index);
			long permutation_pair_index = upper_permutation_index * lower_c_region->permutations.count + lower_permutation_index;

			for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
			{
				long section_index1 = get_section_index_from_connected_permutation(lower_c_permutation, LOD_index);
				long section_index2 = get_section_index_from_connected_permutation(upper_c_permutation, LOD_index);

				if (section_pair_test_flag(&invalid_section_pairs, section_index1, section_index2))
				{
					region_adjacency->invalid_permutation_pairs.bit_vector_set_flag(permutation_pair_index, true);
					invalid_permutation_pair_count++;
					break;
				}

				if (!has_LODs)
				{
					break;
				}
			}
		}
	}
}

void render_geometry::build_region_adjacency_shared_edge_section_sets(long region_adjacency_index, array_template<unsigned long> *processed_section_pairs, array_template<unsigned long> const *adjacent_section_pairs)
{
	render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
	render_region const *lower_region = regions.get_element(region_adjacency->lower_region_index);
	render_region const *upper_region = regions.get_element(region_adjacency->upper_region_index);

	for (long first_lower_index = 0; first_lower_index < lower_region->section_indices.count; first_lower_index++)
	{
		for (long first_upper_index = 0; first_upper_index < upper_region->section_indices.count; first_upper_index++)
		{
			long first_lower_section_index = lower_region->section_indices.element(first_lower_index);
			long first_upper_section_index = upper_region->section_indices.element(first_upper_index);

			if (!section_pair_test_flag(processed_section_pairs, first_lower_section_index, first_upper_section_index) &&
				section_pair_test_flag(adjacent_section_pairs, first_lower_section_index, first_upper_section_index))
			{
				render_shared_edge_section_set *section_set = region_adjacency->shared_edge_section_sets.get_new_element();
				long lower_index;
				long upper_index;

				// the other sections that share edges with one of these two
				for (lower_index = first_lower_index; lower_index < lower_region->section_indices.count; lower_index++)
				{
					for (upper_index = first_upper_index; upper_index < upper_region->section_indices.count; upper_index++)
					{
						long lower_section_index = lower_region->section_indices.element(lower_index);
						long upper_section_index = upper_region->section_indices.element(upper_index);

						if (upper_index == first_upper_index &&
							!section_pair_test_flag(processed_section_pairs, lower_section_index, first_upper_section_index) &&
							section_pair_test_flag(adjacent_section_pairs, lower_section_index, first_upper_section_index))
						{
							render_shared_edge_section_reference *section_reference = section_set->lower_section_references.get_new_element();

							section_reference->section_index = lower_section_index;
						}

						if (lower_index == first_lower_index &&
							!section_pair_test_flag(processed_section_pairs, first_lower_section_index, upper_section_index) &&
							section_pair_test_flag(adjacent_section_pairs, first_lower_section_index, upper_section_index))
						{
							render_shared_edge_section_reference *section_reference = section_set->upper_section_references.get_new_element();

							section_reference->section_index = upper_section_index;
						}
					}
				}

				for (lower_index = 0; lower_index < section_set->lower_section_references.count; lower_index++)
				{
					for (upper_index = 0; upper_index < section_set->upper_section_references.count; upper_index++)
					{
						render_shared_edge_section_reference const *lower_section_reference = section_set->lower_section_references.get_element(lower_index);
						render_shared_edge_section_reference const *upper_section_reference = section_set->upper_section_references.get_element(upper_index);

						section_pair_set_flag(processed_section_pairs, lower_section_reference->section_index, upper_section_reference->section_index, true);
					}
				}

				render_shared_edge_section_reference const *first_section_reference = section_set->lower_section_references.get_element(0);

				for (long shared_edge_index = 0; shared_edge_index < region_adjacency->shared_edges.count; shared_edge_index++)
				{
					render_shared_edge const *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);
					long triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, first_section_reference->section_index, true);

					if (triangle_reference_index != NONE)
					{
						section_set->shared_edge_indices.new_element() = shared_edge_index;
					}
				}

				long section_reference_index;

				for (section_reference_index = 0; section_reference_index < section_set->lower_section_references.count; section_reference_index++)
				{
					render_shared_edge_section_reference *section_reference = section_set->lower_section_references.get_element(section_reference_index);

					section_reference->triangle_reference_indices.resize_fill(section_set->shared_edge_indices.count, NONE);

					for (long set_shared_edge_index = 0; set_shared_edge_index < section_set->shared_edge_indices.count; set_shared_edge_index++)
					{
						long shared_edge_index = section_set->shared_edge_indices.element(set_shared_edge_index);
						render_shared_edge const *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);
						long triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, section_reference->section_index, true);

						match_assert(THIS_FILE, 4578, triangle_reference_index!=NONE);
						section_reference->triangle_reference_indices.element(set_shared_edge_index) = triangle_reference_index;
					}
				}

				for (section_reference_index = 0; section_reference_index < section_set->upper_section_references.count; section_reference_index++)
				{
					render_shared_edge_section_reference *section_reference = section_set->upper_section_references.get_element(section_reference_index);

					section_reference->triangle_reference_indices.resize_fill(section_set->shared_edge_indices.count, NONE);

					for (long set_shared_edge_index = 0; set_shared_edge_index < section_set->shared_edge_indices.count; set_shared_edge_index++)
					{
						long shared_edge_index = section_set->shared_edge_indices.element(set_shared_edge_index);
						render_shared_edge const *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);
						long triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, section_reference->section_index, true);

						match_assert(THIS_FILE, 4597, triangle_reference_index!=NONE);
						section_reference->triangle_reference_indices.element(set_shared_edge_index) = triangle_reference_index;
					}
				}
			}
		}
	}
}

void render_geometry::build_geometry_classifications()
{
	if (node_relative)
	{
		progress_new(c_string_resource(4909).c_str());

		for (long first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			render_section *section = sections.get_element(first_section_index);

			match_assert(THIS_FILE, 4622, section->geometry_classification==NONE);
			match_assert(THIS_FILE, 4623, section->vertex_info.rigid_node_index==0);

			section->geometry_classification = _geometry_classification_rigid;
		}

		progress_done();
	}
	else if (has_skinning)
	{
		array_template<unsigned long> visited_section_flags;

		progress_new(c_string_resource(4909).c_str());

		visited_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);
		long visited_section_count = 0;

		for (long first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			if (!visited_section_flags.bit_vector_test_flag(first_section_index))
			{
				array_template<long> section_queue;
				long section_reference_index = 0;
				unsigned long geometry_classification_flags = 0;

				section_queue.new_element() = first_section_index;
				visited_section_flags.bit_vector_set_flag(first_section_index, true);
				visited_section_count++;

				while (section_reference_index < section_queue.count)
				{
					long section_index = section_queue.element(section_reference_index++);
					render_section const *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					progress_update(visited_section_count, sections.count);

					match_assert(THIS_FILE, 4662, visited_section_flags.bit_vector_test_flag(section_index));
					match_assert(THIS_FILE, 4663, visited_section_count<=sections.count);
					match_assert(THIS_FILE, 4664, c_section->geometry_classification>=0 && c_section->geometry_classification<NUMBER_OF_GEOMETRY_CLASSIFICATIONS);

					SET_FLAG(geometry_classification_flags, c_section->geometry_classification, true);

					for (long index = 0; index < section->adjacent_section_indices.count; index++)
					{
						long adjacent_section_index = section->adjacent_section_indices.element(index);

						if (!visited_section_flags.bit_vector_test_flag(adjacent_section_index))
						{
							section_queue.new_element() = adjacent_section_index;
							visited_section_flags.bit_vector_set_flag(adjacent_section_index, true);
							visited_section_count++;
						}
					}
				}

				long geometry_classification = NONE;

				if (TEST_FLAG(geometry_classification_flags, _geometry_classification_skinned))
				{
					geometry_classification = _geometry_classification_skinned;
				}

				for (section_reference_index = 0; section_reference_index < section_queue.count; section_reference_index++)
				{
					long section_index = section_queue.element(section_reference_index);
					render_section *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					match_assert(THIS_FILE, 4702, section->geometry_classification==NONE);

					section->geometry_classification = MAX(c_section->geometry_classification, geometry_classification);

					if (section->geometry_classification == _geometry_classification_rigid)
					{
						section->vertex_info.rigid_node_index = c_section->most_influential_node_index;
					}
				}
			}
		}

		match_assert(THIS_FILE, 4715, visited_section_count==sections.count);

		progress_done();
	}
	else
	{
		progress_new(c_string_resource(4909).c_str());

		for (long first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			render_section *section = sections.get_element(first_section_index);

			progress_update(first_section_index, sections.count);

			section->geometry_classification = geometry->forced_geometry_classification;
		}

		progress_done();
	}

	status_update(_render_geometry_status_built_geometry_classifications_bit, has_skinning && !node_relative);
}

void render_geometry::clean_shadow_manifolds()
{
	if (!has_open_edges)
	{
		array_template<unsigned long> visited_section_flags;

		progress_new(c_string_resource(4910).c_str());

		visited_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);

		long visited_section_count = 0;

		for (long first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			progress_update(first_section_index, sections.count);

			if (!visited_section_flags.bit_vector_test_flag(first_section_index))
			{
				// the sections that are connected with this one
				array_template<long> section_queue;
				long section_reference_index = 0;
				bool valid_shadow_manifold = true;
				bool has_valid_shadow_manifold = false; // never read, also in the original

				section_queue.new_element() = first_section_index;
				visited_section_flags.bit_vector_set_flag(first_section_index, true);
				visited_section_count++;

				while (section_reference_index < section_queue.count)
				{
					long section_index = section_queue.element(section_reference_index++);
					render_section const *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					progress_update(visited_section_count, sections.count);

					match_assert(THIS_FILE, 4781, visited_section_flags.bit_vector_test_flag(section_index));
					match_assert(THIS_FILE, 4782, visited_section_count<=sections.count);

					if (!TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
					{
						valid_shadow_manifold = false;
					}
					else
					{
						has_valid_shadow_manifold = true;
					}

					for (long index = 0; index < section->adjacent_shadow_casting_section_indices.count; index++)
					{
						long adjacent_section_index = section->adjacent_shadow_casting_section_indices.element(index);

						if (!visited_section_flags.bit_vector_test_flag(adjacent_section_index))
						{
							section_queue.new_element() = adjacent_section_index;
							visited_section_flags.bit_vector_set_flag(adjacent_section_index, true);
							visited_section_count++;
						}
					}
				}

				if (!valid_shadow_manifold)
				{
					for (section_reference_index = 0; section_reference_index < section_queue.count; section_reference_index++)
					{
						long section_index = section_queue.element(section_reference_index);
						render_section *section = sections.get_element(section_index);

						if (TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
						{
							SET_FLAG(section->flags, _render_section_valid_shadow_manifold_bit, false);
							SET_FLAG(section->flags, _render_section_open_shadow_manifold_bit, true);
						}

						clean_section_shadow_manifold(section_index);
					}
				}
				else if (section_queue.count == 1)
				{
					if (section_shadow_manifold_is_closed(first_section_index))
					{
						render_section *section = sections.get_element(first_section_index);

						SET_FLAG(section->flags, _render_section_closed_shadow_manifold_bit, true);
					}
				}
			}
		}

		match_assert(THIS_FILE, 4845, visited_section_count==sections.count);

		progress_done();
	}
	else
	{
		progress_new(c_string_resource(4910).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);

			if (!TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
			{
				match_vassert(THIS_FILE, 4864, false, "found structure cluster with invalid shadow-manifold");
				clean_section_shadow_manifold(section_index);
			}
		}

		progress_done();
	}

	build_connected_edge_mappings();
	report_invalid_shadow_manifolds();

	status_update(_render_geometry_status_cleaned_shadow_manifolds_bit, !has_open_edges);
}

void render_geometry::clean_section_shadow_manifold(long section_index)
{
	render_section *section = sections.get_element(section_index);

	match_assert(THIS_FILE, 4886, !status_test_flag(_render_geometry_status_merged_section_geometry_bit));
	match_assert(THIS_FILE, 4887, !TEST_BIT(section->flags, _render_section_valid_shadow_manifold_bit));

	for (long part_index = section->parts.count - 1; part_index >= 0; part_index--)
	{
		render_part *part = section->parts.get_element(part_index);

		if (geometry_part_type_is_shadow_casting(part->geometry_part_type))
		{
			switch (part->geometry_part_type)
			{
			case _geometry_part_type_opaque_shadow_casting:
				part->geometry_part_type = _geometry_part_type_opaque_non_shadowing;
				break;

			case _geometry_part_type_opaque_shadow_only:
				delete_shadow_only_part(section_index, part_index);
				break;

			default:
				match_unreachable(THIS_FILE, 4904);
			}
		}
	}

	section->manifold_edges[_render_manifold_edge_class_shadow].clear();
	section->explicit_edges.clear();
}

void render_geometry::delete_shadow_only_part(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part const *part = section->parts.get_element(part_index);
	long part2_index;

	match_assert(THIS_FILE, 4927, !status_test_flag(_render_geometry_status_merged_section_geometry_bit));
	match_assert(THIS_FILE, 4928, part->geometry_part_type==_geometry_part_type_opaque_shadow_only);

	for (part2_index = part_index + 1; part2_index < section->parts.count; part2_index++)
	{
		render_part *part2 = section->parts.get_element(part2_index);

		if (part2->section_first_vertex_index != NONE)
		{
			part2->section_first_vertex_index -= part->vertex_count;
			match_assert(THIS_FILE, 4937, part2->section_first_vertex_index>=0);
		}

		if (part2->section_first_triangle_index != NONE)
		{
			part2->section_first_triangle_index -= part->triangle_count;
			match_assert(THIS_FILE, 4943, part2->section_first_triangle_index>=0);
		}

		if (part2->section_start_index != NONE)
		{
			part2->section_start_index -= part->indices_length;
			match_assert(THIS_FILE, 4949, part2->section_start_index>=0);
		}

		if (part2->section_first_indices_segment_index != NONE)
		{
			part2->section_first_indices_segment_index -= part->strip_segment_count;
			match_assert(THIS_FILE, 4955, part2->section_first_indices_segment_index>=0);
		}
	}

	section->parts.delete_element(part_index);
}

bool render_geometry::section_shadow_manifold_is_closed(long section_index)
{
	render_section *section = sections.get_element(section_index);
	bool closed = true;

	for (long part_index = 0; closed && part_index < section->parts.count; part_index++)
	{
		render_part const *part = section->parts.get_element(part_index);

		if (geometry_part_type_is_shadow_casting(part->geometry_part_type))
		{
			for (long triangle_index = 0; closed && triangle_index < part->triangles.count; triangle_index++)
			{
				render_triangle const *triangle = part->triangles.get_element(triangle_index);

				for (long edge = 0; closed && edge < k_edges_per_triangle_count; edge++)
				{
					if (triangle->manifold_edge_designators[_render_manifold_edge_class_shadow][edge] == NONE)
					{
						closed = false;
					}
				}
			}
		}
	}

	return closed;
}

void render_geometry::build_connected_edge_mappings()
{
	progress_new(c_string_resource(4911).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
		{
			for (long edge_index = 0; edge_index < section->manifold_edges[edge_class].count; edge_index++)
			{
				render_manifold_edge *edge = section->manifold_edges[edge_class].get_element(edge_index);
				connected_edge_render_mapping *edge_mapping = connected_edge_mappings.get_element(edge->connected_edge_index);
				long mapping_index = edge_mapping->manifold_edge_references.new_element_index();
				render_manifold_edge_reference *edge_reference = edge_mapping->manifold_edge_references.get_element(mapping_index);

				edge_reference->edge_class = edge_class;
				edge_reference->manifold_edge_index = edge_index;
				edge_reference->section_index = section_index;

				match_assert(THIS_FILE, 5028, edge->mapping_index==NONE);

				edge->mapping_index = mapping_index;
			}
		}
	}

	progress_done();
}

void render_geometry::report_invalid_shadow_manifolds()
{
	/* of the sections with open edges, and of those that are connected to them */
	char error_strings[2][4096];
	long section_index;

	csstrnzcpy(error_strings[0], "", sizeof(error_strings[0]));
	csstrnzcpy(error_strings[1], "", sizeof(error_strings[1]));

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);
		connected_section const *c_section = geometry->sections.get_element(section_index);

		if (TEST_FLAG(section->flags, _render_section_open_edges_bit))
		{
			if (strlen(error_strings[0]) > 0)
			{
				csnzappendf(error_strings[0], sizeof(error_strings[0]), "\r\n");
			}

			csnzappendf(error_strings[0], sizeof(error_strings[0]), "\t'%s'", c_section->name);
		}

		if (TEST_FLAG(section->flags, _render_section_open_shadow_manifold_bit))
		{
			if (strlen(error_strings[1]) > 0)
			{
				csnzappendf(error_strings[1], sizeof(error_strings[1]), "\r\n");
			}

			csnzappendf(error_strings[1], sizeof(error_strings[1]), "\t'%s'", c_section->name);
		}
	}

	error_state->print_category_summary(error_name_open_edge);
	error_state->print_category_summary(error_name_open_edge_multiple_regions);
	error_state->print_category_summary(error_name_open_edge_multiple_sections);
	error_state->print_category_summary(error_name_open_edge_inconsistent_windings);

	if (strlen(error_strings[0]) > 0)
	{
		match_report_warning(THIS_FILE, 5084)(error_state, "*sections have open edges", "the following sections will not cast shadows because they contain open or unresolvable edges:\r\n%s", error_strings[0]);
	}

	if (strlen(error_strings[1]) > 0)
	{
		match_report_warning(THIS_FILE, 5092)(error_state, "*sections are connected to open sections", "the following sections will not cast shadows because they are connected to sections with open or unresolvable edges:\r\n%s", error_strings[1]);
	}
}

void render_geometry::clean_region_adjacencies()
{
	if (has_permutations)
	{
		array_template<long> forward_map_table;
		long new_region_adjacency_count = 0;

		forward_map_table.resize_fill(region_adjacencies.count, NONE);

		progress_new(c_string_resource(4912).c_str());

		for (long region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
		{
			render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);

			progress_update(region_adjacency_index, region_adjacencies.count);

			for (long section_set_index = region_adjacency->shared_edge_section_sets.count - 1; section_set_index >= 0; section_set_index--)
			{
				render_shared_edge_section_set *section_set = region_adjacency->shared_edge_section_sets.get_element(section_set_index);
				bool has_invalid_shadow_manifold = false;
				bool has_valid_shadow_manifold = false;
				long index;

				for (index = 0; index < section_set->lower_section_references.count; index++)
				{
					render_shared_edge_section_reference const *section_reference = section_set->lower_section_references.get_element(index);
					render_section const *section = sections.get_element(section_reference->section_index);

					if (TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
					{
						has_valid_shadow_manifold = true;
					}
					else
					{
						has_invalid_shadow_manifold = true;
					}
				}

				for (index = 0; index < section_set->upper_section_references.count; index++)
				{
					render_shared_edge_section_reference const *section_reference = section_set->upper_section_references.get_element(index);
					render_section const *section = sections.get_element(section_reference->section_index);

					if (TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
					{
						has_valid_shadow_manifold = true;
					}
					else
					{
						has_invalid_shadow_manifold = true;
					}
				}

				if (!has_open_edges)
				{
					match_assert(THIS_FILE, 5167, has_valid_shadow_manifold!=has_invalid_shadow_manifold);
				}

				if (!has_valid_shadow_manifold)
				{
					region_adjacency->shared_edge_section_sets.delete_element(section_set_index);
				}
			}

			if (region_adjacency->shared_edge_section_sets.count == 0)
			{
				forward_map_table.element(region_adjacency_index) = NONE;
			}
			else
			{
				forward_map_table.element(region_adjacency_index) = new_region_adjacency_count++;
			}
		}

		progress_done();

		if (new_region_adjacency_count < region_adjacencies.count)
		{
			progress_new(c_string_resource(4913).c_str());

			for (long region_adjacency_index = region_adjacencies.count - 1; region_adjacency_index >= 0; region_adjacency_index--)
			{
				long new_region_adjacency_index = forward_map_table.element(region_adjacency_index);

				if (new_region_adjacency_index == NONE)
				{
					region_adjacencies.delete_element(region_adjacency_index);
				}
			}

			progress_done();

			progress_new(c_string_resource(4913).c_str());

			for (long region_index = 0; region_index < regions.count; region_index++)
			{
				render_region *region = regions.get_element(region_index);
				long index;

				progress_update(region_index, regions.count);

				for (index = region->lower_region_adjacency_indices.count - 1; index >= 0; index--)
				{
					long old_region_adjacency_index = region->lower_region_adjacency_indices.element(index);
					long new_region_adjacency_index = forward_map_table.element(old_region_adjacency_index);

					if (new_region_adjacency_index == NONE)
					{
						region->lower_region_adjacency_indices.delete_element(index);
					}
				}

				for (index = region->upper_region_adjacency_indices.count - 1; index >= 0; index--)
				{
					long old_region_adjacency_index = region->upper_region_adjacency_indices.element(index);
					long new_region_adjacency_index = forward_map_table.element(old_region_adjacency_index);

					if (new_region_adjacency_index == NONE)
					{
						region->upper_region_adjacency_indices.delete_element(index);
					}
				}
			}

			progress_done();
		}
	}

	status_update(_render_geometry_status_cleaned_region_adjacencies_bit, has_permutations);
}

void render_geometry::skip_shared_edge_groups()
{
	status_update(_render_geometry_status_built_shared_edge_groups_bit, true);
}

/* empty but for a count of zero; name and arguments are guesses */
long render_geometry::add_shared_edge_groups(long section_index, long region_adjacency_index, long shared_edge_section_set_index, long section_reference_index)
{
	long shared_edge_group_count = 0;

	return shared_edge_group_count;
}

/* no one calls this; the name is a guess */
static bool const split_open_edge_groups = true;   // the original has a constant here and its opposite in merge_open_edge_groups

void render_geometry::build_shared_edge_groups()
{
	if (split_open_edge_groups)
	{
		progress_new(c_string_resource(4917).c_str());

		for (long region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
		{
			render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
			array_template<render_shared_edge_reference> forward_shared_edge_references;
			array_template<render_shared_edge_reference> backward_shared_edge_references;

			progress_update(region_adjacency_index, region_adjacencies.count);

			{
				render_section *section = sections.get_element(region_adjacency->lower_region_index);
				long index;
				long found_index = NONE;

				for (index = 0; index < section->forward_shared_edge_groups.count; index++)
				{
					render_shared_edge_group *shared_edge_group = section->forward_shared_edge_groups.get_element(index);

					if (shared_edge_group->region_adjacency_index == region_adjacency_index)
					{
						match_assert(THIS_FILE, 5508, found_index==NONE);
						found_index = index;
					}
				}

				match_assert(THIS_FILE, 5513, found_index!=NONE);

				split_shared_edge_group_by_subcluster(&section->forward_shared_edge_groups, found_index, 0, &region_adjacency->shared_edges, &forward_shared_edge_references);
			}

			{
				render_section *section = sections.get_element(region_adjacency->upper_region_index);
				long index;
				long found_index = NONE;

				for (index = 0; index < section->backward_shared_edge_groups.count; index++)
				{
					render_shared_edge_group *shared_edge_group = section->backward_shared_edge_groups.get_element(index);

					if (shared_edge_group->region_adjacency_index == region_adjacency_index)
					{
						match_assert(THIS_FILE, 5536, found_index==NONE);
						found_index = index;
					}
				}

				match_assert(THIS_FILE, 5541, found_index!=NONE);

				split_shared_edge_group_by_subcluster(&section->backward_shared_edge_groups, found_index, 1, &region_adjacency->shared_edges, &backward_shared_edge_references);
			}

			array_template<long> shared_edge_to_forward_shared_edge_map_table;
			array_template<long> shared_edge_to_backward_shared_edge_map_table;
			long shared_edge_index;

			shared_edge_to_forward_shared_edge_map_table.resize_fill(region_adjacency->shared_edges.count, NONE);
			shared_edge_to_backward_shared_edge_map_table.resize_fill(region_adjacency->shared_edges.count, NONE);

			for (shared_edge_index = 0; shared_edge_index < region_adjacency->shared_edges.count; shared_edge_index++)
			{
				render_shared_edge_reference *forward_shared_edge_reference = forward_shared_edge_references.get_element(shared_edge_index);
				render_shared_edge_reference *backward_shared_edge_reference = backward_shared_edge_references.get_element(shared_edge_index);

				shared_edge_to_forward_shared_edge_map_table.element(forward_shared_edge_reference->shared_edge_index) = shared_edge_index;
				shared_edge_to_backward_shared_edge_map_table.element(backward_shared_edge_reference->shared_edge_index) = shared_edge_index;
			}

			for (shared_edge_index = 0; shared_edge_index < region_adjacency->shared_edges.count; shared_edge_index++)
			{
				render_shared_edge *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);
				long forward_shared_edge_index = shared_edge_to_forward_shared_edge_map_table.element(shared_edge_index);
				long backward_shared_edge_index = shared_edge_to_backward_shared_edge_map_table.element(shared_edge_index);

				shared_edge->backward_shared_edge_index = backward_shared_edge_index + region_adjacency->first_backward_shared_edge_index;
				shared_edge->forward_shared_edge_index = forward_shared_edge_index + region_adjacency->first_forward_shared_edge_index;
			}
		}

		progress_done();

		progress_new(c_string_resource(4918).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			if (section->open_edges.count > 0)
			{
				array_template<render_shared_edge_reference> shared_edge_references;
				render_shared_edge_group *shared_edge_group = section->open_edge_groups.get_new_element();

				progress_update(section_index, sections.count);

				shared_edge_group->region_adjacency_index = NONE;
				shared_edge_group->shared_edge_section_set_index = NONE;
				shared_edge_group->section_reference_index = NONE;
				shared_edge_group->subcluster_index = NONE;
				shared_edge_group->first_shared_edge_offset = section->forward_shared_edge_count;

				split_shared_edge_group_by_subcluster(&section->open_edge_groups, 0, 0, &section->open_edges, &shared_edge_references);
			}
		}

		progress_done();

		progress_new(c_string_resource(4919).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);

			section->forward_shared_edge_groups.sort(compare_shared_edge_groups_by_region_adjacency_and_subcluster, this);
			section->backward_shared_edge_groups.sort(compare_shared_edge_groups_by_region_adjacency_and_subcluster, this);
		}

		progress_done();
	}
}

/* only build_shared_edge_groups calls this; the name is a guess */
void render_geometry::split_shared_edge_group_by_subcluster(array_template<render_shared_edge_group> *shared_edge_groups, long shared_edge_group_index, long triangle_reference_index, array_template<render_shared_edge> const *shared_edges, array_template<render_shared_edge_reference> *out_shared_edge_references)
{
	match_assert(THIS_FILE, 5652, shared_edge_groups);
	match_assert(THIS_FILE, 5653, shared_edges);
	match_assert(THIS_FILE, 5654, out_shared_edge_references && out_shared_edge_references->count==0);

	out_shared_edge_references->resize_fill(shared_edges->count, NONE);

	for (long shared_edge_index = 0; shared_edge_index < shared_edges->count; shared_edge_index++)
	{
		render_shared_edge_reference *shared_edge_reference = out_shared_edge_references->get_element(shared_edge_index);
		render_shared_edge const *shared_edge = shared_edges->get_element(shared_edge_index);
		render_triangle_reference const *triangle_reference = shared_edge->adjacent_triangle_references.get_element(triangle_reference_index);
		render_triangle const *triangle = get_triangle_from_triangle_reference_const(triangle_reference);

		shared_edge_reference->subcluster_index = triangle->subcluster_index;
		shared_edge_reference->shared_edge_index = shared_edge_index;
	}

	out_shared_edge_references->sort(compare_shared_edge_references_by_subcluster_and_index, this);

	render_shared_edge_group *current_shared_edge_group = NULL;

	for (long index = 0; index < shared_edges->count; index++)
	{
		render_shared_edge_reference const *shared_edge_reference = out_shared_edge_references->get_element(index);
		render_shared_edge const *shared_edge = shared_edges->get_element(shared_edge_reference->shared_edge_index);
		long shared_edge_index = shared_edge_reference->shared_edge_index;
		long subcluster_index = shared_edge_reference->subcluster_index;

		if (!current_shared_edge_group)
		{
			current_shared_edge_group = shared_edge_groups->get_element(shared_edge_group_index);
			current_shared_edge_group->subcluster_index = subcluster_index;
		}

		if (subcluster_index != current_shared_edge_group->subcluster_index)
		{
			render_shared_edge_group *new_shared_edge_group = shared_edge_groups->get_new_element();
			render_shared_edge_group const *shared_edge_group = shared_edge_groups->get_element(shared_edge_group_index);

			new_shared_edge_group->region_adjacency_index = shared_edge_group->region_adjacency_index;
			new_shared_edge_group->shared_edge_section_set_index = shared_edge_group->shared_edge_section_set_index;
			new_shared_edge_group->section_reference_index = shared_edge_group->section_reference_index;
			new_shared_edge_group->subcluster_index = subcluster_index;
			new_shared_edge_group->first_shared_edge_offset = index + shared_edge_group->first_shared_edge_offset;

			current_shared_edge_group = new_shared_edge_group;
		}

		current_shared_edge_group->shared_edge_indices.new_element() = shared_edge_index;
	}
}

/* no one calls this, and it does nothing; the name is a guess */
void render_geometry::merge_open_edge_groups()
{
	if (!split_open_edge_groups)
	{
		progress_new(c_string_resource(4920).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);
			long shared_edge_offset = section->forward_shared_edge_count;

			progress_update(section_index, sections.count);

			for (long open_edge_group_index = 0; open_edge_group_index < section->open_edge_groups.count; open_edge_group_index++)
			{
				render_shared_edge_group *open_edge_group = section->open_edge_groups.get_element(open_edge_group_index);
				render_shared_edge_group *shared_edge_group = section->forward_shared_edge_groups.get_new_element();

				shared_edge_group->region_adjacency_index = open_edge_group->region_adjacency_index;
				shared_edge_group->shared_edge_section_set_index = open_edge_group->shared_edge_section_set_index;
				shared_edge_group->section_reference_index = open_edge_group->section_reference_index;
				shared_edge_group->subcluster_index = open_edge_group->subcluster_index;
				shared_edge_group->first_shared_edge_offset = shared_edge_offset;
				shared_edge_group->shared_edge_indices.copy_from(&open_edge_group->shared_edge_indices);

				shared_edge_offset += open_edge_group->shared_edge_indices.count;
			}

			section->forward_shared_edge_count += section->open_edges.count;
			match_assert(THIS_FILE, 5754, section->forward_shared_edge_count==shared_edge_offset);

			section->open_edge_groups.clear();
		}

		progress_done();
	}
}

void render_geometry::merge_section_geometry()
{
	progress_new(c_string_resource(4921).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		section->shadow_casting_vertex_count = 0;
		section->shadow_casting_triangle_count = 0;
		section->shadow_casting_rigid_triangle_count = 0;
		section->shadow_casting_part_count = 0;
		section->opaque_vertex_count = 0;
		section->opaque_part_count = 0;

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);
			connected_material const *c_material = geometry->materials.get_element(part->connected_material_index);

			match_assert(THIS_FILE, 5793, part->section_first_vertex_index!=NONE);
			match_assert(THIS_FILE, 5794, part->section_first_triangle_index!=NONE);
			match_assert(THIS_FILE, 5795, part->section_start_index!=NONE);

			if (geometry_part_type_is_shadow_casting(part->geometry_part_type) && TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
			{
				section->shadow_casting_vertex_count += part->vertex_count;
				section->shadow_casting_triangle_count += part->triangle_count;
				section->shadow_casting_part_count++;

				for (long index = 0; index < part->triangles.count; index++)
				{
					render_triangle const *triangle = part->triangles.get_element(index);

					if (triangle->rigid_node_index != NONE)
					{
						section->shadow_casting_rigid_triangle_count++;
					}
				}
			}

			if (geometry_part_type_is_opaque(part->geometry_part_type))
			{
				section->opaque_vertex_count += part->vertex_count;
				section->opaque_part_count++;
			}

			for (long index = 0; index < part->indices.count; index++)
			{
				long strip_index = part->indices.element(index);
				long triangle_designator = NONE;

				if (geometry_is_stripified)
				{
					triangle_designator = part->strip_triangle_designators.element(index);
				}

				part->indices.element(index) = strip_index + part->section_first_vertex_index;

				if (triangle_designator != NONE)
				{
					part->strip_triangle_designators.element(index) = triangle_designator + part->section_first_triangle_index;
				}
			}

			for (long index = 0; index < part->triangles.count; index++)
			{
				render_triangle *triangle = part->triangles.get_element(index);

				triangle->vertex_indices[0] += part->section_first_vertex_index;
				triangle->vertex_indices[1] += part->section_first_vertex_index;
				triangle->vertex_indices[2] += part->section_first_vertex_index;
				triangle->indices_start_index += part->section_start_index;

				if (triangle->implicit_edge_triangle_index != NONE)
				{
					triangle->implicit_edge_triangle_index += part->section_first_triangle_index;
				}
			}

			part->vertex_info.max_nodes_per_vertex = 0;

			for (long index = 0; index < part->vertices.count; index++)
			{
				render_vertex const *vertex = part->vertices.get_element(index);

				for (long node_number = 0; node_number < MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX; node_number++)
				{
					if (vertex->node_indices[node_number] != NONE)
					{
						part->vertex_info.max_nodes_per_vertex = MAX(node_number + 1, part->vertex_info.max_nodes_per_vertex);
					}
					else
					{
						break;
					}
				}
			}

			if (geometry_part_type_is_opaque(part->geometry_part_type))
			{
				section->opaque_max_nodes_per_vertex = MAX(part->vertex_info.max_nodes_per_vertex, section->opaque_max_nodes_per_vertex);
			}
			else
			{
				section->transparent_max_nodes_per_vertex = MAX(part->vertex_info.max_nodes_per_vertex, section->transparent_max_nodes_per_vertex);
			}

			section->vertices.append(&part->vertices);
			section->triangles.append(&part->triangles);
			section->indices.append(&part->indices);
			section->strip_triangle_designators.append(&part->strip_triangle_designators);

			part->vertices.clear();
			part->triangles.clear();
			part->indices.clear();
			part->strip_triangle_designators.clear();
		}
	}

	progress_done();
	remap_everything();
	status_update(_render_geometry_status_merged_section_geometry_bit, true);
}

void render_geometry::remap_everything()
{
	progress_new(c_string_resource(4922).c_str());

	for (long connected_vertex_index = 0; connected_vertex_index < geometry->vertices.count; connected_vertex_index++)
	{
		connected_vertex_render_mapping *vertex_mapping = connected_vertex_mappings.get_element(connected_vertex_index);

		progress_update(connected_vertex_index, geometry->vertices.count);

		if (vertex_mapping->part_index != NONE)
		{
			connected_vertex const *c_vertex = geometry->vertices.get_element(connected_vertex_index);
			render_section const *section = sections.get_element(c_vertex->section_index);
			render_part const *part = section->parts.get_element(vertex_mapping->part_index);

			if (vertex_mapping->vertex_indices[_render_side_front] != NONE)
			{
				vertex_mapping->vertex_indices[_render_side_front] += part->section_first_vertex_index;
			}

			if (vertex_mapping->vertex_indices[_render_side_back] != NONE)
			{
				vertex_mapping->vertex_indices[_render_side_back] += part->section_first_vertex_index;
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(4923).c_str());

	for (long connected_triangle_index = 0; connected_triangle_index < geometry->triangles.count; connected_triangle_index++)
	{
		connected_triangle_render_mapping *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

		progress_update(connected_triangle_index, geometry->triangles.count);

		if (triangle_mapping->part_index != NONE)
		{
			connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
			render_section const *section = sections.get_element(c_triangle->section_index);
			render_part const *part = section->parts.get_element(triangle_mapping->part_index);

			if (triangle_mapping->triangle_indices[_render_side_front] != NONE)
			{
				triangle_mapping->triangle_indices[_render_side_front] += part->section_first_triangle_index;
			}

			if (triangle_mapping->triangle_indices[_render_side_back] != NONE)
			{
				triangle_mapping->triangle_indices[_render_side_back] += part->section_first_triangle_index;
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(4924).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
		{
			for (long edge_index = 0; edge_index < section->manifold_edges[edge_class].count; edge_index++)
			{
				render_manifold_edge *edge = section->manifold_edges[edge_class].get_element(edge_index);
				render_part const *part1 = section->parts.get_element(edge->triangle_references[0].part_index);
				render_part const *part2 = section->parts.get_element(edge->triangle_references[1].part_index);

				edge->triangle_references[0].triangle_designator += part1->section_first_triangle_index;
				edge->triangle_references[1].triangle_designator += part2->section_first_triangle_index;
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(4925).c_str());

	for (long region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
	{
		render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);

		progress_update(region_adjacency_index, region_adjacencies.count);

		for (long shared_edge_index = 0; shared_edge_index < region_adjacency->shared_edges.count; shared_edge_index++)
		{
			render_shared_edge *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);

			for (long i = 0; i < shared_edge->adjacent_triangle_references.count; i++)
			{
				render_triangle_reference *triangle_reference = shared_edge->adjacent_triangle_references.get_element(i);
				connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
				render_section const *section = sections.get_element(c_triangle->section_index);
				render_part const *part = section->parts.get_element(triangle_reference->part_index);

				triangle_reference->triangle_designator += part->section_first_triangle_index;
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(4926).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long open_edge_index = 0; open_edge_index < section->open_edges.count; open_edge_index++)
		{
			render_shared_edge *open_edge = section->open_edges.get_element(open_edge_index);
			render_triangle_reference *triangle_reference = open_edge->adjacent_triangle_references.get_element(0);
			connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
			render_section const *triangle_section = sections.get_element(c_triangle->section_index);
			render_part const *part = triangle_section->parts.get_element(triangle_reference->part_index);

			match_assert(THIS_FILE, 6077, open_edge->adjacent_triangle_references.count==1);

			triangle_reference->triangle_designator += part->section_first_triangle_index;
		}
	}

	progress_done();
}

void render_geometry::build_points()
{
	if (has_points)
	{
		progress_new(c_string_resource(4927).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);

			{
				array_template<long> inverse_map_table;
				array_template<long> forward_map_table;
				array_template<long> temp_connected_point_indices;

				section->opaque_point_count = 0;
				temp_connected_point_indices.resize_fill(section->vertices.count, NONE);

				for (long index = 0; index < section->vertices.count; index++)
				{
					render_vertex const *vertex = section->vertices.get_element(index);
					long connected_vertex_index = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertex->connected_vertex_designator);
					connected_vertex const *c_vertex = geometry->vertices.get_element(connected_vertex_index);

					temp_connected_point_indices.element(index) = c_vertex->point_index;
				}

				temp_connected_point_indices.map_sort(compare_long_indices, this, &inverse_map_table, &forward_map_table);

				render_point *current_point = NULL;

				for (long index = 0; index < section->vertices.count; index++)
				{
					long connected_point_index = temp_connected_point_indices.element(index);
					long vertex_index = inverse_map_table.element(index);
					render_vertex const *vertex = section->vertices.get_element(vertex_index);

					if (!current_point || current_point->connected_point_index != connected_point_index)
					{
						render_point *new_point = section->points.get_new_element();

						new_point->connected_point_index = connected_point_index;
						new_point->opaque = false;
						new_point->rigid_node_index = has_skinning ? NONE : 0;
						new_point->nodes_per_point = has_skinning ? NONE : 0;
						current_point = new_point;
					}

					current_point->vertex_indices.new_element() = vertex_index;

					if (!current_point->opaque)
					{
						long connected_vertex_index = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertex->connected_vertex_designator);
						connected_vertex_render_mapping const *vertex_mapping = connected_vertex_mappings.get_element(connected_vertex_index);
						render_part const *part = section->parts.get_element(vertex_mapping->part_index);

						if (geometry_part_type_is_opaque(part->geometry_part_type))
						{
							current_point->opaque = true;
						}
					}
				}

				if (has_skinning)
				{
					for (long index = 0; index < section->points.count; index++)
					{
						render_point *point = section->points.get_element(index);
						long vertex_index = point->vertex_indices.element(0);
						render_vertex const *vertex = section->vertices.get_element(vertex_index);

						if (vertex->compound_node_index != NONE)
						{
							point->rigid_node_index = geometry->nodes.count + vertex->compound_node_index;
							point->nodes_per_point = 1;
						}
						else if (vertex->node_indices[1] == NONE)
						{
							point->rigid_node_index = vertex->node_indices[0];
							point->nodes_per_point = 1;
						}
						else
						{
							long node_number;

							point->rigid_node_index = NONE;

							for (node_number = 0; node_number < NUMBEROF(vertex->node_indices); node_number++)
							{
								if (vertex->node_indices[node_number] == NONE)
								{
									break;
								}
							}

							point->nodes_per_point = node_number;
						}
					}
				}

				for (long index = 0; index < section->points.count; index++)
				{
					render_point *point = section->points.get_element(index);

					point->vertex_indices.sort(compare_long_indices, this);
				}

				if (optimizations.sort_points_by_node)
				{
					section->points.sort(compare_points_by_opaque_flag_and_node_and_nodes_per_point_and_first_vertex, this);
				}
				else
				{
					section->points.sort(compare_points_by_opaque_flag_and_first_vertex, this);
				}

				section->opaque_point_count = section->points.count;

				for (long index = 0; index < section->points.count; index++)
				{
					render_point const *point = section->points.get_element(index);

					for (long vertex_number = 0; vertex_number < point->vertex_indices.count; vertex_number++)
					{
						long vertex_index = point->vertex_indices.element(vertex_number);
						render_vertex *vertex = section->vertices.get_element(vertex_index);

						match_assert(THIS_FILE, 6250, vertex->section_point_index==NONE);
						vertex->section_point_index = index;
					}

					if (section->opaque_point_count == section->points.count && !point->opaque)
					{
						section->opaque_point_count = index;
					}
				}

				if (optimizations.sort_points_by_node)
				{
					render_rigid_point_group *rigid_point_group = NULL;

					for (long point_index = 0; point_index < section->opaque_point_count; point_index++)
					{
						render_point const *point = section->points.get_element(point_index);

						if (!rigid_point_group || rigid_point_group->rigid_node_index != point->rigid_node_index || rigid_point_group->max_nodes_per_point != point->nodes_per_point)
						{
							render_rigid_point_group *new_rigid_point_group = section->rigid_point_groups.get_new_element();

							new_rigid_point_group->first_point_index = point_index;
							new_rigid_point_group->point_count = 0;
							new_rigid_point_group->rigid_node_index = point->rigid_node_index;
							new_rigid_point_group->max_nodes_per_point = point->nodes_per_point;
							rigid_point_group = new_rigid_point_group;
						}

						rigid_point_group->point_count++;
					}
				}
				else
				{
					render_rigid_point_group *rigid_point_group = section->rigid_point_groups.get_new_element();

					rigid_point_group->first_point_index = 0;
					rigid_point_group->point_count = section->opaque_point_count;
					rigid_point_group->rigid_node_index = has_skinning ? NONE : 0;
					rigid_point_group->max_nodes_per_point = section->opaque_max_nodes_per_vertex;
				}
			}
		}

		progress_done();
	}

	status_update(_render_geometry_status_built_points_bit, has_points);
}

void render_geometry::build_rigid_plane_groups()
{
	progress_new(c_string_resource(4928).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);
		render_rigid_plane_group *rigid_plane_group = NULL;

		progress_update(section_index, sections.count);

		for (long part_index = 0; part_index < section->shadow_casting_part_count; part_index++)
		{
			render_part const *part = section->parts.get_element(part_index);

			if (has_skinning)
			{
				rigid_plane_group = NULL;
			}

			for (long triangle_index = 0; triangle_index < part->triangle_count; triangle_index++)
			{
				render_triangle const *triangle = get_triangle_const(section, part, triangle_index, true);

				if (!rigid_plane_group || rigid_plane_group->rigid_node_index != triangle->rigid_node_index)
				{
					render_rigid_plane_group *new_rigid_plane_group = section->rigid_plane_groups.get_new_element();

					new_rigid_plane_group->first_triangle_index = triangle_index + part->section_first_triangle_index;
					new_rigid_plane_group->triangle_count = 0;
					new_rigid_plane_group->rigid_node_index = triangle->rigid_node_index;
					new_rigid_plane_group->part_index = part_index;
					rigid_plane_group = new_rigid_plane_group;
				}

				rigid_plane_group->triangle_count++;
			}
		}
	}

	progress_done();

	status_update(_render_geometry_status_built_rigid_plane_groups_bit, true);
}

void render_geometry::build_dsq_info()
{
	if (has_dsq_info)
	{
		progress_new(c_string_resource(4929).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);

			/* switched off with a constant, also in the original */
			if (TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit) &&
				TEST_FLAG(section->flags, _render_section_closed_shadow_manifold_bit) &&
				section->shadow_casting_part_count > 0 &&
				false &&
				(section->geometry_classification == _geometry_classification_rigid || section->geometry_classification == _geometry_classification_rigid_boned))
			{
				build_section_dsq_vertices(section_index);
				build_section_dsq_strip_and_silhouette_quads(section_index);
				section->dsq_info.valid = true;
			}
		}

		progress_done();
	}

	status_update(_render_geometry_status_built_dsq_info_bit, has_dsq_info);
}

/* degenerate stencil quads: every point has a vertex for each plane that meets in it; the name is a guess */
void render_geometry::build_section_dsq_vertices(long section_index)
{
	render_section *section = sections.get_element(section_index);
	render_dsq_info *dsq_info = &section->dsq_info;

	dsq_info->dsq_points.resize_fill(section->points.count, NONE);
	dsq_info->dsq_triangles.resize_fill(section->shadow_casting_triangle_count, NONE);

	match_assert(THIS_FILE, 6412, dsq_info->dsq_vertices.count==0);

	dsq_info->dsq_strip_triangle_count = 0;

	for (long triangle_index = 0; triangle_index < section->shadow_casting_triangle_count; triangle_index++)
	{
		render_triangle const *triangle = section->triangles.get_element(triangle_index);
		long connected_triangle_index = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle->connected_triangle_designator);
		bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);
		connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
		long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(c_triangle->plane_designator);
		bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(c_triangle->plane_designator);
		long plane_designator = TRIANGLE_PLANE_DESIGNATOR(plane_index, plane_reversed != backfacing);
		render_dsq_triangle *dsq_triangle = dsq_info->dsq_triangles.get_element(triangle_index);

		for (long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
		{
			render_vertex const *vertex = section->vertices.get_element(triangle->vertex_indices[triangle_vertex]);
			long connected_vertex_index = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertex->connected_vertex_designator);
			connected_vertex const *c_vertex = geometry->vertices.get_element(connected_vertex_index);
			render_dsq_point *dsq_point = dsq_info->dsq_points.get_element(vertex->section_point_index);
			bool found = false;

			for (long index = 0; index < dsq_point->vertex_indices.count; index++)
			{
				long dsq_vertex_index = dsq_point->vertex_indices.element(index);
				render_dsq_vertex *dsq_vertex = dsq_info->dsq_vertices.get_element(dsq_vertex_index);

				match_assert(THIS_FILE, 6442, dsq_vertex->connected_point_index==c_vertex->point_index);

				if (dsq_vertex->plane_designator == plane_designator)
				{
					dsq_triangle->vertex_indices[triangle_vertex] = dsq_vertex_index;
					found = true;
					break;
				}
			}

			if (!found)
			{
				long dsq_vertex_index = dsq_info->dsq_vertices.new_element_index();
				render_dsq_vertex *dsq_vertex = dsq_info->dsq_vertices.get_element(dsq_vertex_index);

				dsq_vertex->plane_designator = plane_designator;
				dsq_vertex->connected_point_index = c_vertex->point_index;
				dsq_vertex->section_point_index = vertex->section_point_index;
				dsq_triangle->vertex_indices[triangle_vertex] = dsq_vertex_index;
				dsq_point->vertex_indices.new_element() = dsq_vertex_index;
			}
		}
	}
}

/* the name is a guess */
void render_geometry::build_section_dsq_strip_and_silhouette_quads(long section_index)
{
	render_section *section = sections.get_element(section_index);
	render_dsq_info *dsq_info = &section->dsq_info;
	array_template<unsigned long> dsq_edge_flags;

	dsq_edge_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(section->manifold_edges[_render_manifold_edge_class_shadow].count), 0);

	render_dsq_triangle const *last_dsq_triangle = NULL;
	long last_triangle_vertex = NONE;
	long last_triangle_reversed = NONE;
	bool last_triangle_odd = false;
	long last_plane_designator = NONE;
	long last_connected_point_indices[k_vertices_per_triangle_count];

	last_connected_point_indices[0] = NONE;
	last_connected_point_indices[1] = NONE;
	last_connected_point_indices[2] = NONE;

	match_assert(THIS_FILE, 6493, section->shadow_casting_triangle_count==dsq_info->dsq_triangles.count);

	for (long triangle_index = 0; triangle_index < section->shadow_casting_triangle_count; triangle_index++)
	{
		render_triangle const *triangle = section->triangles.get_element(triangle_index);
		long connected_triangle_index = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle->connected_triangle_designator);
		bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);
		connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
		long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(c_triangle->plane_designator);
		bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(c_triangle->plane_designator);
		long plane_designator = TRIANGLE_PLANE_DESIGNATOR(plane_index, plane_reversed != backfacing);
		long part_index = section->connected_material_part_indices.element(c_triangle->material_index);
		render_part const *part = section->parts.get_element(part_index);
		bool triangle_odd = ((triangle->indices_start_index - part->section_start_index) & 1) > 0;
		long triangle_designator = section->strip_triangle_designators.element(triangle->indices_start_index);
		long triangle_vertex = STRIP_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
		bool triangle_reversed = STRIP_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator);
		render_dsq_triangle const *dsq_triangle = dsq_info->dsq_triangles.get_element(triangle_index);
		long connected_point_indices[k_vertices_per_triangle_count];

		connected_point_indices[0] = NONE;
		connected_point_indices[1] = NONE;
		connected_point_indices[2] = NONE;

		match_assert(THIS_FILE, 6513, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
		match_assert(THIS_FILE, 6514, STRIP_TRIANGLE_DESIGNATOR_INDEX(triangle_designator)==triangle_index);

		get_strip_triangle_connected_point_indices(section, triangle, connected_point_indices);

		if (triangle_index == 0)
		{
			dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
			dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
			dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
			dsq_info->dsq_strip_triangle_count++;
		}
		else
		{
			bool shared_edge_is_silhouette = false;

			if (triangle_odd != last_triangle_odd)
			{
				if (connected_point_indices[0] == last_connected_point_indices[1] && connected_point_indices[1] == last_connected_point_indices[2])
				{
					if (plane_designator != last_plane_designator)
					{
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
						dsq_info->dsq_strip_triangle_count += 3;
						shared_edge_is_silhouette = true;
					}
					else
					{
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
						dsq_info->dsq_strip_triangle_count++;
					}
				}
				else
				{
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(last_dsq_triangle, last_triangle_reversed, last_triangle_vertex, 2);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(last_dsq_triangle, last_triangle_reversed, last_triangle_vertex, 2);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
					dsq_info->dsq_strip_triangle_count++;
				}
			}
			else
			{
				if (connected_point_indices[0] == last_connected_point_indices[2] && connected_point_indices[1] == last_connected_point_indices[1])
				{
					if (plane_designator != last_plane_designator)
					{
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
						dsq_info->dsq_strip_triangle_count += 3;
						shared_edge_is_silhouette = true;
					}
					else
					{
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
						dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
						dsq_info->dsq_strip_triangle_count++;
					}
				}
				else
				{
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(last_dsq_triangle, last_triangle_reversed, last_triangle_vertex, 2);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 0);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 1);
					dsq_info->dsq_strip_indices.new_element() = DSQ_TRIANGLE_VERTEX_INDEX(dsq_triangle, triangle_reversed, triangle_vertex, 2);
					dsq_info->dsq_strip_triangle_count++;
				}
			}

			if (shared_edge_is_silhouette)
			{
				long triangle_edge = (render_triangle_edge_table[triangle_reversed][0] + triangle_vertex) % k_edges_per_triangle_count;
				long edge_designator = triangle->manifold_edge_designators[_render_manifold_edge_class_shadow][triangle_edge];
				long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
				bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge_designator);

				match_assert(THIS_FILE, 6605, edge_designator!=NONE);

				dsq_edge_flags.bit_vector_set_flag(edge_index, true);
			}
		}

		last_dsq_triangle = dsq_triangle;
		last_triangle_vertex = triangle_vertex;
		last_triangle_reversed = triangle_reversed;
		last_triangle_odd = triangle_odd;
		last_plane_designator = plane_designator;
		last_connected_point_indices[0] = connected_point_indices[0];
		last_connected_point_indices[1] = connected_point_indices[1];
		last_connected_point_indices[2] = connected_point_indices[2];
	}

	for (long edge_index = 0; edge_index < section->manifold_edges[_render_manifold_edge_class_shadow].count; edge_index++)
	{
		render_manifold_edge const *edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(edge_index);

		if (edge->type != NONE)
		{
			long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
			long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
			long triangle_edge1 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[0].triangle_designator);
			long triangle_edge2 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[1].triangle_designator);
			bool triangle_reversed1 = EDGE_TRIANGLE_DESIGNATOR_REVERSED(edge->triangle_references[0].triangle_designator);
			bool triangle_reversed2 = EDGE_TRIANGLE_DESIGNATOR_REVERSED(edge->triangle_references[1].triangle_designator);
			render_dsq_triangle const *dsq_triangle1 = dsq_info->dsq_triangles.get_element(triangle_index1);
			render_dsq_triangle const *dsq_triangle2 = dsq_info->dsq_triangles.get_element(triangle_index2);
			render_dsq_silhouette_quad *silhouette_quad = dsq_info->dsq_silhouette_quads.get_new_element();

			match_assert(THIS_FILE, 6668, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
			match_assert(THIS_FILE, 6669, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);

			silhouette_quad->vertex_indices[0] = dsq_triangle1->vertex_indices[triangle_edge1];
			silhouette_quad->vertex_indices[1] = dsq_triangle2->vertex_indices[(triangle_edge2 + 1) % k_edges_per_triangle_count];
			silhouette_quad->vertex_indices[2] = dsq_triangle2->vertex_indices[triangle_edge2];
			silhouette_quad->vertex_indices[3] = dsq_triangle1->vertex_indices[(triangle_edge1 + 1) % k_edges_per_triangle_count];
			silhouette_quad->carmack = !dsq_edge_flags.bit_vector_test_flag(edge_index);
		}
	}

	dsq_info->dsq_silhouette_quads.sort(compare_dsq_silhouette_quads_by_carmack_flag, this);
	dsq_info->carmack_silhouette_quad_count = 0;

	for (long silhouette_quad_index = 0; silhouette_quad_index < dsq_info->dsq_silhouette_quads.count; silhouette_quad_index++)
	{
		render_dsq_silhouette_quad *silhouette_quad = dsq_info->dsq_silhouette_quads.get_element(silhouette_quad_index);

		if (!silhouette_quad->carmack)
		{
			dsq_info->carmack_silhouette_quad_count = silhouette_quad_index;
			break;
		}
	}
}

void render_geometry::build_strip_segments_and_subclusters()
{
	if (has_subclusters)
	{
		progress_new(c_string_resource(4930).c_str());

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);
			long subcluster_count = 1;
			long subcluster_index;

			progress_update(section_index, sections.count);

			if (!builder || (builder && section_index != builder->sky_section_index))
			{
				structure_builder_cluster const *cluster = clusters->get_element(section_index);

				subcluster_count = cluster->subclusters.count;
			}

			section->subclusters.resize_fill(subcluster_count, NONE);

			for (subcluster_index = 0; subcluster_index < section->subclusters.count; subcluster_index++)
			{
				render_subcluster *subcluster = section->subclusters.get_element(subcluster_index);

				subcluster->explicit_edge_count = 0;
			}

			build_section_strip_segments_and_assign_to_subclusters(section_index);
			build_section_strip_segment_references(section_index);
			build_section_subcluster_boundaries(section_index);
		}

		progress_done();
	}

	status_update(_render_geometry_status_built_strip_segments_and_subclusters_bit, has_subclusters);
}

void render_geometry::build_section_strip_segments_and_assign_to_subclusters(long section_index)
{
	render_section *section = sections.get_element(section_index);
	long current_subcluster_index = NONE;

	for (long part_index = 0; part_index < section->parts.count; part_index++)
	{
		render_part *part = section->parts.get_element(part_index);

		current_subcluster_index = NONE;
		part->section_first_indices_segment_index = section->strip_segments.count;
		part->strip_segment_count = 0;

		for (long part_triangle_index = 0; part_triangle_index < part->triangle_count; part_triangle_index++)
		{
			long triangle_index = part_triangle_index + part->section_first_triangle_index;
			render_triangle const *triangle = section->triangles.get_element(triangle_index);

			match_assert(THIS_FILE, 6798, triangle->subcluster_index!=NONE);

			if (triangle->subcluster_index != current_subcluster_index)
			{
				long strip_segment_index = section->strip_segments.new_element_index();
				render_strip_segment *strip_segment = section->strip_segments.get_element(strip_segment_index);
				render_subcluster *subcluster = section->subclusters.get_element(triangle->subcluster_index);

				strip_segment->section_triangle_index = triangle_index;
				strip_segment->strip_start_index = part_triangle_index == 0 ? part->section_start_index : triangle->indices_start_index;
				strip_segment->part_index = part_index;

				subcluster->strip_segment_indices.new_element() = strip_segment_index;
				current_subcluster_index = triangle->subcluster_index;
				part->strip_segment_count++;
			}
		}
	}

	render_strip_segment *strip_segment = section->strip_segments.get_new_element();

	strip_segment->strip_start_index = section->indices.count;
	strip_segment->part_index = NONE;
	strip_segment->section_triangle_index = NONE;
}

void render_geometry::build_section_strip_segment_references(long section_index)
{
	render_section *section = sections.get_element(section_index);
	long first_strip_segment_reference_index = 0;

	for (long subcluster_index = 0; subcluster_index < section->subclusters.count; subcluster_index++)
	{
		render_subcluster *subcluster = section->subclusters.get_element(subcluster_index);

		for (long index = 0; index < subcluster->strip_segment_indices.count; index++)
		{
			long strip_segment_index = subcluster->strip_segment_indices.element(index);
			render_strip_segment const *strip_segment = section->strip_segments.get_element(strip_segment_index);
			render_strip_segment_reference *strip_segment_reference = section->strip_segment_references.get_new_element();

			strip_segment_reference->strip_segment_index = strip_segment_index;
			strip_segment_reference->part_index = strip_segment->part_index;
		}

		subcluster->first_strip_segment_reference_index = first_strip_segment_reference_index;
		subcluster->strip_segment_reference_count = subcluster->strip_segment_indices.count;
		first_strip_segment_reference_index += subcluster->strip_segment_indices.count;
	}
}

/* empty; the name is a guess, because no one fills the boundaries */
void render_geometry::build_section_subcluster_boundaries(long section_index)
{
}

bool render_geometry::build_subparts(real maximum_subpart_size)
{
	bool success = true;

	progress_new(c_string_resource(4931).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long part_index = 0; part_index < section->parts.count && success; part_index++)
		{
			success &= build_part_subparts(section_index, part_index, maximum_subpart_size);
		}
	}

	progress_done();

	if (split_subparts_by_rigid_node)
	{
		sort_triangles_by_subpart();
	}

	return success;
}

bool render_geometry::build_part_subparts(long section_index, long part_index, real maximum_subpart_size)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	bool result = true;
	array_template<long> triangle_subpart_indices;

	triangle_subpart_indices.resize_fill(part->triangle_count, NONE);

	if (split_subparts_by_rigid_node)
	{
		for (long triangle_index = 0; triangle_index < part->triangle_count; triangle_index++)
		{
			if (triangle_subpart_indices.element(triangle_index) == NONE)
			{
				long rigid_node_index = get_triangle_rigid_node_index(section, part, triangle_index);
				long subpart_index = part->subparts.new_element_index();
				render_subpart *subpart = part->subparts.get_element(subpart_index);
				long next_part_triangle_index;
				real_rectangle3d next_subpart_bounds;

				get_triangle_bounds(section_index, part_index, triangle_index, &subpart->bounds);
				add_triangle_to_subpart(section_index, part_index, subpart_index, triangle_index, &triangle_subpart_indices);

				while (find_best_triangle_for_subpart(section_index, part_index, subpart_index, &next_part_triangle_index, &next_subpart_bounds, &triangle_subpart_indices, maximum_subpart_size, rigid_node_index))
				{
					subpart->bounds = next_subpart_bounds;
					add_triangle_to_subpart(section_index, part_index, subpart_index, next_part_triangle_index, &triangle_subpart_indices);
				}
			}
		}
	}
	else
	{
		for (long triangle_index = 0; triangle_index < part->triangle_count; triangle_index++)
		{
			if (triangle_subpart_indices.element(triangle_index) == NONE)
			{
				long subpart_index = part->subparts.new_element_index();
				render_subpart *subpart = part->subparts.get_element(subpart_index);
				long next_part_triangle_index;
				real_rectangle3d next_subpart_bounds;

				get_triangle_bounds(section_index, part_index, triangle_index, &subpart->bounds);
				add_triangle_to_subpart(section_index, part_index, subpart_index, triangle_index, &triangle_subpart_indices);

				while (find_best_triangle_for_subpart(section_index, part_index, subpart_index, &next_part_triangle_index, &next_subpart_bounds, &triangle_subpart_indices, maximum_subpart_size, NONE))
				{
					subpart->bounds = next_subpart_bounds;
					add_triangle_to_subpart(section_index, part_index, subpart_index, next_part_triangle_index, &triangle_subpart_indices);
				}
			}
		}
	}

	return result;
}

long render_geometry::get_triangle_rigid_node_index(render_section *section, render_part *part, long triangle_index)
{
	long section_triangle_index = triangle_index + part->section_first_triangle_index;
	render_triangle const *triangle = section->triangles.get_element(section_triangle_index);
	long triangle_node_index = NONE;

	if (triangle->rigid_node_index != NONE)
	{
		triangle_node_index = triangle->rigid_node_index;
	}
	else
	{
		render_vertex const *vertex = part->vertices.get_element(triangle->vertex_indices[0]);

		match_assert(THIS_FILE, 7130, vertex->node_indices[1] == NONE);
		match_assert(THIS_FILE, 7131, vertex->node_indices[2] == NONE);
		match_assert(THIS_FILE, 7132, vertex->node_indices[3] == NONE);

		triangle_node_index = vertex->node_indices[0];

		for (long triangle_vertex = 1; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
		{
			render_vertex const *local_vertex = part->vertices.get_element(triangle->vertex_indices[triangle_vertex]);

			match_assert(THIS_FILE, 7141, local_vertex->node_indices[1] == NONE);
			match_assert(THIS_FILE, 7142, local_vertex->node_indices[2] == NONE);
			match_assert(THIS_FILE, 7143, local_vertex->node_indices[3] == NONE);
			match_assert(THIS_FILE, 7144, local_vertex->node_indices[0] == triangle_node_index);
		}
	}

	return triangle_node_index;
}

void render_geometry::get_triangle_bounds(long section_index, long part_index, long triangle_index, real_rectangle3d *out_bounds)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long section_triangle_index = triangle_index + part->section_first_triangle_index;
	render_triangle const *triangle = section->triangles.get_element(section_triangle_index);

	*out_bounds = *global_null_rectangle3d;

	for (long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
	{
		long vertex_index = triangle->vertex_indices[triangle_vertex];
		render_vertex const *vertex = section->vertices.get_element(vertex_index);

		real_rectangle3d_enclose_point(out_bounds, &vertex->position);
	}
}

void render_geometry::add_triangle_to_subpart(long section_index, long part_index, long subpart_index, long triangle_index, array_template<long> *triangle_subpart_indices)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	render_subpart *subpart = part->subparts.get_element(subpart_index);
	long section_triangle_index = triangle_index + part->section_first_triangle_index;

	triangle_subpart_indices->element(triangle_index) = subpart_index;
	subpart->triangle_indices.add_element(&section_triangle_index);
}

/* how good a subpart with these bounds is: many triangles, small, nearly a cube */
real render_geometry::evaluate_subpart(long triangle_count, real_rectangle3d const *bounds, real maximum_subpart_size) const
{
	real width = bounds->x1 - bounds->x0;
	real depth = bounds->y1 - bounds->y0;
	real height = bounds->z1 - bounds->z0;
	real largest_dimension = MAX(width, MAX(depth, height));
	real volume = width * depth * height;
	real volume_difference = fabs(maximum_subpart_size - volume);
	real value = 0.0f;
	real shape_difference = 0.0f;
	real size_threshold = maximum_subpart_size * 0.75f;
	real excess = largest_dimension > size_threshold ? largest_dimension - size_threshold : 0.0;

	excess *= excess;

	shape_difference = fabs(width - depth);
	shape_difference += fabs(depth - height);
	shape_difference += fabs(height - width);

	if (shape_difference > 0.0f || volume_difference > 0.0f || excess > 0.0f)
	{
		value = (real)triangle_count / (shape_difference + excess + volume_difference);
	}
	else if (shape_difference == 0.0f && volume_difference == 0.0f && volume != 0.0f)
	{
		value = REAL_MAX;
	}

	return value;
}

bool render_geometry::find_best_triangle_for_subpart(long section_index, long part_index, long subpart_index, long *out_triangle_index, real_rectangle3d *out_bounds, array_template<long> *triangle_subpart_indices, real maximum_subpart_size, long rigid_node_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	render_subpart *subpart = part->subparts.get_element(subpart_index);
	bool found = false;
	long best_triangle_index = NONE;
	real_rectangle3d best_world_bounds;
	real value = evaluate_subpart(subpart->triangle_indices.count, &subpart->bounds, maximum_subpart_size);
	real best_value = value;

	for (long index = 0; index < subpart->triangle_indices.count; index++)
	{
		long section_triangle_index = subpart->triangle_indices.element(index);
		render_triangle const *triangle = section->triangles.get_element(section_triangle_index);
		long connected_triangle_index = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle->connected_triangle_designator);
		connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);

		for (long triangle_edge = 0; triangle_edge < k_edges_per_triangle_count; triangle_edge++)
		{
			long connected_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(c_triangle->edge_designators[triangle_edge]);
			connected_edge const *c_edge = geometry->edges.get_element(connected_edge_index);

			for (long adjacent_index = 0; adjacent_index < c_edge->adjacent_triangle_designators.count; adjacent_index++)
			{
				long adjacent_connected_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(c_edge->adjacent_triangle_designators.element(adjacent_index));
				connected_triangle const *c_adjacent_triangle = geometry->triangles.get_element(adjacent_connected_triangle_index);
				connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(adjacent_connected_triangle_index);

				if (c_adjacent_triangle->section_index == section_index && triangle_mapping->part_index == part_index)
				{
					for (long side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
					{
						long adjacent_triangle_index = triangle_mapping->triangle_indices[side];

						if (adjacent_triangle_index != NONE)
						{
							long triangle_index = adjacent_triangle_index - part->section_first_triangle_index;
							bool rigid_node_matches = rigid_node_index != NONE ? get_triangle_rigid_node_index(section, part, triangle_index) == rigid_node_index : true;

							if (triangle_subpart_indices->element(triangle_index) == NONE && rigid_node_matches)
							{
								real_rectangle3d potential_triangle_bounds;
								real_point3d corner_point;
								real value;

								long front_triangle_index = triangle_mapping->triangle_indices[_render_side_front];                     // unused, like the next one
								render_triangle const *adjacent_triangle = section->triangles.get_element(adjacent_triangle_index);

								get_triangle_bounds(section_index, part_index, triangle_index, &potential_triangle_bounds);
								set_real_point3d(&corner_point, subpart->bounds.x0, subpart->bounds.y0, subpart->bounds.z0);
								real_rectangle3d_enclose_point(&potential_triangle_bounds, &corner_point);
								set_real_point3d(&corner_point, subpart->bounds.x1, subpart->bounds.y1, subpart->bounds.z1);
								real_rectangle3d_enclose_point(&potential_triangle_bounds, &corner_point);

								value = evaluate_subpart(subpart->triangle_indices.count + 1, &potential_triangle_bounds, maximum_subpart_size);

								if (value > best_value)
								{
									best_triangle_index = triangle_index;
									best_value = value;
									best_world_bounds = potential_triangle_bounds;
								}
							}
						}
					}
				}
			}
		}
	}

	if (best_triangle_index != NONE)
	{
		*out_triangle_index = best_triangle_index;
		*out_bounds = best_world_bounds;
		found = true;
	}

	return found;
}

void render_geometry::sort_triangles_by_subpart()
{
	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			sort_part_triangles_by_subpart(section_index, part_index);
		}
	}
}

void render_geometry::sort_part_triangles_by_subpart(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	array_template<word> new_indices;
	array_template<render_triangle> new_section_triangles;
	long unused = 0;                // also in the original

	for (long subpart_index = 0; subpart_index < part->subparts.count; subpart_index++)
	{
		render_subpart *subpart = part->subparts.get_element(subpart_index);

		subpart->section_start_index = new_section_triangles.count * k_vertices_per_triangle_count + part->section_start_index;
		subpart->indices_length = subpart->triangle_indices.count * k_vertices_per_triangle_count;

		for (long index = 0; index < subpart->triangle_indices.count; index++)
		{
			long section_triangle_index = subpart->triangle_indices.element(index);
			render_triangle const *triangle = section->triangles.get_element(section_triangle_index);

			new_indices.add_element(&(word const &)(word)triangle->vertex_indices[0]);
			new_indices.add_element(&(word const &)(word)triangle->vertex_indices[1]);
			new_indices.add_element(&(word const &)(word)triangle->vertex_indices[2]);
			new_section_triangles.add_element(section->triangles.get_element(section_triangle_index));
		}

		subpart->triangle_indices.clear();
	}

	match_assert(THIS_FILE, 6955, new_section_triangles.count==part->triangle_count);
	match_assert(THIS_FILE, 6956, new_indices.count==part->indices_length);

	{
		render_triangle const *render_triangle = section->triangles.get_element(part->section_first_triangle_index);

		match_assert(THIS_FILE, 6958, part->section_start_index==render_triangle->indices_start_index);
	}

	for (long triangle_index = 0; triangle_index < part->triangle_count; triangle_index++)
	{
		long section_triangle_index = triangle_index + part->section_first_triangle_index;
		render_triangle *triangle = section->triangles.get_element(section_triangle_index);
		render_triangle const *new_triangle = new_section_triangles.get_element(triangle_index);

		*triangle = *new_triangle;
		triangle->indices_start_index = triangle_index * k_vertices_per_triangle_count + part->section_start_index;

		long connected_triangle_index = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle->connected_triangle_designator);
		long backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);

		match_assert(THIS_FILE, 6976, connected_triangle_mappings.element(connected_triangle_index).part_index==part_index);
		connected_triangle_mappings.element(connected_triangle_index).triangle_indices[backfacing] = section_triangle_index;
	}

	for (long index = 0; index < part->indices_length; index++)
	{
		long strip_index = index + part->section_start_index;

		section->indices.element(strip_index) = new_indices.element(index);
	}
}

void render_geometry::build_transparent_planes()
{
	transparent_planes.resize(0);

	if (has_transparent_planes)
	{
		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *section = sections.get_element(section_index);

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part const *part = section->parts.get_element(part_index);
				connected_material const *c_material = geometry->materials.get_element(part->connected_material_index);

				if (c_material->plane_designator != NONE)
				{
					render_transparent_plane *transparent_plane = transparent_planes.get_new_element();
					connected_plane const *c_plane = geometry->planes.get_element(TRIANGLE_PLANE_DESIGNATOR_INDEX(c_material->plane_designator));

					transparent_plane->section_index = (short)section_index;
					transparent_plane->unknown = 0;
					transparent_plane->part_index = part_index;
					transparent_plane->plane = c_plane->plane;
				}
			}
		}
	}
}

void render_geometry::section_pair_set_flag(array_template<unsigned long> *bitvector, long section_index1, long section_index2, bool value) const
{
	long lower_section_index = MIN(section_index1, section_index2);
	long upper_section_index = MAX(section_index1, section_index2);
	long pair_index = upper_section_index * (upper_section_index - 1) / 2 + lower_section_index;

	match_assert(THIS_FILE, 7372, bitvector);

	bitvector->bit_vector_set_flag(pair_index, value);
}

void render_geometry::status_update(long new_status_flag, bool performed)
{
	long status_bit;

	match_assert(THIS_FILE, 7397, geometry);
	match_assert(THIS_FILE, 7398, new_status_flag>=0 && new_status_flag<NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS);

	for (status_bit = 0; status_bit < NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS; status_bit++)
	{
		if (status_bit < new_status_flag)
		{
			match_assert(THIS_FILE, 7404, TEST_BIT(status_flags, status_bit));
		}
		else
		{
			match_assert(THIS_FILE, 7408, !TEST_BIT(status_flags, status_bit));
		}
	}

	SET_FLAG(status_flags, new_status_flag, true);

	if (performed)
	{
		assert_geometry_is_valid();
	}
}

bool render_geometry::status_test_flag(long status_bit) const
{
	match_assert(THIS_FILE, 7425, geometry);

	return TEST_FLAG(status_flags, status_bit);
}

long render_geometry::get_or_add_new_region_adjacency_index(long lower_region_index, long upper_region_index)
{
	render_region *lower_region = regions.get_element(lower_region_index);
	long result = NONE;

	match_assert(THIS_FILE, 7438, 0<=lower_region_index && lower_region_index<upper_region_index && upper_region_index<regions.count);

	for (long index = 0; index < lower_region->upper_region_adjacency_indices.count; index++)
	{
		long region_adjacency_index = lower_region->upper_region_adjacency_indices.element(index);
		render_region_adjacency const *region_adjacency = region_adjacencies.get_element(region_adjacency_index);

		match_assert(THIS_FILE, 7445, region_adjacency->lower_region_index==lower_region_index);

		if (region_adjacency->upper_region_index == upper_region_index)
		{
			result = region_adjacency_index;
			break;
		}
	}

	if (result == NONE)
	{
		render_region *upper_region = regions.get_element(upper_region_index);

		result = region_adjacencies.new_element_index();

		render_region_adjacency *region_adjacency = region_adjacencies.get_element(result);

		region_adjacency->lower_region_index = lower_region_index;
		region_adjacency->upper_region_index = upper_region_index;
		lower_region->upper_region_adjacency_indices.new_element() = result;
		upper_region->lower_region_adjacency_indices.new_element() = result;
		region_adjacency->first_forward_shared_edge_index = NONE;
		region_adjacency->first_backward_shared_edge_index = NONE;
	}

	return result;
}

long render_geometry::get_section_index_from_connected_permutation(connected_permutation const *permutation, long LOD_index) const
{
	long section_index = NONE;

	match_assert(THIS_FILE, 7483, geometry);
	match_assert(THIS_FILE, 7484, LOD_index>=0 && LOD_index<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	if (has_LODs)
	{
		section_index = permutation->LOD_section_indices[LOD_index];
	}
	else
	{
		section_index = permutation->section_indices.element(0);
	}

	match_assert(THIS_FILE, 7497, geometry->sections.is_valid_index(section_index));

	return section_index;
}

/* the connected points of a triangle in the order of the strip */
void render_geometry::get_strip_triangle_connected_point_indices(render_section const *section, render_triangle const *triangle, long *out_connected_point_indices) const
{
	match_assert(THIS_FILE, 7508, geometry);
	match_assert(THIS_FILE, 7509, section);
	match_assert(THIS_FILE, 7510, triangle);

	if (out_connected_point_indices)
	{
		long connected_triangle_index = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle->connected_triangle_designator);
		connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
		long part_index = section->connected_material_part_indices.element(c_triangle->material_index);
		render_part const *part = section->parts.get_element(part_index);
		long strip_indices[k_vertices_per_triangle_count];
		render_vertex const *vertices[k_vertices_per_triangle_count];
		long connected_vertex_indices[k_vertices_per_triangle_count];
		connected_vertex const *c_vertices[k_vertices_per_triangle_count];

		strip_indices[0] = get_strip_index_const(section, part, triangle->indices_start_index - 2, false);
		strip_indices[1] = get_strip_index_const(section, part, triangle->indices_start_index - 1, false);
		strip_indices[2] = get_strip_index_const(section, part, triangle->indices_start_index, false);

		vertices[0] = get_vertex_const(section, part, strip_indices[0], false);
		vertices[1] = get_vertex_const(section, part, strip_indices[1], false);
		vertices[2] = get_vertex_const(section, part, strip_indices[2], false);

		connected_vertex_indices[0] = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertices[0]->connected_vertex_designator);
		connected_vertex_indices[1] = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertices[1]->connected_vertex_designator);
		connected_vertex_indices[2] = CONNECTED_VERTEX_DESIGNATOR_INDEX(vertices[2]->connected_vertex_designator);

		c_vertices[0] = geometry->vertices.get_element(connected_vertex_indices[0]);
		c_vertices[1] = geometry->vertices.get_element(connected_vertex_indices[1]);
		c_vertices[2] = geometry->vertices.get_element(connected_vertex_indices[2]);

		out_connected_point_indices[0] = c_vertices[0]->point_index;
		out_connected_point_indices[1] = c_vertices[1]->point_index;
		out_connected_point_indices[2] = c_vertices[2]->point_index;
	}
}

long render_geometry::find_first_triangle_reference_index_by_section(array_template<render_triangle_reference> const *triangle_references, long section_index, bool assert_if_duplicate) const
{
	long found_index = NONE;
	long triangle_reference_index;

	match_assert(THIS_FILE, 7560, triangle_references);
	match_assert(THIS_FILE, 7561, geometry && geometry->sections.is_valid_index(section_index));

	for (triangle_reference_index = 0; triangle_reference_index < triangle_references->count; triangle_reference_index++)
	{
		render_triangle_reference const *triangle_reference = triangle_references->get_element(triangle_reference_index);
		connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);

		if (c_triangle->section_index == section_index)
		{
			if (found_index == NONE)
			{
				found_index = triangle_reference_index;
			}
			else
			{
				match_assert(THIS_FILE, 7576, !assert_if_duplicate);
			}

			if (!assert_if_duplicate)
			{
				break;
			}
		}
	}

	return found_index;
}

long render_geometry::get_part_type_from_connected_material_flags(unsigned long connected_material_flags) const
{
	long part_type = NONE;

	match_assert(THIS_FILE, 7595, TEST_BIT(connected_material_flags, _connected_material_render_bit));

	if (TEST_FLAG(connected_material_flags, _connected_material_render_shadow_casting_bit))
	{
		match_assert(THIS_FILE, 7599, !TEST_BIT(connected_material_flags, _connected_material_render_transparent_bit));

		if (TEST_FLAG(connected_material_flags, _connected_material_render_visible_bit))
		{
			part_type = _geometry_part_type_opaque_shadow_casting;
		}
		else
		{
			part_type = _geometry_part_type_opaque_shadow_only;
		}
	}
	else if (TEST_FLAG(connected_material_flags, _connected_material_render_transparent_bit))
	{
		match_assert(THIS_FILE, 7612, !TEST_BIT(connected_material_flags, _connected_material_render_shadow_casting_bit));
		match_assert(THIS_FILE, 7613, TEST_BIT(connected_material_flags, _connected_material_render_visible_bit));

		part_type = _geometry_part_type_transparent;
	}
	else if (!TEST_FLAG(connected_material_flags, _connected_material_render_visible_bit))
	{
		part_type = _geometry_part_type_lightmap_only;
	}
	else
	{
		match_assert(THIS_FILE, 7623, !TEST_BIT(connected_material_flags, _connected_material_render_transparent_bit));
		match_assert(THIS_FILE, 7624, !TEST_BIT(connected_material_flags, _connected_material_render_shadow_casting_bit));
		match_assert(THIS_FILE, 7625, TEST_BIT(connected_material_flags, _connected_material_render_visible_bit));

		part_type = _geometry_part_type_opaque_non_shadowing;
	}

	return part_type;
}

render_vertex const *render_geometry::get_vertex_const(render_section const *section, render_part const *part, long vertex_index, bool part_relative) const
{
	render_vertex const *vertex = NULL;

	if (status_test_flag(_render_geometry_status_merged_section_geometry_bit))
	{
		if (part_relative)
		{
			match_assert(THIS_FILE, 7645, part);
			match_assert(THIS_FILE, 7646, part->section_first_vertex_index!=NONE);

			vertex_index += part->section_first_vertex_index;
		}

		match_assert(THIS_FILE, 7650, section);

		vertex = section->vertices.get_element(vertex_index);
	}
	else
	{
		match_assert(THIS_FILE, 7655, part);

		vertex = part->vertices.get_element(vertex_index);
	}

	match_assert(THIS_FILE, 7659, vertex);

	return vertex;
}

render_triangle const *render_geometry::get_triangle_const(render_section const *section, render_part const *part, long triangle_index, bool part_relative) const
{
	render_triangle const *triangle = NULL;

	if (status_test_flag(_render_geometry_status_merged_section_geometry_bit))
	{
		if (part_relative)
		{
			match_assert(THIS_FILE, 7675, part);
			match_assert(THIS_FILE, 7676, part->section_first_triangle_index!=NONE);

			triangle_index += part->section_first_triangle_index;
		}

		match_assert(THIS_FILE, 7680, section);

		triangle = section->triangles.get_element(triangle_index);
	}
	else
	{
		match_assert(THIS_FILE, 7685, part);

		triangle = part->triangles.get_element(triangle_index);
	}

	match_assert(THIS_FILE, 7689, triangle);

	return triangle;
}

long render_geometry::get_strip_index_const(render_section const *section, render_part const *part, long index, bool part_relative) const
{
	long strip_index = NONE;

	if (status_test_flag(_render_geometry_status_merged_section_geometry_bit))
	{
		if (part_relative)
		{
			match_assert(THIS_FILE, 7705, part);
			match_assert(THIS_FILE, 7706, part->section_start_index!=NONE);

			index += part->section_start_index;
		}

		match_assert(THIS_FILE, 7710, section);

		strip_index = section->indices.element(index);
	}
	else
	{
		match_assert(THIS_FILE, 7715, part);

		strip_index = part->indices.element(index);
	}

	match_assert(THIS_FILE, 7719, strip_index!=NONE);

	return strip_index;
}

long render_geometry::get_strip_triangle_designator_const(render_section const *section, render_part const *part, long index, bool part_relative) const
{
	long triangle_designator = NONE;

	if (status_test_flag(_render_geometry_status_merged_section_geometry_bit))
	{
		if (part_relative)
		{
			match_assert(THIS_FILE, 7735, part);
			match_assert(THIS_FILE, 7736, part->section_start_index!=NONE);

			index += part->section_start_index;
		}

		match_assert(THIS_FILE, 7740, section);

		triangle_designator = section->strip_triangle_designators.element(index);
	}
	else
	{
		match_assert(THIS_FILE, 7745, part);

		triangle_designator = part->strip_triangle_designators.element(index);
	}

	return triangle_designator;
}

render_triangle const *render_geometry::get_triangle_from_triangle_reference_const(render_triangle_reference const *triangle_reference)
{
	render_triangle const *triangle = NULL;

	match_assert(THIS_FILE, 7757, triangle_reference);
	match_assert(THIS_FILE, 7758, geometry);

	connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
	render_section const *section = sections.get_element(c_triangle->section_index);
	render_part const *part = section->parts.get_element(triangle_reference->part_index);
	long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_reference->triangle_designator);

	triangle = get_triangle_const(section, part, triangle_index, false);

	return triangle;
}

bool render_geometry::connected_geometry_valid_for_tag(unsigned long tag_group) const
{
	long maximum_region_count = NONE;
	long maximum_section_count = NONE;
	long maximum_permutation_count = NONE;
	long maximum_node_count = NONE;
	bool valid = true;
	long region_index;

	switch (tag_group)
	{
	case RENDER_MODEL_DEFINITION_TAG:
		maximum_region_count = 16;
		maximum_permutation_count = 32;
		maximum_section_count = 255;
		maximum_node_count = 255;
		break;

	case STRUCTURE_BSP_TAG:
		maximum_region_count = 512;
		maximum_permutation_count = 1;
		maximum_section_count = 512;
		maximum_node_count = 0;
		break;

	case NONE:
		maximum_region_count = 0;
		maximum_permutation_count = 0;
		maximum_section_count = 1;
		maximum_node_count = 1;
		break;

	default:
		match_unreachable(THIS_FILE, 7805);
	}

	if (geometry->regions.count > maximum_region_count && maximum_region_count != NONE)
	{
		error(_error_silent, c_string_resource(3698).c_str(), geometry->regions.count, maximum_region_count);
		valid = false;
	}

	if (sections.count > maximum_section_count && maximum_section_count != NONE)
	{
		error(_error_silent, c_string_resource(3699).c_str(), sections.count, maximum_section_count);
		valid = false;
	}

	for (region_index = 0; valid && region_index < geometry->regions.count; region_index++)
	{
		connected_region const *c_region = geometry->regions.get_element(region_index);

		if (c_region->permutations.count > maximum_permutation_count && maximum_permutation_count != NONE)
		{
			/* an original bug: the name of the region is missing */
			error(_error_silent, c_string_resource(3700).c_str(), c_region->permutations.count, maximum_permutation_count);
			valid = false;
		}
	}

	if (geometry->nodes.count > maximum_node_count && maximum_node_count != NONE)
	{
		error(_error_silent, c_string_resource(3701).c_str(), geometry->nodes.count, maximum_node_count);
		valid = false;
	}

	return valid;
}

bool render_geometry::valid_for_tag(unsigned long tag_group)
{
	bool valid = true;
	long maximum_material_count = MAXIMUM_MATERIALS_PER_RENDER_GEOMETRY;
	long maximum_marker_group_count = MAXIMUM_MARKER_GROUPS_PER_RENDER_GEOMETRY;
	long maximum_marker_count = MAXIMUM_MARKERS_PER_RENDER_MARKER_GROUP;

	match_assert(THIS_FILE, 7865, status_flags==(FLAG(NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS) - 1));

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		if (!section_valid_for_tag(section_index, tag_group))
		{
			valid = false;
		}
	}

	if (materials.count > maximum_material_count && maximum_material_count != NONE)
	{
		error(_error_silent, c_string_resource(3702).c_str(), materials.count, maximum_material_count);
		valid = false;
	}

	if (marker_groups.count > maximum_marker_group_count && maximum_marker_group_count != NONE)
	{
		error(_error_silent, c_string_resource(3703).c_str(), marker_groups.count, maximum_marker_group_count);
		valid = false;
	}

	for (long marker_group_index = 0; marker_group_index < marker_groups.count; marker_group_index++)
	{
		render_marker_group const *marker_group = marker_groups.get_element(marker_group_index);

		if (marker_group->markers.count > maximum_marker_count && maximum_marker_count != NONE)
		{
			error(_error_silent, c_string_resource(3704).c_str(), c_string_converter(marker_group->name).get_wide(), marker_group->markers.count, maximum_marker_count);
			valid = false;
		}
	}

	return valid;
}

bool render_geometry::section_valid_for_tag(long section_index, unsigned long tag_group)
{
	render_section *section = sections.get_element(section_index);
	connected_section const *c_section = geometry->sections.get_element(section_index);
	long maximum_vertex_count = MAXIMUM_VERTICES_PER_RENDER_SECTION;
	long maximum_triangle_count = MAXIMUM_TRIANGLES_PER_RENDER_SECTION;
	long maximum_strip_index_count = MAXIMUM_STRIP_INDICES_PER_RENDER_SECTION;
	long maximum_strip_segment_count = MAXIMUM_STRIP_SEGMENTS_PER_RENDER_SECTION;
	long maximum_strip_segment_reference_count = MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_RENDER_SECTION;
	long maximum_explicit_edge_count = MAXIMUM_EXPLICIT_EDGES_PER_RENDER_SECTION;
	long maximum_shared_edge_group_count = MAXIMUM_FORWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION;
	long maximum_shared_edge_count = MAXIMUM_FORWARD_SHARED_EDGES_PER_RENDER_SECTION;
	long maximum_subcluster_count = MAXIMUM_SUBCLUSTERS_PER_RENDER_SECTION;
	long maximum_subcluster_boundary_count = MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_RENDER_SECTION;
	long maximum_rigid_plane_group_count = MAXIMUM_RIGID_PLANE_GROUPS_PER_RENDER_SECTION;
	long maximum_dsq_vertex_count = MAXIMUM_DSQ_VERTICES_PER_RENDER_SECTION;
	long maximum_dsq_strip_index_count = MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_SECTION;
	long maximum_dsq_silhouette_quad_count = MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_SECTION;
	long maximum_part_count = MAXIMUM_PARTS_PER_RENDER_SECTION;
	bool valid = true;

	if (section->vertices.count > maximum_vertex_count && maximum_vertex_count != NONE)
	{
		error(_error_silent, c_string_resource(3705).c_str(), c_string_converter(c_section->name).get_wide(), section->vertices.count, maximum_vertex_count);
		valid = false;
	}

	if (section->triangles.count > maximum_triangle_count && maximum_triangle_count != NONE)
	{
		error(_error_silent, c_string_resource(3706).c_str(), c_string_converter(c_section->name).get_wide(), section->triangles.count, maximum_triangle_count);
		valid = false;
	}

	if (section->indices.count > maximum_strip_index_count && maximum_strip_index_count != NONE)
	{
		error(_error_silent, c_string_resource(3707).c_str(), c_string_converter(c_section->name).get_wide(), section->indices.count, maximum_strip_index_count);
		valid = false;
	}

	if (section->strip_segments.count > maximum_strip_segment_count && maximum_strip_segment_count != NONE)
	{
		error(_error_silent, c_string_resource(3708).c_str(), c_string_converter(c_section->name).get_wide(), section->strip_segments.count, maximum_strip_segment_count);
		valid = false;
	}

	if (section->strip_segment_references.count > maximum_strip_segment_reference_count && maximum_strip_segment_reference_count != NONE)
	{
		error(_error_silent, c_string_resource(3709).c_str(), c_string_converter(c_section->name).get_wide(), section->strip_segment_references.count, maximum_strip_segment_reference_count);
		valid = false;
	}

	if (section->explicit_edges.count > maximum_explicit_edge_count && maximum_explicit_edge_count != NONE)
	{
		section->explicit_edges.clear();
		error(_error_silent, c_string_resource(3710).c_str(), c_string_converter(c_section->name).get_wide(), section->explicit_edges.count, maximum_explicit_edge_count);
		valid = false;
	}

	if (section->forward_shared_edge_groups.count > maximum_shared_edge_group_count && maximum_shared_edge_group_count != NONE)
	{
		section->forward_shared_edge_groups.clear();
		error(_error_silent, c_string_resource(3711).c_str(), c_string_converter(c_section->name).get_wide(), section->forward_shared_edge_groups.count, maximum_shared_edge_group_count);
		valid = false;
	}

	if (section->forward_shared_edge_count > maximum_shared_edge_count && maximum_shared_edge_count != NONE)
	{
		section->forward_shared_edge_count = 0;
		error(_error_silent, c_string_resource(3712).c_str(), c_string_converter(c_section->name).get_wide(), section->forward_shared_edge_count, maximum_shared_edge_count);
		valid = false;
	}

	if (section->backward_shared_edge_groups.count > maximum_shared_edge_group_count && maximum_shared_edge_group_count != NONE)
	{
		section->backward_shared_edge_groups.clear();
		error(_error_silent, c_string_resource(3713).c_str(), c_string_converter(c_section->name).get_wide(), section->backward_shared_edge_groups.count, maximum_shared_edge_group_count);
		valid = false;
	}

	if (section->backward_shared_edge_count > maximum_shared_edge_count && maximum_shared_edge_count != NONE)
	{
		section->backward_shared_edge_count = 0;
		error(_error_silent, c_string_resource(3714).c_str(), c_string_converter(c_section->name).get_wide(), section->backward_shared_edge_count, maximum_shared_edge_count);
		valid = false;
	}

	if (section->subclusters.count > maximum_subcluster_count && maximum_subcluster_count != NONE)
	{
		error(_error_silent, c_string_resource(3715).c_str(), c_string_converter(c_section->name).get_wide(), section->subclusters.count, maximum_subcluster_count);
		valid = false;
	}

	if (section->subcluster_boundaries.count > maximum_subcluster_boundary_count && maximum_subcluster_boundary_count != NONE)
	{
		error(_error_silent, c_string_resource(3716).c_str(), c_string_converter(c_section->name).get_wide(), section->subcluster_boundaries.count, maximum_subcluster_boundary_count);
		valid = false;
	}

	if (section->rigid_plane_groups.count > maximum_rigid_plane_group_count && maximum_rigid_plane_group_count != NONE)
	{
		section->rigid_plane_groups.clear();
		error(_error_silent, c_string_resource(3717).c_str(), c_string_converter(c_section->name).get_wide(), section->rigid_plane_groups.count, maximum_rigid_plane_group_count);
		valid = false;
	}

	if (section->dsq_info.dsq_vertices.count > maximum_dsq_vertex_count && maximum_dsq_vertex_count != NONE)
	{
		section->dsq_info.dsq_vertices.clear();
		error(_error_silent, c_string_resource(3718).c_str(), c_string_converter(c_section->name).get_wide(), section->dsq_info.dsq_vertices.count, maximum_dsq_vertex_count);
		valid = false;
	}

	if (section->dsq_info.dsq_strip_indices.count > maximum_dsq_strip_index_count && maximum_dsq_strip_index_count != NONE)
	{
		section->dsq_info.dsq_strip_indices.clear();
		error(_error_silent, c_string_resource(3719).c_str(), c_string_converter(c_section->name).get_wide(), section->dsq_info.dsq_strip_indices.count, maximum_dsq_strip_index_count);
		valid = false;
	}

	if (section->dsq_info.dsq_silhouette_quads.count > maximum_dsq_silhouette_quad_count && maximum_dsq_silhouette_quad_count != NONE)
	{
		section->dsq_info.dsq_silhouette_quads.clear();
		error(_error_silent, c_string_resource(3720).c_str(), c_string_converter(c_section->name).get_wide(), section->dsq_info.dsq_silhouette_quads.count, maximum_dsq_silhouette_quad_count);
		valid = false;
	}

	if (section->parts.count > maximum_part_count && maximum_part_count != NONE)
	{
		error(_error_silent, c_string_resource(3721).c_str(), c_string_converter(c_section->name).get_wide(), section->parts.count, maximum_part_count);
		valid = false;
	}

	return valid;
}

void render_geometry::tag_set_char(char *dest, long value, long range) const
{
	match_assert(THIS_FILE, 8134, value==NONE || (value>=0 && value<MIN(range, CHAR_MAX + 1)));
	match_assert(THIS_FILE, 8135, dest);

	*dest = (char)value;
}

void render_geometry::tag_set_byte(byte *dest, long value, long range) const
{
	match_assert(THIS_FILE, 8145, value>=0 && value<MIN(range, UNSIGNED_CHAR_MAX + 1));
	match_assert(THIS_FILE, 8146, dest);

	*dest = (byte)value;
}

void render_geometry::tag_set_word(word *dest, long value, long range) const
{
	match_assert(THIS_FILE, 8156, value>=0 && value<MIN(range, UNSIGNED_SHORT_MAX + 1));
	match_assert(THIS_FILE, 8157, dest);

	*dest = (word)value;
}

void render_geometry::tag_set_short(short *dest, long value, long range) const
{
	match_assert(THIS_FILE, 8167, value==NONE || (value>=0 && value<MIN(range, SHORT_MAX + 1)));
	match_assert(THIS_FILE, 8168, dest);

	*dest = (short)value;
}

void render_geometry::tag_set_long(long *dest, long value, long range, bool allow_none) const
{
	match_assert(THIS_FILE, 8179, (allow_none && value==NONE) || (value>=0 && value<range));
	match_assert(THIS_FILE, 8180, dest);

	*dest = value;
}

/* no one calls this; the name is a guess */
void render_geometry::tag_set_designator(long *dest, long value, long secondary_index_bits, bool has_flag, long primary_index_range, long secondary_index_range, bool allow_none) const
{
	if (value == NONE)
	{
		match_assert(THIS_FILE, 8196, allow_none);
	}
	else if (secondary_index_bits > 0)
	{
		long primary_index = value & (FLAG(LONG_BITS - secondary_index_bits - (has_flag ? 1 : 0)) - 1);
		long secondary_index = ((unsigned long)value & ((FLAG(secondary_index_bits) - 1) << (LONG_BITS - secondary_index_bits - (has_flag ? 1 : 0)))) >> (LONG_BITS - secondary_index_bits - (has_flag ? 1 : 0));

		match_assert(THIS_FILE, 8203, primary_index>=0 && primary_index<primary_index_range);
		match_assert(THIS_FILE, 8204, secondary_index>=0 && secondary_index<secondary_index_range);
	}
	else
	{
		long index = value & LONG_MAX;

		match_assert(THIS_FILE, 8210, has_flag);
		match_assert(THIS_FILE, 8211, index>=0 && index<primary_index_range);
	}

	match_assert(THIS_FILE, 8214, dest);

	*dest = value;
}

void render_geometry::print_section_diagnostics() const
{
	wprintf(c_string_resource(3722).c_str());

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);
		connected_section const *c_section = geometry->sections.get_element(section_index);
		long section_possible_implicit_edge_count = 0;
		long opposite_edge_count = 0; // never read, also in the original
		long section_actual_implicit_edge_count = 0;

		for (long triangle_index = 0; triangle_index < section->triangles.count; triangle_index++)
		{
			render_triangle const *triangle = section->triangles.get_element(triangle_index);

			if (triangle->implicit_edge_triangle_index != NONE)
			{
				section_actual_implicit_edge_count++;
			}
		}

		for (long edge_index = 0; edge_index < section->manifold_edges[_render_manifold_edge_class_shadow].count; edge_index++)
		{
			render_manifold_edge const *edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(edge_index);

			if (edge->triangle_references[0].part_index == edge->triangle_references[1].part_index)
			{
				render_part const *part = section->parts.get_element(edge->triangle_references[0].part_index);

				if (geometry_part_type_is_shadow_casting(part->geometry_part_type))
				{
					long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
					long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
					long triangle_edge1 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[0].triangle_designator);
					long triangle_edge2 = EDGE_TRIANGLE_DESIGNATOR_EDGE(edge->triangle_references[1].triangle_designator);
					render_triangle const *triangle1 = section->triangles.get_element(triangle_index1);
					render_triangle const *triangle2 = section->triangles.get_element(triangle_index2);

					match_assert(THIS_FILE, 8273, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
					match_assert(THIS_FILE, 8274, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);

					if (triangle1->subcluster_index == triangle2->subcluster_index)
					{
						long connected_triangle_index1 = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle1->connected_triangle_designator);
						long connected_triangle_index2 = CONNECTED_TRIANGLE_DESIGNATOR_INDEX(triangle2->connected_triangle_designator);
						connected_triangle const *c_triangle1 = geometry->triangles.get_element(connected_triangle_index1);
						connected_triangle const *c_triangle2 = geometry->triangles.get_element(connected_triangle_index2);

						if (c_triangle1->plane_designator != c_triangle2->plane_designator)
						{
							long edge1_vertex_index1 = triangle1->vertex_indices[triangle_edge1];
							long edge1_vertex_index2 = triangle1->vertex_indices[(triangle_edge1 + 1) % k_edges_per_triangle_count];
							long edge2_vertex_index1 = triangle2->vertex_indices[triangle_edge2];
							long edge2_vertex_index2 = triangle2->vertex_indices[(triangle_edge2 + 1) % k_edges_per_triangle_count];

							section_possible_implicit_edge_count++;

							if (edge1_vertex_index1 == edge2_vertex_index2 && edge1_vertex_index2 == edge2_vertex_index1)
							{
								opposite_edge_count++;
							}
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 8306, section_actual_implicit_edge_count<=section_possible_implicit_edge_count);

		wprintf(
			c_string_resource(3725).c_str(),
			section_index,
			section->parts.count,
			section->points.count,
			section->vertices.count,
			section->triangles.count,
			section->indices.count,
			section->manifold_edges[_render_manifold_edge_class_shadow].count,
			section_actual_implicit_edge_count,
			section_possible_implicit_edge_count,
			section->explicit_edges.count);
	}

	wprintf(L"\r\n");

	if (has_skinning)
	{
		long rigid_triangle_count = 0;
		long soft_triangle_count = 0;

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *section = sections.get_element(section_index);

			for (long triangle_index = 0; triangle_index < section->triangles.count; triangle_index++)
			{
				render_triangle const *triangle = section->triangles.get_element(triangle_index);
				long rigid_node_index = NONE;

				for (long i = 0; i < k_vertices_per_triangle_count; i++)
				{
					render_vertex const *vertex = section->vertices.get_element(triangle->vertex_indices[i]);

					if (i == 0)
					{
						rigid_node_index = vertex->node_indices[0];
					}
					else if (rigid_node_index != vertex->node_indices[0])
					{
						rigid_node_index = NONE;
						break;
					}

					if (vertex->node_indices[1] != NONE)
					{
						rigid_node_index = NONE;
						break;
					}
				}

				if (rigid_node_index != NONE)
				{
					rigid_triangle_count++;
				}
				else
				{
					soft_triangle_count++;
				}

				match_assert(THIS_FILE, 8372, rigid_node_index==triangle->rigid_node_index);
			}
		}

		if (rigid_triangle_count + soft_triangle_count > 0)
		{
			wprintf(c_string_resource(3726).c_str(), soft_triangle_count, rigid_triangle_count, (real)rigid_triangle_count * 100.0f / (rigid_triangle_count + soft_triangle_count));
			wprintf(c_string_resource(3727).c_str(), geometry->planes.count, (real)geometry->planes.count * 100.0f / (rigid_triangle_count + soft_triangle_count));
		}
	}
}

/* never used; the name is a guess */
bool render_geometry::compare_parts_by_type_and_vertex_info_and_connected_material(render_part const *part1, render_part const *part2, void const *data)
{
	if (part1->geometry_part_type > part2->geometry_part_type)
	{
		return true;
	}

	if (part1->geometry_part_type < part2->geometry_part_type)
	{
		return false;
	}

	if (part1->vertex_info.software_transform_flags > part2->vertex_info.software_transform_flags)
	{
		return true;
	}

	if (part1->vertex_info.software_transform_flags < part2->vertex_info.software_transform_flags)
	{
		return false;
	}

	if (part1->vertex_info.rigid_node_index > part2->vertex_info.rigid_node_index)
	{
		return true;
	}

	if (part1->vertex_info.rigid_node_index < part2->vertex_info.rigid_node_index)
	{
		return false;
	}

	if (part1->vertex_info.triangles_are_rigid && !part2->vertex_info.triangles_are_rigid)
	{
		return true;
	}

	if (!part1->vertex_info.triangles_are_rigid && part2->vertex_info.triangles_are_rigid)
	{
		return false;
	}

	if (part1->vertex_info.max_nodes_per_vertex > part2->vertex_info.max_nodes_per_vertex)
	{
		return true;
	}

	if (part1->vertex_info.max_nodes_per_vertex < part2->vertex_info.max_nodes_per_vertex)
	{
		return false;
	}

	if (part1->geometry_part_type > part2->geometry_part_type)
	{
		return true;
	}

	if (part1->geometry_part_type < part2->geometry_part_type)
	{
		return false;
	}

	if (part1->connected_material_index > part2->connected_material_index)
	{
		return true;
	}

	if (part1->connected_material_index < part2->connected_material_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_parts_by_type_and_connected_material(render_part const *part1, render_part const *part2, void const *data)
{
	if (part1->geometry_part_type > part2->geometry_part_type)
	{
		return true;
	}

	if (part1->geometry_part_type < part2->geometry_part_type)
	{
		return false;
	}

	if (part1->connected_material_index > part2->connected_material_index)
	{
		return true;
	}

	if (part1->connected_material_index < part2->connected_material_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_connected_triangle_indices_by_material(long const *index1, long const *index2, void const *data)
{
	render_geometry const *_this = (render_geometry const *)data;

	match_assert(THIS_FILE, 8572, _this && _this->geometry);

	connected_triangle const *c_triangle1 = _this->geometry->triangles.get_element(*index1);
	connected_triangle const *c_triangle2 = _this->geometry->triangles.get_element(*index2);

	return c_triangle1->material_index > c_triangle2->material_index;
}

bool render_geometry::compare_long_indices(long const *index1, long const *index2, void const *data)
{
	return *index1 > *index2;
}

bool render_geometry::compare_triangle_references_by_region_and_section(render_triangle_reference const *triangle_reference1, render_triangle_reference const *triangle_reference2, void const *data)
{
	render_geometry const *_this = (render_geometry const *)data;

	match_assert(THIS_FILE, 8591, _this && _this->geometry);

	connected_triangle const *c_triangle1 = _this->geometry->triangles.get_element(triangle_reference1->connected_triangle_index);
	connected_triangle const *c_triangle2 = _this->geometry->triangles.get_element(triangle_reference2->connected_triangle_index);
	connected_section const *c_section1 = _this->geometry->sections.get_element(c_triangle1->section_index);
	connected_section const *c_section2 = _this->geometry->sections.get_element(c_triangle2->section_index);

	if (c_section1->region_index > c_section2->region_index)
	{
		return true;
	}

	if (c_section1->region_index < c_section2->region_index)
	{
		return false;
	}

	if (c_triangle1->section_index > c_triangle2->section_index)
	{
		return true;
	}

	if (c_triangle1->section_index < c_triangle2->section_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_triangles_by_rigid_node_index(render_triangle const *triangle1, render_triangle const *triangle2, void const *data)
{
	return triangle1->rigid_node_index > triangle2->rigid_node_index;
}

bool render_geometry::compare_triangles_by_strip_start_index(render_triangle const *triangle1, render_triangle const *triangle2, void const *data)
{
	return triangle1->indices_start_index > triangle2->indices_start_index;
}

bool render_geometry::compare_marker_groups_alphabetically(render_marker_group const *marker_group1, render_marker_group const *marker_group2, void const *data)
{
	return _wcsicmp(marker_group1->name, marker_group2->name) > 0;
}

bool render_geometry::compare_manifold_edges_by_part(render_manifold_edge const *manifold_edge1, render_manifold_edge const *manifold_edge2, void const *data)
{
	return manifold_edge1->part_index > manifold_edge2->part_index;
}

bool render_geometry::compare_region_adjacencies_by_upper_and_lower_region(render_region_adjacency const *region_adjacency1, render_region_adjacency const *region_adjacency2, void const *data)
{
	if (region_adjacency1->upper_region_index > region_adjacency2->upper_region_index)
	{
		return true;
	}

	if (region_adjacency1->upper_region_index < region_adjacency2->upper_region_index)
	{
		return false;
	}

	if (region_adjacency1->lower_region_index > region_adjacency2->lower_region_index)
	{
		return true;
	}

	if (region_adjacency1->lower_region_index < region_adjacency2->lower_region_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_shared_edge_groups_by_region_adjacency_and_subcluster(render_shared_edge_group const *shared_edge_group1, render_shared_edge_group const *shared_edge_group2, void const *data)
{
	if (shared_edge_group1->region_adjacency_index > shared_edge_group2->region_adjacency_index)
	{
		return true;
	}

	if (shared_edge_group1->region_adjacency_index < shared_edge_group2->region_adjacency_index)
	{
		return false;
	}

	if (shared_edge_group1->subcluster_index > shared_edge_group2->subcluster_index)
	{
		return true;
	}

	if (shared_edge_group1->subcluster_index < shared_edge_group2->subcluster_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_shared_edge_references_by_subcluster_and_index(render_shared_edge_reference const *shared_edge_reference1, render_shared_edge_reference const *shared_edge_reference2, void const *data)
{
	if (shared_edge_reference1->subcluster_index > shared_edge_reference2->subcluster_index)
	{
		return true;
	}

	if (shared_edge_reference1->subcluster_index < shared_edge_reference2->subcluster_index)
	{
		return false;
	}

	if (shared_edge_reference1->shared_edge_index > shared_edge_reference2->shared_edge_index)
	{
		return true;
	}

	if (shared_edge_reference1->shared_edge_index < shared_edge_reference2->shared_edge_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_points_by_opaque_flag_and_node_and_nodes_per_point_and_first_vertex(render_point const *point1, render_point const *point2, void const *data)
{
	if (point2->opaque && !point1->opaque)
	{
		return true;
	}

	if (point1->opaque && !point2->opaque)
	{
		return false;
	}

	if (point1->rigid_node_index > point2->rigid_node_index)
	{
		return true;
	}

	if (point1->rigid_node_index < point2->rigid_node_index)
	{
		return false;
	}

	if (point1->nodes_per_point > point2->nodes_per_point)
	{
		return true;
	}

	if (point1->nodes_per_point < point2->nodes_per_point)
	{
		return false;
	}

	long first_vertex_index1 = point1->vertex_indices.element(0);
	long first_vertex_index2 = point2->vertex_indices.element(0);

	if (first_vertex_index1 > first_vertex_index2)
	{
		return true;
	}

	if (first_vertex_index1 < first_vertex_index2)
	{
		return false;
	}

	match_vassert(THIS_FILE, 8770, false, "point first vertex indices must not be equal");

	return false;
}

bool render_geometry::compare_points_by_opaque_flag_and_first_vertex(render_point const *point1, render_point const *point2, void const *data)
{
	if (point2->opaque && !point1->opaque)
	{
		return true;
	}

	if (point1->opaque && !point2->opaque)
	{
		return false;
	}

	long first_vertex_index1 = point1->vertex_indices.element(0);
	long first_vertex_index2 = point2->vertex_indices.element(0);

	if (first_vertex_index1 > first_vertex_index2)
	{
		return true;
	}

	if (first_vertex_index1 < first_vertex_index2)
	{
		return false;
	}

	match_vassert(THIS_FILE, 8794, false, "point first vertex indices must not be equal");

	return false;
}

/* the name is a guess */
bool render_geometry::compare_dsq_silhouette_quads_by_carmack_flag(render_dsq_silhouette_quad const *silhouette_quad1, render_dsq_silhouette_quad const *silhouette_quad2, void const *data)
{
	return !silhouette_quad1->carmack && silhouette_quad2->carmack;
}

bool render_geometry::compare_explicit_edges_by_subcluster(render_explicit_edge const *explicit_edge1, render_explicit_edge const *explicit_edge2, void const *data)
{
	render_section const *section = (render_section const *)data;

	match_assert(THIS_FILE, 8816, section);

	if (explicit_edge1->subcluster_index != NONE)
	{
		if (explicit_edge2->subcluster_index != NONE)
		{
			return explicit_edge1->subcluster_index > explicit_edge2->subcluster_index;
		}
		else
		{
			return false;
		}
	}
	else if (explicit_edge2->subcluster_index != NONE)
	{
		return true;
	}
	else
	{
		long edge_a_subcluster_indices[2];
		long edge_b_subcluster_indices[2];

		{
			render_manifold_edge const *edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(explicit_edge1->manifold_edge_index);
			long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
			long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
			render_part const *part1 = section->parts.get_element(edge->triangle_references[0].part_index);
			render_part const *part2 = section->parts.get_element(edge->triangle_references[1].part_index);
			render_triangle const *triangle1 = part1->triangles.get_element(triangle_index1);
			render_triangle const *triangle2 = part2->triangles.get_element(triangle_index2);

			edge_a_subcluster_indices[0] = MIN(triangle1->subcluster_index, triangle2->subcluster_index);
			edge_a_subcluster_indices[1] = MAX(triangle1->subcluster_index, triangle2->subcluster_index);
		}

		{
			render_manifold_edge const *edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(explicit_edge2->manifold_edge_index);
			long triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
			long triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
			render_part const *part1 = section->parts.get_element(edge->triangle_references[0].part_index);
			render_part const *part2 = section->parts.get_element(edge->triangle_references[1].part_index);
			render_triangle const *triangle1 = part1->triangles.get_element(triangle_index1);
			render_triangle const *triangle2 = part2->triangles.get_element(triangle_index2);

			edge_b_subcluster_indices[0] = MIN(triangle1->subcluster_index, triangle2->subcluster_index);
			edge_b_subcluster_indices[1] = MAX(triangle1->subcluster_index, triangle2->subcluster_index);
		}

		if (edge_a_subcluster_indices[0] > edge_b_subcluster_indices[0])
		{
			return true;
		}

		if (edge_a_subcluster_indices[0] < edge_b_subcluster_indices[0])
		{
			return false;
		}

		if (edge_a_subcluster_indices[1] > edge_b_subcluster_indices[1])
		{
			return true;
		}

		if (edge_a_subcluster_indices[1] < edge_b_subcluster_indices[1])
		{
			return false;
		}
	}

	return false;
}

bool render_geometry::compare_compound_nodes_by_priority_and_influences(render_compound_node const *compound_node1, render_compound_node const *compound_node2, void const *data)
{
	long influence_index;

	if (compound_node2->priority > compound_node1->priority)
	{
		return true;
	}

	if (compound_node2->priority < compound_node1->priority)
	{
		return false;
	}

	if (compound_node2->influences.count > compound_node1->influences.count)
	{
		return true;
	}

	if (compound_node2->influences.count < compound_node1->influences.count)
	{
		return false;
	}

	for (influence_index = 0; influence_index < compound_node1->influences.count; influence_index++)
	{
		render_compound_node_influence const *influence1 = compound_node1->influences.get_element(influence_index);
		render_compound_node_influence const *influence2 = compound_node2->influences.get_element(influence_index);

		if (influence1->node_index > influence2->node_index)
		{
			return true;
		}

		if (influence1->node_index < influence2->node_index)
		{
			return false;
		}
	}

	for (influence_index = 0; influence_index < compound_node1->influences.count; influence_index++)
	{
		render_compound_node_influence const *influence1 = compound_node1->influences.get_element(influence_index);
		render_compound_node_influence const *influence2 = compound_node2->influences.get_element(influence_index);

		if (influence2->node_weight > influence1->node_weight)
		{
			return true;
		}

		if (influence2->node_weight < influence1->node_weight)
		{
			return false;
		}
	}

	return false;
}

bool render_geometry::compare_compound_node_influences_by_node_index(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data)
{
	if (compound_node_influence1->node_index > compound_node_influence2->node_index)
	{
		return true;
	}

	if (compound_node_influence1->node_index < compound_node_influence2->node_index)
	{
		return false;
	}

	match_vassert(THIS_FILE, 8893, false, "node indices must not be equal");

	return false;
}

bool render_geometry::compare_compound_node_influences_by_node_weight(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data)
{
	if (compound_node_influence2->node_weight > compound_node_influence1->node_weight)
	{
		return true;
	}

	if (compound_node_influence2->node_weight < compound_node_influence1->node_weight)
	{
		return false;
	}

	if (compound_node_influence1->node_index > compound_node_influence2->node_index)
	{
		return true;
	}

	if (compound_node_influence1->node_index < compound_node_influence2->node_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_compound_node_influences_by_node_weight_error(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data)
{
	if (compound_node_influence2->node_weight_error > compound_node_influence1->node_weight_error)
	{
		return true;
	}

	if (compound_node_influence2->node_weight_error < compound_node_influence1->node_weight_error)
	{
		return false;
	}

	if (compound_node_influence1->node_index > compound_node_influence2->node_index)
	{
		return true;
	}

	if (compound_node_influence1->node_index < compound_node_influence2->node_index)
	{
		return false;
	}

	return false;
}

/* ---------- checks, all empty in the program */

void render_geometry::assert_connected_geometry_is_valid() const
{
}

void render_geometry::assert_geometry_is_valid() const
{
}

void render_geometry::assert_materials_are_valid() const
{
}

void render_geometry::assert_regions_are_valid() const
{
}

void render_geometry::assert_connected_vertex_mappings_are_valid() const
{
}

void render_geometry::assert_connected_triangle_mappings_are_valid() const
{
}

void render_geometry::assert_connected_edge_mappings_are_valid() const
{
}

void render_geometry::assert_section_is_valid(long section_index) const
{
}

void render_geometry::assert_section_node_map_is_valid(long section_index) const
{
}

void render_geometry::assert_section_edges_are_valid(long section_index) const
{
}

void render_geometry::assert_triangle_reference_is_valid(long section_index, long part_index, long triangle_index, long vertex_index) const
{
}

void render_geometry::assert_section_points_are_valid(long section_index) const
{
}

void render_geometry::assert_section_rigid_plane_groups_are_valid(long section_index) const
{
}

void render_geometry::assert_section_dsq_info_is_valid(long section_index) const
{
}

void render_geometry::assert_part_is_valid(long section_index, long part_index) const
{
}

void render_geometry::assert_part_triangles_are_valid(long section_index, long part_index) const
{
}

void render_geometry::assert_part_strips_are_valid(long section_index, long part_index) const
{
}

void render_geometry::assert_section_subclusters_are_valid(long section_index) const
{
}

void render_geometry::assert_marker_groups_are_valid() const
{
}

void render_geometry::assert_region_adjacencies_are_valid() const
{
}

void render_geometry::assert_region_adjacency_is_valid(long region_adjacency_index) const
{
}

void render_geometry::assert_shared_edge_groups_are_valid(long section_index) const
{
}

void render_geometry::assert_section_groups_are_valid() const
{
}

void render_geometry::assert_compound_nodes_are_valid(long section_group_index) const
{
}
