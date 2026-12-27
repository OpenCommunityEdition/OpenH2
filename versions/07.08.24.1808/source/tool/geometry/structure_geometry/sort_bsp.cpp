/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\sort_bsp.cpp"

/* ---------- macros */

#define SWAP_BYTES(a, b, size) \
	{ \
		byte buffer[size]; \
		\
		csmemcpy(buffer, a, size); \
		csmemcpy(a, b, size); \
		csmemcpy(b, buffer, size); \
	}

/* ---------- types */

/* Puts the nodes of the bsp into the order of a traversal, the planes into the order of the nodes
	and the leaves into the order of their clusters. */
struct bsp_sorter_s
{
	bsp_sorter_s(structure_builder &builder);
	~bsp_sorter_s();

	void sort_nodes();
	void sort_planes();
	bool sort_leaves();
	void update_nodes();
	void update_plane_mappings();

	long sort_nodes_recursive(long node_index, long &sorted_node_count, array_template<large_bsp3d_node> &sorted_nodes);
	static bool compare_leaf_indices(long leaf_index0, long leaf_index1, void const *data);

	structure_builder &builder;
	array_template<large_bsp3d_node> &nodes;
	array_template<real_plane3d> &planes;
	array_template<structure_builder_leaf> &leaves;
	struct leaf_map &leaf_map;
	array_template<long> &connected_to_bsp_plane_indices;
	array_template<long> &bsp_to_connected_plane_indices;

	/* original to sorted */
	array_template<long> node_remap_table;
	array_template<long> plane_remap_table;
	array_template<long> leaf_remap_table;

	/* sorted to original */
	array_template<long> original_leaf_indices;
};

/* ---------- code */

bool structure_builder::sort_bsp()
{
	bool success = true;

	match_assert(THIS_FILE, 74, !TEST_BIT(status_flags, _structure_builder_status_sorted_bsp_bit));
	match_assert(THIS_FILE, 75, TEST_BIT(status_flags, _structure_builder_status_final_portals_and_clusters_bit));

	{
		bsp_sorter_s sorter(*this);

		sorter.sort_nodes();
		sorter.sort_planes();
		success = success && sorter.sort_leaves();

		if (success)
		{
			sorter.update_nodes();
			sorter.update_plane_mappings();
			update_portal_planes(&sorter.plane_remap_table);
			leaf_map_update_indices(&leaf_map,
				sorter.node_remap_table.count, sorter.node_remap_table.get_elements(),
				sorter.plane_remap_table.count, sorter.plane_remap_table.get_elements(),
				sorter.leaf_remap_table.count, sorter.leaf_remap_table.get_elements());
			original_leaf_indices.swap(&sorter.original_leaf_indices);
			leaf_remap_table.swap(&sorter.leaf_remap_table);
			collision->assert_bsp_valid();
			collision->assert_plane_mappings_valid();
			success = success && collision->check_bsp();
		}
	}

	SET_FLAG(status_flags, _structure_builder_status_sorted_bsp_bit, true);

	return success;
}

bsp_sorter_s::bsp_sorter_s(structure_builder &builder) :
	builder(builder),
	nodes(builder.collision->bsp3d_nodes),
	planes(builder.collision->planes),
	leaves(builder.leaves),
	leaf_map(builder.leaf_map),
	connected_to_bsp_plane_indices(builder.collision->connected_to_bsp_plane_indices),
	bsp_to_connected_plane_indices(builder.collision->bsp_to_connected_plane_indices)
{
}

bsp_sorter_s::~bsp_sorter_s()
{
}

void bsp_sorter_s::sort_nodes()
{
	array_template<large_bsp3d_node> sorted_nodes;
	long sorted_node_count;

	node_remap_table.resize_fill(nodes.count, NONE);
	sorted_nodes.resize(nodes.count);
	sorted_node_count = 0;
	sort_nodes_recursive(0, sorted_node_count, sorted_nodes);
	match_assert(THIS_FILE, 135, sorted_node_count==sorted_nodes.count);
	nodes.swap(&sorted_nodes);
}

long bsp_sorter_s::sort_nodes_recursive(long node_index, long &sorted_node_count, array_template<large_bsp3d_node> &sorted_nodes)
{
	if (!LARGE_BSP3D_DESIGNATOR_FLAG(node_index))
	{
		long original_node_index = node_index;
		large_bsp3d_node const &node = nodes.element(original_node_index);
		long sorted_node_index = sorted_node_count++;
		large_bsp3d_node &sorted_node = sorted_nodes.element(sorted_node_index);

		node_remap_table.element(original_node_index) = sorted_node_index;
		sorted_node.plane_index = node.plane_index;
		sorted_node.child_indices[0] = sort_nodes_recursive(node.child_indices[0], sorted_node_count, sorted_nodes);
		sorted_node.child_indices[1] = sort_nodes_recursive(node.child_indices[1], sorted_node_count, sorted_nodes);
		node_index = sorted_node_index;
	}

	return node_index;
}

void bsp_sorter_s::sort_planes()
{
	array_template<real_plane3d> sorted_planes;

	plane_remap_table.resize_fill(planes.count, NONE);
	sorted_planes.resize(planes.count);

	long sorted_plane_count = 0;
	long node_index;

	for (node_index = 0; node_index < nodes.count; node_index++)
	{
		long node_plane_index = nodes.element(node_index).plane_index;
		long &sorted_plane_index = plane_remap_table.element(node_plane_index);

		if (sorted_plane_index == NONE)
		{
			sorted_plane_index = sorted_plane_count++;
			sorted_planes.element(sorted_plane_index) = planes.element(node_plane_index);
		}
	}

	if (sorted_plane_count < sorted_planes.count)
	{
		long plane_index;

		for (plane_index = 0; plane_index < planes.count; plane_index++)
		{
			long &sorted_plane_index = plane_remap_table.element(plane_index);

			if (sorted_plane_index == NONE)
			{
				sorted_plane_index = sorted_plane_count++;
				sorted_planes.element(sorted_plane_index) = planes.element(plane_index);

				if (TEST_FLAG(builder.parameter_flags, _structure_builder_parameter_verbose_bit))
				{
					long connected_plane_index = bsp_to_connected_plane_indices.element(plane_index);
					long error_index = match_report_warning(THIS_FILE, 217)(builder.connected->error_state, "bsp sorter discarded plane", "bsp builder did not use plane #%d (connected plane #%d)", plane_index, connected_plane_index);

					builder.connected->error_add_plane_triangles(error_index, builder.connected->error_state, connected_plane_index, global_real_argb_red, true);
				}
			}
		}
	}

	match_assert(THIS_FILE, 232, sorted_plane_count==sorted_planes.count);
	planes.swap(&sorted_planes);
}

bool bsp_sorter_s::sort_leaves()
{
	array_template<long> leaf_indices;
	bool success = true;
	long leaf_index;

	leaf_indices.resize(leaves.count);

	for (leaf_index = 0; leaf_index < leaf_indices.count; leaf_index++)
	{
		leaf_indices.element(leaf_index) = leaf_index;
	}

	qsort_4byte(leaf_indices.get_elements(), leaf_indices.count, compare_leaf_indices, &leaves);

	{
		array_template<structure_builder_leaf> sorted_leaves;
		tag_block sorted_leaf_map_leaves;
		long sorted_leaf_index;

		sorted_leaves.resize(leaves.count);
		leaf_remap_table.resize_fill(leaves.count, NONE);
		tag_block_initialize(&sorted_leaf_map_leaves, &global_map_leaf_block);
		tool_tag_block_resize(THIS_FILE, 269, &sorted_leaf_map_leaves, leaves.count);

		for (sorted_leaf_index = 0; success && sorted_leaf_index < leaves.count; sorted_leaf_index++)
		{
			long original_leaf_index = leaf_indices.element(sorted_leaf_index);

			/* the elements have blocks of their own: swap them, so that each one is disposed of once */
			structure_builder_leaf &original_leaf = leaves.element(original_leaf_index);
			structure_builder_leaf &sorted_leaf = sorted_leaves.element(sorted_leaf_index);

			SWAP_BYTES(&original_leaf, &sorted_leaf, sizeof(structure_builder_leaf));

			map_leaf *original_map_leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(original_leaf_index), map_leaf);
			map_leaf *sorted_map_leaf = TAG_BLOCK_GET_ELEMENT(&sorted_leaf_map_leaves, sorted_leaf_index, map_leaf);

			SWAP_BYTES(original_map_leaf, sorted_map_leaf, sizeof(map_leaf));

			leaf_remap_table.element(original_leaf_index) = sorted_leaf_index;
		}

		original_leaf_indices.swap(&leaf_indices);
		leaves.swap(&sorted_leaves);
		tool_tag_block_resize(THIS_FILE, 308, &leaf_map.leaves, 0);
		leaf_map.leaves = sorted_leaf_map_leaves;
	}

	return success;
}

bool bsp_sorter_s::compare_leaf_indices(long leaf_index0, long leaf_index1, void const *data)
{
	array_template<structure_builder_leaf> const *leaves = (array_template<structure_builder_leaf> const *)data;

	return leaves->get_element(leaf_index0)->cluster_index > leaves->get_element(leaf_index1)->cluster_index;
}

void bsp_sorter_s::update_nodes()
{
	long node_index;

	for (node_index = 0; node_index < nodes.count; node_index++)
	{
		large_bsp3d_node &node = nodes.element(node_index);

		node.plane_index = plane_remap_table.element(node.plane_index);

		long child_index;

		for (child_index = 0; child_index < 2; child_index++)
		{
			long &child = node.child_indices[child_index];

			if (LARGE_BSP3D_DESIGNATOR_FLAG(child) && child != NONE)
			{
				long leaf_index = LARGE_BSP3D_DESIGNATOR_INDEX(child);
				long sorted_leaf_index = leaf_remap_table.element(leaf_index);

				child = sorted_leaf_index | FLAG(31);
			}
		}
	}
}

void bsp_sorter_s::update_plane_mappings()
{
	long connected_plane_index;

	for (connected_plane_index = 0; connected_plane_index < connected_to_bsp_plane_indices.count; connected_plane_index++)
	{
		long &bsp_plane_index = connected_to_bsp_plane_indices.element(connected_plane_index);

		if (bsp_plane_index != NONE)
		{
			bsp_plane_index = plane_remap_table.element(bsp_plane_index);
		}
	}

	{
		array_template<long> sorted_connected_plane_indices;
		long plane_index;

		sorted_connected_plane_indices.resize_fill(bsp_to_connected_plane_indices.count, NONE);

		for (plane_index = 0; plane_index < bsp_to_connected_plane_indices.count; plane_index++)
		{
			long sorted_plane_index = plane_remap_table.element(plane_index);

			sorted_connected_plane_indices.element(sorted_plane_index) = bsp_to_connected_plane_indices.element(plane_index);
		}

		bsp_to_connected_plane_indices.swap(&sorted_connected_plane_indices);
	}
}
