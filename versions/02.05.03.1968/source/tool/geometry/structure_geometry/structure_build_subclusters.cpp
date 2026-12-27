/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\structure_build_subclusters.cpp"

enum
{
	MINIMUM_SURFACES_PER_SUBCLUSTER = 64,
	MAXIMUM_SURFACES_PER_SUBCLUSTER = 256
};

/* ---------- types */

struct subcluster_remap_table
{
	array_template<long> subcluster_remap_indices;
};

/* ---------- code */

bool structure_builder::build_subclusters()
{
	bool success = true;
	long cluster_index;

	match_assert(THIS_FILE, 42, !TEST_FLAG(status_flags, _structure_builder_status_built_subclusters_bit));

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		printf("building subclusters...\n");
	}

	connected_triangle_subcluster_indices.resize_fill(connected->triangles.count, NONE);

	progress_new("growing subclusters");
	for (cluster_index = 0; success && cluster_index < clusters.count; cluster_index++)
	{
		progress_update(cluster_index, clusters.count);
		success = success && assign_triangles_to_subclusters(cluster_index);
	}
	progress_done();

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		print_subcluster_diagnostics("growth phase");
	}

	progress_new("merging subclusters");
	for (cluster_index = 0; success && cluster_index < clusters.count; cluster_index++)
	{
		progress_update(cluster_index, clusters.count);
		success = success && merge_subclusters(cluster_index);
	}
	progress_done();

	discard_empty_subclusters();

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		print_subcluster_diagnostics("merge phase");
	}

	assert_subclusters_valid();
	SET_FLAG(status_flags, _structure_builder_status_built_subclusters_bit, true);

	return success;
}

bool structure_builder::assign_triangles_to_subclusters(long cluster_index)
{
	structure_builder_cluster *cluster = clusters.get_element(cluster_index);
	long triangle_index;

	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		connected_material const *material = connected->materials.get_element(triangle->material_index);

		if (connected_triangle_subcluster_indices.element(triangle_index) == NONE && triangle->section_index == cluster_index && TEST_FLAG(material->flags, _connected_material_render_bit))
		{
			long subcluster_index = cluster->subclusters.new_element_index();
			structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);
			real_rectangle3d expanded_bounds;
			long expanded_triangle_index;

			get_triangle_world_bounds(triangle_index, &subcluster->bounds);
			add_triangle_to_subcluster(cluster_index, subcluster_index, triangle_index);

			while (expand_subcluster(cluster_index, subcluster_index, &expanded_triangle_index, &expanded_bounds))
			{
				subcluster->bounds = expanded_bounds;
				add_triangle_to_subcluster(cluster_index, subcluster_index, expanded_triangle_index);
			}
		}
	}

	return true;
}

void structure_builder::add_triangle_to_subcluster(long cluster_index, long subcluster_index, long triangle_index)
{
	connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
	connected_material const *material = connected->materials.get_element(triangle->material_index);
	structure_builder_cluster *cluster = clusters.get_element(cluster_index);
	structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);

	match_assert(THIS_FILE, 171, triangle->section_index == cluster_index);
	match_assert(THIS_FILE, 172, connected_triangle_subcluster_indices.element(triangle_index) == NONE);

	connected_triangle_subcluster_indices.element(triangle_index) = subcluster_index;
	subcluster->triangle_designators.new_element() = SUBCLUSTER_TRIANGLE_DESIGNATOR(triangle_index, false);
	if (TEST_FLAG(material->flags, _connected_material_render_two_sided_bit))
	{
		subcluster->triangle_designators.new_element() = SUBCLUSTER_TRIANGLE_DESIGNATOR(triangle_index, true);
	}
	subcluster->surface_count++;
}

/* finds the triangle at the edge of the subcluster that suits it best */
bool structure_builder::expand_subcluster(long cluster_index, long subcluster_index, long *triangle_index, real_rectangle3d *expanded_bounds) const
{
	structure_builder_cluster const *cluster = clusters.get_element(cluster_index);
	structure_builder_subcluster const *subcluster = cluster->subclusters.get_element(subcluster_index);
	bool result = false;

	if (subcluster->triangle_designators.count < MAXIMUM_SURFACES_PER_SUBCLUSTER)
	{
		long best_triangle_index = NONE;
		real best_score = -REAL_MAX;
		real_rectangle3d best_bounds;
		long subcluster_triangle_index;

		for (subcluster_triangle_index = 0; subcluster_triangle_index < subcluster->triangle_designators.count; subcluster_triangle_index++)
		{
			long connected_triangle_index = SUBCLUSTER_TRIANGLE_DESIGNATOR_INDEX(subcluster->triangle_designators.element(subcluster_triangle_index));
			connected_triangle const *triangle = connected->triangles.get_element(connected_triangle_index);
			long triangle_edge_index;

			for (triangle_edge_index = 0; triangle_edge_index < k_edges_per_triangle_count; triangle_edge_index++)
			{
				connected_edge const *edge = connected->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[triangle_edge_index]));
				long edge_triangle_index;

				for (edge_triangle_index = 0; edge_triangle_index < edge->adjacent_triangle_designators.count; edge_triangle_index++)
				{
					long adjacent_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(edge_triangle_index));

					if (connected_triangle_subcluster_indices.element(adjacent_triangle_index) == NONE)
					{
						connected_triangle const *adjacent_triangle = connected->triangles.get_element(adjacent_triangle_index);

						if (adjacent_triangle->section_index == cluster_index && TEST_FLAG(connected->materials.get_element(adjacent_triangle->material_index)->flags, _connected_material_render_bit))
						{
							real_rectangle3d adjacent_triangle_bounds;
							real_rectangle3d new_bounds;
							real score;

							get_triangle_world_bounds(adjacent_triangle_index, &adjacent_triangle_bounds);
							new_bounds.x0 = MIN(subcluster->bounds.x0, adjacent_triangle_bounds.x0);
							new_bounds.x1 = MAX(subcluster->bounds.x1, adjacent_triangle_bounds.x1);
							new_bounds.y0 = MIN(subcluster->bounds.y0, adjacent_triangle_bounds.y0);
							new_bounds.y1 = MAX(subcluster->bounds.y1, adjacent_triangle_bounds.y1);
							new_bounds.z0 = MIN(subcluster->bounds.z0, adjacent_triangle_bounds.z0);
							new_bounds.z1 = MAX(subcluster->bounds.z1, adjacent_triangle_bounds.z1);
							score = compute_subcluster_score(subcluster->surface_count + 1, &new_bounds);

							if (score > best_score && score > compute_subcluster_score(1, &adjacent_triangle_bounds))
							{
								best_triangle_index = adjacent_triangle_index;
								best_score = score;
								best_bounds = new_bounds;
							}
						}
					}
				}
			}
		}

		if (best_triangle_index != NONE)
		{
			*triangle_index = best_triangle_index;
			*expanded_bounds = best_bounds;
			result = true;
		}
	}

	return result;
}

void structure_builder::get_triangle_world_bounds(long triangle_index, real_rectangle3d *bounds) const
{
	connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
	long triangle_vertex_index;

	*bounds = *global_null_rectangle3d;
	for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
	{
		long point_index = connected->vertices.get_element(triangle->vertex_indices[triangle_vertex_index])->point_index;
		real_point3d const *position = &connected->points.get_element(point_index)->position;

		bounds->x0 = MIN(bounds->x0, position->x);
		bounds->x1 = MAX(bounds->x1, position->x);
		bounds->y0 = MIN(bounds->y0, position->y);
		bounds->y1 = MAX(bounds->y1, position->y);
		bounds->z0 = MIN(bounds->z0, position->z);
		bounds->z1 = MAX(bounds->z1, position->z);
	}
}

/* many surfaces in little space are good */
real structure_builder::compute_subcluster_score(long surface_count, real_rectangle3d const *bounds) const
{
	real width = bounds->x1 - bounds->x0;
	real depth = bounds->y1 - bounds->y0;
	real height = bounds->z1 - bounds->z0;
	real maximum_size = MAX(width, MAX(depth, height));
	real volume = width * depth * height;
	real score = 0.0f;

	if (maximum_size > 0.0f && volume > 0.0f)
	{
		score = (real)surface_count / (volume + maximum_size);
	}

	return score;
}

bool structure_builder::merge_subclusters(long cluster_index)
{
	structure_builder_cluster *cluster = clusters.get_element(cluster_index);
	long subcluster_index;

	for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
	{
		structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);

		if (!subcluster->discarded && subcluster->surface_count < MINIMUM_SURFACES_PER_SUBCLUSTER)
		{
			long best_subcluster_index = NONE;
			real best_score = -REAL_MAX;
			real_rectangle3d best_bounds;
			long other_subcluster_index;

			for (other_subcluster_index = 0; other_subcluster_index < cluster->subclusters.count; other_subcluster_index++)
			{
				structure_builder_subcluster const *other_subcluster = cluster->subclusters.get_element(other_subcluster_index);
				long surface_count = subcluster->surface_count + other_subcluster->surface_count;

				if (other_subcluster_index != subcluster_index && !other_subcluster->discarded && surface_count <= MAXIMUM_SURFACES_PER_SUBCLUSTER)
				{
					real_rectangle3d new_bounds;
					real score;

					new_bounds.x0 = MIN(other_subcluster->bounds.x0, subcluster->bounds.x0);
					new_bounds.x1 = MAX(other_subcluster->bounds.x1, subcluster->bounds.x1);
					new_bounds.y0 = MIN(other_subcluster->bounds.y0, subcluster->bounds.y0);
					new_bounds.y1 = MAX(other_subcluster->bounds.y1, subcluster->bounds.y1);
					new_bounds.z0 = MIN(other_subcluster->bounds.z0, subcluster->bounds.z0);
					new_bounds.z1 = MAX(other_subcluster->bounds.z1, subcluster->bounds.z1);
					score = compute_subcluster_score(surface_count, &new_bounds);

					if (score > best_score)
					{
						best_subcluster_index = other_subcluster_index;
						best_score = score;
						best_bounds = new_bounds;
					}
				}
			}

			if (best_subcluster_index != NONE)
			{
				structure_builder_subcluster *best_subcluster = cluster->subclusters.get_element(best_subcluster_index);
				long subcluster_triangle_index;

				best_subcluster->surface_count += subcluster->surface_count;
				best_subcluster->triangle_designators.append(&subcluster->triangle_designators);
				best_subcluster->bounds = best_bounds;

				for (subcluster_triangle_index = 0; subcluster_triangle_index < subcluster->triangle_designators.count; subcluster_triangle_index++)
				{
					long triangle_designator = subcluster->triangle_designators.element(subcluster_triangle_index);

					if (!SUBCLUSTER_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator))
					{
						long connected_triangle_index = SUBCLUSTER_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);

						match_assert(THIS_FILE, 372, connected_triangle_subcluster_indices.element(connected_triangle_index) == subcluster_index);
						connected_triangle_subcluster_indices.element(connected_triangle_index) = best_subcluster_index;
					}
				}

				subcluster->triangle_designators.clear();
				subcluster->surface_count = 0;
				subcluster->discarded = true;
			}
		}
	}

	return true;
}

bool structure_builder::discard_empty_subclusters()
{
	array_template<subcluster_remap_table> remap_tables;
	long cluster_index;
	long triangle_index;

	progress_new("discarding subclusters");
	remap_tables.resize(clusters.count);
	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster *cluster = clusters.get_element(cluster_index);
		subcluster_remap_table *remap_table = remap_tables.get_element(cluster_index);
		array_template<long> original_subcluster_indices;
		long first_empty_subcluster_index = NONE;
		long subcluster_index;

		progress_update(cluster_index, clusters.count);

		original_subcluster_indices.resize(cluster->subclusters.count);
		remap_table->subcluster_remap_indices.resize(cluster->subclusters.count);
		cluster->subclusters.map_sort(empty_subcluster_comparison, NULL, &original_subcluster_indices, &remap_table->subcluster_remap_indices);

		for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
		{
			structure_builder_subcluster const *subcluster = cluster->subclusters.get_element(subcluster_index);

			if (subcluster->discarded || subcluster->triangle_designators.count == 0)
			{
				if (first_empty_subcluster_index == NONE)
				{
					first_empty_subcluster_index = subcluster_index;
				}
			}
			else
			{
				match_assert(THIS_FILE, 448, first_empty_subcluster_index == NONE);
			}
		}

		if (first_empty_subcluster_index != NONE)
		{
			cluster->subclusters.resize(first_empty_subcluster_index);
		}
	}
	progress_done();

	progress_new("remapping subclusters");
	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		long previous_subcluster_index = connected_triangle_subcluster_indices.element(triangle_index);

		progress_update(triangle_index, connected->triangles.count);

		if (previous_subcluster_index != NONE)
		{
			structure_builder_cluster const *cluster = clusters.get_element(triangle->section_index);
			subcluster_remap_table const *remap_table = remap_tables.get_element(triangle->section_index);
			long new_subcluster_index;

			match_assert(THIS_FILE, 479, remap_table->subcluster_remap_indices.is_valid_index(previous_subcluster_index));
			new_subcluster_index = remap_table->subcluster_remap_indices.element(previous_subcluster_index);
			match_assert(THIS_FILE, 483, cluster->subclusters.is_valid_index(new_subcluster_index));
			connected_triangle_subcluster_indices.element(triangle_index) = new_subcluster_index;
		}
		else
		{
			connected_material const *material = connected->materials.get_element(triangle->material_index);

			match_assert(THIS_FILE, 491, !TEST_FLAG(material->flags, _connected_material_render_bit) || (triangle->section_index == not_in_world_section_index));
		}
	}
	progress_done();

	return true;
}

bool structure_builder::empty_subcluster_comparison(structure_builder_subcluster const *subcluster0, structure_builder_subcluster const *subcluster1, void const *data)
{
	if ((subcluster0->discarded || subcluster0->triangle_designators.count == 0) && !subcluster1->discarded && subcluster1->triangle_designators.count > 0)
	{
		return true;
	}

	return false;
}
