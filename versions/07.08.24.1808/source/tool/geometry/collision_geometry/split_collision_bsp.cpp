/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\split_collision_bsp.cpp"

/* ---------- code */

/* Puts a new node in the place of a leaf. The leaf stays below it, and a copy of the leaf is above. */
/* The names of this function and of the next one are guesses. */
bool collision_geometry::split_leaves(array_template<long> const *leaf_chopped_by_plane_table)
{
	bool success = true;

	match_assert(THIS_FILE, 21, leaf_chopped_by_plane_table);

	if (bsp3d_nodes.count > 0)
	{
		split_node_count = 0;
		progress_new(c_string_resource(0x13d4).c_str());
		success = split_leaves_recursive(leaf_chopped_by_plane_table, 0, 0);
		progress_done();
	}

	assert_bsp_valid();
	success = success && check_bsp();

	return success;
}

bool collision_geometry::split_leaves_recursive(array_template<long> const *leaf_chopped_by_plane_table, long node_index, long depth)
{
	bool success = true;

	split_node_count++;
	progress_update(split_node_count, bsp3d_nodes.count);

	for (long child_side = 0; child_side < 2; child_side++)
	{
		long child_index = bsp3d_nodes.element(node_index).child_indices[child_side];

		if (child_index == NONE)
		{
			/* solid */
		}
		else if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(child_index))
		{
			if (!split_leaves_recursive(leaf_chopped_by_plane_table, child_index, depth + 1))
			{
				success = false;
				break;
			}
		}
		else
		{
			long leaf_index = child_index & k_large_bsp3d_child_index_mask;
			long bsp_plane_index = leaf_chopped_by_plane_table->element(leaf_index);

			if (bsp_plane_index != NONE)
			{
				if (depth < MAXIMUM_BSP3D_DEPTH)
				{
					split_leaf(LARGE_BSP3D_DESIGNATOR(node_index, child_side), leaf_index, bsp_plane_index);
				}
				else
				{
					error(_error_silent, c_string_resource(3469).c_str());
					success = false;
					break;
				}
			}
		}
	}

	return success;
}

void collision_geometry::split_leaf(long parent_designator, long leaf_index, long bsp_plane_index)
{
	long parent_node_index = LARGE_BSP3D_DESIGNATOR_INDEX(parent_designator);
	long parent_child_side = LARGE_BSP3D_DESIGNATOR_FLAG(parent_designator);
	long node_index = bsp3d_nodes.new_element_index();
	long new_leaf_index = leaf_count++;
	large_bsp3d_node *parent_node = bsp3d_nodes.get_element(parent_node_index);
	large_bsp3d_node *node = bsp3d_nodes.get_element(node_index);

	match_assert(THIS_FILE, 104, parent_node->child_indices[parent_child_side] == LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(leaf_index));
	parent_node->child_indices[parent_child_side] = node_index;

	match_assert(THIS_FILE, 107, planes.is_valid_index(bsp_plane_index));
	node->plane_index = bsp_plane_index;
	node->child_indices[0] = LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(leaf_index);
	node->child_indices[1] = LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(new_leaf_index);

	if (leaves.count > 0)
	{
		large_collision_leaf const *leaf;
		large_collision_leaf *new_leaf;

		match_assert(THIS_FILE, 115, leaves.count == leaf_count - 1);
		leaves.new_element();
		leaf = leaves.get_element(leaf_index);
		new_leaf = leaves.get_element(new_leaf_index);
		*new_leaf = *leaf;
	}
}
