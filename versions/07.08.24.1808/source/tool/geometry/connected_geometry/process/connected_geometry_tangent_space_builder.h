#ifndef __CONNECTED_GEOMETRY_TANGENT_SPACE_BUILDER_H__
#define __CONNECTED_GEOMETRY_TANGENT_SPACE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- types */

struct connected_triangle_tangent_space
{
	real_vector3d vertex_tangents[k_vertices_per_triangle_count];
	bool degenerate;
	bool mirrored;
	char tangent_space_type;
	char texcoord_index;
};

struct connected_triangle_tangent_spaces
{
	real_vector3d normal;
	connected_triangle_tangent_space tangent_spaces[MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY];
};

/* First every triangle gets its tangent spaces, then (after the vertices are welded) every vertex the average of its triangles.
A vertex is split where the tangent spaces of its triangles differ too much. */
class connected_tangent_space_builder
{
public:
	connected_tangent_space_builder(connected_geometry *geometry, error_report_state *error_state);
	~connected_tangent_space_builder(void);

	bool build_triangle_tangent_space(real skew_tolerance, real *out_textured_triangle_fraction);
	bool build_vertex_tangent_space(real smoothing_tolerance);
	void clear_error_reports(void);

	/* the names of these two are guesses */
	void silence_error_reports(void);
	void print_error_report_summaries(void);

private:
	void begin_triangle_tangent_space(void);
	void end_triangle_tangent_space(void);
	void begin_vertex_tangent_space(void);
	void end_vertex_tangent_space(void);
	void print_diagnostics(void);

	long build_tangent_space_axes(real_vector3d const *u, real_vector3d const *v, real_vector2d const *s, real_vector2d const *t, long *out_error, real_vector3d *out_binormal, real_vector3d *out_tangent, bool *out_mirrored) const;
	long build_tangent_space(long triangle_index, real_vector3d const *normal, real_vector3d const *u, real_vector3d const *v, long tangent_space_type, long texcoord_index, real maximum_skew, long *out_error, real_vector3d *out_tangent, bool *out_mirrored, real *out_skew) const;
	bool tangent_spaces_must_be_split(connected_triangle_tangent_space const *a, connected_triangle_tangent_space const *b) const;
	bool vertex_has_tangent_space(long vertex_index, long tangent_space_index) const;
	bool vertex_find_extreme_associated_triangles(long vertex_index, long tangent_space_index, real smoothing_cosine, long *const results) const;

	void error_add_triangle(long triangle_index, long tangent_space_error, real skew) const;
	void error_add_vertex(long vertex_index, long tangent_space_error) const;
	char const *get_tangent_space_error_name(long tangent_space_error) const;

	struct
	{
		real skew_tolerance;
		real smoothing_tolerance;
		long initial_vertex_count;
		real triangle_skew_sums[MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY];
		real maximum_triangle_skews[MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY];
		long unused[8];
	} diagnostics;
	connected_geometry *geometry;
	error_report_state *error_state;
	bool verbose;
	array_template<connected_triangle_tangent_spaces> triangle_tangent_spaces;
};

#endif // __CONNECTED_GEOMETRY_TANGENT_SPACE_BUILDER_H__
