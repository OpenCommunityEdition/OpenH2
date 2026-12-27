/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_vertex_welder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_vertex_welder.cpp"

/* ---------- code */

connected_vertex_welder::connected_vertex_welder(connected_geometry *geometry, error_report_state *error_state)
{
	match_assert(THIS_FILE, 17, geometry);
	this->geometry = geometry;
	this->error_state = error_state;
	verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_vertex_welder::~connected_vertex_welder(void)
{
}

bool connected_vertex_welder::weld(real const *const texcoord_tolerances, real normal_tolerance)
{
	long const smallest_real = 1;
	long texcoord_index;

	match_assert(THIS_FILE, 46, texcoord_tolerances);
	match_assert(THIS_FILE, 47, normal_tolerance>=0.0f && normal_tolerance<=180.0f);

	for (texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
	{
		match_assert(THIS_FILE, 51, texcoord_tolerances[texcoord_index]>=0.0f);
		this->texcoord_tolerances[texcoord_index] = MAX(*(real *)&smallest_real, texcoord_tolerances[texcoord_index]);
	}

	normal_tolerance_cosine = PIN(cosine(normal_tolerance * (_pi / 180.0f)), -1.0f, 1.0f);

	begin();

	csmemcpy(diagnostics.texcoord_tolerances, texcoord_tolerances, sizeof(diagnostics.texcoord_tolerances));
	diagnostics.normal_tolerance = normal_tolerance;
	diagnostics.initial_vertex_count = geometry->vertices.count;

	if (geometry->vertices.count > 0)
	{
		weld_vertices();
		reassign_point_section_indices();
	}

	end();

	return true;
}

void connected_vertex_welder::begin(void)
{
	match_assert(THIS_FILE, 81, geometry);
	match_assert(THIS_FILE, 82, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 83, TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_points_bit));
	match_assert(THIS_FILE, 84, !TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
	match_assert(THIS_FILE, 85, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));

	geometry->remove_section_status_relation(
		FLAG(_connected_geometry_status_points_separated_by_section_bit)
		| FLAG(_connected_geometry_status_points_sorted_by_section_bit)
		| FLAG(_connected_geometry_status_vertices_separated_by_section_bit)
		| FLAG(_connected_geometry_status_vertices_sorted_by_section_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_vertex_welder::weld_vertices(void)
{
	progress_new("welding vertices");
	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		connected_point const *point = geometry->points.get_element(point_index);

		progress_update(point_index, geometry->points.count);
		for (long i = 0; i < point->associated_vertex_indices.count; i++)
		{
			long vertex_index = point->associated_vertex_indices.element(i);

			if (!geometry->is_vertex_discarded(vertex_index))
			{
				connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);

				match_assert(THIS_FILE, 122, vertex->point_index==point_index);
				for (long j = i + 1; j < point->associated_vertex_indices.count; j++)
				{
					long vertex_index2 = point->associated_vertex_indices.element(j);

					if (!geometry->is_vertex_discarded(vertex_index2))
					{
						connected_vertex const *vertex2 = geometry->vertices.get_element(vertex_index2);
						real dt[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
						bool weld = true;

						for (long texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
						{
							real u_delta = vertex2->texcoords[texcoord_index].u - vertex->texcoords[texcoord_index].u;
							real v_delta = vertex2->texcoords[texcoord_index].v - vertex->texcoords[texcoord_index].v;

							u_delta = fabs(u_delta);
							v_delta = fabs(v_delta);

							real texcoord_delta = MAX(u_delta, v_delta);

							dt[texcoord_index] = texcoord_delta;
							if (texcoord_delta > 0.0f)
							{
								diagnostics.active_texcoord_count = MAX(texcoord_index + 1, diagnostics.active_texcoord_count);
							}

							if (texcoord_delta >= texcoord_tolerances[texcoord_index])
							{
								weld = false;
								break;
							}
						}

						if (weld)
						{
							real normal_cosine = PIN(dot_product3d(&vertex2->normal, &vertex->normal), -1.0f, 1.0f);

							if (!(normal_cosine <= normal_tolerance_cosine
								|| (normal_cosine == normal_tolerance_cosine && normal_tolerance_cosine == 1.0f)))
							{
								geometry->merge_vertex(vertex_index2, vertex_index);
								match_assert(THIS_FILE, 175, !geometry->is_vertex_discarded(vertex_index));
								match_assert(THIS_FILE, 176, geometry->is_vertex_discarded(vertex_index2));
								j--;

								real normal_delta = (real)acos(normal_cosine);
								normal_delta *= 57.2957795f;
								diagnostics.normal_merge_delta_sum += normal_delta;
								diagnostics.maximum_normal_merge_delta = MAX(normal_delta, diagnostics.maximum_normal_merge_delta);
								if (normal_cosine != 1.0f)
								{
									if (diagnostics.minimum_normal_merge_delta == 0.0f)
									{
										diagnostics.minimum_normal_merge_delta = normal_delta;
									}
									else
									{
										diagnostics.minimum_normal_merge_delta = MIN(normal_delta, diagnostics.minimum_normal_merge_delta);
									}
									diagnostics.normal_merge_count++;
								}

								for (long texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
								{
									real texcoord_delta = dt[texcoord_index];

									diagnostics.texcoord_merge_delta_sums[texcoord_index] += texcoord_delta;
									diagnostics.maximum_texcoord_merge_deltas[texcoord_index] = MAX(texcoord_delta, diagnostics.maximum_texcoord_merge_deltas[texcoord_index]);
									if (texcoord_delta > 0.0f)
									{
										if (diagnostics.minimum_texcoord_merge_deltas[texcoord_index] == 0.0f)
										{
											diagnostics.minimum_texcoord_merge_deltas[texcoord_index] = texcoord_delta;
										}
										else
										{
											diagnostics.minimum_texcoord_merge_deltas[texcoord_index] = MIN(texcoord_delta, diagnostics.minimum_texcoord_merge_deltas[texcoord_index]);
										}
										diagnostics.texcoord_merge_counts[texcoord_index]++;
									}
								}

								diagnostics.vertex_weld_count++;
							}
						}
					}
				}
			}
		}
	}
	progress_done();
}

void connected_vertex_welder::reassign_point_section_indices(void)
{
	progress_new("reassigning point section indices");
	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		connected_point *point = geometry->points.get_element(point_index);

		progress_update(point_index, geometry->points.count);
		point->section_index = geometry->compute_point_section_index(point_index);
		diagnostics.maximum_vertices_welded_per_point = MAX(point->associated_vertex_indices.count - 1, diagnostics.maximum_vertices_welded_per_point);
	}
	progress_done();
}

void connected_vertex_welder::end(void)
{
	match_assert(THIS_FILE, 265, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_welded_vertices_bit, true);
	geometry->flush_discarded_geometry();

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_vertex_welder::print_diagnostics(void)
{
	long texcoord_index;

	match_assert(THIS_FILE, 284, geometry);
	match_assert(THIS_FILE, 285, TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));

	printf("vertex welder diagnostics:\r\n");
	for (texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
	{
		printf("\ttexcoord#%d tolerance....................%f\r\n", texcoord_index, diagnostics.texcoord_tolerances[texcoord_index]);
	}
	printf("\tnormal tolerance........................%f (degrees)\r\n"
		"\tactive texcoord channels................%d\r\n",
		diagnostics.normal_tolerance,
		diagnostics.active_texcoord_count);
	for (texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
	{
		printf("\ttexcoord#%d merge count (non-trivial)....%d\r\n", texcoord_index, diagnostics.texcoord_merge_counts[texcoord_index]);
		if (diagnostics.texcoord_merge_counts[texcoord_index] > 0)
		{
			printf("\ttexcoord#%d merge deltas (avg, non-zero).%f\r\n"
				"\ttexcoord#%d merge deltas (min, non-zero).%f\r\n"
				"\ttexcoord#%d merge deltas (max)...........%f\r\n",
				texcoord_index,
				diagnostics.texcoord_merge_delta_sums[texcoord_index] / diagnostics.texcoord_merge_counts[texcoord_index],
				texcoord_index,
				diagnostics.minimum_texcoord_merge_deltas[texcoord_index],
				texcoord_index,
				diagnostics.maximum_texcoord_merge_deltas[texcoord_index]);
		}
	}
	printf("\tnormal merge count (non-trivial)........%d\r\n", diagnostics.normal_merge_count);
	if (diagnostics.normal_merge_count > 0)
	{
		printf("\tnormal merge deltas (avg, non-zero).....%f (degrees)\r\n"
			"\tnormal merge deltas (min, non-zero).....%f (degrees)\r\n"
			"\tnormal merge deltas (max)...............%f (degrees)\r\n",
			diagnostics.normal_merge_delta_sum / diagnostics.normal_merge_count,
			diagnostics.minimum_normal_merge_delta,
			diagnostics.maximum_normal_merge_delta);
	}
	printf("\tinitial vertex count....................%d\r\n"
		"\tvertex weld count.......................%d\r\n"
		"\tvertices welded per point (max).........%d\r\n",
		diagnostics.initial_vertex_count,
		diagnostics.vertex_weld_count,
		diagnostics.maximum_vertices_welded_per_point);
}
