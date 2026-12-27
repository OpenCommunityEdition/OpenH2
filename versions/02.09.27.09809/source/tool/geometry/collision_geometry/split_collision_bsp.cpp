/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\split_collision_bsp.cpp"

/* ---------- code */

/* Puts a new node in the place of a leaf. The leaf stays below it, and a copy of the leaf is above. */
void collision_geometry::split_leaf(long parent_designator, long leaf_index, long bsp_plane_index)
{
	long parent_node_index = LARGE_BSP3D_DESIGNATOR_INDEX(parent_designator);
	long parent_child_side = LARGE_BSP3D_DESIGNATOR_FLAG(parent_designator);
	long node_index = bsp3d_nodes.new_element_index();
	long new_leaf_index = leaf_count++;
	large_bsp3d_node *parent_node = &bsp3d_nodes.element(parent_node_index);
	large_bsp3d_node *node = &bsp3d_nodes.element(node_index);

	match_assert(THIS_FILE, 103, parent_node->child_indices[parent_child_side] == LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(leaf_index));
	parent_node->child_indices[parent_child_side] = node_index;

	match_assert(THIS_FILE, 106, planes.is_valid_index(bsp_plane_index));
	node->plane_index = bsp_plane_index;
	node->child_indices[0] = LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(leaf_index);
	node->child_indices[1] = LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(new_leaf_index);

	if (leaves.count > 0)
	{
		large_collision_leaf const *leaf;
		large_collision_leaf *new_leaf;

		match_assert(THIS_FILE, 114, leaves.count == leaf_count - 1);
		leaves.new_element();
		leaf = &leaves.element(leaf_index);
		new_leaf = &leaves.element(new_leaf_index);
		*new_leaf = *leaf;
	}
}
