/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_edge_builder.h"

/* ---------- constants */

#define THIS_FILE "geometry\\connected_geometry\\process\\connected_geometry_edge_builder.cpp"

/* ---------- code */

connected_edge_builder::connected_edge_builder(connected_geometry *geometry, error_report_state *errors)
{
	match_assert(THIS_FILE, 16, geometry);

	this->geometry = geometry;
	this->errors = errors;
	this->verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_edge_builder::~connected_edge_builder(void)
{
}

bool connected_edge_builder::build(void)
{
	begin();

	if (geometry->triangles.count > 0)
	{
		long triangle_index;

		progress_new("building edges");

		for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
			long edge_num;

			progress_update(triangle_index, geometry->triangles.count);

			for (edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
			{
				connected_vertex const *vertex0 = geometry->vertices.get_element(triangle->vertex_indices[edge_num]);
				connected_point *point0 = geometry->points.get_element(vertex0->point_index);
				connected_vertex const *vertex1 = geometry->vertices.get_element(triangle->vertex_indices[(edge_num + 1) % k_vertices_per_triangle_count]);
				bool found = false;
				long i;

				match_assert(THIS_FILE, 64, triangle->edge_designators[edge_num]==NONE);

				for (i = 0; i < point0->adjacent_edge_designators.count; i++)
				{
					long edge_designator = *point0->adjacent_edge_designators.get_element(i);
					long edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator);
					connected_edge *edge = geometry->edges.get_element(POINT_EDGE_DESIGNATOR_INDEX(edge_designator));

					match_assert(THIS_FILE, 73, edge_endpoint>=0 && edge_endpoint<k_vertices_per_line_count);

					if (edge->point_indices[1 - edge_endpoint] == vertex1->point_index)
					{
						triangle->edge_designators[edge_num] = edge_designator;
						edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, edge_endpoint);

						if (edge->section_index != triangle->section_index)
						{
							edge->section_index = NONE;
						}

						found = true;
						break;
					}
				}

				if (!found)
				{
					long edge_index = geometry->edges.new_element_index();
					connected_edge *edge = geometry->edges.get_element(edge_index);
					long point_num;

					triangle->edge_designators[edge_num] = TRIANGLE_EDGE_DESIGNATOR(edge_index, false);

					edge->point_indices[0] = vertex0->point_index;
					edge->point_indices[1] = vertex1->point_index;
					edge->section_index = triangle->section_index;
					edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, false);

					for (point_num = 0; point_num < k_vertices_per_line_count; point_num++)
					{
						connected_point *point = geometry->points.get_element(edge->point_indices[point_num]);

						point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(edge_index, point_num);
					}
				}
			}
		}

		progress_done();
	}

	end();

	return true;
}

void connected_edge_builder::begin(void)
{
	match_assert(THIS_FILE, 130, geometry);

	match_assert(THIS_FILE, 132, TEST_FLAG(geometry->status_flags, _connected_geometry_status_built_geometry_bit));

	match_assert(THIS_FILE, 134, !TEST_FLAG(geometry->status_flags, _connected_geometry_status_built_edges_bit));

	geometry->remove_section_status_relation(
		FLAG(_connected_geometry_status_edges_separated_by_section_bit) |
		FLAG(_connected_geometry_status_edges_sorted_by_section_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_edge_builder::end(void)
{
	match_assert(THIS_FILE, 149, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_edges_bit, true);

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_edge_builder::print_diagnostics(void)
{
	match_assert(THIS_FILE, 163, geometry);
	match_assert(THIS_FILE, 164, TEST_FLAG(geometry->status_flags, _connected_geometry_status_built_edges_bit));
}
