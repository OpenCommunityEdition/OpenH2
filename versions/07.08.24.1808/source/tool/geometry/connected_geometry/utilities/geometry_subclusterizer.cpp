/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/geometry_subclusterizer.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

#include <math.h>
#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\utilities\\geometry_subclusterizer.cpp"

enum
{
	k_subcluster_histogram_size = 256
};

/* ---------- types */

struct subcluster_remap_table
{
	array_template<long> subcluster_remap_indices;
};

/* ---------- prototypes */

static bool assign_triangles_to_subclusters(long cluster_index, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected);
static bool merge_subclusters(long cluster_index, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected);
static bool discard_empty_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected, long not_in_world_section_index);
static bool empty_subcluster_comparison(structure_builder_subcluster const *subcluster0, structure_builder_subcluster const *subcluster1, void const *data);
static void add_triangle_to_subcluster(long cluster_index, long subcluster_index, long triangle_index, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected);
static bool expand_subcluster(long cluster_index, long subcluster_index, long *triangle_index, real_rectangle3d *expanded_bounds, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected);
static void get_triangle_world_bounds(long triangle_index, real_rectangle3d *bounds, connected_geometry *connected);
static real compute_subcluster_score(long surface_count, real_rectangle3d const *bounds);
static void print_subcluster_diagnostics(char const *description, array_template<structure_builder_cluster> *clusters);
static void verify_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> const *connected_triangle_subcluster_indices, connected_geometry *connected);

/* ---------- globals */

static long g_maximum_subcluster_volume;
static long g_minimum_subcluster_surface_count; // never set; the name is a guess

/* ---------- code */

bool divide_geometry_by_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected)
{
	bool success = true;

	match_assert(THIS_FILE, 71, connected->sections.count == clusters->count + 2 || connected->sections.count == clusters->count);

	for (long cluster_index = 0; cluster_index < clusters->count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters->get_element(cluster_index);
		connected_section *section = connected->sections.get_element(cluster_index);

		section->subsection_count = cluster->subclusters.count;
	}

	for (long triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		connected_triangle *triangle = connected->triangles.get_element(triangle_index);
		connected_material const *material = connected->materials.get_element(triangle->material_index);

		if (TEST_BIT(material->flags, _connected_material_render_bit) && clusters->is_valid_index(triangle->section_index))
		{
			connected_section const *section = connected->sections.get_element(triangle->section_index);
			structure_builder_cluster const *cluster = clusters->get_element(triangle->section_index);
			long subcluster_index = connected_triangle_subcluster_indices->element(triangle_index);

			match_assert(THIS_FILE, 97, cluster->subclusters.is_valid_index(subcluster_index));
			match_assert(THIS_FILE, 98, section->subsection_count == cluster->subclusters.count);
			match_assert(THIS_FILE, 99, (subcluster_index >= 0) && (subcluster_index < section->subsection_count));
			match_assert(THIS_FILE, 100, triangle->subsection_index == NONE);

			triangle->subsection_index = subcluster_index;
		}
	}

	verify_subclusters(clusters, connected_triangle_subcluster_indices, connected);

	return success;
}

bool build_geometry_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected, long maximum_subcluster_volume, long not_in_world_section_index, bool merge, bool verbose)
{
	bool success;

	match_assert(THIS_FILE, 124, clusters && connected_triangle_subcluster_indices && connected);

	success = true;
	g_maximum_subcluster_volume = maximum_subcluster_volume;

	if (verbose)
	{
		wprintf(c_string_resource(3656).c_str());
	}

	connected_triangle_subcluster_indices->resize_fill(connected->triangles.count, NONE);

	progress_new(c_string_resource(5121).c_str());
	for (long cluster_index = 0; success && cluster_index < clusters->count; cluster_index++)
	{
		progress_update(cluster_index, clusters->count);
		success = success && assign_triangles_to_subclusters(cluster_index, clusters, connected_triangle_subcluster_indices, connected);
	}
	progress_done();

	if (verbose)
	{
		print_subcluster_diagnostics("growth phase", clusters);
	}

	if (merge)
	{
		progress_new(c_string_resource(5122).c_str());
		for (long cluster_index = 0; success && cluster_index < clusters->count; cluster_index++)
		{
			progress_update(cluster_index, clusters->count);
			success = success && merge_subclusters(cluster_index, clusters, connected_triangle_subcluster_indices, connected);
		}
		progress_done();
	}

	discard_empty_subclusters(clusters, connected_triangle_subcluster_indices, connected, not_in_world_section_index);

	if (verbose)
	{
		print_subcluster_diagnostics("merge phase", clusters);
	}

	verify_subclusters(clusters, connected_triangle_subcluster_indices, connected);

	return success;
}

/* ---------- private code */

static bool assign_triangles_to_subclusters(long cluster_index, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected)
{
	structure_builder_cluster *cluster = clusters->get_element(cluster_index);
	long triangle_index;
	bool success = true;

	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		connected_material const *material = connected->materials.get_element(triangle->material_index);

		if (connected_triangle_subcluster_indices->element(triangle_index) == NONE && triangle->section_index == cluster_index && TEST_BIT(material->flags, _connected_material_render_bit))
		{
			long subcluster_index = cluster->subclusters.new_element_index();
			structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);
			long next_triangle_index;
			real_rectangle3d next_subcluster_bounds;

			get_triangle_world_bounds(triangle_index, &subcluster->bounds, connected);
			add_triangle_to_subcluster(cluster_index, subcluster_index, triangle_index, clusters, connected_triangle_subcluster_indices, connected);

			while (expand_subcluster(cluster_index, subcluster_index, &next_triangle_index, &next_subcluster_bounds, clusters, connected_triangle_subcluster_indices, connected))
			{
				subcluster->bounds = next_subcluster_bounds;
				add_triangle_to_subcluster(cluster_index, subcluster_index, next_triangle_index, clusters, connected_triangle_subcluster_indices, connected);
			}
		}
	}

	return success;
}

static void get_triangle_world_bounds(long triangle_index, real_rectangle3d *bounds, connected_geometry *connected)
{
	connected_triangle const *triangle = connected->triangles.get_element(triangle_index);

	*bounds = *global_null_rectangle3d;
	for (long triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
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

static void add_triangle_to_subcluster(long cluster_index, long subcluster_index, long triangle_index, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected)
{
	connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
	connected_material const *material = connected->materials.get_element(triangle->material_index);
	structure_builder_cluster *cluster = clusters->get_element(cluster_index);
	structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);

	match_assert(THIS_FILE, 264, triangle->section_index == cluster_index);
	match_assert(THIS_FILE, 265, connected_triangle_subcluster_indices->element(triangle_index) == NONE);

	connected_triangle_subcluster_indices->element(triangle_index) = subcluster_index;
	subcluster->triangle_designators.new_element() = SUBCLUSTER_TRIANGLE_DESIGNATOR(triangle_index, false);
	if (TEST_BIT(material->flags, _connected_material_render_two_sided_bit))
	{
		subcluster->triangle_designators.new_element() = SUBCLUSTER_TRIANGLE_DESIGNATOR(triangle_index, true);
	}
	subcluster->surface_count++;
}

/* finds the triangle of the same material at the edge of the subcluster that suits it best */
static bool expand_subcluster(long cluster_index, long subcluster_index, long *triangle_index, real_rectangle3d *expanded_bounds, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected)
{
	structure_builder_cluster const *cluster = clusters->get_element(cluster_index);
	structure_builder_subcluster const *subcluster = cluster->subclusters.get_element(subcluster_index);
	real score = compute_subcluster_score(subcluster->surface_count, &subcluster->bounds);
	bool result = false;

	if (real_rectangle3d_volume(&subcluster->bounds) < g_maximum_subcluster_volume)
	{
		real_rectangle3d best_world_bounds;
		long best_triangle_index = NONE;
		real best_score = score;


		for (long subcluster_triangle_index = 0; subcluster_triangle_index < subcluster->triangle_designators.count; subcluster_triangle_index++)
		{
			long connected_triangle_index = SUBCLUSTER_TRIANGLE_DESIGNATOR_INDEX(subcluster->triangle_designators.element(subcluster_triangle_index));
			connected_triangle const *triangle = connected->triangles.get_element(connected_triangle_index);

			for (long triangle_edge_index = 0; triangle_edge_index < k_edges_per_triangle_count; triangle_edge_index++)
			{
				long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[triangle_edge_index]);
				connected_edge const *edge = connected->edges.get_element(edge_index);

				for (long edge_triangle_index = 0; edge_triangle_index < edge->adjacent_triangle_designators.count; edge_triangle_index++)
				{
					long adjacent_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(edge_triangle_index));

					if (connected_triangle_subcluster_indices->element(adjacent_triangle_index) == NONE)
					{
						connected_triangle const *adjacent_triangle = connected->triangles.get_element(adjacent_triangle_index);

						if (adjacent_triangle->section_index == cluster_index)
						{
							connected_material const *adjacent_material = connected->materials.get_element(adjacent_triangle->material_index);

							if (adjacent_triangle->material_index == triangle->material_index && TEST_BIT(adjacent_material->flags, _connected_material_render_bit))
							{
								real_rectangle3d adjacent_triangle_bounds;
								real_rectangle3d combined_bounds;
								real expanded_score;

								get_triangle_world_bounds(adjacent_triangle_index, &adjacent_triangle_bounds, connected);
								combined_bounds.x0 = MIN(subcluster->bounds.x0, adjacent_triangle_bounds.x0);
								combined_bounds.x1 = MAX(subcluster->bounds.x1, adjacent_triangle_bounds.x1);
								combined_bounds.y0 = MIN(subcluster->bounds.y0, adjacent_triangle_bounds.y0);
								combined_bounds.y1 = MAX(subcluster->bounds.y1, adjacent_triangle_bounds.y1);
								combined_bounds.z0 = MIN(subcluster->bounds.z0, adjacent_triangle_bounds.z0);
								combined_bounds.z1 = MAX(subcluster->bounds.z1, adjacent_triangle_bounds.z1);
								expanded_score = compute_subcluster_score(subcluster->surface_count + 1, &combined_bounds);

								if (expanded_score > best_score)
								{
									best_triangle_index = adjacent_triangle_index;
									best_score = expanded_score;
									best_world_bounds = combined_bounds;
								}
							}
						}
					}
				}
			}
		}

		if (best_triangle_index != NONE)
		{
			*triangle_index = best_triangle_index;
			*expanded_bounds = best_world_bounds;
			result = true;
		}
	}

	return result;
}

/* many surfaces in a cube of the desired volume are good */
static real compute_subcluster_score(long surface_count, real_rectangle3d const *bounds)
{
	real width = bounds->x1 - bounds->x0;
	real depth = bounds->y1 - bounds->y0;
	real height = bounds->z1 - bounds->z0;
	real maximum_size = MAX(width, MAX(depth, height));
	real volume = width * depth * height;
	real volume_difference = (real)fabs(g_maximum_subcluster_volume - volume);
	real score = 0.0f;
	real shape_difference = 0.0f;
	real desired_size = g_maximum_subcluster_volume * 0.75f;
	real excess_size = maximum_size > desired_size ? maximum_size - desired_size : 0.0f;

	excess_size *= excess_size;
	shape_difference = (real)fabs(width - depth);
	shape_difference += (real)fabs(depth - height);
	shape_difference += (real)fabs(height - width);

	/* does nothing, also in the original: for a breakpoint? */
	if (fabs(bounds->z1 - 3.32f) < 0.01f && fabs(bounds->z0 - 3.32f) < 0.01f)
	{
		bool found = false;

		found = true;
	}

	if (shape_difference > 0.0f || volume_difference > 0.0f || excess_size > 0.0f)
	{
		score = (real)surface_count / (shape_difference + excess_size + volume_difference);
	}
	else if (shape_difference == 0.0f && volume_difference == 0.0f && volume != 0.0f)
	{
		score = REAL_MAX;
	}

	return score;
}

/* returns at once, also in the original: the subclusters are left as they grew */
static bool merge_subclusters(long cluster_index, array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected)
{
	structure_builder_cluster *cluster = clusters->get_element(cluster_index);
	long subcluster_index;
	bool success = true;

	return success;

	for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
	{
		structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);

		if (!subcluster->discarded && subcluster->surface_count < g_minimum_subcluster_surface_count)
		{
			long best_merge_index = NONE;
			real best_merge_score = REAL_MIN;
			real_rectangle3d best_merge_bounds;

			for (long merge_index = 0; merge_index < cluster->subclusters.count; merge_index++)
			{
				structure_builder_subcluster const *merge_subcluster = cluster->subclusters.get_element(merge_index);
				long combined_surface_count = merge_subcluster->surface_count + subcluster->surface_count;

				if (merge_index != subcluster_index && !merge_subcluster->discarded && combined_surface_count <= g_maximum_subcluster_volume)
				{
					real combined_score;
					real_rectangle3d combined_world_bounds;

					combined_world_bounds.x0 = MIN(merge_subcluster->bounds.x0, subcluster->bounds.x0);
					combined_world_bounds.x1 = MAX(merge_subcluster->bounds.x1, subcluster->bounds.x1);
					combined_world_bounds.y0 = MIN(merge_subcluster->bounds.y0, subcluster->bounds.y0);
					combined_world_bounds.y1 = MAX(merge_subcluster->bounds.y1, subcluster->bounds.y1);
					combined_world_bounds.z0 = MIN(merge_subcluster->bounds.z0, subcluster->bounds.z0);
					combined_world_bounds.z1 = MAX(merge_subcluster->bounds.z1, subcluster->bounds.z1);
					combined_score = compute_subcluster_score(combined_surface_count, &combined_world_bounds);

					if (combined_score > best_merge_score)
					{
						best_merge_index = merge_index;
						best_merge_score = combined_score;
						best_merge_bounds = combined_world_bounds;
					}
				}
			}

			if (best_merge_index != NONE)
			{
				structure_builder_subcluster *merge_subcluster = cluster->subclusters.get_element(best_merge_index);

				merge_subcluster->surface_count += subcluster->surface_count;
				merge_subcluster->triangle_designators.append(&subcluster->triangle_designators);
				merge_subcluster->bounds = best_merge_bounds;

				for (long index = 0; index < subcluster->triangle_designators.count; index++)
				{
					long triangle_designator = subcluster->triangle_designators.element(index);

					if (!SUBCLUSTER_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator))
					{
						long connected_triangle_index = SUBCLUSTER_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);

						match_assert(THIS_FILE, 506, connected_triangle_subcluster_indices->element(connected_triangle_index) == subcluster_index);
						connected_triangle_subcluster_indices->element(connected_triangle_index) = best_merge_index;
					}
				}

				subcluster->triangle_designators.clear();
				subcluster->surface_count = 0;
				subcluster->discarded = true;
			}
		}
	}

	return success;
}

static bool discard_empty_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry *connected, long not_in_world_section_index)
{
	array_template<subcluster_remap_table> remap_tables;
	bool success = true;


	progress_new(c_string_resource(5123).c_str());
	remap_tables.resize(clusters->count);
	for (long cluster_index = 0; cluster_index < clusters->count; cluster_index++)
	{
		structure_builder_cluster *cluster = clusters->get_element(cluster_index);
		subcluster_remap_table *remap_table = remap_tables.get_element(cluster_index);
		array_template<long> subcluster_map_table;
		long first_empty_subcluster_index = NONE;

		progress_update(cluster_index, clusters->count);

		subcluster_map_table.resize(cluster->subclusters.count);
		remap_table->subcluster_remap_indices.resize(cluster->subclusters.count);
		cluster->subclusters.map_sort(empty_subcluster_comparison, NULL, &subcluster_map_table, &remap_table->subcluster_remap_indices);

		for (long subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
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
				match_assert(THIS_FILE, 585, first_empty_subcluster_index == NONE);
			}
		}

		if (first_empty_subcluster_index != NONE)
		{
			cluster->subclusters.resize(first_empty_subcluster_index);
		}
	}
	progress_done();

	progress_new(c_string_resource(5124).c_str());
	for (long triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		long previous_subcluster_index = connected_triangle_subcluster_indices->element(triangle_index);

		progress_update(triangle_index, connected->triangles.count);

		if (previous_subcluster_index != NONE)
		{
			structure_builder_cluster const *cluster = clusters->get_element(triangle->section_index);
			subcluster_remap_table const *remap_table = remap_tables.get_element(triangle->section_index);
			long new_subcluster_index;

			match_assert(THIS_FILE, 616, remap_table->subcluster_remap_indices.is_valid_index(previous_subcluster_index));
			new_subcluster_index = remap_table->subcluster_remap_indices.element(previous_subcluster_index);
			match_assert(THIS_FILE, 620, cluster->subclusters.is_valid_index(new_subcluster_index));
			connected_triangle_subcluster_indices->element(triangle_index) = new_subcluster_index;
		}
		else
		{
			connected_material const *material = connected->materials.get_element(triangle->material_index);

			match_assert(THIS_FILE, 628, !TEST_BIT(material->flags, _connected_material_render_bit) || (triangle->section_index == not_in_world_section_index));
		}
	}
	progress_done();

	return success;
}

static bool empty_subcluster_comparison(structure_builder_subcluster const *subcluster0, structure_builder_subcluster const *subcluster1, void const *data)
{
	if ((subcluster0->discarded || subcluster0->triangle_designators.count == 0) && !subcluster1->discarded && subcluster1->triangle_designators.count > 0)
	{
		return true;
	}
	else
	{
		return false;
	}
}

static void print_subcluster_diagnostics(char const *description, array_template<structure_builder_cluster> *clusters)
{
	long cluster_index;
	long cluster_count = 0;
	long discarded_subcluster_count = 0; // never printed
	long subcluster_count = 0;
	real minimum_size = REAL_MAX;
	real maximum_size = REAL_MIN;
	real total_small_size = 0.0f;
	real total_size = 0.0f;
	long minimum_subcluster_count = LONG_MAX;
	long maximum_subcluster_count = LONG_MIN;
	long total_surface_count = 0;
	long minimum_surface_count = LONG_MAX;
	long maximum_surface_count = LONG_MIN;
	long subclusters_by_unique_surface_count[k_subcluster_histogram_size];
	real min_size_by_unique_surface_count[k_subcluster_histogram_size];
	real max_size_by_unique_surface_count[k_subcluster_histogram_size];
	real median = 0.0f;
	long mode = 0;

	for (long index = 0; index < k_subcluster_histogram_size; index++)
	{
		subclusters_by_unique_surface_count[index] = 0;
		min_size_by_unique_surface_count[index] = REAL_MAX;
		max_size_by_unique_surface_count[index] = REAL_MIN;
	}
	csmemset(subclusters_by_unique_surface_count, 0, sizeof(subclusters_by_unique_surface_count));

	for (cluster_index = 0; cluster_index < clusters->count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters->get_element(cluster_index);

		if (!cluster->degenerate)
		{
			long subcluster_index;
			long cluster_subcluster_count = 0;

			cluster_count++;

			for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				structure_builder_subcluster const *subcluster = cluster->subclusters.get_element(subcluster_index);
				long histogram_index = MIN(subcluster->surface_count, k_subcluster_histogram_size - 1);

				if (subcluster->discarded || subcluster->surface_count == 0)
				{
					discarded_subcluster_count++;
				}
				else
				{
					real bounds_size[3] = { subcluster->bounds.x1 - subcluster->bounds.x0, subcluster->bounds.y1 - subcluster->bounds.y0, subcluster->bounds.z1 - subcluster->bounds.z0 };
					real small_size = MIN(bounds_size[0], MIN(bounds_size[1], bounds_size[2]));
					real size = MAX(bounds_size[0], MAX(bounds_size[1], bounds_size[2]));

					minimum_size = MIN(minimum_size, size);
					maximum_size = MAX(maximum_size, size);
					min_size_by_unique_surface_count[histogram_index] = MIN(min_size_by_unique_surface_count[histogram_index], size);
					max_size_by_unique_surface_count[histogram_index] = MAX(max_size_by_unique_surface_count[histogram_index], size);
					total_small_size += small_size;
					total_size += size;
					subcluster_count++;
					cluster_subcluster_count++;
				}

				if (!subcluster->discarded)
				{
					minimum_surface_count = MIN(minimum_surface_count, subcluster->surface_count);
					maximum_surface_count = MAX(maximum_surface_count, subcluster->surface_count);
					total_surface_count += subcluster->surface_count;
					subclusters_by_unique_surface_count[histogram_index]++;
				}
			}

			minimum_subcluster_count = MIN(minimum_subcluster_count, cluster_subcluster_count);
			maximum_subcluster_count = MAX(maximum_subcluster_count, cluster_subcluster_count);
		}
	}

	if (subcluster_count > 0)
	{
		long median_count = subcluster_count / 2 + 1;
		long count = 0;
		long mode_count = LONG_MIN;
		bool found_median = false; // never read, also in the original; the name is a guess

		for (long index = 0; index < k_subcluster_histogram_size; index++)
		{
			long histogram_count = subclusters_by_unique_surface_count[index];

			if (count < median_count && count + histogram_count >= median_count)
			{
				if (index == 0)
				{
					median = 0.0f;
				}
				else
				{
					real interp = (real)(median_count - count) / (real)histogram_count;

					match_assert(THIS_FILE, 754, (interp >= 0.0f) && (interp <= 1.0f));
					median = (real)(index - 1) + interp;
				}
			}
			count += histogram_count;

			if (histogram_count > mode_count)
			{
				mode_count = histogram_count;
				mode = index;
			}
		}
	}

	wprintf(c_string_resource(3657).c_str(), c_string_converter(description).get_wide());
	wprintf(c_string_resource(3658).c_str(), cluster_count, subcluster_count, minimum_subcluster_count, maximum_subcluster_count);
	if (subcluster_count > 0)
	{
		wprintf(c_string_resource(3659).c_str(), minimum_size, maximum_size, total_size / (real)subcluster_count, total_small_size / (real)subcluster_count);
		wprintf(c_string_resource(3660).c_str(), minimum_surface_count, maximum_surface_count, (real)total_surface_count / (real)subcluster_count, median, mode);
	}
}

/* empty in 2007; the name is a guess */
static void verify_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> const *connected_triangle_subcluster_indices, connected_geometry *connected)
{
}
