/* the empty() of array_template */
#define ARRAY_TEMPLATE_HAS_EMPTY

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "geometry/geometry_definitions_new.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_centroid_builder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_point_welder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_point_welder.cpp"

/* ---------- code */

connected_point_welder::connected_point_welder(connected_geometry *geometry, error_report_state *errors)
{
	match_assert(THIS_FILE, 55, geometry);

	this->geometry = geometry;
	this->errors = errors;
	this->verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_point_welder::~connected_point_welder(void)
{
}

bool connected_point_welder::weld(real precise_position_tolerance, real coarse_position_tolerance, real node_weight_tolerance)
{
	bool success = true;
	long precision;
	long pass;

	match_assert(THIS_FILE, 81, precise_position_tolerance>=0.0f);
	match_assert(THIS_FILE, 82, coarse_position_tolerance>=0.0f);
	match_assert(THIS_FILE, 83, node_weight_tolerance>=0.0f);

	pass = 0;
	for (precision = 0; precision < NUMBER_OF_CONNECTED_POINT_WELDER_PRECISIONS; precision++)
	{
		bool nothing_to_weld = false;
		unsigned long smallest_real_bits = 1;
		real const smallest_real = *(real *)&smallest_real_bits;
		real position_tolerance = precision == _connected_point_welder_precision_precise ? precise_position_tolerance : coarse_position_tolerance;

		position_epsilon = MAX(smallest_real, position_tolerance);
		position_epsilon_squared = MAX(smallest_real, position_tolerance * position_tolerance);
		node_weight_epsilon = MAX(smallest_real, node_weight_tolerance);
		precise_points_only = precision == _connected_point_welder_precision_precise;

		while (success && pass < MAXIMUM_CONNECTED_POINT_WELDER_PASSES)
		{
			begin(pass);

			diagnostics[pass].position_tolerance = position_epsilon;
			diagnostics[pass].node_weight_tolerance = node_weight_tolerance;
			diagnostics[pass].initial_point_count = geometry->points.count;
			diagnostics[pass].initial_vertex_count = geometry->vertices.count;
			diagnostics[pass].initial_edge_count = geometry->edges.count;
			diagnostics[pass].initial_triangle_count = geometry->triangles.count;

			if (build_points())
			{
				build_slice_groups();

				sort_point_references();
				match_assert(THIS_FILE, 121, check_point_reference_slice_ordering());
				build_point_groups();
				match_assert(THIS_FILE, 123, check_point_groups());
				build_point_group_neighbor_connectivity();
				match_assert(THIS_FILE, 125, check_point_group_neighbor_connectivity());

				point_slice_groups[_x].clear();
				point_slice_groups[_y].clear();
				point_slice_groups[_z].clear();

				build_point_references();
				build_point_neighborhoods();
				match_assert(THIS_FILE, 133, check_point_neighborhoods());
				weld_point_positions();
				weld_point_skinning();
				weld_points();

				point_groups.clear();
				point_references.clear();
				point_neighborhoods.clear();
			}
			else
			{
				nothing_to_weld = true;
			}

			end();

			if (diagnostics[pass].points_welded_count == 0)
			{
				if (!nothing_to_weld)
				{
					match_assert(THIS_FILE, 153, check_triangles());
				}

				break;
			}
			else if (pass == MAXIMUM_CONNECTED_POINT_WELDER_PASSES - 1)
			{
				match_report_error(THIS_FILE, 164)(errors, "unable to weld points", "points still not welded after maximum number of passes (%d)", MAXIMUM_CONNECTED_POINT_WELDER_PASSES);
				error(_error_silent, c_string_resource(3599).c_str());
				success = false;
			}

			pass++;
		}
	}

	return success;
}

void connected_point_welder::begin(long current_pass)
{
	match_assert(THIS_FILE, 182, geometry);

	match_assert(THIS_FILE, 184, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));

	match_assert(THIS_FILE, 186, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_edges_bit));

	match_assert(THIS_FILE, 188, current_pass>=0 && current_pass<MAXIMUM_CONNECTED_POINT_WELDER_PASSES);

	this->current_pass = current_pass;
	geometry->remove_section_status_relation(
		FLAG(_connected_geometry_status_points_separated_by_section_bit) |
		FLAG(_connected_geometry_status_points_sorted_by_section_bit) |
		FLAG(_connected_geometry_status_vertices_sorted_by_section_bit) |
		FLAG(_connected_geometry_status_edges_separated_by_section_bit) |
		FLAG(_connected_geometry_status_edges_sorted_by_section_bit) |
		FLAG(_connected_geometry_status_triangles_sorted_by_section_bit));
	csmemset(&diagnostics[current_pass], 0, sizeof(diagnostics[current_pass]));
}

bool connected_point_welder::build_points(void)
{
	long precise_point_count = 0;
	long coarse_point_count = 0;
	bool unused = false;
	long point_index;

	progress_new(c_string_resource(5101).c_str());

	point_references.clear();

	for (point_index = 0; point_index < geometry->points.count; point_index++)
	{
		connected_point const *point = geometry->points.get_element(point_index);

		progress_update(point_index, geometry->points.count);

		if (point->precise)
		{
			precise_point_count++;
		}
		else
		{
			coarse_point_count++;
		}

		if (point->precise && !precise_points_only)
		{
			/* a precise point is welded only in the precise pass */
		}
		else
		{
			point_reference *reference = point_references.get_new_element();

			csmemset(reference, NONE, sizeof(*reference));
			reference->point_index = point_index;
		}
	}

	progress_done();

	if (precise_points_only && precise_point_count == 0)
	{
		point_references.clear();
	}

	return !point_references.empty();
}

void connected_point_welder::build_slice_groups(void)
{
	progress_new(c_string_resource(5102).c_str());

	for (axis = _x; axis <= _z; axis++)
	{
		array_template<long> slice_point_counts;
		point_slice_group *slice;
		long slice_index;
		long reference_index;

		progress_update(axis, 3);

		point_references.sort(compare_point_references_by_position_component, this);
		slice_point_counts.clear();

		for (reference_index = 0; reference_index < point_references.count; reference_index++)
		{
			point_reference *reference = point_references.get_element(reference_index);
			real_point3d const *position = &geometry->points.get_element(reference->point_index)->position;

			if (reference_index == 0 || position->n[axis] - slice->range_min >= position_epsilon)
			{
				slice_index = point_slice_groups[axis].new_element_index();
				slice = point_slice_groups[axis].get_element(slice_index);
				slice->range_min = position->n[axis];
				slice_point_counts.new_element() = 0;
			}

			match_assert(THIS_FILE, 298, position->n[axis]>=slice->range_min);
			match_assert(THIS_FILE, 299, reference->slice_indices[axis]==NONE);

			slice->range_max = position->n[axis];
			reference->slice_indices[axis] = slice_index;
			slice_point_counts.element(slice_point_counts.count - 1)++;
		}

		for (slice_index = 0; slice_index < point_slice_groups[axis].count; slice_index++)
		{
			point_slice_group const *this_slice = point_slice_groups[axis].get_element(slice_index);

			match_assert(THIS_FILE, 314, this_slice->range_max - this_slice->range_min>=0.0f);
			match_assert(THIS_FILE, 315, this_slice->range_max - this_slice->range_min<position_epsilon);

			if (slice_index > 0)
			{
				point_slice_group const *prev_slice = point_slice_groups[axis].get_element(slice_index - 1);

				match_assert(THIS_FILE, 323, this_slice->range_min - prev_slice->range_max>0.0f);
				match_assert(THIS_FILE, 324, this_slice->range_min - prev_slice->range_min>=position_epsilon);
			}

			long point_count = slice_point_counts.element(slice_index);
			diagnostics[current_pass].slice_counts[axis]++;
			diagnostics[current_pass].maximum_points_per_slice[axis] = MAX(point_count, diagnostics[current_pass].maximum_points_per_slice[axis]);
		}
	}

	progress_done();
}

void connected_point_welder::sort_point_references(void)
{
	progress_new(c_string_resource(5103).c_str());
	point_references.sort(compare_point_references_by_slice_index, this);
	progress_done();
}

bool connected_point_welder::check_point_reference_slice_ordering(void) const
{
	bool success = true;

	return success;
}

void connected_point_welder::build_point_groups(void)
{
	point_group *group = NULL;
	long reference_index;

	progress_new(c_string_resource(5105).c_str());

	for (reference_index = 0; reference_index < point_references.count; reference_index++)
	{
		point_reference const *last_reference = reference_index > 0 ? point_references.get_element(reference_index - 1) : NULL;
		point_reference const *this_reference = point_references.get_element(reference_index);
		real_point3d const *position = &geometry->points.get_element(this_reference->point_index)->position;

		progress_update(reference_index, point_references.count);

		if (!last_reference || compare_point_references_by_slice_index(this_reference, last_reference, this))
		{
			group = point_groups.get_new_element();

			match_assert(THIS_FILE, 418, this_reference->slice_indices[_x]>=0 && this_reference->slice_indices[_x]<point_slice_groups[_x].count);
			match_assert(THIS_FILE, 419, this_reference->slice_indices[_y]>=0 && this_reference->slice_indices[_y]<point_slice_groups[_y].count);
			match_assert(THIS_FILE, 420, this_reference->slice_indices[_z]>=0 && this_reference->slice_indices[_z]<point_slice_groups[_z].count);

			group->slice_indices[_x] = this_reference->slice_indices[_x];
			group->slice_indices[_y] = this_reference->slice_indices[_y];
			group->slice_indices[_z] = this_reference->slice_indices[_z];
			group->bounds.x0 = group->bounds.x1 = position->x;
			group->bounds.y0 = group->bounds.y1 = position->y;
			group->bounds.z0 = group->bounds.z1 = position->z;
		}
		else
		{
			group->bounds.x0 = MIN(position->x, group->bounds.x0);
			group->bounds.x1 = MAX(position->x, group->bounds.x1);
			group->bounds.y0 = MIN(position->y, group->bounds.y0);
			group->bounds.y1 = MAX(position->y, group->bounds.y1);
			group->bounds.z0 = MIN(position->z, group->bounds.z0);
			group->bounds.z1 = MAX(position->z, group->bounds.z1);
		}

		match_assert(THIS_FILE, 438, group->bounds.x1 - group->bounds.x0>=0.0f && group->bounds.x1 - group->bounds.x0<position_epsilon);
		match_assert(THIS_FILE, 439, group->bounds.y1 - group->bounds.y0>=0.0f && group->bounds.y1 - group->bounds.y0<position_epsilon);
		match_assert(THIS_FILE, 440, group->bounds.z1 - group->bounds.z0>=0.0f && group->bounds.z1 - group->bounds.z0<position_epsilon);

		match_assert(THIS_FILE, 443, group->bounds.x0>=point_slice_groups[_x].get_element(group->slice_indices[_x])->range_min && group->bounds.x1<=point_slice_groups[_x].get_element(group->slice_indices[_x])->range_max);
		match_assert(THIS_FILE, 444, group->bounds.y0>=point_slice_groups[_y].get_element(group->slice_indices[_y])->range_min && group->bounds.y1<=point_slice_groups[_y].get_element(group->slice_indices[_y])->range_max);
		match_assert(THIS_FILE, 445, group->bounds.z0>=point_slice_groups[_z].get_element(group->slice_indices[_z])->range_min && group->bounds.z1<=point_slice_groups[_z].get_element(group->slice_indices[_z])->range_max);

		group->point_reference_indices.new_element() = reference_index;
	}

	for (long group_index = 0; group_index < point_groups.count; group_index++)
	{
		point_group const *group = point_groups.get_element(group_index);

		diagnostics[current_pass].group_count++;
		diagnostics[current_pass].maximum_points_per_group = MAX(group->point_reference_indices.count, diagnostics[current_pass].maximum_points_per_group);

		if (group->point_reference_indices.count > 1)
		{
			diagnostics[current_pass].nontrivial_group_count++;
		}
	}

	progress_done();
}

bool connected_point_welder::check_point_groups(void) const
{
	bool success = true;

	return success;
}

void connected_point_welder::build_point_group_neighbor_connectivity(void)
{
	long group_index;

	progress_new(c_string_resource(0x13f3).c_str());

	for (group_index = 0; group_index < point_groups.count; group_index++)
	{
		point_group *group = point_groups.get_element(group_index);
		long neighbor_group_count = 0;
		long slice_offsets[3];

		progress_update(group_index, point_groups.count);

		group->neighbor_group_indices.resize(3*3*3);

		for (slice_offsets[_z] = -1; slice_offsets[_z] <= 1; slice_offsets[_z]++)
		{
			point_slice_group const *slice_z = point_slice_groups[_z].try_and_get_element(group->slice_indices[_z] + slice_offsets[_z]);

			if (slice_z && slice_z->range_min - group->bounds.z1 < position_epsilon && group->bounds.z0 - slice_z->range_max < position_epsilon)
			{
				for (slice_offsets[_y] = -1; slice_offsets[_y] <= 1; slice_offsets[_y]++)
				{
					point_slice_group const *slice_y = point_slice_groups[_y].try_and_get_element(group->slice_indices[_y] + slice_offsets[_y]);

					if (slice_y && slice_y->range_min - group->bounds.y1 < position_epsilon && group->bounds.y0 - slice_y->range_max < position_epsilon)
					{
						for (slice_offsets[_x] = -1; slice_offsets[_x] <= 1; slice_offsets[_x]++)
						{
							point_slice_group const *slice_x = point_slice_groups[_x].try_and_get_element(group->slice_indices[_x] + slice_offsets[_x]);

							if (slice_x && slice_x->range_min - group->bounds.x1 < position_epsilon && group->bounds.x0 - slice_x->range_max < position_epsilon)
							{
								if (slice_offsets[_x] || slice_offsets[_y] || slice_offsets[_z])
								{
									long slice_indices[3];
									long neighbor_group_index;

									slice_indices[_x] = group->slice_indices[_x] + slice_offsets[_x];
									slice_indices[_y] = group->slice_indices[_y] + slice_offsets[_y];
									slice_indices[_z] = group->slice_indices[_z] + slice_offsets[_z];

									neighbor_group_index = point_groups.search(slice_indices, find_point_group_by_slice_index, this);

									if (neighbor_group_index != NONE)
									{
										point_group const *neighbor_group = point_groups.get_element(neighbor_group_index);

										match_assert(THIS_FILE, 623, neighbor_group->slice_indices[_x]==slice_indices[_x]);
										match_assert(THIS_FILE, 624, neighbor_group->slice_indices[_y]==slice_indices[_y]);
										match_assert(THIS_FILE, 625, neighbor_group->slice_indices[_z]==slice_indices[_z]);

										if (neighbor_group->bounds.x0 - group->bounds.x1 < position_epsilon &&
											group->bounds.x0 - neighbor_group->bounds.x1 < position_epsilon &&
											neighbor_group->bounds.y0 - group->bounds.y1 < position_epsilon &&
											group->bounds.y0 - neighbor_group->bounds.y1 < position_epsilon &&
											neighbor_group->bounds.z0 - group->bounds.z1 < position_epsilon &&
											group->bounds.z0 - neighbor_group->bounds.z1 < position_epsilon)
										{
											group->neighbor_group_indices.element(neighbor_group_count++) = neighbor_group_index;
										}
									}
								}
								else
								{
									group->neighbor_group_indices.element(neighbor_group_count++) = group_index;
								}
							}
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 647, neighbor_group_count>=1 && neighbor_group_count<3*3*3);

		group->neighbor_group_indices.resize(neighbor_group_count);

		if (neighbor_group_count > 1)
		{
			diagnostics[current_pass].groups_with_multiple_neighbors_count++;
			diagnostics[current_pass].group_adjacency_count += neighbor_group_count - 1;
			diagnostics[current_pass].maximum_neighbors_per_group = MAX(neighbor_group_count - 1, diagnostics[current_pass].maximum_neighbors_per_group);
		}
	}

	progress_done();
}

bool connected_point_welder::check_point_group_neighbor_connectivity(void) const
{
	bool success = true;

	return success;
}

void connected_point_welder::build_point_references(void)
{
	long group_index;

	progress_new(c_string_resource(5109).c_str());

	for (group_index = 0; group_index < point_groups.count; group_index++)
	{
		point_group const *group = point_groups.get_element(group_index);
		long i;

		progress_update(group_index, point_groups.count);

		for (i = 0; i < group->point_reference_indices.count; i++)
		{
			long reference_index = group->point_reference_indices.element(i);
			point_reference *reference = point_references.get_element(reference_index);

			match_assert(THIS_FILE, 738, reference->group_index==NONE);
			match_assert(THIS_FILE, 739, reference->neighborhood_index==NONE);

			reference->group_index = group_index;
		}
	}

	progress_done();
}

void connected_point_welder::build_point_neighborhoods(void)
{
	long reference_index;

	progress_new(c_string_resource(5110).c_str());

	for (reference_index = 0; reference_index < point_references.count; reference_index++)
	{
		point_reference *reference = point_references.get_element(reference_index);

		progress_update(reference_index, point_references.count);

		if (reference->neighborhood_index == NONE)
		{
			long neighborhood_index = point_neighborhoods.new_element_index();
			point_neighborhood *neighborhood = point_neighborhoods.get_element(neighborhood_index);
			long i = 0;

			reference->neighborhood_index = neighborhood_index;
			neighborhood->point_reference_indices.new_element() = reference_index;

			while (i < neighborhood->point_reference_indices.count)
			{
				long reference2_index = neighborhood->point_reference_indices.element(i++);
				point_reference const *reference2 = point_references.get_element(reference2_index);
				point_group const *group = point_groups.get_element(reference2->group_index);
				long j;

				match_assert(THIS_FILE, 800, reference2->neighborhood_index==neighborhood_index);

				for (j = 0; j < group->neighbor_group_indices.count; j++)
				{
					long neighbor_group_index = group->neighbor_group_indices.element(j);
					point_group const *neighbor_group = point_groups.get_element(neighbor_group_index);
					long k;

					for (k = 0; k < neighbor_group->point_reference_indices.count; k++)
					{
						long neighbor_reference_index = neighbor_group->point_reference_indices.element(k);
						point_reference *neighbor_reference = point_references.get_element(neighbor_reference_index);

						if (points_are_within_epsilon(reference2->point_index, neighbor_reference->point_index))
						{
							if (neighbor_reference->neighborhood_index == NONE)
							{
								neighbor_reference->neighborhood_index = neighborhood_index;
								neighborhood->point_reference_indices.new_element() = neighbor_reference_index;
							}
							else
							{
								match_assert(THIS_FILE, 823, neighbor_reference->neighborhood_index==neighborhood_index);
							}
						}
					}
				}
			}
		}
	}

	progress_done();
}

bool connected_point_welder::check_point_neighborhoods(void) const
{
	bool success = true;

	return success;
}

void connected_point_welder::weld_point_positions(void)
{
	long neighborhood_index;

	progress_new(c_string_resource(0x13f8).c_str());

	for (neighborhood_index = 0; neighborhood_index < point_neighborhoods.count; neighborhood_index++)
	{
		point_neighborhood const *neighborhood = point_neighborhoods.get_element(neighborhood_index);
		real_point3d position_sum = {0.0f, 0.0f, 0.0f};
		real_rectangle3d bounds;
		long neighborhood_first_point_index;
		long i;

		progress_update(neighborhood_index, point_neighborhoods.count);

		match_assert(THIS_FILE, 896, neighborhood->point_reference_indices.count>0);

		for (i = 0; i < neighborhood->point_reference_indices.count; i++)
		{
			long reference_index = neighborhood->point_reference_indices.element(i);
			long point_index = point_references.get_element(reference_index)->point_index;
			connected_point const *point = geometry->points.get_element(point_index);

			if (i == 0)
			{
				bounds.x0 = bounds.x1 = point->position.x;
				bounds.y0 = bounds.y1 = point->position.y;
				bounds.z0 = bounds.z1 = point->position.z;
				neighborhood_first_point_index = point_index;
			}
			else
			{
				bounds.x0 = MIN(point->position.x, bounds.x0);
				bounds.x1 = MAX(point->position.x, bounds.x1);
				bounds.y0 = MIN(point->position.y, bounds.y0);
				bounds.y1 = MAX(point->position.y, bounds.y1);
				bounds.z0 = MIN(point->position.z, bounds.z0);
				bounds.z1 = MAX(point->position.z, bounds.z1);
			}

			position_sum.x += point->position.x;
			position_sum.y += point->position.y;
			position_sum.z += point->position.z;
		}

		{
			connected_point *point = geometry->points.get_element(neighborhood_first_point_index);
			real dx, dy, dz;

			point->position.x = position_sum.x / neighborhood->point_reference_indices.count;
			point->position.y = position_sum.y / neighborhood->point_reference_indices.count;
			point->position.z = position_sum.z / neighborhood->point_reference_indices.count;

			dx = bounds.x1 - bounds.x0;
			dy = bounds.y1 - bounds.y0;
			dz = bounds.z1 - bounds.z0;

			diagnostics[current_pass].total_neighborhood_position_error += (dx + dy + dz) / 3.0f;
			diagnostics[current_pass].maximum_neighborhood_position_error = MAX(MAX(dx, MAX(dy, dz)), diagnostics[current_pass].maximum_neighborhood_position_error);
		}

		{
			array_template<long> point_subneighborhood_indices;
			long subneighborhood_count = 0;

			point_subneighborhood_indices.resize_fill(geometry->points.count, NONE);

			for (i = 0; i < neighborhood->point_reference_indices.count; i++)
			{
				long reference_index1 = neighborhood->point_reference_indices.element(i);
				long point_index1 = point_references.get_element(reference_index1)->point_index;
				connected_point const *point1 = geometry->points.get_element(point_index1);

				long subneighborhood_index = point_subneighborhood_indices.element(point_index1);

				if (subneighborhood_index == NONE)
				{
					long subneighborhood_point_count = 1;
					long j;

					subneighborhood_index = subneighborhood_count++;
					point_subneighborhood_indices.element(point_index1) = subneighborhood_index;

					for (j = i + 1; j < neighborhood->point_reference_indices.count; j++)
					{
						long reference_index2 = neighborhood->point_reference_indices.element(j);
						long point_index2 = point_references.get_element(reference_index2)->point_index;
						connected_point const *point2 = geometry->points.get_element(point_index2);

						if (csmemcmp(&point1->position, &point2->position, sizeof(point1->position)) == 0 &&
							csmemcmp(point1->node_indices, point2->node_indices, sizeof(point1->node_indices)) == 0 &&
							csmemcmp(point1->node_weights, point2->node_weights, sizeof(point1->node_weights)) == 0)
						{
							long subneighborhood_index2 = point_subneighborhood_indices.element(point_index2);

							match_assert(THIS_FILE, 978, subneighborhood_index2==NONE);

							point_subneighborhood_indices.element(point_index2) = subneighborhood_index;
							subneighborhood_point_count++;
						}
					}

					diagnostics[current_pass].nontrivial_subneighborhood_count += subneighborhood_point_count > 1;
					diagnostics[current_pass].maximum_points_per_subneighborhood = MAX(subneighborhood_point_count, diagnostics[current_pass].maximum_points_per_subneighborhood);
				}
			}

			match_assert(THIS_FILE, 989, subneighborhood_count>0 && subneighborhood_count<=neighborhood->point_reference_indices.count);

			diagnostics[current_pass].subneighborhood_count += subneighborhood_count;
			diagnostics[current_pass].nontrivial_neighborhood_count += subneighborhood_count > 1;
			diagnostics[current_pass].maximum_subneighborhoods_per_neighborhood = MAX(subneighborhood_count, diagnostics[current_pass].maximum_subneighborhoods_per_neighborhood);
		}
	}

	diagnostics[current_pass].neighborhood_count = point_neighborhoods.count;

	progress_done();
}

void connected_point_welder::weld_point_skinning(void)
{
	if (geometry->forced_geometry_classification != _geometry_classification_world)
	{
		long neighborhood_index;

		progress_new(c_string_resource(5113).c_str());

		for (neighborhood_index = 0; neighborhood_index < point_neighborhoods.count; neighborhood_index++)
		{
			point_neighborhood const *neighborhood = point_neighborhoods.get_element(neighborhood_index);
			array_template<long> point_indices;
			long i;

			progress_update(neighborhood_index, point_neighborhoods.count);

			match_assert(THIS_FILE, 1024, neighborhood->point_reference_indices.count>0);

			point_indices.resize(neighborhood->point_reference_indices.count);

			for (i = 0; i < neighborhood->point_reference_indices.count; i++)
			{
				long reference_index = neighborhood->point_reference_indices.element(i);
				long point_index = point_references.get_element(reference_index)->point_index;

				point_indices.element(i) = point_index;
			}

			{
				connected_centroid_builder centroid_builder;
				long reference_index = neighborhood->point_reference_indices.element(0);
				long point_index = point_references.get_element(reference_index)->point_index;
				connected_point *point = geometry->points.get_element(point_index);

				centroid_builder.build(&geometry->points, &point_indices, MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT, NULL, NULL, point->node_indices, point->node_weights);
			}
		}

		progress_done();
	}
}

void connected_point_welder::weld_points(void)
{
	long neighborhood_index;

	progress_new(c_string_resource(5114).c_str());

	for (neighborhood_index = 0; neighborhood_index < point_neighborhoods.count; neighborhood_index++)
	{
		point_neighborhood const *neighborhood = point_neighborhoods.get_element(neighborhood_index);
		long welded_point_index = NONE;
		long i;

		progress_update(neighborhood_index, point_neighborhoods.count);

		for (i = 0; i < neighborhood->point_reference_indices.count; i++)
		{
			long reference_index = neighborhood->point_reference_indices.element(i);
			long point_index = point_references.get_element(reference_index)->point_index;

			if (welded_point_index == NONE)
			{
				welded_point_index = point_index;
			}
			else
			{
				welded_point_index = geometry->weld_point(point_index, welded_point_index);
			}
		}
	}

	progress_done();
}

void connected_point_welder::end(void)
{
	match_assert(THIS_FILE, 1100, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_welded_points_bit, true);

	geometry->flush_discarded_geometry();
	geometry->reapply_geometry_classifications();

	diagnostics[current_pass].points_welded_count = diagnostics[current_pass].initial_point_count - geometry->points.count;

	if (verbose && (current_pass == 0 || diagnostics[current_pass].points_welded_count > 0))
	{
		print_diagnostics();
	}
}

bool connected_point_welder::check_triangles(void)
{
	bool success = true;
	long triangle_index;

	match_assert(THIS_FILE, 1122, geometry);
	match_assert(THIS_FILE, 1123, TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_points_bit));

	for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
		long edge_num;

		for (edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
		{
			connected_vertex const *vertex1 = geometry->vertices.get_element(triangle->vertex_indices[edge_num]);
			connected_vertex const *vertex2 = geometry->vertices.get_element(triangle->vertex_indices[(edge_num + 1) % k_vertices_per_triangle_count]);
			connected_point const *point1 = geometry->points.get_element(vertex1->point_index);
			connected_point const *point2 = geometry->points.get_element(vertex2->point_index);

			if (!precise_points_only && (point1->precise || point2->precise))
			{
				/* the points of a precise pass were not welded together with these */
			}
			else
			{
				match_assert(THIS_FILE, 1144, !points_are_within_epsilon(vertex1->point_index, vertex2->point_index));
			}
		}
	}

	return success;
}

void connected_point_welder::print_diagnostics(void)
{
	char const *num_strings[MAXIMUM_CONNECTED_POINT_WELDER_PASSES] = {"first", "second", "third"};

	match_assert(THIS_FILE, 1165, geometry);
	match_assert(THIS_FILE, 1166, TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_points_bit));

	wprintf(
		c_string_resource(3600).c_str(),
		num_strings[current_pass],
		diagnostics[current_pass].position_tolerance,
		diagnostics[current_pass].node_weight_tolerance,
		diagnostics[current_pass].initial_point_count);

	wprintf(
		c_string_resource(3604).c_str(),
		diagnostics[current_pass].nontrivial_neighborhood_count,
		diagnostics[current_pass].neighborhood_count,
		diagnostics[current_pass].nontrivial_subneighborhood_count,
		diagnostics[current_pass].subneighborhood_count,
		diagnostics[current_pass].neighborhood_count > 0 ? (real)diagnostics[current_pass].subneighborhood_count / (real)diagnostics[current_pass].neighborhood_count : 0.0f,
		diagnostics[current_pass].maximum_subneighborhoods_per_neighborhood,
		diagnostics[current_pass].subneighborhood_count > 0 ? (real)diagnostics[current_pass].initial_point_count / (real)diagnostics[current_pass].subneighborhood_count : 0.0f,
		diagnostics[current_pass].maximum_points_per_subneighborhood);

	wprintf(
		c_string_resource(3612).c_str(),
		diagnostics[current_pass].neighborhood_count > 0 ? diagnostics[current_pass].total_neighborhood_position_error / (real)diagnostics[current_pass].neighborhood_count : 0.0f,
		diagnostics[current_pass].maximum_neighborhood_position_error);

	wprintf(
		c_string_resource(3614).c_str(),
		diagnostics[current_pass].group_count,
		diagnostics[current_pass].nontrivial_group_count,
		diagnostics[current_pass].group_count > 0 ? (real)diagnostics[current_pass].initial_point_count / (real)diagnostics[current_pass].group_count : 0.0f,
		diagnostics[current_pass].maximum_points_per_group,
		diagnostics[current_pass].groups_with_multiple_neighbors_count,
		diagnostics[current_pass].group_adjacency_count / 2,
		diagnostics[current_pass].group_count > 0 ? (real)diagnostics[current_pass].group_adjacency_count / (real)diagnostics[current_pass].group_count : 0.0f,
		diagnostics[current_pass].maximum_neighbors_per_group,
		diagnostics[current_pass].slice_counts[_x],
		diagnostics[current_pass].slice_counts[_y],
		diagnostics[current_pass].slice_counts[_z],
		diagnostics[current_pass].slice_counts[_x] > 0 ? (real)diagnostics[current_pass].initial_point_count / (real)diagnostics[current_pass].slice_counts[_x] : 0.0f,
		diagnostics[current_pass].slice_counts[_y] > 0 ? (real)diagnostics[current_pass].initial_point_count / (real)diagnostics[current_pass].slice_counts[_y] : 0.0f,
		diagnostics[current_pass].slice_counts[_z] > 0 ? (real)diagnostics[current_pass].initial_point_count / (real)diagnostics[current_pass].slice_counts[_z] : 0.0f,
		diagnostics[current_pass].maximum_points_per_slice[_x],
		diagnostics[current_pass].maximum_points_per_slice[_y],
		diagnostics[current_pass].maximum_points_per_slice[_z]);

	wprintf(c_string_resource(3631).c_str(), diagnostics[current_pass].initial_point_count - geometry->points.count);
	wprintf(c_string_resource(3632).c_str(), diagnostics[current_pass].initial_vertex_count - geometry->vertices.count);
	wprintf(c_string_resource(3633).c_str(), diagnostics[current_pass].initial_edge_count - geometry->edges.count);
	wprintf(c_string_resource(3634).c_str(), diagnostics[current_pass].initial_triangle_count - geometry->triangles.count);
}

bool connected_point_welder::points_are_within_epsilon(long point_index0, long point_index1) const
{
	connected_point const *point0 = geometry->points.get_element(point_index0);
	connected_point const *point1 = geometry->points.get_element(point_index1);

	if (distance_squared3d(&point0->position, &point1->position) < position_epsilon_squared)
	{
		return geometry->compare_node_weighting(point0->node_indices, point0->node_weights, point1->node_indices, point1->node_weights, node_weight_epsilon);
	}

	return false;
}

bool connected_point_welder::compare_point_references_by_position_component(point_reference const *a, point_reference const *b, void const *data)
{
	connected_point_welder const *_this = (connected_point_welder const *)data;
	connected_point const *point_a;
	connected_point const *point_b;

	match_assert(THIS_FILE, 1288, _this);

	point_a = _this->geometry->points.get_element(a->point_index);
	point_b = _this->geometry->points.get_element(b->point_index);

	return point_a->position.n[_this->axis] > point_b->position.n[_this->axis];
}

bool connected_point_welder::compare_point_references_by_slice_index(point_reference const *a, point_reference const *b, void const *data)
{
	if (a->slice_indices[_z] > b->slice_indices[_z])
	{
		return true;
	}

	if (a->slice_indices[_z] < b->slice_indices[_z])
	{
		return false;
	}

	if (a->slice_indices[_y] > b->slice_indices[_y])
	{
		return true;
	}

	if (a->slice_indices[_y] < b->slice_indices[_y])
	{
		return false;
	}

	if (a->slice_indices[_x] > b->slice_indices[_x])
	{
		return true;
	}

	if (a->slice_indices[_x] < b->slice_indices[_x])
	{
		return false;
	}

	return false;
}

long connected_point_welder::find_point_group_by_slice_index(void const *key, void const *element, void const *data)
{
	long const *slice_indices = (long const *)key;
	point_group const *group = (point_group const *)element;

	if (slice_indices[_z] > group->slice_indices[_z])
	{
		return 1;
	}

	if (slice_indices[_z] < group->slice_indices[_z])
	{
		return -1;
	}

	if (slice_indices[_y] > group->slice_indices[_y])
	{
		return 1;
	}

	if (slice_indices[_y] < group->slice_indices[_y])
	{
		return -1;
	}

	if (slice_indices[_x] > group->slice_indices[_x])
	{
		return 1;
	}

	if (slice_indices[_x] < group->slice_indices[_x])
	{
		return -1;
	}

	return 0;
}

/* not called; the name is a guess after the one above */
long connected_point_welder::find_point_reference_by_slice_index(void const *key, void const *element, void const *data)
{
	long const *slice_indices = (long const *)key;
	point_reference const *reference = (point_reference const *)element;

	if (slice_indices[_z] > reference->slice_indices[_z])
	{
		return 1;
	}

	if (slice_indices[_z] < reference->slice_indices[_z])
	{
		return -1;
	}

	if (slice_indices[_y] > reference->slice_indices[_y])
	{
		return 1;
	}

	if (slice_indices[_y] < reference->slice_indices[_y])
	{
		return -1;
	}

	if (slice_indices[_x] > reference->slice_indices[_x])
	{
		return 1;
	}

	if (slice_indices[_x] < reference->slice_indices[_x])
	{
		return -1;
	}

	return 0;
}
