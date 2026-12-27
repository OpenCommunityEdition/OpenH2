#ifndef __CONNECTED_GEOMETRY_VERTEX_WELDER_H__
#define __CONNECTED_GEOMETRY_VERTEX_WELDER_H__
#pragma once

/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- types */

class connected_vertex_welder
{
public:
	connected_vertex_welder(connected_geometry *geometry, error_report_state *error_state);
	~connected_vertex_welder(void);
	bool weld(real const *const texcoord_tolerances, real normal_tolerance);

private:
	void begin(void);
	void weld_vertices(void);
	void reassign_point_section_indices(void);
	void end(void);
	void print_diagnostics(void);

	struct
	{
		real texcoord_tolerances[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
		real normal_tolerance;
		long initial_vertex_count;
		long active_texcoord_count;
		real texcoord_merge_delta_sums[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
		real maximum_texcoord_merge_deltas[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
		real minimum_texcoord_merge_deltas[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
		real normal_merge_delta_sum;
		real maximum_normal_merge_delta;
		real minimum_normal_merge_delta;
		long texcoord_merge_counts[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
		long normal_merge_count;
		long vertex_weld_count;
		long maximum_vertices_welded_per_point;
	} diagnostics;
	connected_geometry *geometry;
	error_report_state *error_state;
	bool verbose;
	real texcoord_tolerances[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];
	real normal_tolerance_cosine;
};

#endif // __CONNECTED_GEOMETRY_VERTEX_WELDER_H__
