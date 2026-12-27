#ifndef __CONNECTED_GEOMETRY_POINT_WELDER_H__
#define __CONNECTED_GEOMETRY_POINT_WELDER_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- constants */

enum
{
	MAXIMUM_CONNECTED_POINT_WELDER_PASSES = 10
};

enum
{
	_connected_point_welder_precision_precise = 0,
	_connected_point_welder_precision_coarse,
	NUMBER_OF_CONNECTED_POINT_WELDER_PRECISIONS
};

/* ---------- types */

struct connected_point_welder_diagnostics
{
	real position_tolerance;
	real node_weight_tolerance;
	long initial_point_count;
	long initial_vertex_count;
	long initial_edge_count;
	long initial_triangle_count;
	long neighborhood_count;
	long nontrivial_neighborhood_count;
	long subneighborhood_count;
	long nontrivial_subneighborhood_count;
	long maximum_points_per_subneighborhood;
	long maximum_subneighborhoods_per_neighborhood;
	long group_count;
	long nontrivial_group_count;
	long maximum_points_per_group;
	long slice_counts[3];
	long maximum_points_per_slice[3];
	real total_neighborhood_position_error;
	real maximum_neighborhood_position_error;
	long groups_with_multiple_neighbors_count;
	long group_adjacency_count;
	long maximum_neighbors_per_group;
	long points_welded_count;
	long unused[3];
};

struct point_reference
{
	long point_index;
	long slice_indices[3];
	long group_index;
	long neighborhood_index;
};

struct point_slice_group
{
	real range_min;
	real range_max;
};

struct point_group
{
	array_template<long> point_reference_indices;
	array_template<long> neighbor_group_indices;
	long slice_indices[3];
	real_rectangle3d bounds;
};

struct point_neighborhood
{
	array_template<long> point_reference_indices;
};

class connected_point_welder
{
public:
	connected_point_welder(connected_geometry *geometry, error_report_state *errors);
	~connected_point_welder(void);

	bool weld(real precise_position_tolerance, real coarse_position_tolerance, real node_weight_tolerance);

private:
	void begin(long current_pass);
	bool build_points(void);
	void build_slice_groups(void);
	void sort_point_references(void);
	bool check_point_reference_slice_ordering(void) const;
	void build_point_groups(void);
	bool check_point_groups(void) const;
	void build_point_group_neighbor_connectivity(void);
	bool check_point_group_neighbor_connectivity(void) const;
	void build_point_references(void);
	void build_point_neighborhoods(void);
	bool check_point_neighborhoods(void) const;
	void weld_point_positions(void);
	void weld_point_skinning(void);
	void weld_points(void);
	void end(void);
	bool check_triangles(void);
	void print_diagnostics(void);

	bool points_are_within_epsilon(long point_index0, long point_index1) const;

	static bool compare_point_references_by_position_component(point_reference const *a, point_reference const *b, void const *data);
	static bool compare_point_references_by_slice_index(point_reference const *a, point_reference const *b, void const *data);
	static long find_point_group_by_slice_index(void const *key, void const *element, void const *data);
	static long find_point_reference_by_slice_index(void const *key, void const *element, void const *data);

	connected_point_welder_diagnostics diagnostics[MAXIMUM_CONNECTED_POINT_WELDER_PASSES];
	connected_geometry *geometry;
	error_report_state *errors;
	bool verbose;

	array_template<point_reference> point_references;
	array_template<point_slice_group> point_slice_groups[3];
	array_template<point_group> point_groups;
	array_template<point_neighborhood> point_neighborhoods;

	long axis;
	long current_pass;
	real position_epsilon;
	real position_epsilon_squared;
	real node_weight_epsilon;
	bool precise_points_only;
};

#endif // __CONNECTED_GEOMETRY_POINT_WELDER_H__
