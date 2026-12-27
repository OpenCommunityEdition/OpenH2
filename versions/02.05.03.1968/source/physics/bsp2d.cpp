/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

long small_bsp2d_test_point_node_offset(bsp2d const *bsp, real_point2d const *point, long root_index)
{
	if (!(root_index & LONG_MIN))
	{
		long root_node_index = root_index;
		long child_index = 0;

		do
		{
			root_node_index += child_index & k_small_bsp2d_child_index_mask;
			small_bsp2d_node *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, root_node_index, small_bsp2d_node);
			real d = plane2d_distance_to_point(&node->plane, point);

			child_index = node->child_indices[d >= 0.0f];
		}
		while (!(child_index & k_small_bsp2d_leaf_flag));

		return (child_index != NONE) ? (child_index & k_small_bsp2d_child_index_mask) : NONE;
	}
	else
	{
		return (root_index != NONE) ? (root_index & LONG_MAX) : NONE;
	}
}

long small_bsp2d_test_point(bsp2d const *bsp, real_point2d const *point, long child_index)
{
	while (!(child_index & k_small_bsp2d_leaf_flag))
	{
		small_bsp2d_node *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, child_index & k_small_bsp2d_child_index_mask, small_bsp2d_node);
		real d = plane2d_distance_to_point(&node->plane, point);

		child_index = node->child_indices[d >= 0.0f];
	}

	return (child_index != NONE) ? (child_index & k_small_bsp2d_child_index_mask) : NONE;
}

long large_bsp2d_test_point(bsp2d const *bsp, real_point2d const *point, long child_index)
{
	while (!(child_index & k_large_bsp2d_leaf_flag))
	{
		large_bsp2d_node *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, child_index, large_bsp2d_node);
		real d = plane2d_distance_to_point(&node->plane, point);

		child_index = node->child_indices[d >= 0.0f];
	}

	return (child_index != NONE) ? (child_index & k_large_bsp2d_child_index_mask) : NONE;
}
