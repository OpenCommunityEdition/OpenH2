#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

long bsp2d_test_point_node_offset(bsp2d const *bsp, real_point2d const *point, long root_index);

/* ---------- public code */

long bsp2d_test_point_node_offset(
	bsp2d const *bsp,
	real_point2d const *point,
	long root_index)
{
	if (!(root_index & LONG_MIN))
	{
		long root_node_index = root_index;
		long child_index = 0;

		do
		{
			root_node_index += child_index & k_bsp2d_child_index_mask;
			bsp2d_node *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, root_node_index, bsp2d_node);
			real d = plane2d_distance_to_point(&node->plane, point);

			child_index = node->child_indices[d >= 0.0f];
		}
		while (!(child_index & k_bsp2d_leaf_flag));

		return (child_index != NONE) ? (child_index & k_bsp2d_child_index_mask) : NONE;
	}
	else
	{
		return (root_index != NONE) ? (root_index & LONG_MAX) : NONE;
	}
}

long bsp2d_test_point(
	bsp2d const *bsp,
	real_point2d const *point,
	long child_index)
{
	while (!(child_index & k_bsp2d_leaf_flag))
	{
		bsp2d_node *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, child_index & k_bsp2d_child_index_mask, bsp2d_node);
		real d = plane2d_distance_to_point(&node->plane, point);

		child_index = node->child_indices[d >= 0.0f];
	}

	return (child_index != NONE) ? (child_index & k_bsp2d_child_index_mask) : NONE;
}
