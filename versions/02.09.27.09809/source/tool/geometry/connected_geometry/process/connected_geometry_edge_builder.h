#ifndef __CONNECTED_GEOMETRY_EDGE_BUILDER_H__
#define __CONNECTED_GEOMETRY_EDGE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- constants */

#define CONNECTED_GEOMETRY_EDGE_BUILDER_H "..\\..\\source\\tool\\geometry\\connected_geometry\\process\\connected_geometry_edge_builder.h"

/* ---------- types */

struct connected_edge_builder_diagnostics
{
	long unused;
};

class connected_edge_builder
{
public:
	connected_edge_builder(connected_geometry *geometry, error_report_state *errors, bool check_edges);
	~connected_edge_builder(void);

	bool build(void);

private:
	void begin(void);
	void end(void);
	void print_diagnostics(void);

	/* only for the part of build() that is switched off; inferred from Halo 2 Vista (August 2007), as are the lines of their assertions, the names are ours */
	void create_triangle(long triangle_index, long vertex0_index, long vertex1_index, long vertex2_index, long edge0_index, long edge1_index, long edge2_index);
	void create_edge(long edge_index, long point0_index, long point1_index);
	void discard_triangle(long triangle_index, array_template<bool> *discarded_triangle_flags);
	void discard_edge(long edge_index, array_template<bool> *discarded_edge_flags);

	connected_edge_builder_diagnostics diagnostics;
	connected_geometry *geometry;
	error_report_state *errors;
	bool verbose;
	bool check_edges;
};

/* ---------- inline code */

inline void connected_edge_builder::create_triangle(long triangle_index, long vertex0_index, long vertex1_index, long vertex2_index, long edge0_index, long edge1_index, long edge2_index)
{
	connected_triangle *triangle = geometry->triangles.get_element(triangle_index);

	match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 110, !geometry->is_triangle_discarded(triangle_index));

	triangle->vertex_indices[0] = vertex0_index;
	triangle->vertex_indices[1] = vertex1_index;
	triangle->vertex_indices[2] = vertex2_index;
	triangle->edge_designators[0] = TRIANGLE_EDGE_DESIGNATOR(edge0_index, false);
	triangle->edge_designators[1] = TRIANGLE_EDGE_DESIGNATOR(edge1_index, false);
	triangle->edge_designators[2] = TRIANGLE_EDGE_DESIGNATOR(edge2_index, false);

	for (long vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
	{
		connected_vertex *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_num]);

		*vertex->associated_triangle_designators.get_new_element() = VERTEX_TRIANGLE_DESIGNATOR(triangle_index, vertex_num);
	}

	for (long edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
	{
		long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[edge_num]);
		bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(triangle->edge_designators[edge_num]);
		connected_edge *edge = geometry->edges.get_element(edge_index);

		*edge->adjacent_triangle_designators.get_new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, edge_reversed);
	}
}

inline void connected_edge_builder::create_edge(long edge_index, long point0_index, long point1_index)
{
	connected_edge *edge = geometry->edges.get_element(edge_index);

	match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 151, !geometry->is_edge_discarded(edge_index));

	edge->point_indices[0] = point0_index;
	edge->point_indices[1] = point1_index;

	for (long edge_endpoint = 0; edge_endpoint < k_vertices_per_line_count; edge_endpoint++)
	{
		connected_point *point = geometry->points.get_element(edge->point_indices[edge_endpoint]);

		*point->adjacent_edge_designators.get_new_element() = POINT_EDGE_DESIGNATOR(edge_index, edge_endpoint);
	}

	edge->section_index = geometry->compute_edge_section_index(edge_index);
}

inline void connected_edge_builder::discard_triangle(long triangle_index, array_template<bool> *discarded_triangle_flags)
{
	connected_triangle *triangle = geometry->triangles.get_element(triangle_index);

	match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 177, discarded_triangle_flags);
	match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 178, discarded_triangle_flags->count<=triangle_index || !discarded_triangle_flags->element(triangle_index));

	for (long vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
	{
		long vertex_index = triangle->vertex_indices[vertex_num];
		bool deleted = geometry->delete_vertex_triangle_designator(vertex_index, VERTEX_TRIANGLE_DESIGNATOR(triangle_index, vertex_num));

		match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 188, deleted);
	}

	for (long edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
	{
		long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[edge_num]);
		bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(triangle->edge_designators[edge_num]);
		bool deleted = geometry->delete_edge_triangle_designator(edge_index, EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, edge_reversed));

		match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 200, deleted);
	}

	if (discarded_triangle_flags->count <= triangle_index)
	{
		discarded_triangle_flags->resize_fill(triangle_index + 1, 0);
	}

	discarded_triangle_flags->element(triangle_index) = true;
}

inline void connected_edge_builder::discard_edge(long edge_index, array_template<bool> *discarded_edge_flags)
{
	connected_edge *edge = geometry->edges.get_element(edge_index);

	match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 220, discarded_edge_flags);
	match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 221, discarded_edge_flags->count<=edge_index || !discarded_edge_flags->element(edge_index));

	for (long edge_endpoint = 0; edge_endpoint < k_vertices_per_line_count; edge_endpoint++)
	{
		long point_index = edge->point_indices[edge_endpoint];
		bool deleted = geometry->delete_point_edge_designator(point_index, POINT_EDGE_DESIGNATOR(edge_index, edge_endpoint));

		match_assert(CONNECTED_GEOMETRY_EDGE_BUILDER_H, 231, deleted);
	}

	if (discarded_edge_flags->count <= edge_index)
	{
		discarded_edge_flags->resize_fill(edge_index + 1, 0);
	}

	discarded_edge_flags->element(edge_index) = true;
}

#endif // __CONNECTED_GEOMETRY_EDGE_BUILDER_H__
