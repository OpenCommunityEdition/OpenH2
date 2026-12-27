/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_centroid_builder.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/render_geometry/render_geometry_stripper_wrappers.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

/* ---------- constants */

#define THIS_FILE "geometry\\render_geometry\\render_geometry.cpp"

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

char const *error_name_open_edge = "open edge";
char const *error_name_open_edge_multiple_regions = "open edge - adjacent to multiple regions";
char const *error_name_open_edge_multiple_sections = "open edge - adjacent to two or more triangles from the same section";
char const *error_name_open_edge_inconsistent_windings = "open edge - inconsistent windings";

/* ---------- code */

static void *__cdecl XBStrip_malloc(dword size)
{
	return match_malloc(THIS_FILE, 106, size);
}

render_geometry::render_geometry()
{
	csmemset(name, 0, sizeof(name));
	geometry = NULL;
	builder = NULL;
	error_state = NULL;
	status_flags = 0;
	optimizations.build_compound_nodes = true;
	optimizations.sort_points_by_node = true;
	optimizations.optimize_triangle_strips = true;
	optimizations.section_node_maps_include_split_node_indices = true;
	optimizations.node_weight_denominator = 10;
	optimizations.minimum_compound_node_vertex_count = 16;
}

render_geometry::~render_geometry()
{
}

void render_geometry::setup(connected_geometry const *geometry, structure_builder const *builder, error_report_state *error_state)
{
	match_assert(THIS_FILE, 192, this->geometry==NULL && geometry);
	match_assert(THIS_FILE, 193, this->builder==NULL);
	match_assert(THIS_FILE, 194, this->error_state==NULL && error_state);
	match_assert(THIS_FILE, 195, this->name[0]=='\0' && geometry->name[0]!='\0');
	match_assert(THIS_FILE, 196, this->status_flags==0);

	this->geometry = geometry;
	this->builder = builder;
	this->error_state = error_state;
	csstrnzcpy(name, geometry->name, sizeof(name));
}

bool render_geometry::process(unsigned long tag_group)
{
	long section_count = 0;
	bool success = true;

	match_assert(THIS_FILE, 217, geometry);
	match_assert(THIS_FILE, 218, status_flags==0);
	assert_connected_geometry_is_valid();

	node_relative = false;

	switch (tag_group)
	{
	case STRUCTURE_BSP_TAG:
		match_assert(THIS_FILE, 226, builder);
		match_assert(THIS_FILE, 227, builder->not_in_world_section_index==(geometry->sections.count - 1));
		match_assert(THIS_FILE, 228, builder->sky_section_index==(geometry->sections.count - 2));
		match_assert(THIS_FILE, 229, builder->clusters.count==(geometry->sections.count - 2));
		match_assert(THIS_FILE, 230, geometry->regions.count==geometry->sections.count);
		match_assert(THIS_FILE, 231, geometry->nodes.count==0);
		match_assert(THIS_FILE, 232, geometry->forced_geometry_classification==_geometry_classification_world);
		match_assert(THIS_FILE, 233, TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_ignore_LODs_bit));

		has_shadow_manifolds = false;
		has_permutations = false;
		has_skinning = false;
		has_LODs = false;
		has_points = false;
		has_subclusters = true;
		has_dsq_info = false;
		has_open_edges = true;
		sky_section_index = builder->sky_section_index;
		section_count = geometry->sections.count - 2;
		break;

	case RENDER_MODEL_DEFINITION_TAG:
		match_assert(THIS_FILE, 246, builder==NULL);
		match_assert(THIS_FILE, 247, geometry->regions.count<=geometry->sections.count);
		match_assert(THIS_FILE, 248, geometry->nodes.count>0);
		match_assert(THIS_FILE, 249, geometry->forced_geometry_classification==NONE);
		match_assert(THIS_FILE, 250, !TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_ignore_LODs_bit));

		has_shadow_manifolds = true;
		has_permutations = true;
		has_skinning = true;
		has_LODs = true;
		has_points = true;
		has_subclusters = false;
		has_dsq_info = true;
		has_open_edges = false;
		sky_section_index = NONE;
		section_count = geometry->sections.count;
		break;

	default:
		match_unreachable(THIS_FILE, 263);
	}

	if (connected_geometry_valid_for_tag(tag_group))
	{
		build_geometry(section_count);
		build_section_groups();
		build_node_maps(MAXIMUM_NODES_PER_RENDER_MODEL, MAXIMUM_NODES_PER_RENDER_SECTION);
		build_vertex_info();
		status_update(_render_geometry_status_assigned_software_transform_flags_bit, false);
		build_triangle_strips();
		build_centroids_and_bounds();
		build_marker_groups();
		build_edges();
		build_region_adjacencies();
		build_geometry_classifications();
		clean_shadow_manifolds();
		clean_region_adjacencies();
		build_shared_edge_groups();
		merge_section_geometry();
		build_points();
		build_rigid_plane_groups();
		build_dsq_info();
		build_strip_segments_and_subclusters();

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
	long section_index;

	match_assert(THIS_FILE, 7554, out_summary);

	csmemset(out_summary, 0, sizeof(*out_summary));
	out_summary->material_count = materials.count;
	out_summary->section_count = sections.count;

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);

		if (TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
		{
			out_summary->valid_shadow_manifold_count++;
		}
		else if (TEST_MASK(section->flags, FLAG(_render_section_open_edges_bit) | FLAG(_render_section_open_shadow_manifold_bit)))
		{
			out_summary->invalid_shadow_manifold_count++;
		}
	}
}

void render_geometry::build_geometry(long section_count)
{
	match_assert(THIS_FILE, 415, status_flags==0);
	match_assert(THIS_FILE, 416, geometry);

	build_sections(section_count);
	build_regions();
	build_materials();
	assign_subclusters_to_triangles();

	status_update(_render_geometry_status_built_geometry_bit, true);
}

void render_geometry::build_sections(long section_count)
{
	progress_new("building render sections");

	connected_vertex_mappings.resize_fill(geometry->vertices.count, NONE);
	connected_triangle_mappings.resize_fill(geometry->triangles.count, NONE);
	connected_edge_mappings.resize_fill(geometry->edges.count, NONE);
	sections.resize_fill(section_count, NONE);

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section const *c_section = geometry->sections.get_element(section_index);
		render_section *section = sections.get_element(section_index);
		array_template<long> sorted_triangle_indices;
		long index;
		long part_index;

		progress_update(section_index, section_count);

		section->flags = FLAG(_render_section_valid_shadow_manifold_bit);
		section->dsq_info.valid = false;
		section->hardware_node_count = NONE;
		section->connected_material_part_indices.resize_fill(geometry->materials.count, NONE);

		sorted_triangle_indices.resize_fill(c_section->triangle_count, NONE);
		for (index = 0; index < c_section->triangle_count; index++)
		{
			sorted_triangle_indices.element(index) = c_section->first_triangle_index + index;
		}
		sorted_triangle_indices.sort(compare_connected_triangle_indices_by_material, this);

		part_index = NONE;
		for (index = 0; index < c_section->triangle_count; index++)
		{
			long connected_triangle_index = sorted_triangle_indices.element(index);

			part_index = process_connected_triangle(section_index, part_index, connected_triangle_index);
		}

		sort_section_parts_by_type(section_index);

		long first_vertex_index = 0;
		long first_triangle_index = 0;

		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);

			long vertex_count = part->vertices.count;
			long triangle_count = part->triangles.count;

			part->section_first_vertex_index = first_vertex_index;
			part->section_first_triangle_index = first_triangle_index;
			part->vertex_count = vertex_count;
			part->triangle_count = triangle_count;
			first_vertex_index += vertex_count;
			first_triangle_index += triangle_count;
		}

		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			assign_part_triangle_rigid_node_indices(section_index, part_index);
		}
	}

	progress_done();
}

long render_geometry::process_connected_triangle(long section_index, long part_index, long connected_triangle_index)
{
	render_section *section = sections.get_element(section_index);
	connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
	connected_material const *c_material = geometry->materials.get_element(c_triangle->material_index);

	match_assert(THIS_FILE, 548, c_triangle->section_index==section_index);

	if (TEST_FLAG(c_material->flags, _connected_material_render_bit))
	{
		render_part *part;
		long side;

		if (section->connected_material_part_indices.element(c_triangle->material_index) == NONE)
		{
			long new_part_index = section->parts.new_element_index();
			render_part *new_part = section->parts.get_element(new_part_index);

			new_part->geometry_part_type = get_part_type_from_connected_material_flags(c_material->flags);
			new_part->connected_material_index = c_triangle->material_index;
			new_part->section_first_vertex_index = NONE;
			new_part->section_first_triangle_index = NONE;
			new_part->section_strip_start_index = NONE;
			new_part->section_first_strip_segment_index = NONE;
			new_part->vertex_count = 0;
			new_part->triangle_count = 0;
			new_part->strip_index_count = 0;
			new_part->strip_segment_count = 0;
			new_part->vertex_info.software_transform_flags = 0;
			new_part->vertex_info.rigid_node_index = NONE;
			new_part->vertex_info.triangles_are_rigid = false;
			new_part->vertex_info.max_nodes_per_vertex = NONE;
			section->connected_material_part_indices.element(c_triangle->material_index) = new_part_index;
			new_part->flags = geometry_part_type_is_transparent(new_part->geometry_part_type) ? FLAG(_render_part_transparent_bit) : 0;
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

		match_assert(THIS_FILE, 606, part);

		for (side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
		{
			if (side == _render_side_front || TEST_FLAG(c_material->flags, _connected_material_render_two_sided_bit))
			{
				long triangle_index = part->triangles.new_element_index();
				render_triangle *triangle = part->triangles.get_element(triangle_index);
				connected_triangle_render_mapping *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);
				long vertex_number;

				triangle->connected_triangle_designator = CONNECTED_TRIANGLE_DESIGNATOR(connected_triangle_index, side > _render_side_front);
				csmemset(triangle->vertex_indices, NONE, sizeof(triangle->vertex_indices));
				csmemset(triangle->manifold_edge_designators, NONE, sizeof(triangle->manifold_edge_designators));
				triangle->subcluster_index = NONE;
				triangle->implicit_edge_triangle_index = NONE;
				triangle->strip_start_index = NONE;
				triangle->rigid_node_index = NONE;

				triangle_mapping->part_index = part_index;
				triangle_mapping->triangle_indices[side] = triangle_index;

				for (vertex_number = 0; vertex_number < k_vertices_per_triangle_count; vertex_number++)
				{
					long connected_vertex_index = c_triangle->vertex_indices[vertex_number];
					connected_vertex_render_mapping *vertex_mapping = connected_vertex_mappings.get_element(connected_vertex_index);

					if (vertex_mapping->vertex_indices[side] == NONE)
					{
						connected_vertex const *c_vertex = geometry->vertices.get_element(c_triangle->vertex_indices[vertex_number]);
						connected_point const *c_point = geometry->points.get_element(c_vertex->point_index);
						long vertex_index = part->vertices.new_element_index();
						render_vertex *new_vertex = part->vertices.get_element(vertex_index);

						new_vertex->compound_node_index = NONE;
						new_vertex->section_point_index = NONE;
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

						match_assert(THIS_FILE, 677, vertex_mapping->part_index==NONE || vertex_mapping->part_index==part_index);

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
	match_assert(THIS_FILE, 705, node_indices);
	match_assert(THIS_FILE, 706, node_weights);
	match_assert(THIS_FILE, 707, count>0 && count<=MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX);
	match_assert(THIS_FILE, 708, out_influences && out_influences->count==0);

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

		real scaled_weight_error_sum = 0.0f;
		long influence_index;

		for (influence_index = 0; influence_index < temp_influences.count; influence_index++)
		{
			render_compound_node_influence *influence = temp_influences.get_element(influence_index);
			real scaled_weight = (real)optimizations.node_weight_denominator * influence->node_weight;

			influence->node_weight = floorf(scaled_weight);
			influence->node_weight_error = scaled_weight - influence->node_weight;
			match_assert(THIS_FILE, 750, influence->node_weight_error>=0.0f);

			scaled_weight_error_sum += influence->node_weight_error;
		}

		match_assert(THIS_FILE, 756, fabsf(scaled_weight_error_sum - floorf(scaled_weight_error_sum + 0.5f))<_real_epsilon);
		match_assert(THIS_FILE, 757, scaled_weight_error_sum>=0.0f);

		long round_up_count = (long)floorf(scaled_weight_error_sum + 0.5f);

		match_assert(THIS_FILE, 761, temp_influences.count>0);

		temp_influences.sort(compare_compound_node_influences_by_node_weight_error, this);

		real node_weight_sum = 0.0f;

		for (influence_index = 0; influence_index < temp_influences.count; influence_index++)
		{
			render_compound_node_influence *influence = temp_influences.get_element(influence_index);

			if (influence_index < round_up_count)
			{
				influence->node_weight += 1.0f;
			}

			influence->node_weight /= (real)optimizations.node_weight_denominator;
			node_weight_sum += influence->node_weight;

			match_assert(THIS_FILE, 783, influence->node_weight>=0.0f && influence->node_weight<=1.0f);
		}

		match_assert(THIS_FILE, 786, fabsf(node_weight_sum - 1.0f)<_real_epsilon);

		temp_influences.sort(compare_compound_node_influences_by_node_weight, this);

		csmemset(node_indices, NONE, count * sizeof(long));
		csmemset(node_weights, 0, count * sizeof(real));

		count = 0;

		for (influence_index = 0; influence_index < temp_influences.count; influence_index++)
		{
			render_compound_node_influence const *influence = temp_influences.get_element(influence_index);

			if (influence->node_weight > 0.0f)
			{
				node_indices[count] = influence->node_index;
				node_weights[count] = influence->node_weight;
				count++;
			}
		}

		match_assert(THIS_FILE, 813, count>0);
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

void render_geometry::assign_part_triangle_rigid_node_indices(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);

	for (long triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
	{
		render_triangle *triangle = part->triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 880, triangle->rigid_node_index==NONE);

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

			match_assert(THIS_FILE, 908, triangle->rigid_node_index==NONE || triangle->rigid_node_index<geometry->nodes.count);
		}
		else
		{
			triangle->rigid_node_index = 0;
		}
	}

	if (has_skinning)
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

	progress_new("building render regions");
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

	progress_new("building render materials");
	connected_material_render_material_indices.resize_fill(geometry->materials.count, NONE);

	for (connected_material_index = 0; connected_material_index < geometry->materials.count; connected_material_index++)
	{
		connected_material const *c_material = geometry->materials.get_element(connected_material_index);
		long material_index = NONE;

		progress_update(connected_material_index, geometry->materials.count);

		if (TEST_FLAG(c_material->flags, _connected_material_render_bit) && TEST_FLAG(c_material->flags, _connected_material_has_shader_bit))
		{
			bool found = false;

			for (material_index = 0; material_index < materials.count; material_index++)
			{
				render_material const *material = materials.get_element(material_index);
				bool equal = material->shader_group_tag == c_material->shader_group_tag &&
					material->permutation_index == c_material->material_permutation_index &&
					strncmp(material->shader_name, c_material->shader_tag_path, sizeof(material->shader_name)) == 0 &&
					material->properties.count == c_material->properties.count;
				long property_index;

				for (property_index = 0; equal && property_index < material->properties.count; property_index++)
				{
					connected_material_property const *c_property = c_material->properties.get_element(property_index);
					render_material_property const *property = material->properties.get_element(property_index);

					equal = equal &&
						property->type == c_property->property_type &&
						property->int_value == c_property->property_integer_value &&
						property->real_value == c_property->property_real_value;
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
				long property_index;

				material_index = materials.new_element_index();
				material = materials.get_element(material_index);
				material->shader_group_tag = c_material->shader_group_tag;
				material->permutation_index = c_material->material_permutation_index;
				csstrnzcpy(material->shader_name, c_material->shader_tag_path, sizeof(material->shader_name));

				for (property_index = 0; property_index < c_material->properties.count; property_index++)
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

		match_assert(THIS_FILE, 1060, builder);

		progress_new("assigning subclusters to triangles");

		for (cluster_index = 0; cluster_index < builder->clusters.count; cluster_index++)
		{
			structure_builder_cluster const *cluster = builder->clusters.get_element(cluster_index);
			long subcluster_index;

			progress_update(cluster_index, builder->clusters.count);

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

					match_assert(THIS_FILE, 1091, c_triangle->section_index==cluster_index);
					match_assert(THIS_FILE, 1092, triangle->subcluster_index==NONE);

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

	progress_new("building section/LOD groups");

	for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
	{
		progress_update(LOD_index, MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION);

		if (!TEST_FLAG(processed_LOD_flags, LOD_index))
		{
			long section_group_index = section_groups.new_element_index();
			render_section_group *section_group = section_groups.get_element(section_group_index);
			long section_index;

			if (has_LODs)
			{
				for (section_index = 0; section_index < sections.count; section_index++)
				{
					connected_section const *c_section = geometry->sections.get_element(section_index);

					if (TEST_FLAG(c_section->valid_LOD_flags, LOD_index))
					{
						for (long bit = 0; bit < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; bit++)
						{
							if (TEST_FLAG(c_section->valid_LOD_flags, bit))
							{
								SET_FLAG(section_group->LOD_flags, bit, true);
							}
						}
					}
				}
			}

			for (section_index = 0; section_index < sections.count; section_index++)
			{
				connected_section const *c_section = geometry->sections.get_element(section_index);

				if (!has_LODs || (section_group->LOD_flags & c_section->valid_LOD_flags))
				{
					render_section *section = sections.get_element(section_index);

					section_group->section_indices.new_element() = section_index;
					match_assert(THIS_FILE, 1156, section->section_group_index==NONE);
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
		progress_new("building node maps");

		match_assert(THIS_FILE, 1190, geometry->nodes.count<=maximum_nodes_per_model);

		for (long section_group_index = 0; section_group_index < section_groups.count; section_group_index++)
		{
			render_section_group *section_group = section_groups.get_element(section_group_index);

			progress_update(section_group_index, section_groups.count);

			build_compound_nodes(section_group_index);
			prioritize_and_sort_compound_nodes(section_group_index);

			if (geometry->nodes.count + section_group->compound_nodes.count > maximum_nodes_per_section)
			{
				long iteration = 0;
				long index;
				bool dirty;

				for (long section_reference_index = 0; section_reference_index < section_group->section_indices.count; section_reference_index++)
				{
					long section_index = section_group->section_indices.element(section_reference_index);

					build_section_node_map(section_group_index, section_index);
				}

				long compound_node_limit = split_compound_nodes(section_group_index, FLOOR(maximum_nodes_per_model - geometry->nodes.count, 0));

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
							long last_node_index = section->inverse_node_map.element(section->inverse_node_map.count - 1);

							if (last_node_index < maximum_nodes_per_section)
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

									if (node_index >= geometry->nodes.count)
									{
										long compound_node_index = node_index - geometry->nodes.count;

										match_assert(THIS_FILE, 1273, compound_node_index<section_group->compound_nodes.count);
										compound_node_limit = MIN(compound_node_index, compound_node_limit);
										dirty = true;
									}
									else
									{
										node_relative = true;
										invalid_section_index = section_index;
										break;
									}
								}
							}
						}
					}

					if (node_relative)
					{
						break;
					}

					assert_compound_nodes_are_valid(section_group_index);

					if (dirty)
					{
						match_assert(THIS_FILE, 1295, compound_node_limit>=0 && compound_node_limit<section_group->compound_nodes.count);
						compound_node_limit = split_compound_nodes(section_group_index, compound_node_limit);
					}

					iteration++;
					match_vassert(THIS_FILE, 1303, iteration < maximum_nodes_per_model, "failed to build node maps - infinite loop encountered");

					if (optimizations.section_node_maps_include_split_node_indices)
					{
						match_assert(THIS_FILE, 1308, iteration<=2);
						match_assert(THIS_FILE, 1309, iteration<=1 || !dirty);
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
		long index;

		csnzprintf(error_string, sizeof(error_string), "%s has too many non-splittable nodes - model will not animate:", c_section->name);

		for (long node_map_index = 0; node_map_index < invalid_section->inverse_node_map.count; node_map_index++)
		{
			long node_index = invalid_section->inverse_node_map.element(node_map_index);

			if (node_index >= geometry->nodes.count)
			{
				break;
			}

			csnzappendf(error_string, sizeof(error_string), "\r\n\t'%s'", geometry->nodes.get_element(node_index)->name);
		}

		match_report_warning(THIS_FILE, 1352)(error_state, error_string, "");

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
					part->triangles.element(triangle_index).rigid_node_index = 0;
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

		for (long section_index = 0; section_index < section_group->section_indices.count; section_index++)
		{
			render_section *section = sections.get_element(section_group->section_indices.element(section_index));

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part *part = section->parts.get_element(part_index);

				for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex *vertex = part->vertices.get_element(vertex_index);

					if (vertex->node_indices[1] != NONE)
					{
						long compound_node_index = temp_compound_nodes.new_element_index();

						vertex->compound_node_index = compound_node_index;

						render_compound_node *compound_node = temp_compound_nodes.get_element(compound_node_index);

						compound_node->priority = 0.0f;

						for (long influence_index = 0; influence_index < NUMBEROF(vertex->node_indices) && vertex->node_indices[influence_index] != NONE; influence_index++)
						{
							render_compound_node_influence &influence = compound_node->influences.new_element();

							influence.node_index = vertex->node_indices[influence_index];
							influence.node_weight = vertex->node_weights[influence_index];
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
			bool duplicate = false;

			if (previous_compound_node && compound_node->influences.count == previous_compound_node->influences.count)
			{
				duplicate = true;

				for (long influence_index = 0; influence_index < compound_node->influences.count; influence_index++)
				{
					render_compound_node_influence const *influence = compound_node->influences.get_element(influence_index);
					render_compound_node_influence const *previous_influence = previous_compound_node->influences.get_element(influence_index);

					if (influence->node_index != previous_influence->node_index || influence->node_weight != previous_influence->node_weight)
					{
						duplicate = false;
						break;
					}
				}
			}

			if (!duplicate)
			{
				new_compound_node_index = section_group->compound_nodes.new_element_index();
				previous_compound_node = section_group->compound_nodes.get_element(new_compound_node_index);
				previous_compound_node->priority = 0.0f;
				previous_compound_node->influences.copy_from(&compound_node->influences);
			}

			forward_map_table.element(inverse_map_table.element(old_compound_node_index)) = new_compound_node_index;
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
	long section_group_section_index;
	render_section_group *section_group = section_groups.get_element(section_group_index);

	match_assert(THIS_FILE, 1436, forward_map_table);

	for (section_group_section_index = 0; section_group_section_index < section_group->section_indices.count; section_group_section_index++)
	{
		long section_index = section_group->section_indices.element(section_group_section_index);
		render_section *section = sections.get_element(section_index);
		long part_index;

		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);
			long vertex_index;

			for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
			{
				render_vertex *vertex = part->vertices.get_element(vertex_index);

				if (vertex->compound_node_index != NONE)
				{
					vertex->compound_node_index = forward_map_table->element(vertex->compound_node_index);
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
		unsigned long LOD_flags = section_group->LOD_flags & c_section->valid_LOD_flags;

		for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
		{
			if (TEST_FLAG(LOD_flags, LOD_index))
			{
				LOD_count++;
			}
		}

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part const *part = section->parts.get_element(part_index);

			for (long vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
			{
				render_vertex const *vertex = part->vertices.get_element(vertex_index);

				if (vertex->compound_node_index != NONE)
				{
					render_compound_node *compound_node = section_group->compound_nodes.get_element(vertex->compound_node_index);

					match_assert(THIS_FILE, 1664, c_region->permutations.count>0);

					compound_node->priority += (real)LOD_count / (real)(c_region->permutations.count * MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION);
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

	array_template<long> inverse_map_table;
	array_template<long> forward_map_table;

	section_group->compound_nodes.map_sort(compare_compound_nodes_by_priority_and_influences, this, &inverse_map_table, &forward_map_table);
	remap_vertex_compound_node_indices(section_group_index, &forward_map_table);
}

long render_geometry::split_compound_nodes(long section_group_index, long maximum_compound_node_count)
{
	render_section_group *section_group = section_groups.get_element(section_group_index);
	array_template<long> forward_map_table;
	long compound_node_index;

	forward_map_table.resize_fill(section_group->compound_nodes.count, NONE);
	maximum_compound_node_count = MIN(section_group->compound_nodes.count, maximum_compound_node_count);

	for (compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
	{
		render_compound_node const *compound_node = section_group->compound_nodes.get_element(compound_node_index);

		if (compound_node_index < maximum_compound_node_count && compound_node->priority > 0.0f)
		{
			forward_map_table.element(compound_node_index) = compound_node_index;
		}
		else
		{
			long node_index = compound_node_index + geometry->nodes.count;
			long section_number;

			maximum_compound_node_count = MIN(compound_node_index, maximum_compound_node_count);

			for (section_number = 0; section_number < section_group->section_indices.count; section_number++)
			{
				render_section *section = sections.get_element(section_group->section_indices.element(section_number));

				if (section->inverse_node_map.count > 0 && section->node_map.element(node_index) != NONE)
				{
					long influence_index;

					compound_node = section_group->compound_nodes.get_element(compound_node_index);

					for (influence_index = 0; influence_index < compound_node->influences.count; influence_index++)
					{
						render_compound_node_influence const *influence = compound_node->influences.get_element(influence_index);

						if (section->node_map.element(influence->node_index) == NONE)
						{
							long node_map_index = section->inverse_node_map.new_element_index();

							match_assert(THIS_FILE, 1760, !optimizations.section_node_maps_include_split_node_indices);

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
		long section_number;

		for (section_number = 0; section_number < section_group->section_indices.count; section_number++)
		{
			render_section *section = sections.get_element(section_group->section_indices.element(section_number));
			long node_map_index;

			for (node_map_index = section->inverse_node_map.count - 1; node_map_index >= 0; node_map_index--)
			{
				long node_index = section->inverse_node_map.element(node_map_index);

				if (node_index >= geometry->nodes.count && node_index - geometry->nodes.count >= maximum_compound_node_count)
				{
					section->inverse_node_map.delete_element(node_map_index);
				}
			}

			if (section->inverse_node_map.count > 0)
			{
				section->node_map.clear();
				section->node_map.resize_fill(geometry->nodes.count + maximum_compound_node_count, NONE);

				for (node_map_index = 0; node_map_index < section->inverse_node_map.count; node_map_index++)
				{
					section->node_map.element(section->inverse_node_map.element(node_map_index)) = node_map_index;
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
	long part_index;

	section->node_map.resize_fill(geometry->nodes.count + section_group->compound_nodes.count, NONE);

	for (part_index = 0; part_index < section->parts.count; part_index++)
	{
		render_part *part = section->parts.get_element(part_index);
		long vertex_index;

		for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
		{
			render_vertex *vertex = part->vertices.get_element(vertex_index);

			if (vertex->compound_node_index != NONE)
			{
				long node_index = geometry->nodes.count + vertex->compound_node_index;

				if (section->node_map.element(node_index) == NONE)
				{
					long node_map_index = section->inverse_node_map.new_element_index();

					section->node_map.element(node_index) = node_map_index;
					section->inverse_node_map.element(node_map_index) = node_index;
				}
			}

			if (vertex->compound_node_index == NONE || optimizations.section_node_maps_include_split_node_indices)
			{
				long i;

				for (i = 0; i < NUMBEROF(vertex->node_indices) && vertex->node_indices[i] != NONE; i++)
				{
					if (section->node_map.element(vertex->node_indices[i]) == NONE)
					{
						long node_map_index = section->inverse_node_map.new_element_index();

						section->node_map.element(vertex->node_indices[i]) = node_map_index;
						section->inverse_node_map.element(node_map_index) = vertex->node_indices[i];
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
				node_map_index = forward_map_table.element(node_map_index);
				section->node_map.element(index) = node_map_index;
			}
		}
	}
}

void render_geometry::build_vertex_info()
{
	long section_index;

	progress_new("building part vertex info");

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			build_part_vertex_info(section_index, part_index);
		}
	}

	progress_done();

	progress_new("assigning software-transform flags");
	assign_software_transform_flags();
	progress_done();

	progress_new("building section vertex info");

	for (section_index = 0; section_index < sections.count; section_index++)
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
			section->parts.element(part_index).vertex_info.rigid_node_index = NONE;
		}
	}
}

void render_geometry::build_part_vertex_info(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long triangle_index;
	long vertex_index;

	part->vertex_info.software_transform_flags =
		FLAG(_render_part_software_transform_normal_bit) |
		FLAG(_render_part_transparent_bit) |
		FLAG(_render_part_software_transform_tangent_space_bit);
	part->vertex_info.triangles_are_rigid = true;
	part->vertex_info.max_nodes_per_vertex = 0;
	part->vertex_info.rigid_node_index = 0;

	for (triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
	{
		render_triangle const *triangle = part->triangles.get_element(triangle_index);

		if (triangle->rigid_node_index == NONE)
		{
			part->vertex_info.triangles_are_rigid = false;
			break;
		}
	}

	for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
	{
		render_vertex const *vertex = part->vertices.get_element(vertex_index);
		long i;

		if (vertex_index == 0)
		{
			part->vertex_info.rigid_node_index = vertex->node_indices[0];
		}

		if (vertex->node_indices[0] != part->vertex_info.rigid_node_index || vertex->node_indices[1] != NONE)
		{
			part->vertex_info.rigid_node_index = NONE;
		}

		for (i = MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX - 1; i >= 0; i--)
		{
			if (vertex->node_indices[i] != NONE)
			{
				part->vertex_info.max_nodes_per_vertex = MAX(i + 1, part->vertex_info.max_nodes_per_vertex);
				break;
			}
		}
	}

	match_assert(THIS_FILE, 2035, part->vertex_info.rigid_node_index==NONE || part->vertex_info.triangles_are_rigid==true);
	match_assert(THIS_FILE, 2036, !part->vertex_info.triangles_are_rigid || part->vertex_info.max_nodes_per_vertex==1 || !has_skinning);
}

void render_geometry::assign_software_transform_flags()
{
	if (has_skinning)
	{
		array_template<unsigned long> software_transformed_section_flags;
		array_template<unsigned long> visited_section_flags;
		long first_section_index;

		visited_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);
		long visited_section_count = 0;
		software_transformed_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);

		for (first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			render_section *section = sections.get_element(first_section_index);

			for (long part_index = 0; part_index < section->parts.count; part_index++)
			{
				render_part *part = section->parts.get_element(part_index);

				if (geometry_part_type_is_shadow_casting(part->geometry_part_type) && !part->vertex_info.triangles_are_rigid)
				{
					SET_FLAG(part->vertex_info.software_transform_flags, _render_part_software_transform_position_bit, true);
					software_transformed_section_flags.bit_vector_set_flag(first_section_index, true);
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

					match_assert(THIS_FILE, 2109, visited_section_flags.bit_vector_test_flag(section_index));
					match_assert(THIS_FILE, 2110, visited_section_count<=sections.count);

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
						render_section *section = sections.get_element(section_queue.element(section_reference_index));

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

		match_assert(THIS_FILE, 2157, visited_section_count==sections.count);
	}
}

void render_geometry::build_triangle_strips()
{
	long section_index;

	progress_new("building triangle strips");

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

			part->section_strip_start_index = strip_start_index;
			part->strip_index_count = part->strip_indices.count;
			strip_start_index += part->strip_indices.count;
		}
	}

	progress_done();
	status_update(_render_geometry_status_built_triangle_strips_bit, true);
}

void render_geometry::build_part_triangle_strip(long section_index, long part_index)
{
	long const max_indices_per_triangle = 6;
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long first_triangle_index = 0;

	match_assert(THIS_FILE, 2349, part->triangles.count>0);

	while (first_triangle_index < part->triangles.count)
	{
		array_template<word> triangle_vertex_indices;
		array_template<long> inverse_map_table;
		long triangle_count = MIN(part->triangles.count - first_triangle_index, max_triangle_batch_size);

		{
			long rigid_node_index = NONE;
			array_template<long> forward_map_table;

			for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
			{
				render_triangle const *triangle = part->triangles.get_element(first_triangle_index + triangle_index);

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
						long temp_vertex_index;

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
		}

		{
			word *temp_strip_indices = NULL;
			long strip_length;

			XB_stripify(triangle_count, triangle_vertex_indices.elements, &strip_length, &temp_strip_indices, XBStrip_malloc);

			match_assert(THIS_FILE, 2447, temp_strip_indices);
			match_assert(THIS_FILE, 2448, strip_length>=(triangle_count + 2));
			match_assert(THIS_FILE, 2449, strip_length<=triangle_count*max_indices_per_triangle);

			long strip_start_index = part->strip_indices.count;
			bool concatenate = strip_start_index > 0;

			if (concatenate)
			{
				long last_vertex_index = part->strip_indices.element(strip_start_index - 1);
				long degenerate_index_count = 2;

				if (strip_start_index & 1)
				{
					degenerate_index_count = 3;
				}

				part->strip_indices.grow_fill(degenerate_index_count + strip_length, NONE);
				part->strip_indices.element(strip_start_index++) = last_vertex_index;

				if (degenerate_index_count == 3)
				{
					part->strip_indices.element(strip_start_index++) = last_vertex_index;
				}
			}
			else
			{
				part->strip_indices.resize_fill(strip_length, NONE);
			}

			for (long index = 0; index < strip_length; index++)
			{
				long vertex_index = temp_strip_indices[index];

				if (inverse_map_table.count > 0)
				{
					vertex_index = inverse_map_table.element(vertex_index);
				}

				if (concatenate && index == 0)
				{
					part->strip_indices.element(strip_start_index++) = vertex_index;
				}

				part->strip_indices.element(strip_start_index++) = vertex_index;
			}

			match_assert(THIS_FILE, 2503, strip_start_index==part->strip_indices.count);

			debug_free(temp_strip_indices, THIS_FILE, 2506);
		}

		first_triangle_index += triangle_count;
	}

	match_assert(THIS_FILE, 2514, geometry->check_indices_are_valid(&part->strip_indices, part->vertices.count, false));
	match_assert(THIS_FILE, 2515, part->strip_indices.count>=(part->triangles.count + 2));
	match_assert(THIS_FILE, 2516, part->strip_indices.count<=part->triangles.count*max_indices_per_triangle);
}

long render_geometry::find_triangle_in_strip(long section_index, long part_index, long strip_index) const
{
	render_section const *section = sections.get_element(section_index);
	render_part const *part = section->parts.get_element(part_index);
	bool reversed = (strip_index & 1) > 0;
	long strip_indices[k_vertices_per_triangle_count];
	long triangle_designator;

	strip_indices[0] = part->strip_indices.element(strip_index - render_triangle_vertex_table[reversed][2]);
	strip_indices[1] = part->strip_indices.element(strip_index - render_triangle_vertex_table[reversed][1]);
	strip_indices[2] = part->strip_indices.element(strip_index - render_triangle_vertex_table[reversed][0]);
	triangle_designator = NONE;

	match_assert(THIS_FILE, 2538, geometry);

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

		match_assert(THIS_FILE, 2560, backfacing==CONNECTED_VERTEX_DESIGNATOR_BACKFACING(vertices[1]->connected_vertex_designator));
		match_assert(THIS_FILE, 2561, backfacing==CONNECTED_VERTEX_DESIGNATOR_BACKFACING(vertices[2]->connected_vertex_designator));

		for (i = 0; i < c_vertex->associated_triangle_designators.count; i++)
		{
			long connected_triangle_designator = c_vertex->associated_triangle_designators.element(i);
			long connected_triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(connected_triangle_designator);
			long connected_triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(connected_triangle_designator);
			connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
			connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

			match_assert(THIS_FILE, 2571, connected_triangle_vertex>=0 && connected_triangle_vertex<k_vertices_per_triangle_count);
			match_assert(THIS_FILE, 2572, c_triangle->vertex_indices[connected_triangle_vertex]==connected_vertex_indices[0]);

			if (c_triangle->vertex_indices[(connected_triangle_vertex + render_triangle_vertex_table[backfacing][1]) % k_vertices_per_triangle_count] == connected_vertex_indices[1] &&
				c_triangle->vertex_indices[(connected_triangle_vertex + render_triangle_vertex_table[backfacing][2]) % k_vertices_per_triangle_count] == connected_vertex_indices[2])
			{
				long triangle_index = triangle_mapping->triangle_indices[backfacing];

				match_assert(THIS_FILE, 2579, triangle_index!=NONE);
				match_vassert(THIS_FILE, 2580, triangle_designator==NONE, "more than one triangle shares the same vertices within a strip");

				triangle_designator = EDGE_TRIANGLE_DESIGNATOR(triangle_index, render_triangle_vertex_table[reversed][connected_triangle_vertex], reversed);
			}
		}

		match_assert(THIS_FILE, 2588, triangle_designator!=NONE);
	}

	return triangle_designator;
}

void render_geometry::sort_part_vertices_in_strip_order(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	array_template<long> forward_map_table;
	long unique_vertex_index = 0;
	long index;

	forward_map_table.resize_fill(part->vertices.count, NONE);

	for (index = 0; index < part->strip_indices.count; index++)
	{
		long vertex_index = part->strip_indices.element(index);

		if (forward_map_table.element(vertex_index) == NONE)
		{
			forward_map_table.element(vertex_index) = unique_vertex_index++;
		}
	}

	match_assert(THIS_FILE, 2623, unique_vertex_index==part->vertices.count);

	{
		array_template<render_vertex> temp_vertices;

		temp_vertices.copy_from(&part->vertices);

		for (index = 0; index < part->vertices.count; index++)
		{
			part->vertices.element(forward_map_table.element(index)) = temp_vertices.element(index);
		}
	}

	for (index = 0; index < part->strip_indices.count; index++)
	{
		long vertex_index = forward_map_table.element(part->strip_indices.element(index));

		part->strip_indices.element(index) = vertex_index;
	}

	for (index = 0; index < part->triangles.count; index++)
	{
		render_triangle *triangle = part->triangles.get_element(index);
		long vertex_number;

		for (vertex_number = 0; vertex_number < k_vertices_per_triangle_count; vertex_number++)
		{
			triangle->vertex_indices[vertex_number] = forward_map_table.element(triangle->vertex_indices[vertex_number]);
		}
	}

	{
		connected_section const *c_section = geometry->sections.get_element(section_index);

		for (index = c_section->first_vertex_index; index < c_section->first_vertex_index + c_section->vertex_count; index++)
		{
			connected_vertex_render_mapping *vertex_mapping = connected_vertex_mappings.get_element(index);

			if (vertex_mapping->part_index == part_index)
			{
				long side;

				for (side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
				{
					if (vertex_mapping->vertex_indices[side] != NONE)
					{
						vertex_mapping->vertex_indices[side] = forward_map_table.element(vertex_mapping->vertex_indices[side]);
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

	for (long strip_index = 0; strip_index < part->strip_indices.count; strip_index++)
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

	match_assert(THIS_FILE, 2743, forward_map_table && forward_map_table->count==part->triangles.count);

	for (triangle_index = 0; triangle_index < part->triangles.count; triangle_index++)
	{
		render_triangle const *triangle = part->triangles.get_element(triangle_index);
		long connected_triangle_index = triangle->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
		bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);
		connected_triangle_render_mapping *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);

		match_assert(THIS_FILE, 2752, triangle_mapping->part_index==part_index);

		triangle_mapping->triangle_indices[backfacing] = forward_map_table->element(triangle_mapping->triangle_indices[backfacing]);
	}
}

void render_geometry::build_part_strip_triangle_designators(long section_index, long part_index)
{
	render_section *section = sections.get_element(section_index);
	render_part *part = section->parts.get_element(part_index);
	long strip_index;

	part->strip_triangle_designators.resize_fill(part->strip_indices.count, NONE);

	for (strip_index = 2; strip_index < part->strip_indices.count; strip_index++)
	{
		long triangle_designator = find_triangle_in_strip(section_index, part_index, strip_index);

		part->strip_triangle_designators.element(strip_index) = triangle_designator;

		if (triangle_designator != NONE)
		{
			render_triangle *triangle = part->triangles.get_element(EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator));

			match_assert(THIS_FILE, 2781, triangle->strip_start_index==NONE);

			triangle->strip_start_index = strip_index;
		}
	}
}

void render_geometry::build_centroids_and_bounds()
{
	progress_new("building centroids and bounds");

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
			long vertex_index;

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

				for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
				{
					render_vertex const *vertex = part->vertices.get_element(vertex_index);
					connected_vertex const *c_vertex = geometry->vertices.get_element(vertex->connected_vertex_designator & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK);

					connected_point_indices.element(vertex_index) = c_vertex->point_index;
				}

				centroid_builder.build(&geometry->points, &connected_point_indices, geometry->nodes.count > 0 ? MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX : 0, &part->bounds, NULL, part->centroid_node_indices, part->centroid_node_weights);
			}

			for (vertex_index = 0; vertex_index < part->vertices.count; vertex_index++)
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

	progress_new("building marker groups");

	for (connected_marker_index = 0; connected_marker_index < geometry->markers.count; connected_marker_index++)
	{
		connected_marker const *c_marker = geometry->markers.get_element(connected_marker_index);
		render_marker_group *marker_group = NULL;
		render_marker *marker;
		bool found = false;
		long marker_group_index;

		progress_update(connected_marker_index, geometry->markers.count);

		for (marker_group_index = 0; marker_group_index < marker_groups.count; marker_group_index++)
		{
			marker_group = marker_groups.get_element(marker_group_index);

			if (csstricmp(c_marker->name, marker_group->name) == 0)
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			marker_group = marker_groups.get_new_element();
			csstrnzcpy(marker_group->name, c_marker->name, sizeof(marker_group->name));
		}

		match_assert(THIS_FILE, 2912, marker_group);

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
	progress_new("processing connected edges");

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
	array_template<render_triangle_reference> triangle_references;
	bool ignore_open_edges = collect_triangle_references_from_connected_edge(connected_edge_index, &triangle_references);

	update_section_adjacent_section_indices(connected_edge_index, &triangle_references, false);
	build_manifold_edges_and_delete_references(connected_edge_index, &triangle_references);
	update_section_adjacent_section_indices(connected_edge_index, &triangle_references, true);
	add_triangle_references_to_region_adjacency(connected_edge_index, &triangle_references, ignore_open_edges);
}

bool render_geometry::collect_triangle_references_from_connected_edge(long connected_edge_index, array_template<render_triangle_reference> *out_triangle_references) const
{
	connected_edge const *c_edge = geometry->edges.get_element(connected_edge_index);
	bool adjacent_to_sky = false;

	match_assert(THIS_FILE, 3029, out_triangle_references && out_triangle_references->count==0);

	for (long index = 0; index < c_edge->adjacent_triangle_designators.count; index++)
	{
		long connected_triangle_designator = c_edge->adjacent_triangle_designators.element(index);
		long connected_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(connected_triangle_designator);
		long connected_triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(connected_triangle_designator);
		bool connected_triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(connected_triangle_designator);
		connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
		connected_material const *c_material = geometry->materials.get_element(c_triangle->material_index);

		match_assert(THIS_FILE, 3041, connected_triangle_edge>=0 && connected_triangle_edge<k_edges_per_triangle_count);

		if (c_triangle->section_index == sky_section_index)
		{
			adjacent_to_sky = true;
		}
		else if (TEST_FLAG(c_material->flags, _connected_material_render_bit) && c_triangle->section_index < sections.count)
		{
			connected_section const *c_section = geometry->sections.get_element(c_triangle->section_index);
			connected_triangle_render_mapping const *mapping = connected_triangle_mappings.get_element(connected_triangle_index);

			for (long side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
			{
				if (mapping->triangle_indices[side] != NONE)
				{
					render_triangle_reference *triangle_reference = out_triangle_references->get_new_element();

					triangle_reference->connected_triangle_index = connected_triangle_index;
					triangle_reference->part_index = mapping->part_index;
					triangle_reference->triangle_designator = EDGE_TRIANGLE_DESIGNATOR(mapping->triangle_indices[side], render_triangle_edge_table[side][connected_triangle_edge], connected_triangle_reversed != (side > 0));

					render_section const *section = sections.get_element(c_triangle->section_index);
					render_part const *part = section->parts.get_element(triangle_reference->part_index);
					long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_reference->triangle_designator);
					long triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_reference->triangle_designator);
					render_triangle const *triangle = part->triangles.get_element(triangle_index);
					bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(triangle->connected_triangle_designator);
					long expected_connected_triangle_edge = render_triangle_edge_table[backfacing][triangle_edge];
					long expected_connected_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(c_triangle->edge_designators[expected_connected_triangle_edge]);

					match_assert(THIS_FILE, 3075, connected_edge_index==expected_connected_edge_index);
				}
			}
		}
	}

	out_triangle_references->sort(compare_triangle_references_by_region_and_section, this);

	return adjacent_to_sky;
}

void render_geometry::update_section_adjacent_section_indices(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, bool shadow_casting)
{
	long i;
	long j;

	match_assert(THIS_FILE, 3095, triangle_references);

	for (i = 0; i < triangle_references->count; i++)
	{
		render_triangle_reference const *triangle_reference1 = triangle_references->get_element(i);
		connected_triangle const *c_triangle1 = geometry->triangles.get_element(triangle_reference1->connected_triangle_index);
		render_section *section1 = sections.get_element(c_triangle1->section_index);
		render_part const *part1 = section1->parts.get_element(triangle_reference1->part_index);

		match_assert(THIS_FILE, 3104, section1->section_group_index!=NONE);

		for (j = 0; j < triangle_references->count; j++)
		{
			if (j != i)
			{
				render_triangle_reference const *triangle_reference2 = triangle_references->get_element(j);
				connected_triangle const *c_triangle2 = geometry->triangles.get_element(triangle_reference2->connected_triangle_index);
				render_section const *section2 = sections.get_element(c_triangle2->section_index);
				render_part const *part2 = section2->parts.get_element(triangle_reference2->part_index);

				match_assert(THIS_FILE, 3115, section2->section_group_index!=NONE);

				if (c_triangle2->section_index != c_triangle1->section_index && section2->section_group_index == section1->section_group_index)
				{
					if (shadow_casting)
					{
						match_assert(THIS_FILE, 3123, geometry_part_type_is_shadow_casting(part1->geometry_part_type));
						match_assert(THIS_FILE, 3124, geometry_part_type_is_shadow_casting(part2->geometry_part_type));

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

void render_geometry::build_manifold_edges_and_delete_references(long connected_edge_index, array_template<render_triangle_reference> *triangle_references)
{
	array_template<unsigned long> shadow_reference_flags;
	array_template<unsigned long> decal_reference_flags;

	match_assert(THIS_FILE, 3156, triangle_references);

	shadow_reference_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(triangle_references->count), 0);
	decal_reference_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(triangle_references->count), 0);

	for (long edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
	{
		array_template<unsigned long> *reference_flags = NULL;
		long material_flag = NONE;

		switch (edge_class)
		{
			case _render_manifold_edge_class_shadow:
				reference_flags = &shadow_reference_flags;
				material_flag = _connected_material_render_shadow_casting_bit;
				break;
			case _render_manifold_edge_class_decal:
				reference_flags = &decal_reference_flags;
				material_flag = _connected_material_render_decalable_bit;
				break;
			default:
				match_unreachable(THIS_FILE, 3189);
				break;
		}

		/* first between triangles of the same material, then of the same section, then also between the two sides of a triangle */
		for (long pass = 0; pass < 3; pass++)
		{
			for (long reference_index1 = 0; reference_index1 < triangle_references->count; reference_index1++)
			{
				if (!reference_flags->bit_vector_test_flag(reference_index1))
				{
					render_triangle_reference const *triangle_reference1 = triangle_references->get_element(reference_index1);
					connected_triangle const *c_triangle1 = geometry->triangles.get_element(triangle_reference1->connected_triangle_index);
					connected_material const *c_material1 = geometry->materials.get_element(c_triangle1->material_index);

					if (TEST_FLAG(c_material1->flags, material_flag))
					{
						for (long reference_index2 = reference_index1 + 1; reference_index2 < triangle_references->count; reference_index2++)
						{
							if (!reference_flags->bit_vector_test_flag(reference_index2))
							{
								render_triangle_reference const *triangle_reference2 = triangle_references->get_element(reference_index2);
								connected_triangle const *c_triangle2 = geometry->triangles.get_element(triangle_reference2->connected_triangle_index);
								connected_material const *c_material2 = geometry->materials.get_element(c_triangle2->material_index);

								if (TEST_FLAG(c_material2->flags, material_flag) &&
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

									match_assert(THIS_FILE, 3245, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
									match_assert(THIS_FILE, 3246, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);
									match_assert(THIS_FILE, 3248, triangle1->manifold_edge_designators[edge_class][triangle_edge1]==NONE);
									match_assert(THIS_FILE, 3249, triangle2->manifold_edge_designators[edge_class][triangle_edge2]==NONE);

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

									reference_flags->bit_vector_set_flag(reference_index1, true);
									reference_flags->bit_vector_set_flag(reference_index2, true);
									break;
								}
							}
						}
					}
				}
			}
		}
	}

	for (long reference_index = triangle_references->count - 1; reference_index >= 0; reference_index--)
	{
		render_triangle_reference const *triangle_reference = triangle_references->get_element(reference_index);
		connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
		render_section const *section = sections.get_element(c_triangle->section_index);
		render_part const *part = section->parts.get_element(triangle_reference->part_index);

		if (shadow_reference_flags.bit_vector_test_flag(reference_index) || !geometry_part_type_is_shadow_casting(part->geometry_part_type))
		{
			triangle_references->delete_element(reference_index);
		}
	}
}

void render_geometry::add_triangle_references_to_region_adjacency(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, bool ignore_open_edges)
{
	match_assert(THIS_FILE, 3310, triangle_references);

	if (triangle_references->count > 0)
	{
		array_template<long> adjacent_region_indices;
		array_template<render_triangle_reference> open_triangle_references;
		bool inconsistent_windings = false;
		long report_index = NONE;
		long index;

		find_adjacent_regions_from_triangle_references(connected_edge_index, triangle_references, &adjacent_region_indices, &open_triangle_references);

		if (open_triangle_references.count > 0)
		{
			for (index = 0; index < open_triangle_references.count; index++)
			{
				render_triangle_reference const *triangle_reference = open_triangle_references.get_element(index);

				if (has_open_edges)
				{
					add_open_triangle_reference_to_section(connected_edge_index, triangle_reference);
				}
				else
				{
					connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
					render_section *section = sections.get_element(c_triangle->section_index);

					SET_FLAG(section->flags, _render_section_valid_shadow_manifold_bit, false);
					SET_FLAG(section->flags, _render_section_open_edges_bit, true);
				}
			}

			render_triangle_reference const *open_triangle_reference = open_triangle_references.get_element(0);
			connected_triangle const *open_c_triangle = geometry->triangles.get_element(open_triangle_reference->connected_triangle_index);
			connected_section const *open_c_section = geometry->sections.get_element(open_c_triangle->section_index);

			error_state->set_category_generation_flags(error_name_open_edge_multiple_sections, FLAG(_error_report_generation_silent_bit));
			report_index = match_report_warning(THIS_FILE, 3356)(error_state, error_name_open_edge_multiple_sections, "edge #%d is adjacent to two or more triangles from section '%s'", connected_edge_index, open_c_section->name);
		}

		if (adjacent_region_indices.count > 1)
		{
			long lower_region_index = adjacent_region_indices.element(0);
			long upper_region_index = adjacent_region_indices.element(1);
			bool lower_region_reversed = false;
			bool upper_region_reversed = false;
			bool lower_region_found = false;
			bool upper_region_found = false;

			for (index = 0; index < triangle_references->count; index++)
			{
				render_triangle_reference const *triangle_reference = triangle_references->get_element(index);
				connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
				connected_section const *c_section = geometry->sections.get_element(c_triangle->section_index);
				long region_index = c_section->region_index;
				bool reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_reference->triangle_designator);

				if (region_index == lower_region_index)
				{
					if (!lower_region_found)
					{
						lower_region_reversed = reversed;
						lower_region_found = true;
					}
					else if (lower_region_reversed != reversed)
					{
						inconsistent_windings = true;
						break;
					}
				}

				if (region_index == upper_region_index)
				{
					if (!upper_region_found)
					{
						upper_region_reversed = reversed;
						upper_region_found = true;
					}
					else if (upper_region_reversed != reversed)
					{
						inconsistent_windings = true;
						break;
					}
				}
			}

			match_assert(THIS_FILE, 3413, lower_region_found && upper_region_found);

			if (lower_region_reversed == upper_region_reversed)
			{
				inconsistent_windings = true;
			}
		}

		if (adjacent_region_indices.count == 1 || adjacent_region_indices.count >= 3 || inconsistent_windings)
		{
			for (index = 0; index < triangle_references->count; index++)
			{
				render_triangle_reference const *triangle_reference = triangle_references->get_element(index);

				if (has_open_edges)
				{
					add_open_triangle_reference_to_section(connected_edge_index, triangle_reference);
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
				if (!ignore_open_edges)
				{
					connected_region const *c_region = geometry->regions.get_element(adjacent_region_indices.element(0));

					error_state->set_category_generation_flags(error_name_open_edge, FLAG(_error_report_generation_silent_bit));
					report_index = match_report_warning(THIS_FILE, 3457)(error_state, error_name_open_edge, "edge #%d is open and adjacent to region '%s'", connected_edge_index, c_region->name);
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
				report_index = match_report_warning(THIS_FILE, 3478)(error_state, error_name_open_edge_multiple_regions, "edge #%d is adjacent to %d regions ('%s', '%s', '%s', ...)", connected_edge_index, adjacent_region_indices.count, c_region0->name, c_region1->name, c_region2->name);
			}
			else if (inconsistent_windings)
			{
				error_state->set_category_generation_flags(error_name_open_edge_inconsistent_windings, FLAG(_error_report_generation_silent_bit));
				report_index = match_report_warning(THIS_FILE, 3490)(error_state, error_name_open_edge_inconsistent_windings, "edge #%d is open because triangles have inconsistent winding order", connected_edge_index);
			}
			else
			{
				match_unreachable(THIS_FILE, 3497);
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

			match_assert(THIS_FILE, 3511, triangle_references->count>1);

			shared_edge->connected_edge_index = connected_edge_index;
			shared_edge->adjacent_triangle_references.copy_from(triangle_references);
			shared_edge->backward_shared_edge_index = NONE;
			shared_edge->forward_shared_edge_index = NONE;
		}
		else
		{
			match_assert(THIS_FILE, 3520, triangle_references->count==0);
		}

		if (report_index != NONE)
		{
			geometry->error_add_edge(report_index, error_state, connected_edge_index, global_real_argb_red);
		}
	}
}

void render_geometry::find_adjacent_regions_from_triangle_references(long connected_edge_index, array_template<render_triangle_reference> *triangle_references, array_template<long> *out_adjacent_region_indices, array_template<render_triangle_reference> *out_open_triangle_references) const
{
	match_assert(THIS_FILE, 3541, triangle_references);
	match_assert(THIS_FILE, 3542, out_adjacent_region_indices && out_adjacent_region_indices->count==0);
	match_assert(THIS_FILE, 3543, out_open_triangle_references && out_open_triangle_references->count==0);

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

				match_assert(THIS_FILE, 3582, c_last_section->region_index<=c_section->region_index);
				match_assert(THIS_FILE, 3585, c_last_triangle->section_index!=c_triangle->section_index);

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

void render_geometry::add_open_triangle_reference_to_section(long connected_edge_index, render_triangle_reference const *open_triangle_reference)
{
	connected_triangle const *c_triangle;
	render_section *section;
	render_shared_edge *open_edge;

	match_assert(THIS_FILE, 3606, open_triangle_reference);

	c_triangle = geometry->triangles.get_element(open_triangle_reference->connected_triangle_index);
	section = sections.get_element(c_triangle->section_index);
	open_edge = section->open_edges.get_new_element();
	open_edge->connected_edge_index = connected_edge_index;
	open_edge->adjacent_triangle_references.append(open_triangle_reference, 1);
	open_edge->backward_shared_edge_index = NONE;
	open_edge->forward_shared_edge_index = NONE;
}

void render_geometry::sort_manifold_edges()
{
	progress_new("sorting manifold edges");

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
							if (triangle->manifold_edge_designators[edge_class][triangle_edge] != NONE)
							{
								triangle->manifold_edge_designators[edge_class][triangle_edge] = geometry->remap_designator(triangle->manifold_edge_designators[edge_class][triangle_edge], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, &forward_map_table);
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
	long section_index;

	progress_new("building implicit and explicit edges");

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);
		connected_section const *c_section;
		long manifold_edge_index;

		progress_update(section_index, sections.count);
		c_section = geometry->sections.get_element(section_index);

		for (manifold_edge_index = 0; manifold_edge_index < section->manifold_edges[_render_manifold_edge_class_shadow].count; manifold_edge_index++)
		{
			render_manifold_edge const *manifold_edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(manifold_edge_index);
			render_part const *part1 = section->parts.get_element(manifold_edge->triangle_references[0].part_index);
			render_part const *part2 = section->parts.get_element(manifold_edge->triangle_references[1].part_index);
			long triangle1_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(manifold_edge->triangle_references[0].triangle_designator);
			long triangle2_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(manifold_edge->triangle_references[1].triangle_designator);
			render_triangle const *triangle1 = part1->triangles.get_element(triangle1_index);
			render_triangle const *triangle2 = part2->triangles.get_element(triangle2_index);
			long section_triangle1_index = part1->section_first_triangle_index + triangle1_index;
			long section_triangle2_index = part2->section_first_triangle_index + triangle2_index;

			if ((triangle2->implicit_edge_triangle_index == NONE || section_triangle1_index != part2->section_first_triangle_index + triangle2->implicit_edge_triangle_index) &&
				(triangle1->implicit_edge_triangle_index == NONE || section_triangle2_index != part1->section_first_triangle_index + triangle1->implicit_edge_triangle_index))
			{
				add_explicit_edge_to_section(section_index, manifold_edge_index);
			}
		}

		if (has_subclusters)
		{
			long explicit_edge_index;

			match_assert(THIS_FILE, 3728, builder);

			for (explicit_edge_index = 0; explicit_edge_index < section->explicit_edges.count; explicit_edge_index++)
			{
				render_explicit_edge *explicit_edge = section->explicit_edges.get_element(explicit_edge_index);
				render_manifold_edge const *manifold_edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(explicit_edge->manifold_edge_index);
				long triangle1_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(manifold_edge->triangle_references[0].triangle_designator);
				long triangle2_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(manifold_edge->triangle_references[1].triangle_designator);
				render_part const *part1 = section->parts.get_element(manifold_edge->triangle_references[0].part_index);
				render_part const *part2 = section->parts.get_element(manifold_edge->triangle_references[1].part_index);
				render_triangle const *triangle1 = part1->triangles.get_element(triangle1_index);
				render_triangle const *triangle2 = part2->triangles.get_element(triangle2_index);

				if (triangle1->subcluster_index > triangle2->subcluster_index)
				{
					long temporary_index;

					temporary_index = explicit_edge->vertex_indices[0];
					explicit_edge->vertex_indices[0] = explicit_edge->vertex_indices[1];
					explicit_edge->vertex_indices[1] = temporary_index;

					temporary_index = explicit_edge->triangle_indices[0];
					explicit_edge->triangle_indices[0] = explicit_edge->triangle_indices[1];
					explicit_edge->triangle_indices[1] = temporary_index;
				}
			}

			section->explicit_edges.sort(compare_explicit_edges_by_subcluster, section);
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

	match_assert(THIS_FILE, 3796, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
	match_assert(THIS_FILE, 3797, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);
	match_assert(THIS_FILE, 3798, c_triangle1->section_index==section_index);
	match_assert(THIS_FILE, 3799, c_triangle2->section_index==section_index);
	match_assert(THIS_FILE, 3800, !triangle_reversed1 && triangle_reversed2);

	if (c_triangle1->plane_designator != c_triangle2->plane_designator ||
		backfacing1 != backfacing2 ||
		triangle1->subcluster_index != triangle2->subcluster_index ||
		triangle1->rigid_node_index == NONE ||
		triangle2->rigid_node_index == NONE)
	{
		render_explicit_edge *explicit_edge = section->explicit_edges.get_new_element();
		long c_vertex_index1 = c_triangle1->vertex_indices[render_triangle_vertex_table[backfacing1][triangle_edge1]];
		long c_vertex_index2 = c_triangle1->vertex_indices[render_triangle_vertex_table[backfacing1][(triangle_edge1 + 1) % 3]];
		connected_vertex_render_mapping const *mapping1 = connected_vertex_mappings.get_element(c_vertex_index1);
		connected_vertex_render_mapping const *mapping2 = connected_vertex_mappings.get_element(c_vertex_index2);
		long vertex_index1 = mapping1->vertex_indices[backfacing1];
		long vertex_index2 = mapping2->vertex_indices[backfacing1];
		connected_vertex const *c_vertex1 = geometry->vertices.get_element(c_vertex_index1);
		connected_vertex const *c_vertex2 = geometry->vertices.get_element(c_vertex_index2);
		connected_point const *c_point1 = geometry->points.get_element(c_vertex1->point_index);
		connected_point const *c_point2 = geometry->points.get_element(c_vertex2->point_index);

		match_assert(THIS_FILE, 3836, geometry->check_designator_reference_exists(&c_point1->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, edge->connected_edge_index));
		match_assert(THIS_FILE, 3837, geometry->check_designator_reference_exists(&c_point2->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, edge->connected_edge_index));
		match_assert(THIS_FILE, 3838, c_vertex1->point_index!=c_vertex2->point_index);

		if (triangle1->subcluster_index == triangle2->subcluster_index)
		{
			explicit_edge->subcluster_index = triangle1->subcluster_index;
		}
		else
		{
			explicit_edge->subcluster_index = NONE;
		}

		explicit_edge->vertex_indices[0] = part1->section_first_vertex_index + vertex_index1;
		explicit_edge->vertex_indices[1] = part1->section_first_vertex_index + vertex_index2;
		explicit_edge->triangle_indices[0] = part1->section_first_triangle_index + triangle_index1;
		explicit_edge->triangle_indices[1] = part2->section_first_triangle_index + triangle_index2;
		explicit_edge->manifold_edge_index = manifold_edge_index;

		match_assert(THIS_FILE, 3859, edge->type==_render_manifold_edge_type_none);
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
				match_assert(THIS_FILE, 3897, geometry->check_index_reference_exists(&adjacent_section->adjacent_shadow_casting_section_indices, section_index));
			}
		}

		progress_new("building region-adjacencies");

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

	progress_new("pre-sorting region-adjacency entries");
	region_adjacencies.map_sort(compare_region_adjacencies_by_upper_and_lower_region, this, &inverse_map_table, &forward_map_table);
	progress_done();

	progress_new("remapping region-adjacency entries");

	for (long region_index = 0; region_index < regions.count; region_index++)
	{
		render_region *region = regions.get_element(region_index);
		long index;

		progress_update(region_index, regions.count);

		for (index = 0; index < region->lower_region_adjacency_indices.count; index++)
		{
			long region_adjacency_index = forward_map_table.element(region->lower_region_adjacency_indices.element(index));

			region->lower_region_adjacency_indices.element(index) = region_adjacency_index;
		}

		for (index = 0; index < region->upper_region_adjacency_indices.count; index++)
		{
			long region_adjacency_index = forward_map_table.element(region->upper_region_adjacency_indices.element(index));

			region->upper_region_adjacency_indices.element(index) = region_adjacency_index;
		}

		region->lower_region_adjacency_indices.sort(compare_long_indices, this);
		region->upper_region_adjacency_indices.sort(compare_long_indices, this);
	}

	progress_done();
}

void render_geometry::mark_invalid_section_pairs()
{
	progress_new("marking invalid shadow-casting section pairs");

	invalid_section_pairs.resize(BIT_VECTOR_SIZE_IN_LONGS(sections.count * (sections.count - 1) / 2));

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

	region_adjacency->invalid_permutation_pairs.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(upper_c_region->permutations.count * lower_c_region->permutations.count), 0);

	for (long lower_permutation_index = 0; lower_permutation_index < lower_c_region->permutations.count; lower_permutation_index++)
	{
		for (long upper_permutation_index = 0; upper_permutation_index < upper_c_region->permutations.count; upper_permutation_index++)
		{
			connected_permutation const *lower_c_permutation = lower_c_region->permutations.get_element(lower_permutation_index);
			connected_permutation const *upper_c_permutation = upper_c_region->permutations.get_element(upper_permutation_index);
			long permutation_pair_index = lower_permutation_index + upper_permutation_index * lower_c_region->permutations.count;

			for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
			{
				long section_index1 = get_section_index_from_connected_permutation(lower_c_permutation, LOD_index);
				long section_index2 = get_section_index_from_connected_permutation(upper_c_permutation, LOD_index);
				long lower_section_index = MIN(section_index1, section_index2);
				long upper_section_index = MAX(section_index1, section_index2);

				if (invalid_section_pairs.bit_vector_test_flag(upper_section_index * (upper_section_index - 1) / 2 + lower_section_index))
				{
					region_adjacency->invalid_permutation_pairs.bit_vector_set_flag(permutation_pair_index, true);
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
				long section_reference_index;

				// the other sections that share edges with one of these two
				for (lower_index = first_lower_index; lower_index < lower_region->section_indices.count; lower_index++)
				{
					for (long upper_index = first_upper_index; upper_index < upper_region->section_indices.count; upper_index++)
					{
						long lower_section_index = lower_region->section_indices.element(lower_index);
						long upper_section_index = upper_region->section_indices.element(upper_index);

						if (upper_index == first_upper_index)
						{
							if (!section_pair_test_flag(processed_section_pairs, lower_section_index, first_upper_section_index) &&
								section_pair_test_flag(adjacent_section_pairs, lower_section_index, first_upper_section_index))
							{
								section_set->lower_section_references.get_new_element()->section_index = lower_section_index;
							}
						}

						if (lower_index == first_lower_index)
						{
							if (!section_pair_test_flag(processed_section_pairs, first_lower_section_index, upper_section_index) &&
								section_pair_test_flag(adjacent_section_pairs, first_lower_section_index, upper_section_index))
							{
								section_set->upper_section_references.get_new_element()->section_index = upper_section_index;
							}
						}
					}
				}

				for (lower_index = 0; lower_index < section_set->lower_section_references.count; lower_index++)
				{
					for (long upper_index = 0; upper_index < section_set->upper_section_references.count; upper_index++)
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

					if (find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, first_section_reference->section_index, true) != NONE)
					{
						section_set->shared_edge_indices.new_element() = shared_edge_index;
					}
				}

				for (section_reference_index = 0; section_reference_index < section_set->lower_section_references.count; section_reference_index++)
				{
					render_shared_edge_section_reference *section_reference = section_set->lower_section_references.get_element(section_reference_index);

					section_reference->triangle_reference_indices.resize_fill(section_set->shared_edge_indices.count, NONE);

					for (long set_shared_edge_index = 0; set_shared_edge_index < section_set->shared_edge_indices.count; set_shared_edge_index++)
					{
						render_shared_edge const *shared_edge = region_adjacency->shared_edges.get_element(section_set->shared_edge_indices.element(set_shared_edge_index));
						long triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, section_reference->section_index, true);

						match_assert(THIS_FILE, 4210, triangle_reference_index!=NONE);
						section_reference->triangle_reference_indices.element(set_shared_edge_index) = triangle_reference_index;
					}
				}

				for (section_reference_index = 0; section_reference_index < section_set->upper_section_references.count; section_reference_index++)
				{
					render_shared_edge_section_reference *section_reference = section_set->upper_section_references.get_element(section_reference_index);

					section_reference->triangle_reference_indices.resize_fill(section_set->shared_edge_indices.count, NONE);

					for (long set_shared_edge_index = 0; set_shared_edge_index < section_set->shared_edge_indices.count; set_shared_edge_index++)
					{
						render_shared_edge const *shared_edge = region_adjacency->shared_edges.get_element(section_set->shared_edge_indices.element(set_shared_edge_index));
						long triangle_reference_index = find_first_triangle_reference_index_by_section(&shared_edge->adjacent_triangle_references, section_reference->section_index, true);

						match_assert(THIS_FILE, 4229, triangle_reference_index!=NONE);
						section_reference->triangle_reference_indices.element(set_shared_edge_index) = triangle_reference_index;
					}
				}
			}
		}
	}
}

void render_geometry::build_geometry_classifications()
{
	long first_section_index;

	if (node_relative)
	{
		progress_new("building geometry classifications");

		for (first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			render_section *section = sections.get_element(first_section_index);

			match_assert(THIS_FILE, 4254, section->geometry_classification==NONE);
			match_assert(THIS_FILE, 4255, section->vertex_info.rigid_node_index==0);

			section->geometry_classification = _geometry_classification_rigid;
		}

		progress_done();
	}
	else if (has_skinning)
	{
		array_template<unsigned long> visited_section_flags;

		progress_new("building geometry classifications");

		visited_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);
		long visited_section_count = 0;

		for (first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			if (!visited_section_flags.bit_vector_test_flag(first_section_index))
			{
				array_template<long> section_queue;
				long section_reference_index = 0;
				unsigned long geometry_classification_flags = 0;
				long geometry_classification;

				section_queue.new_element() = first_section_index;
				visited_section_flags.bit_vector_set_flag(first_section_index, true);
				visited_section_count++;

				while (section_reference_index < section_queue.count)
				{
					long section_index = section_queue.element(section_reference_index++);
					render_section const *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					progress_update(visited_section_count, sections.count);

					match_assert(THIS_FILE, 4294, visited_section_flags.bit_vector_test_flag(section_index));
					match_assert(THIS_FILE, 4295, visited_section_count<=sections.count);
					match_assert(THIS_FILE, 4296, c_section->geometry_classification>=0 && c_section->geometry_classification<NUMBER_OF_GEOMETRY_CLASSIFICATIONS);

					geometry_classification_flags |= FLAG(c_section->geometry_classification);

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

				geometry_classification = NONE;

				if (TEST_FLAG(geometry_classification_flags, _geometry_classification_skinned))
				{
					geometry_classification = _geometry_classification_skinned;
				}

				for (section_reference_index = 0; section_reference_index < section_queue.count; section_reference_index++)
				{
					long section_index = section_queue.element(section_reference_index);
					render_section *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					match_assert(THIS_FILE, 4334, section->geometry_classification==NONE);

					section->geometry_classification = MAX(c_section->geometry_classification, geometry_classification);

					if (section->geometry_classification == _geometry_classification_rigid)
					{
						section->vertex_info.rigid_node_index = c_section->most_influential_node_index;
					}
				}
			}
		}

		match_assert(THIS_FILE, 4347, visited_section_count==sections.count);

		progress_done();
	}
	else
	{
		progress_new("building geometry classifications");

		for (first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			render_section *section = sections.get_element(first_section_index);

			progress_update(first_section_index, sections.count);

			section->geometry_classification = _geometry_classification_world;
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

		progress_new("cleaning shadow-manifolds");

		visited_section_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(sections.count), 0);

		long visited_section_count = 0;

		for (long first_section_index = 0; first_section_index < sections.count; first_section_index++)
		{
			progress_update(first_section_index, sections.count);

			if (!visited_section_flags.bit_vector_test_flag(first_section_index))
			{
				// the sections that are connected with this one
				array_template<long> section_queue;
				long next_index = 0;
				bool valid_shadow_manifold = true;

				section_queue.new_element() = first_section_index;
				visited_section_flags.bit_vector_set_flag(first_section_index, true);
				visited_section_count++;

				while (next_index < section_queue.count)
				{
					long section_index = section_queue.element(next_index++);
					render_section const *section = sections.get_element(section_index);
					connected_section const *c_section = geometry->sections.get_element(section_index);

					progress_update(visited_section_count, sections.count);

					match_assert(THIS_FILE, 4413, visited_section_flags.bit_vector_test_flag(section_index));
					match_assert(THIS_FILE, 4414, visited_section_count<=sections.count);

					if (!TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
					{
						valid_shadow_manifold = false;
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
					for (long index = 0; index < section_queue.count; index++)
					{
						long section_index = section_queue.element(index);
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
						SET_FLAG(sections.element(first_section_index).flags, _render_section_invalid_shadow_manifold_bit, true);
					}
				}
			}
		}

		match_assert(THIS_FILE, 4477, visited_section_count==sections.count);

		progress_done();
	}
	else
	{
		progress_new("cleaning shadow-manifolds");

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);

			if (!TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
			{
				match_vassert(THIS_FILE, 4496, false, "found structure cluster with invalid shadow-manifold");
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

	match_assert(THIS_FILE, 4518, !status_test_flag(_render_geometry_status_merged_section_geometry_bit));
	match_assert(THIS_FILE, 4519, !TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit));

	for (long part_index = section->parts.count - 1; part_index >= 0; part_index--)
	{
		render_part *part = section->parts.get_element(part_index);

		if (geometry_part_type_is_shadow_casting(part->geometry_part_type))
		{
			switch (part->geometry_part_type)
			{
			case _geometry_part_type_opaque_shadow_only:
				delete_shadow_only_part(section_index, part_index);
				break;

			case _geometry_part_type_opaque_shadow_casting:
				part->geometry_part_type = _geometry_part_type_opaque_non_shadowing;
				break;

			default:
				match_unreachable(THIS_FILE, 4536);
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

	match_assert(THIS_FILE, 4559, !status_test_flag(_render_geometry_status_merged_section_geometry_bit));
	match_assert(THIS_FILE, 4560, part->geometry_part_type==_geometry_part_type_opaque_shadow_only);

	for (part2_index = part_index + 1; part2_index < section->parts.count; part2_index++)
	{
		render_part *part2 = section->parts.get_element(part2_index);

		if (part2->section_first_vertex_index != NONE)
		{
			part2->section_first_vertex_index -= part->vertex_count;
			match_assert(THIS_FILE, 4569, part2->section_first_vertex_index>=0);
		}

		if (part2->section_first_triangle_index != NONE)
		{
			part2->section_first_triangle_index -= part->triangle_count;
			match_assert(THIS_FILE, 4575, part2->section_first_triangle_index>=0);
		}

		if (part2->section_strip_start_index != NONE)
		{
			part2->section_strip_start_index -= part->strip_index_count;
			match_assert(THIS_FILE, 4581, part2->section_strip_start_index>=0);
		}

		if (part2->section_first_strip_segment_index != NONE)
		{
			part2->section_first_strip_segment_index -= part->strip_segment_count;
			match_assert(THIS_FILE, 4587, part2->section_first_strip_segment_index>=0);
		}
	}

	section->parts.delete_element(part_index);
}

bool render_geometry::section_shadow_manifold_is_closed(long section_index)
{
	render_section const *section = sections.get_element(section_index);
	bool closed = true;
	long part_index;
	long triangle_index;
	long edge;

	for (part_index = 0; closed && part_index < section->parts.count; part_index++)
	{
		render_part const *part = section->parts.get_element(part_index);

		if (geometry_part_type_is_shadow_casting(part->geometry_part_type))
		{
			for (triangle_index = 0; closed && triangle_index < part->triangles.count; triangle_index++)
			{
				render_triangle const *triangle = part->triangles.get_element(triangle_index);

				for (edge = 0; closed && edge < k_edges_per_triangle_count; edge++)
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
	long section_index;
	long edge_class;
	long edge_index;

	progress_new("building connected edge mappings");

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		for (edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
		{
			for (edge_index = 0; edge_index < section->manifold_edges[edge_class].count; edge_index++)
			{
				render_manifold_edge *edge = section->manifold_edges[edge_class].get_element(edge_index);
				connected_edge_render_mapping *edge_mapping = connected_edge_mappings.get_element(edge->connected_edge_index);
				long mapping_index = edge_mapping->manifold_edge_references.new_element_index();
				render_manifold_edge_reference *edge_reference = edge_mapping->manifold_edge_references.get_element(mapping_index);

				edge_reference->edge_class = edge_class;
				edge_reference->manifold_edge_index = edge_index;
				edge_reference->section_index = section_index;

				match_assert(THIS_FILE, 4660, edge->mapping_index==NONE);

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

	strcpy(error_strings[0], "");
	strcpy(error_strings[1], "");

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
		match_report_warning(THIS_FILE, 4716)(error_state, "*sections have open edges", "the following sections will not cast shadows because they contain open or unresolvable edges:\r\n%s", error_strings[0]);
	}

	if (strlen(error_strings[1]) > 0)
	{
		match_report_warning(THIS_FILE, 4724)(error_state, "*sections are connected to open sections", "the following sections will not cast shadows because they are connected to sections with open or unresolvable edges:\r\n%s", error_strings[1]);
	}
}

void render_geometry::clean_region_adjacencies()
{
	if (has_permutations)
	{
		array_template<long> forward_map_table;
		long new_region_adjacency_count = 0;
		long region_adjacency_index;

		forward_map_table.resize_fill(region_adjacencies.count, NONE);

		progress_new("cleaning section sets");

		for (region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
		{
			render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);

			progress_update(region_adjacency_index, region_adjacencies.count);

			for (long section_set_index = region_adjacency->shared_edge_section_sets.count - 1; section_set_index >= 0; section_set_index--)
			{
				render_shared_edge_section_set const *section_set = region_adjacency->shared_edge_section_sets.get_element(section_set_index);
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
					match_assert(THIS_FILE, 4799, has_valid_shadow_manifold!=has_invalid_shadow_manifold);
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
			progress_new("cleaning empty region-adjacencies");

			for (region_adjacency_index = region_adjacencies.count - 1; region_adjacency_index >= 0; region_adjacency_index--)
			{
				if (forward_map_table.element(region_adjacency_index) == NONE)
				{
					region_adjacencies.delete_element(region_adjacency_index);
				}
			}

			progress_done();

			progress_new("cleaning empty region-adjacencies");

			for (long region_index = 0; region_index < regions.count; region_index++)
			{
				render_region *region = regions.get_element(region_index);
				long index;

				progress_update(region_index, regions.count);

				for (index = region->lower_region_adjacency_indices.count - 1; index >= 0; index--)
				{
					if (forward_map_table.element(region->lower_region_adjacency_indices.element(index)) == NONE)
					{
						region->lower_region_adjacency_indices.delete_element(index);
					}
				}

				for (index = region->upper_region_adjacency_indices.count - 1; index >= 0; index--)
				{
					if (forward_map_table.element(region->upper_region_adjacency_indices.element(index)) == NONE)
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

void render_geometry::build_shared_edge_groups()
{
	progress_new("clearing section forward/backward shared edge counts");

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);

		progress_update(section_index, sections.count);

		match_assert(THIS_FILE, 4904, section->forward_shared_edge_count==NONE);
		match_assert(THIS_FILE, 4905, section->backward_shared_edge_count==NONE);
		section->forward_shared_edge_count = 0;
		section->backward_shared_edge_count = 0;
	}

	progress_done();

	if (!has_permutations)
	{
		progress_new("building region-adjacency first forward/backward edge indices");

		for (long region_index = 0; region_index < regions.count; region_index++)
		{
			render_region const *region = regions.get_element(region_index);
			long forward_shared_edge_count = 0;
			long backward_shared_edge_count = 0;
			long index;

			progress_update(region_index, regions.count);

			for (index = 0; index < region->lower_region_adjacency_indices.count; index++)
			{
				render_region_adjacency *region_adjacency = region_adjacencies.get_element(region->lower_region_adjacency_indices.element(index));

				match_assert(THIS_FILE, 4935, region_adjacency->upper_region_index==region_index);
				match_assert(THIS_FILE, 4936, region_adjacency->first_backward_shared_edge_index==NONE);
				region_adjacency->first_backward_shared_edge_index = backward_shared_edge_count;
				backward_shared_edge_count += region_adjacency->shared_edges.count;
			}

			for (index = 0; index < region->upper_region_adjacency_indices.count; index++)
			{
				render_region_adjacency *region_adjacency = region_adjacencies.get_element(region->upper_region_adjacency_indices.element(index));

				match_assert(THIS_FILE, 4947, region_adjacency->lower_region_index==region_index);
				match_assert(THIS_FILE, 4948, region_adjacency->first_forward_shared_edge_index==NONE);
				region_adjacency->first_forward_shared_edge_index = forward_shared_edge_count;
				forward_shared_edge_count += region_adjacency->shared_edges.count;
			}
		}

		progress_done();
	}

	progress_new("building shared edge groups");

	for (long region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
	{
		render_region_adjacency const *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
		long test;

		progress_update(region_adjacency_index, region_adjacencies.count);

		if (has_permutations)
		{
			for (long section_set_index = 0; section_set_index < region_adjacency->shared_edge_section_sets.count; section_set_index++)
			{
				render_shared_edge_section_set const *section_set = region_adjacency->shared_edge_section_sets.get_element(section_set_index);
				long index;

				for (index = 0; index < section_set->lower_section_references.count; index++)
				{
					render_shared_edge_section_reference const *section_reference = section_set->lower_section_references.get_element(index);

					test = add_shared_edge_group_to_section(section_reference->section_index, region_adjacency_index, section_set_index, index);
					match_assert(THIS_FILE, 4989, test==1);
				}

				for (index = 0; index < section_set->upper_section_references.count; index++)
				{
					render_shared_edge_section_reference const *section_reference = section_set->upper_section_references.get_element(index);

					test = add_shared_edge_group_to_section(section_reference->section_index, region_adjacency_index, section_set_index, index);
					match_assert(THIS_FILE, 5002, test==-1);
				}
			}
		}
		else
		{
			test = add_shared_edge_group_to_section(region_adjacency->lower_region_index, region_adjacency_index, NONE, NONE);
			match_assert(THIS_FILE, 5015, test==1);

			test = add_shared_edge_group_to_section(region_adjacency->upper_region_index, region_adjacency_index, NONE, NONE);
			match_assert(THIS_FILE, 5022, test==-1);
		}
	}

	progress_done();

	split_shared_edge_groups_by_subcluster();
	merge_open_edge_groups_into_shared_edge_groups();

	status_update(_render_geometry_status_built_shared_edge_groups_bit, true);
}

long render_geometry::add_shared_edge_group_to_section(long section_index, long region_adjacency_index, long shared_edge_section_set_index, long section_reference_index)
{
	render_region_adjacency const *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
	render_region const *lower_region = regions.get_element(region_adjacency->lower_region_index);
	render_region const *upper_region = regions.get_element(region_adjacency->upper_region_index);
	render_section *section = sections.get_element(section_index);
	render_shared_edge_group *shared_edge_group = NULL;
	long result = 0;

	if (geometry->check_index_reference_exists(&lower_region->section_indices, section_index))
	{
		shared_edge_group = section->forward_shared_edge_groups.get_new_element();
		shared_edge_group->first_shared_edge_offset = section->forward_shared_edge_count;

		if (has_permutations)
		{
			section->forward_shared_edge_count += region_adjacency->shared_edge_section_sets.element(shared_edge_section_set_index).shared_edge_indices.count;
		}
		else
		{
			section->forward_shared_edge_count += region_adjacency->shared_edges.count;
		}

		result = 1;
	}
	else if (geometry->check_index_reference_exists(&upper_region->section_indices, section_index))
	{
		shared_edge_group = section->backward_shared_edge_groups.get_new_element();
		shared_edge_group->first_shared_edge_offset = section->backward_shared_edge_count;

		if (has_permutations)
		{
			section->backward_shared_edge_count += region_adjacency->shared_edge_section_sets.element(shared_edge_section_set_index).shared_edge_indices.count;
		}
		else
		{
			section->backward_shared_edge_count += region_adjacency->shared_edges.count;
		}

		result = -1;
	}
	else
	{
		match_unreachable(THIS_FILE, 5089);
	}

	shared_edge_group->region_adjacency_index = region_adjacency_index;
	shared_edge_group->shared_edge_section_set_index = shared_edge_section_set_index;
	shared_edge_group->section_reference_index = section_reference_index;
	shared_edge_group->subcluster_index = NONE;

	return result;
}

void render_geometry::split_shared_edge_groups_by_subcluster()
{
	if (has_subclusters)
	{
		long region_adjacency_index;
		long section_index;

		progress_new("splitting shared edge groups by subcluster");

		for (region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
		{
			render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
			array_template<render_shared_edge_reference> forward_shared_edge_references;
			array_template<render_shared_edge_reference> backward_shared_edge_references;

			progress_update(region_adjacency_index, region_adjacencies.count);

			{
				render_section *section = sections.get_element(region_adjacency->lower_region_index);
				long found_index = NONE;
				long index;

				for (index = 0; index < section->forward_shared_edge_groups.count; index++)
				{
					if (section->forward_shared_edge_groups.element(index).region_adjacency_index == region_adjacency_index)
					{
						match_assert(THIS_FILE, 5135, found_index==NONE);
						found_index = index;
					}
				}

				match_assert(THIS_FILE, 5140, found_index!=NONE);
				split_shared_edge_group_by_subcluster(&section->forward_shared_edge_groups, found_index, 0, &region_adjacency->shared_edges, &forward_shared_edge_references);
			}

			{
				render_section *section = sections.get_element(region_adjacency->upper_region_index);
				long found_index = NONE;
				long index;

				for (index = 0; index < section->backward_shared_edge_groups.count; index++)
				{
					if (section->backward_shared_edge_groups.element(index).region_adjacency_index == region_adjacency_index)
					{
						match_assert(THIS_FILE, 5163, found_index==NONE);
						found_index = index;
					}
				}

				match_assert(THIS_FILE, 5168, found_index!=NONE);
				split_shared_edge_group_by_subcluster(&section->backward_shared_edge_groups, found_index, 1, &region_adjacency->shared_edges, &backward_shared_edge_references);
			}

			{
				array_template<long> forward_map_table;
				array_template<long> backward_map_table;
				long index;

				forward_map_table.resize_fill(region_adjacency->shared_edges.count, NONE);
				backward_map_table.resize_fill(region_adjacency->shared_edges.count, NONE);

				for (index = 0; index < region_adjacency->shared_edges.count; index++)
				{
					render_shared_edge_reference const *forward_shared_edge_reference = forward_shared_edge_references.get_element(index);
					render_shared_edge_reference const *backward_shared_edge_reference = backward_shared_edge_references.get_element(index);

					forward_map_table.element(forward_shared_edge_reference->shared_edge_index) = index;
					backward_map_table.element(backward_shared_edge_reference->shared_edge_index) = index;
				}

				for (index = 0; index < region_adjacency->shared_edges.count; index++)
				{
					render_shared_edge *shared_edge = region_adjacency->shared_edges.get_element(index);
					long forward_shared_edge_index = forward_map_table.element(index);
					long backward_shared_edge_index = backward_map_table.element(index);

					shared_edge->backward_shared_edge_index = region_adjacency->first_backward_shared_edge_index + backward_shared_edge_index;
					shared_edge->forward_shared_edge_index = region_adjacency->first_forward_shared_edge_index + forward_shared_edge_index;
				}
			}
		}

		progress_done();
		progress_new("splitting open edge groups by subcluster");

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			if (section->open_edges.count > 0)
			{
				array_template<render_shared_edge_reference> shared_edge_references;
				render_shared_edge_group *open_edge_group = section->open_edge_groups.get_new_element();

				progress_update(section_index, sections.count);

				open_edge_group->region_adjacency_index = NONE;
				open_edge_group->shared_edge_section_set_index = NONE;
				open_edge_group->section_reference_index = NONE;
				open_edge_group->subcluster_index = NONE;
				open_edge_group->first_shared_edge_offset = section->forward_shared_edge_count;

				split_shared_edge_group_by_subcluster(&section->open_edge_groups, 0, 0, &section->open_edges, &shared_edge_references);
			}
		}

		progress_done();
		progress_new("re-sorting shared edge groups");

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);

			section->forward_shared_edge_groups.sort(compare_shared_edge_groups_by_region_adjacency_and_subcluster, this);
			section->backward_shared_edge_groups.sort(compare_shared_edge_groups_by_region_adjacency_and_subcluster, this);
		}

		progress_done();
	}
}

void render_geometry::split_shared_edge_group_by_subcluster(array_template<render_shared_edge_group> *shared_edge_groups, long shared_edge_group_index, long triangle_reference_index, array_template<render_shared_edge> const *shared_edges, array_template<render_shared_edge_reference> *out_shared_edge_references)
{
	render_shared_edge_group *shared_edge_group;
	long index;

	match_assert(THIS_FILE, 5279, shared_edge_groups);
	match_assert(THIS_FILE, 5280, shared_edges);
	match_assert(THIS_FILE, 5281, out_shared_edge_references && out_shared_edge_references->count==0);

	out_shared_edge_references->resize_fill(shared_edges->count, NONE);

	for (index = 0; index < shared_edges->count; index++)
	{
		render_shared_edge_reference *shared_edge_reference = out_shared_edge_references->get_element(index);
		render_shared_edge const *shared_edge = shared_edges->get_element(index);
		render_triangle_reference const *triangle_reference = shared_edge->adjacent_triangle_references.get_element(triangle_reference_index);
		render_triangle const *triangle = get_triangle_from_triangle_reference_const(triangle_reference);

		shared_edge_reference->subcluster_index = triangle->subcluster_index;
		shared_edge_reference->shared_edge_index = index;
	}

	out_shared_edge_references->sort(compare_shared_edge_references_by_subcluster_and_index, this);
	shared_edge_group = NULL;

	for (index = 0; index < shared_edges->count; index++)
	{
		render_shared_edge_reference const *shared_edge_reference = out_shared_edge_references->get_element(index);
		render_shared_edge const *shared_edge = shared_edges->get_element(shared_edge_reference->shared_edge_index);
		long shared_edge_index = shared_edge_reference->shared_edge_index;
		long subcluster_index = shared_edge_reference->subcluster_index;

		if (!shared_edge_group)
		{
			shared_edge_group = shared_edge_groups->get_element(shared_edge_group_index);
			shared_edge_group->subcluster_index = subcluster_index;
		}

		if (subcluster_index != shared_edge_group->subcluster_index)
		{
			render_shared_edge_group const *original_shared_edge_group;

			shared_edge_group = shared_edge_groups->get_new_element();
			original_shared_edge_group = shared_edge_groups->get_element(shared_edge_group_index);
			shared_edge_group->region_adjacency_index = original_shared_edge_group->region_adjacency_index;
			shared_edge_group->shared_edge_section_set_index = original_shared_edge_group->shared_edge_section_set_index;
			shared_edge_group->section_reference_index = original_shared_edge_group->section_reference_index;
			shared_edge_group->subcluster_index = subcluster_index;
			shared_edge_group->first_shared_edge_offset = original_shared_edge_group->first_shared_edge_offset + index;
		}

		shared_edge_group->shared_edge_indices.new_element() = shared_edge_index;
	}
}

void render_geometry::merge_open_edge_groups_into_shared_edge_groups()
{
	if (has_open_edges)
	{
		progress_new("merging open edge groups into shared edge groups");

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);
			long shared_edge_offset = section->forward_shared_edge_count;

			progress_update(section_index, sections.count);

			for (long open_edge_group_index = 0; open_edge_group_index < section->open_edge_groups.count; open_edge_group_index++)
			{
				render_shared_edge_group const *open_edge_group = section->open_edge_groups.get_element(open_edge_group_index);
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
			match_assert(THIS_FILE, 5380, section->forward_shared_edge_count==shared_edge_offset);

			section->open_edge_groups.clear();
		}

		progress_done();
	}
}

void render_geometry::merge_section_geometry()
{
	long section_index;

	progress_new("merging section geometry");

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);
		long part_index;

		progress_update(section_index, sections.count);

		section->shadow_casting_vertex_count = 0;
		section->shadow_casting_triangle_count = 0;
		section->shadow_casting_rigid_triangle_count = 0;
		section->shadow_casting_part_count = 0;
		section->opaque_vertex_count = 0;
		section->opaque_part_count = 0;

		for (part_index = 0; part_index < section->parts.count; part_index++)
		{
			render_part *part = section->parts.get_element(part_index);
			connected_material const *c_material = geometry->materials.get_element(part->connected_material_index);
			long index;

			match_assert(THIS_FILE, 5419, part->section_first_vertex_index!=NONE);
			match_assert(THIS_FILE, 5420, part->section_first_triangle_index!=NONE);
			match_assert(THIS_FILE, 5421, part->section_strip_start_index!=NONE);

			if (geometry_part_type_is_shadow_casting(part->geometry_part_type) && TEST_FLAG(section->flags, _render_section_valid_shadow_manifold_bit))
			{
				section->shadow_casting_vertex_count += part->vertex_count;
				section->shadow_casting_triangle_count += part->triangle_count;
				section->shadow_casting_part_count++;

				for (index = 0; index < part->triangles.count; index++)
				{
					if (part->triangles.element(index).rigid_node_index != NONE)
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

			for (index = 0; index < part->strip_indices.count; index++)
			{
				long strip_index = part->strip_indices.element(index);
				long triangle_designator = part->strip_triangle_designators.element(index);

				part->strip_indices.element(index) = strip_index + part->section_first_vertex_index;

				if (triangle_designator != NONE)
				{
					part->strip_triangle_designators.element(index) = triangle_designator + part->section_first_triangle_index;
				}
			}

			for (index = 0; index < part->triangles.count; index++)
			{
				render_triangle *triangle = part->triangles.get_element(index);

				triangle->vertex_indices[0] += part->section_first_vertex_index;
				triangle->vertex_indices[1] += part->section_first_vertex_index;
				triangle->vertex_indices[2] += part->section_first_vertex_index;
				triangle->strip_start_index += part->section_strip_start_index;

				if (triangle->implicit_edge_triangle_index != NONE)
				{
					triangle->implicit_edge_triangle_index += part->section_first_triangle_index;
				}
			}

			part->vertex_info.max_nodes_per_vertex = 0;

			for (index = 0; index < part->vertices.count; index++)
			{
				render_vertex const *vertex = part->vertices.get_element(index);
				long node_number;

				for (node_number = 0; node_number < MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX && vertex->node_indices[node_number] != NONE; node_number++)
				{
					part->vertex_info.max_nodes_per_vertex = MAX(node_number + 1, part->vertex_info.max_nodes_per_vertex);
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
			section->strip_indices.append(&part->strip_indices);
			section->strip_triangle_designators.append(&part->strip_triangle_designators);

			part->vertices.clear();
			part->triangles.clear();
			part->strip_indices.clear();
			part->strip_triangle_designators.clear();
		}
	}

	progress_done();
	remap_everything();
	status_update(_render_geometry_status_merged_section_geometry_bit, true);
}

void render_geometry::remap_everything()
{
	long connected_vertex_index;
	long connected_triangle_index;
	long section_index;
	long region_adjacency_index;
	long open_edge_section_index;

	progress_new("remapping connected vertices");

	for (connected_vertex_index = 0; connected_vertex_index < geometry->vertices.count; connected_vertex_index++)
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

	progress_new("remapping connected triangles");

	for (connected_triangle_index = 0; connected_triangle_index < geometry->triangles.count; connected_triangle_index++)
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

	progress_new("remapping manifold edge triangles");

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section *section = sections.get_element(section_index);
		long edge_class;

		progress_update(section_index, sections.count);

		for (edge_class = 0; edge_class < NUMBER_OF_RENDER_MANIFOLD_EDGE_CLASSES; edge_class++)
		{
			long edge_index;

			for (edge_index = 0; edge_index < section->manifold_edges[edge_class].count; edge_index++)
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

	progress_new("remapping region-adjacency shared edge triangles");

	for (region_adjacency_index = 0; region_adjacency_index < region_adjacencies.count; region_adjacency_index++)
	{
		render_region_adjacency *region_adjacency = region_adjacencies.get_element(region_adjacency_index);
		long shared_edge_index;

		progress_update(region_adjacency_index, region_adjacencies.count);

		for (shared_edge_index = 0; shared_edge_index < region_adjacency->shared_edges.count; shared_edge_index++)
		{
			render_shared_edge *shared_edge = region_adjacency->shared_edges.get_element(shared_edge_index);
			long i;

			for (i = 0; i < shared_edge->adjacent_triangle_references.count; i++)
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

	progress_new("remapping section open edge triangles");

	for (open_edge_section_index = 0; open_edge_section_index < sections.count; open_edge_section_index++)
	{
		render_section *section = sections.get_element(open_edge_section_index);
		long open_edge_index;

		progress_update(open_edge_section_index, sections.count);

		for (open_edge_index = 0; open_edge_index < section->open_edges.count; open_edge_index++)
		{
			render_shared_edge *open_edge = section->open_edges.get_element(open_edge_index);
			render_triangle_reference *triangle_reference = open_edge->adjacent_triangle_references.get_element(0);
			connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
			render_section const *triangle_section = sections.get_element(c_triangle->section_index);
			render_part const *part = triangle_section->parts.get_element(triangle_reference->part_index);

			match_assert(THIS_FILE, 5698, open_edge->adjacent_triangle_references.count==1);

			triangle_reference->triangle_designator += part->section_first_triangle_index;
		}
	}

	progress_done();
}

void render_geometry::build_points()
{
	if (has_points)
	{
		long section_index;

		progress_new("building render points");

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);
			long index;

			progress_update(section_index, sections.count);

			{
				array_template<long> inverse_map_table;
				array_template<long> forward_map_table;
				array_template<long> temp_connected_point_indices;
				render_point *current_point;

				section->opaque_point_count = 0;
				temp_connected_point_indices.resize_fill(section->vertices.count, NONE);

				for (index = 0; index < section->vertices.count; index++)
				{
					render_vertex const *vertex = section->vertices.get_element(index);
					connected_vertex const *c_vertex = geometry->vertices.get_element(vertex->connected_vertex_designator & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK);

					temp_connected_point_indices.element(index) = c_vertex->point_index;
				}

				temp_connected_point_indices.map_sort(compare_long_indices, this, &inverse_map_table, &forward_map_table);
				current_point = NULL;

				for (index = 0; index < section->vertices.count; index++)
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
						connected_vertex_render_mapping const *vertex_mapping = connected_vertex_mappings.get_element(vertex->connected_vertex_designator & CONNECTED_VERTEX_DESIGNATOR_INDEX_MASK);
						render_part const *part = section->parts.get_element(vertex_mapping->part_index);

						if (geometry_part_type_is_opaque(part->geometry_part_type))
						{
							current_point->opaque = true;
						}
					}
				}

				if (has_skinning)
				{
					for (index = 0; index < section->points.count; index++)
					{
						render_point *point = section->points.get_element(index);
						render_vertex const *vertex = section->vertices.get_element(point->vertex_indices.element(0));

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

				for (index = 0; index < section->points.count; index++)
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

				for (index = 0; index < section->points.count; index++)
				{
					render_point const *point = section->points.get_element(index);
					long vertex_number;

					for (vertex_number = 0; vertex_number < point->vertex_indices.count; vertex_number++)
					{
						render_vertex *vertex = section->vertices.get_element(point->vertex_indices.element(vertex_number));

						match_assert(THIS_FILE, 5871, vertex->section_point_index==NONE);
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
					long point_index;

					for (point_index = 0; point_index < section->opaque_point_count; point_index++)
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
	progress_new("building rigid plane groups");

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

					new_rigid_plane_group->first_triangle_index = part->section_first_triangle_index + triangle_index;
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
		long section_index;

		progress_new("building dsq info");

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);

			progress_update(section_index, sections.count);
		}

		progress_done();
	}

	status_update(_render_geometry_status_built_dsq_info_bit, has_dsq_info);
}

void render_geometry::build_strip_segments_and_subclusters()
{
	if (has_subclusters)
	{
		long section_index;

		match_assert(THIS_FILE, 6358, builder);

		progress_new("building strip segments and subclusters");

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section *section = sections.get_element(section_index);
			long subcluster_count = 1;
			long subcluster_index;

			progress_update(section_index, sections.count);

			if (section_index != builder->sky_section_index)
			{
				subcluster_count = builder->clusters.element(section_index).subclusters.count;
			}

			section->subclusters.resize_fill(subcluster_count, NONE);

			for (subcluster_index = 0; subcluster_index < section->subclusters.count; subcluster_index++)
			{
				section->subclusters.element(subcluster_index).explicit_edge_count = 0;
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
	long part_index;
	render_strip_segment *strip_segment;

	for (part_index = 0; part_index < section->parts.count; part_index++)
	{
		render_part *part = section->parts.get_element(part_index);
		long current_subcluster_index = NONE;
		long part_triangle_index;

		part->section_first_strip_segment_index = section->strip_segments.count;
		part->strip_segment_count = 0;

		for (part_triangle_index = 0; part_triangle_index < part->triangle_count; part_triangle_index++)
		{
			long triangle_index = part->section_first_triangle_index + part_triangle_index;
			render_triangle const *triangle = section->triangles.get_element(triangle_index);

			match_assert(THIS_FILE, 6421, triangle->subcluster_index!=NONE);

			if (triangle->subcluster_index != current_subcluster_index)
			{
				long strip_segment_index = section->strip_segments.new_element_index();
				render_subcluster *subcluster;

				strip_segment = section->strip_segments.get_element(strip_segment_index);
				subcluster = section->subclusters.get_element(triangle->subcluster_index);

				strip_segment->section_triangle_index = triangle_index;
				strip_segment->strip_start_index = part_triangle_index == 0 ? part->section_strip_start_index : triangle->strip_start_index;
				strip_segment->part_index = part_index;

				subcluster->strip_segment_indices.new_element() = strip_segment_index;
				current_subcluster_index = triangle->subcluster_index;
				part->strip_segment_count++;
			}
		}
	}

	strip_segment = section->strip_segments.get_new_element();
	strip_segment->strip_start_index = section->strip_indices.count;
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

void render_geometry::build_section_subcluster_boundaries(long section_index)
{
	render_section *section = sections.get_element(section_index);
	render_subcluster_boundary *subcluster_boundary = NULL;

	for (long explicit_edge_index = 0; explicit_edge_index < section->explicit_edges.count; explicit_edge_index++)
	{
		render_explicit_edge const *explicit_edge = section->explicit_edges.get_element(explicit_edge_index);

		if (explicit_edge->subcluster_index != NONE)
		{
			render_subcluster *subcluster = section->subclusters.get_element(explicit_edge->subcluster_index);

			if (subcluster->first_explicit_edge_index == NONE)
			{
				subcluster->first_explicit_edge_index = explicit_edge_index;
			}

			subcluster->explicit_edge_count++;
		}
		else
		{
			render_triangle const *lower_triangle = section->triangles.get_element(explicit_edge->triangle_indices[0]);
			render_triangle const *upper_triangle = section->triangles.get_element(explicit_edge->triangle_indices[1]);

			match_assert(THIS_FILE, 6514, lower_triangle->subcluster_index<=upper_triangle->subcluster_index);

			if (!subcluster_boundary ||
				subcluster_boundary->lower_subcluster_index != lower_triangle->subcluster_index ||
				subcluster_boundary->upper_subcluster_index != upper_triangle->subcluster_index)
			{
				render_subcluster_boundary *new_subcluster_boundary = section->subcluster_boundaries.get_new_element();

				new_subcluster_boundary->lower_subcluster_index = lower_triangle->subcluster_index;
				new_subcluster_boundary->upper_subcluster_index = upper_triangle->subcluster_index;
				new_subcluster_boundary->first_explicit_edge_index = explicit_edge_index;
				new_subcluster_boundary->explicit_edge_count = 0;
				subcluster_boundary = new_subcluster_boundary;
			}

			subcluster_boundary->explicit_edge_count++;
		}
	}
}

void render_geometry::section_pair_set_flag(array_template<unsigned long> *bitvector, long section_index1, long section_index2, bool value) const
{
	long lower_section_index = MIN(section_index1, section_index2);
	long upper_section_index = MAX(section_index1, section_index2);
	long pair_index = upper_section_index * (upper_section_index - 1) / 2 + lower_section_index;

	match_assert(THIS_FILE, 6549, bitvector);

	bitvector->bit_vector_set_flag(pair_index, value);
}

void render_geometry::status_update(long new_status_flag, bool performed)
{
	long status_bit;

	match_assert(THIS_FILE, 6574, geometry);
	match_assert(THIS_FILE, 6575, new_status_flag>=0 && new_status_flag<NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS);

	for (status_bit = 0; status_bit < NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS; status_bit++)
	{
		if (status_bit < new_status_flag)
		{
			match_assert(THIS_FILE, 6581, TEST_FLAG(status_flags, status_bit));
		}
		else
		{
			match_assert(THIS_FILE, 6585, !TEST_FLAG(status_flags, status_bit));
		}
	}

	status_flags |= FLAG(new_status_flag);

	if (performed)
	{
		assert_geometry_is_valid();
	}
}

bool render_geometry::status_test_flag(long status_bit) const
{
	match_assert(THIS_FILE, 6602, geometry);

	return TEST_FLAG(status_flags, status_bit);
}

long render_geometry::get_or_add_new_region_adjacency_index(long lower_region_index, long upper_region_index)
{
	render_region *lower_region = regions.get_element(lower_region_index);
	long result = NONE;

	match_assert(THIS_FILE, 6615, 0<=lower_region_index && lower_region_index<upper_region_index && upper_region_index<regions.count);

	for (long index = 0; index < lower_region->upper_region_adjacency_indices.count; index++)
	{
		long region_adjacency_index = lower_region->upper_region_adjacency_indices.element(index);
		render_region_adjacency const *region_adjacency = region_adjacencies.get_element(region_adjacency_index);

		match_assert(THIS_FILE, 6622, region_adjacency->lower_region_index==lower_region_index);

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
	long section_index;

	match_assert(THIS_FILE, 6660, geometry);
	match_assert(THIS_FILE, 6661, LOD_index>=0 && LOD_index<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	if (has_LODs)
	{
		section_index = permutation->LOD_section_indices[LOD_index];
	}
	else
	{
		section_index = permutation->section_indices.element(0);
	}

	match_assert(THIS_FILE, 6674, geometry->sections.is_valid_index(section_index));

	return section_index;
}

long render_geometry::find_first_triangle_reference_index_by_section(array_template<render_triangle_reference> const *triangle_references, long section_index, bool assert_if_duplicate) const
{
	long found_index = NONE;
	long triangle_reference_index;

	match_assert(THIS_FILE, 6737, triangle_references);
	match_assert(THIS_FILE, 6738, geometry && geometry->sections.is_valid_index(section_index));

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
				match_assert(THIS_FILE, 6753, !assert_if_duplicate);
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
	long part_type;

	match_assert(THIS_FILE, 6772, TEST_FLAG(connected_material_flags, _connected_material_render_bit));

	if (TEST_FLAG(connected_material_flags, _connected_material_render_shadow_casting_bit))
	{
		match_assert(THIS_FILE, 6776, !TEST_FLAG(connected_material_flags, _connected_material_render_transparent_bit));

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
		match_assert(THIS_FILE, 6790, TEST_FLAG(connected_material_flags, _connected_material_render_visible_bit));

		part_type = _geometry_part_type_transparent;
	}
	else
	{
		match_assert(THIS_FILE, 6798, TEST_FLAG(connected_material_flags, _connected_material_render_visible_bit));

		part_type = _geometry_part_type_opaque_non_shadowing;
	}

	return part_type;
}

render_triangle const *render_geometry::get_triangle_const(render_section const *section, render_part const *part, long triangle_index, bool part_relative) const
{
	render_triangle const *triangle;

	if (status_test_flag(_render_geometry_status_merged_section_geometry_bit))
	{
		if (part_relative)
		{
			match_assert(THIS_FILE, 6848, part);
			match_assert(THIS_FILE, 6849, part->section_first_triangle_index!=NONE);

			triangle_index += part->section_first_triangle_index;
		}

		match_assert(THIS_FILE, 6853, section);

		triangle = section->triangles.get_element(triangle_index);
	}
	else
	{
		match_assert(THIS_FILE, 6858, part);

		triangle = part->triangles.get_element(triangle_index);
	}

	match_assert(THIS_FILE, 6862, triangle);

	return triangle;
}

render_triangle const *render_geometry::get_triangle_from_triangle_reference_const(render_triangle_reference const *triangle_reference)
{
	match_assert(THIS_FILE, 6930, triangle_reference);
	match_assert(THIS_FILE, 6931, geometry);

	connected_triangle const *c_triangle = geometry->triangles.get_element(triangle_reference->connected_triangle_index);
	render_section const *section = sections.get_element(c_triangle->section_index);
	render_part const *part = section->parts.get_element(triangle_reference->part_index);
	long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_reference->triangle_designator);

	return get_triangle_const(section, part, triangle_index, false);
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
	case STRUCTURE_BSP_TAG:
		maximum_region_count = 512;
		maximum_permutation_count = 1;
		maximum_section_count = 512;
		maximum_node_count = 0;
		break;

	case RENDER_MODEL_DEFINITION_TAG:
		maximum_region_count = 16;
		maximum_permutation_count = 32;
		maximum_section_count = 3072;
		maximum_node_count = 255;
		break;

	default:
		match_unreachable(THIS_FILE, 6972);
	}

	if (geometry->regions.count > maximum_region_count && maximum_region_count != NONE)
	{
		error(_error_silent, "### ERROR too many regions (count=%d, max=%d)", geometry->regions.count, maximum_region_count);
		valid = false;
	}

	if (sections.count > maximum_section_count && maximum_section_count != NONE)
	{
		error(_error_silent, "### ERROR too many sections (count=%d, max=%d)", sections.count, maximum_section_count);
		valid = false;
	}

	for (region_index = 0; valid && region_index < geometry->regions.count; region_index++)
	{
		connected_region const *c_region = geometry->regions.get_element(region_index);

		if (c_region->permutations.count > maximum_permutation_count && maximum_permutation_count != NONE)
		{
			/* an original bug: the name of the region is missing */
			error(_error_silent, "### ERROR region '%s' has too many permutations (count=%d, max=%d)", c_region->permutations.count, maximum_permutation_count);
			valid = false;
		}
	}

	if (geometry->nodes.count > maximum_node_count && maximum_node_count != NONE)
	{
		error(_error_silent, "### ERROR too many nodes (count=%d, max=%d)", geometry->nodes.count, maximum_node_count);
		valid = false;
	}

	return valid;
}

bool render_geometry::valid_for_tag(unsigned long tag_group) const
{
	bool valid = true;

	match_assert(THIS_FILE, 7032, status_flags==(FLAG(NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS) - 1));

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		if (!section_valid_for_tag(section_index, tag_group))
		{
			valid = false;
		}
	}

	if (materials.count > MAXIMUM_MATERIALS_PER_RENDER_GEOMETRY)
	{
		error(_error_silent, "### ERROR too many renderable materials (count=%d, max=%d)", materials.count, MAXIMUM_MATERIALS_PER_RENDER_GEOMETRY);
		valid = false;
	}

	if (marker_groups.count > MAXIMUM_MARKER_GROUPS_PER_RENDER_GEOMETRY)
	{
		error(_error_silent, "### ERROR too many marker groups (count=%d, max=%d)", marker_groups.count, MAXIMUM_MARKER_GROUPS_PER_RENDER_GEOMETRY);
		valid = false;
	}

	for (long marker_group_index = 0; marker_group_index < marker_groups.count; marker_group_index++)
	{
		render_marker_group const *marker_group = marker_groups.get_element(marker_group_index);

		if (marker_group->markers.count > MAXIMUM_MARKERS_PER_RENDER_MARKER_GROUP)
		{
			error(_error_silent, "### ERROR marker group '%s' has too many marker groups (count= %d, max= %d)", marker_group->name, marker_group->markers.count, MAXIMUM_MARKERS_PER_RENDER_MARKER_GROUP);
			valid = false;
		}
	}

	return valid;
}

bool render_geometry::section_valid_for_tag(long section_index, unsigned long tag_group) const
{
	render_section const *section = sections.get_element(section_index);
	connected_section const *c_section = geometry->sections.get_element(section_index);
	bool valid = true;

	if (section->vertices.count > MAXIMUM_VERTICES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many vertices (count=%d, max=%d)", c_section->name, section->vertices.count, MAXIMUM_VERTICES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->triangles.count > MAXIMUM_TRIANGLES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many triangles (count=%d, max=%d)", c_section->name, section->triangles.count, MAXIMUM_TRIANGLES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->strip_indices.count > MAXIMUM_STRIP_INDICES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many strip indices (count=%d, max=%d)", c_section->name, section->strip_indices.count, MAXIMUM_STRIP_INDICES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->strip_segments.count > MAXIMUM_STRIP_SEGMENTS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many strip segments (count=%d, max=%d)", c_section->name, section->strip_segments.count, MAXIMUM_STRIP_SEGMENTS_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->strip_segment_references.count > MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many strip segment references (count=%d, max=%d)", c_section->name, section->strip_segment_references.count, MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->explicit_edges.count > MAXIMUM_EXPLICIT_EDGES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many explicit edges (count=%d, max=%d)", c_section->name, section->explicit_edges.count, MAXIMUM_EXPLICIT_EDGES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->forward_shared_edge_groups.count > MAXIMUM_FORWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many forward shared edge groups (count=%d, max=%d)", c_section->name, section->forward_shared_edge_groups.count, MAXIMUM_FORWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->forward_shared_edge_count > MAXIMUM_FORWARD_SHARED_EDGES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many forward shared edges (count=%d, max=%d)", c_section->name, section->forward_shared_edge_count, MAXIMUM_FORWARD_SHARED_EDGES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->backward_shared_edge_groups.count > MAXIMUM_BACKWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many backward shared edge groups (count=%d, max=%d)", c_section->name, section->backward_shared_edge_groups.count, MAXIMUM_BACKWARD_SHARED_EDGE_GROUPS_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->backward_shared_edge_count > MAXIMUM_BACKWARD_SHARED_EDGES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many backward shared edges (count=%d, max=%d)", c_section->name, section->backward_shared_edge_count, MAXIMUM_BACKWARD_SHARED_EDGES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->subclusters.count > MAXIMUM_SUBCLUSTERS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many subclusters (count=%d, max=%d)", c_section->name, section->subclusters.count, MAXIMUM_SUBCLUSTERS_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->subcluster_boundaries.count > MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many subcluster boundaries (count=%d, max=%d)", c_section->name, section->subcluster_boundaries.count, MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->rigid_plane_groups.count > MAXIMUM_RIGID_PLANE_GROUPS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many rigid plane groups (count=%d, max=%d)", c_section->name, section->rigid_plane_groups.count, MAXIMUM_RIGID_PLANE_GROUPS_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->dsq_info.dsq_vertices.count > MAXIMUM_DSQ_VERTICES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many DSQ vertices (count=%d, max=%d)", c_section->name, section->dsq_info.dsq_vertices.count, MAXIMUM_DSQ_VERTICES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->dsq_info.dsq_strip_indices.count > MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many DSQ strip indices (count=%d, max=%d)", c_section->name, section->dsq_info.dsq_strip_indices.count, MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->dsq_info.dsq_silhouette_quads.count > MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many DSQ silhouette quads (count=%d, max=%d)", c_section->name, section->dsq_info.dsq_silhouette_quads.count, MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_SECTION);
		valid = false;
	}

	if (section->parts.count > MAXIMUM_PARTS_PER_RENDER_SECTION)
	{
		error(_error_silent, "### ERROR section '%s' has too many parts (count=%d, max=%d)", c_section->name, section->parts.count, MAXIMUM_PARTS_PER_RENDER_SECTION);
		valid = false;
	}

	return valid;
}

void render_geometry::tag_set_char(char *dest, long value, long range) const
{
	match_assert(THIS_FILE, 7287, value==NONE || (value>=0 && value<MIN(range, CHAR_MAX + 1)));
	match_assert(THIS_FILE, 7288, dest);

	*dest = (char)value;
}

void render_geometry::tag_set_byte(byte *dest, long value, long range) const
{
	match_assert(THIS_FILE, 7298, value>=0 && value<MIN(range, UNSIGNED_CHAR_MAX + 1));
	match_assert(THIS_FILE, 7299, dest);

	*dest = (byte)value;
}

void render_geometry::tag_set_word(word *dest, long value, long range) const
{
	match_assert(THIS_FILE, 7309, value>=0 && value<MIN(range, UNSIGNED_SHORT_MAX + 1));
	match_assert(THIS_FILE, 7310, dest);

	*dest = (word)value;
}

void render_geometry::tag_set_short(short *dest, long value, long range) const
{
	match_assert(THIS_FILE, 7320, value==NONE || (value>=0 && value<MIN(range, SHORT_MAX + 1)));
	match_assert(THIS_FILE, 7321, dest);

	*dest = (short)value;
}

void render_geometry::tag_set_long(long *dest, long value, long range, bool allow_none) const
{
	match_assert(THIS_FILE, 7332, (allow_none && value==NONE) || (value>=0 && value<range));
	match_assert(THIS_FILE, 7333, dest);

	*dest = value;
}

void render_geometry::print_section_diagnostics() const
{
	long section_index;

	printf(
		"\r\n"
		"render section diagnostics:\r\n"
		"-----------------------------------------------------------------------------\r\n"
		"section materials points vertices triangles strip manifold  implicit explicit\r\n");

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *section = sections.get_element(section_index);
		connected_section const *c_section = geometry->sections.get_element(section_index);
		connected_region const *c_region = geometry->regions.get_element(c_section->region_index);
		connected_permutation const *c_permutation = c_region->permutations.get_element(c_section->permutation_index);
		long section_possible_implicit_edge_count = 0;
		long triangle_index;
		long section_actual_implicit_edge_count = 0;
		long edge_index;

		for (triangle_index = 0; triangle_index < section->triangles.count; triangle_index++)
		{
			render_triangle const *triangle = section->triangles.get_element(triangle_index);

			if (triangle->implicit_edge_triangle_index != NONE)
			{
				section_actual_implicit_edge_count++;
			}
		}

		for (edge_index = 0; edge_index < section->manifold_edges[_render_manifold_edge_class_shadow].count; edge_index++)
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

					match_assert(THIS_FILE, 7431, triangle_edge1>=0 && triangle_edge1<k_edges_per_triangle_count);
					match_assert(THIS_FILE, 7432, triangle_edge2>=0 && triangle_edge2<k_edges_per_triangle_count);

					if (triangle1->subcluster_index == triangle2->subcluster_index)
					{
						long connected_triangle_index1 = triangle1->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
						long connected_triangle_index2 = triangle2->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
						connected_triangle const *c_triangle1 = geometry->triangles.get_element(connected_triangle_index1);
						connected_triangle const *c_triangle2 = geometry->triangles.get_element(connected_triangle_index2);

						if (c_triangle1->plane_designator != c_triangle2->plane_designator)
						{
							section_possible_implicit_edge_count++;
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 7464, section_actual_implicit_edge_count<=section_possible_implicit_edge_count);

		printf(
			"%7d %9d %6d %8d %9d %5d %8d %4d/%4d %8d\r\n",
			section_index,
			section->parts.count,
			section->points.count,
			section->vertices.count,
			section->triangles.count,
			section->strip_indices.count,
			section->manifold_edges[_render_manifold_edge_class_shadow].count,
			section_actual_implicit_edge_count,
			section_possible_implicit_edge_count,
			section->explicit_edges.count);
	}

	printf("\r\n");

	if (has_skinning)
	{
		long rigid_triangle_count = 0;
		long soft_triangle_count = 0;

		long triangle_count;
		long section_index;

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *section = sections.get_element(section_index);
			long triangle_index;

			for (triangle_index = 0; triangle_index < section->triangles.count; triangle_index++)
			{
				render_triangle const *triangle = section->triangles.get_element(triangle_index);
				long rigid_node_index = NONE;
				long i;

				for (i = 0; i < k_vertices_per_triangle_count; i++)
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

				match_assert(THIS_FILE, 7530, rigid_node_index==triangle->rigid_node_index);
			}
		}

		triangle_count = soft_triangle_count + rigid_triangle_count;

		if (triangle_count > 0)
		{
			printf("%d soft triangles, %d rigid triangles (%.2f%%)\r\n", soft_triangle_count, rigid_triangle_count, rigid_triangle_count * 100.0f / (real)triangle_count);
			printf("%d planes (%.2f%% of triangles)\r\n", geometry->planes.count, geometry->planes.count * 100.0f / (real)triangle_count);
		}
	}
}

bool render_geometry::compare_parts_by_type_and_connected_material(render_part const *part1, render_part const *part2, void const *data)
{
	if (part1->geometry_part_type > part2->geometry_part_type)
	{
		return true;
	}
	else if (part1->geometry_part_type < part2->geometry_part_type)
	{
		return false;
	}
	else if (part1->connected_material_index > part2->connected_material_index)
	{
		return true;
	}
	else if (part1->connected_material_index < part2->connected_material_index)
	{
		return false;
	}

	return false;
}

bool render_geometry::compare_connected_triangle_indices_by_material(long const *index1, long const *index2, void const *data)
{
	render_geometry const *_this = (render_geometry const *)data;

	match_assert(THIS_FILE, 7730, _this && _this->geometry);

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

	match_assert(THIS_FILE, 7749, _this && _this->geometry);

	connected_triangle const *c_triangle1 = _this->geometry->triangles.get_element(triangle_reference1->connected_triangle_index);
	connected_triangle const *c_triangle2 = _this->geometry->triangles.get_element(triangle_reference2->connected_triangle_index);
	connected_section const *c_section1 = _this->geometry->sections.get_element(c_triangle1->section_index);
	connected_section const *c_section2 = _this->geometry->sections.get_element(c_triangle2->section_index);

	if (c_section1->region_index > c_section2->region_index)
	{
		return true;
	}
	else if (c_section1->region_index < c_section2->region_index)
	{
		return false;
	}
	else if (c_triangle1->section_index > c_triangle2->section_index)
	{
		return true;
	}
	else if (c_triangle1->section_index < c_triangle2->section_index)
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
	return triangle1->strip_start_index > triangle2->strip_start_index;
}

bool render_geometry::compare_marker_groups_alphabetically(render_marker_group const *marker_group1, render_marker_group const *marker_group2, void const *data)
{
	return csstricmp(marker_group1->name, marker_group2->name) > 0;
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
	else if (region_adjacency1->upper_region_index < region_adjacency2->upper_region_index)
	{
		return false;
	}
	else if (region_adjacency1->lower_region_index > region_adjacency2->lower_region_index)
	{
		return true;
	}
	else if (region_adjacency1->lower_region_index < region_adjacency2->lower_region_index)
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
	else if (shared_edge_group1->region_adjacency_index < shared_edge_group2->region_adjacency_index)
	{
		return false;
	}
	else if (shared_edge_group1->subcluster_index > shared_edge_group2->subcluster_index)
	{
		return true;
	}
	else if (shared_edge_group1->subcluster_index < shared_edge_group2->subcluster_index)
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
	else if (shared_edge_reference1->subcluster_index < shared_edge_reference2->subcluster_index)
	{
		return false;
	}
	else if (shared_edge_reference1->shared_edge_index > shared_edge_reference2->shared_edge_index)
	{
		return true;
	}
	else if (shared_edge_reference1->shared_edge_index < shared_edge_reference2->shared_edge_index)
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
	else if (point1->opaque && !point2->opaque)
	{
		return false;
	}
	else if (point1->rigid_node_index > point2->rigid_node_index)
	{
		return true;
	}
	else if (point1->rigid_node_index < point2->rigid_node_index)
	{
		return false;
	}
	else if (point1->nodes_per_point > point2->nodes_per_point)
	{
		return true;
	}
	else if (point1->nodes_per_point < point2->nodes_per_point)
	{
		return false;
	}
	else
	{
		long first_vertex_index1 = point1->vertex_indices.element(0);
		long first_vertex_index2 = point2->vertex_indices.element(0);

		if (first_vertex_index1 > first_vertex_index2)
		{
			return true;
		}
		else if (first_vertex_index1 < first_vertex_index2)
		{
			return false;
		}
	}

	match_vassert(THIS_FILE, 7928, false, "point first vertex indices must not be equal");

	return false;
}

bool render_geometry::compare_points_by_opaque_flag_and_first_vertex(render_point const *point1, render_point const *point2, void const *data)
{
	if (point2->opaque && !point1->opaque)
	{
		return true;
	}
	else if (point1->opaque && !point2->opaque)
	{
		return false;
	}
	else
	{
		long first_vertex_index1 = point1->vertex_indices.element(0);
		long first_vertex_index2 = point2->vertex_indices.element(0);

		if (first_vertex_index1 > first_vertex_index2)
		{
			return true;
		}
		else if (first_vertex_index1 < first_vertex_index2)
		{
			return false;
		}
	}

	match_vassert(THIS_FILE, 7952, false, "point first vertex indices must not be equal");

	return false;
}

bool render_geometry::compare_explicit_edges_by_subcluster(render_explicit_edge const *explicit_edge1, render_explicit_edge const *explicit_edge2, void const *data)
{
	render_section const *section = (render_section const *)data;

	match_assert(THIS_FILE, 7974, section);

	if (explicit_edge1->subcluster_index != NONE)
	{
		if (explicit_edge2->subcluster_index != NONE)
		{
			return explicit_edge1->subcluster_index > explicit_edge2->subcluster_index;
		}

		return false;
	}

	if (explicit_edge2->subcluster_index != NONE)
	{
		return true;
	}

	render_manifold_edge const *edge;
	long triangle_index1;
	long triangle_index2;
	render_part const *part1;
	render_part const *part2;
	render_triangle const *triangle1;
	render_triangle const *triangle2;
	long edge_a_subcluster_indices[2];
	long edge_b_subcluster_indices[2];

	edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(explicit_edge1->manifold_edge_index);
	triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
	triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
	part1 = section->parts.get_element(edge->triangle_references[0].part_index);
	part2 = section->parts.get_element(edge->triangle_references[1].part_index);
	triangle1 = part1->triangles.get_element(triangle_index1);
	triangle2 = part2->triangles.get_element(triangle_index2);
	edge_a_subcluster_indices[0] = MIN(triangle1->subcluster_index, triangle2->subcluster_index);
	edge_a_subcluster_indices[1] = MAX(triangle1->subcluster_index, triangle2->subcluster_index);

	edge = section->manifold_edges[_render_manifold_edge_class_shadow].get_element(explicit_edge2->manifold_edge_index);
	triangle_index1 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[0].triangle_designator);
	triangle_index2 = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->triangle_references[1].triangle_designator);
	part1 = section->parts.get_element(edge->triangle_references[0].part_index);
	part2 = section->parts.get_element(edge->triangle_references[1].part_index);
	triangle1 = part1->triangles.get_element(triangle_index1);
	triangle2 = part2->triangles.get_element(triangle_index2);
	edge_b_subcluster_indices[0] = MIN(triangle1->subcluster_index, triangle2->subcluster_index);
	edge_b_subcluster_indices[1] = MAX(triangle1->subcluster_index, triangle2->subcluster_index);

	if (edge_a_subcluster_indices[0] > edge_b_subcluster_indices[0])
	{
		return true;
	}
	else if (edge_a_subcluster_indices[0] < edge_b_subcluster_indices[0])
	{
		return false;
	}
	else if (edge_a_subcluster_indices[1] > edge_b_subcluster_indices[1])
	{
		return true;
	}
	else if (edge_a_subcluster_indices[1] < edge_b_subcluster_indices[1])
	{
		return false;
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
	else if (compound_node2->priority < compound_node1->priority)
	{
		return false;
	}
	else if (compound_node2->influences.count > compound_node1->influences.count)
	{
		return true;
	}
	else if (compound_node2->influences.count < compound_node1->influences.count)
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
		else if (influence1->node_index < influence2->node_index)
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
		else if (influence2->node_weight < influence1->node_weight)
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

	match_vassert(THIS_FILE, 8051, false, "node indices must not be equal");

	return false;
}

bool render_geometry::compare_compound_node_influences_by_node_weight(render_compound_node_influence const *compound_node_influence1, render_compound_node_influence const *compound_node_influence2, void const *data)
{
	if (compound_node_influence2->node_weight > compound_node_influence1->node_weight)
	{
		return true;
	}
	else if (compound_node_influence2->node_weight < compound_node_influence1->node_weight)
	{
		return false;
	}
	else if (compound_node_influence1->node_index > compound_node_influence2->node_index)
	{
		return true;
	}
	else if (compound_node_influence1->node_index < compound_node_influence2->node_index)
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
	else if (compound_node_influence2->node_weight_error < compound_node_influence1->node_weight_error)
	{
		return false;
	}
	else if (compound_node_influence1->node_index > compound_node_influence2->node_index)
	{
		return true;
	}
	else if (compound_node_influence1->node_index < compound_node_influence2->node_index)
	{
		return false;
	}

	return false;
}
