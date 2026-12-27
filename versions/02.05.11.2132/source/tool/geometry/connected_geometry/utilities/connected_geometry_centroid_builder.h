#ifndef __CONNECTED_GEOMETRY_CENTROID_BUILDER_H__
#define __CONNECTED_GEOMETRY_CENTROID_BUILDER_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"
#include "memory/array.h"

/* ---------- forward declarations */

struct connected_centroid_node_influence;
struct connected_point;

/* ---------- types */

/* finds the center of points, and the nodes that influence it */
class connected_centroid_builder
{
public:
	connected_centroid_builder(void);
	~connected_centroid_builder(void);

	void build(array_template<connected_point> const *points, array_template<long> const *point_indices, long max_node_indices, real_rectangle3d *out_bounds, real_point3d *out_average_position, long *out_node_indices, real *out_node_weights);

private:
	static bool compare_node_influences_by_decreasing_weight(connected_centroid_node_influence const *a, connected_centroid_node_influence const *b, void const *_this);
	static bool compare_node_influences_by_increasing_index(connected_centroid_node_influence const *a, connected_centroid_node_influence const *b, void const *_this);
};

#endif // __CONNECTED_GEOMETRY_CENTROID_BUILDER_H__
