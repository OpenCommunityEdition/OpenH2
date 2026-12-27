/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_centroid_builder.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\utilities\\connected_geometry_centroid_builder.cpp"

/* ---------- types */

struct connected_centroid_node_influence
{
	long node_index;
	real weight;
};

/* ---------- code */

connected_centroid_builder::connected_centroid_builder(void)
{
}

connected_centroid_builder::~connected_centroid_builder(void)
{
}

bool connected_centroid_builder::compare_node_influences_by_increasing_index(connected_centroid_node_influence const *a, connected_centroid_node_influence const *b, void const *_this)
{
	return a->node_index > b->node_index;
}

bool connected_centroid_builder::compare_node_influences_by_decreasing_weight(connected_centroid_node_influence const *a, connected_centroid_node_influence const *b, void const *_this)
{
	return a->weight < b->weight;
}

void connected_centroid_builder::build(array_template<connected_point> const *points, array_template<long> const *point_indices, long max_node_indices, real_rectangle3d *out_bounds, real_point3d *out_average_position, long *out_node_indices, real *out_node_weights)
{
	array_template<connected_centroid_node_influence> node_influences;
	array_template<connected_centroid_node_influence> node_influence_sums;

	match_assert(THIS_FILE, 47, points);
	match_assert(THIS_FILE, 48, point_indices && point_indices->count>0);
	match_assert(THIS_FILE, 49, max_node_indices>=0);
	match_assert(THIS_FILE, 50, out_node_indices || !out_node_weights);

	if (max_node_indices == 0)
	{
		out_node_indices = NULL;
		out_node_weights = NULL;
	}

	if (out_average_position)
	{
		*out_average_position = *global_origin3d;
	}

	for (long i = 0; i < point_indices->count; i++)
	{
		long point_index = point_indices->element(i);
		connected_point const *point = points->get_element(point_index);

		match_assert(THIS_FILE, 73, &point->position!=out_average_position);

		if (out_bounds)
		{
			if (i == 0)
			{
				out_bounds->x0 = out_bounds->x1 = point->position.x;
				out_bounds->y0 = out_bounds->y1 = point->position.y;
				out_bounds->z0 = out_bounds->z1 = point->position.z;
			}
			else
			{
				real_rectangle3d_enclose_point(out_bounds, &point->position);
			}
		}

		if (out_average_position)
		{
			out_average_position->x += point->position.x;
			out_average_position->y += point->position.y;
			out_average_position->z += point->position.z;
		}

		if (out_node_indices)
		{
			for (long node_num = 0; node_num < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; node_num++)
			{
				if (point->node_indices[node_num] != NONE && point->node_weights[node_num] > _real_epsilon)
				{
					connected_centroid_node_influence *influence = node_influences.get_new_element();

					influence->node_index = point->node_indices[node_num];
					influence->weight = point->node_weights[node_num];
				}
				else
				{
					match_assert(THIS_FILE, 112, node_num>0);
				}
			}
		}
	}

	if (out_average_position)
	{
		out_average_position->x /= point_indices->count;
		out_average_position->y /= point_indices->count;
		out_average_position->z /= point_indices->count;
	}

	if (out_node_indices)
	{
		node_influences.sort(compare_node_influences_by_increasing_index, this);
	}

	if (out_node_indices)
	{
		connected_centroid_node_influence *sum = NULL;

		for (long i = 0; i < node_influences.count; i++)
		{
			connected_centroid_node_influence const *influence = node_influences.get_element(i);

			match_assert(THIS_FILE, 141, influence->node_index!=NONE);

			if (!sum || sum->node_index < influence->node_index)
			{
				sum = node_influence_sums.get_new_element();
				sum->node_index = influence->node_index;
			}

			match_assert(THIS_FILE, 149, sum);

			sum->weight += influence->weight;
		}

		node_influence_sums.sort(compare_node_influences_by_decreasing_weight, this);
	}

	if (out_node_indices)
	{
		real weight_sum = 0.0f;
		long i;

		if (node_influence_sums.count > max_node_indices)
		{
			node_influence_sums.resize(max_node_indices);
		}

		match_assert(THIS_FILE, 167, node_influence_sums.count>0);

		for (i = 0; i < node_influence_sums.count; i++)
		{
			connected_centroid_node_influence const *influence = node_influence_sums.get_element(i);

			out_node_indices[i] = influence->node_index;
			weight_sum += influence->weight;
		}

		for (; i < max_node_indices; i++)
		{
			out_node_indices[i] = NONE;
		}

		match_assert(THIS_FILE, 182, weight_sum>_real_epsilon);

		if (out_node_weights)
		{
			for (i = 0; i < node_influence_sums.count; i++)
			{
				connected_centroid_node_influence const *influence = node_influence_sums.get_element(i);

				out_node_weights[i] = influence->weight / weight_sum;
			}

			for (; i < max_node_indices; i++)
			{
				out_node_weights[i] = 0.0f;
			}
		}
	}
}
