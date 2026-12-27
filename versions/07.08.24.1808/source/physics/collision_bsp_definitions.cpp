/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\physics\\collision_bsp_definitions.cpp"

enum
{
	k_vertices_per_triangle_count = 3
};

/* ---------- structures */

struct stupid_edge
{
	collision_edge edge;
	long pad;
};

/* ---------- prototypes */

static bool convert_small_collision_bsp(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool shrink_collision_bsp(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_stupid_edge(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- collision bsp */

TAG_BLOCK_ALIGNED(bsp3d_nodes_block, MAXIMUM_NODES_PER_BSP3D, sizeof(struct bsp3d_node), 3, NULL, NULL, NULL)
{
	FIELD_SKIP(8),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(planes_block, MAXIMUM_PLANES_PER_BSP3D, sizeof(real_plane3d), 4, NULL, NULL, NULL)
{
	{ _field_real_plane3d, "plane*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(collision_leaf_flags, NUMBER_OF_COLLISION_LEAF_FLAGS)
{
	"contains double-sided surfaces"
};

TAG_BLOCK_ALIGNED(leaves_block, MAXIMUM_LEAVES_PER_BSP3D, sizeof(struct collision_leaf), 2, NULL, NULL, NULL)
{
	{ _field_byte_flags, "flags*", &collision_leaf_flags },
	{ _field_char_integer, "bsp2d reference count*" },
	{ _field_short_integer, "first bsp2d reference*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(bsp2d_references_block, MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP, sizeof(struct bsp2d_reference), 2, NULL, NULL, NULL)
{
	{ _field_short_integer, "plane*" },
	{ _field_short_integer, "bsp2d node*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(bsp2d_nodes_block, MAXIMUM_NODES_PER_BSP2D, sizeof(struct bsp2d_node), 4, NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_short_integer, "left child*" },
	{ _field_short_integer, "right child*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(collision_surface_flags, NUMBER_OF_COLLISION_SURFACE_FLAGS)
{
	"two sided",
	"invisible",
	"climbable",
	"breakable",
	"invalid",
	"conveyor"
};

TAG_BLOCK_ALIGNED(surfaces_block, MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(struct collision_surface), 3, NULL, NULL, NULL)
{
	{ _field_short_integer, "plane*" },
	{ _field_short_integer, "first edge*" },
	{ _field_byte_flags, "flags*", &collision_surface_flags },
	{ _field_char_integer, "breakable surface*" },
	{ _field_short_integer, "material*" },
	FIELD_TERMINATOR
};

static tag_field stupid_edge_fields[] =
{
	{ _field_short_integer, "start vertex*" },
	{ _field_short_integer, "end vertex*" },
	{ _field_short_integer, "forward edge*" },
	{ _field_short_integer, "reverse edge*" },
	{ _field_short_integer, "left surface*" },
	{ _field_short_integer, "right surface*" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field collision_edge_fields[] =
{
	{ _field_short_integer, "start vertex*" },
	{ _field_short_integer, "end vertex*" },
	{ _field_short_integer, "forward edge*" },
	{ _field_short_integer, "reverse edge*" },
	{ _field_short_integer, "left surface*" },
	{ _field_short_integer, "right surface*" },
	FIELD_TERMINATOR
};

static tag_field_set edges_block_field_sets[] =
{
	TAG_FIELD_SET_FULL(stupid_edge_fields, 0, convert_stupid_edge, NONE, sizeof(struct stupid_edge), 4, NONE),
	TAG_FIELD_SET(collision_edge_fields, 1, NULL, sizeof(struct collision_edge))
};

static TAG_BLOCK_WITH_FIELD_SETS(edges_block, "edges_block", MAXIMUM_EDGES_PER_COLLISION_BSP, edges_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK_ALIGNED(vertices_block, MAXIMUM_VERTICES_PER_COLLISION_BSP, sizeof(struct collision_vertex), 4, NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	{ _field_short_integer, "first edge*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field collision_bsp_fields[] =
{
	{ _field_block, "bsp3d nodes*", &bsp3d_nodes_block },
	{ _field_block, "planes*", &planes_block },
	{ _field_block, "leaves*", &leaves_block },
	{ _field_block, "bsp2d references*", &bsp2d_references_block },
	{ _field_block, "bsp2d nodes*", &bsp2d_nodes_block },
	{ _field_block, "surfaces*", &surfaces_block },
	{ _field_block, "edges*", &edges_block },
	{ _field_block, "vertices*", &vertices_block },
	FIELD_TERMINATOR
};

/* ---------- small collision bsp */

/* The children of its nodes have 16 bits. */

TAG_BLOCK_ALIGNED(small_bsp3d_nodes_block, MAXIMUM_NODES_PER_BSP3D, sizeof(struct small_bsp3d_node), 3, NULL, NULL, NULL)
{
	{ _field_short_integer, "plane*" },
	FIELD_PAD(2),
	{ _field_short_integer, "back child*" },
	{ _field_short_integer, "front child*" },
	FIELD_TERMINATOR
};

static tag_field small_collision_bsp_fields[] =
{
	{ _field_block, "bsp3d nodes*", &small_bsp3d_nodes_block },
	{ _field_block, "planes*", &planes_block },
	{ _field_block, "leaves*", &leaves_block },
	{ _field_block, "bsp2d references*", &bsp2d_references_block },
	{ _field_block, "bsp2d nodes*", &bsp2d_nodes_block },
	{ _field_block, "surfaces*", &surfaces_block },
	{ _field_block, "edges*", &edges_block },
	{ _field_block, "vertices*", &vertices_block },
	FIELD_TERMINATOR
};

/* ---------- large collision bsp */

/* Everything is counted with 32 bits, as the tools build it. */

TAG_BLOCK_NAMED(large_bsp3d_nodes_block, "bsp3d node", MAXIMUM_NODES_PER_BSP3D, sizeof(struct large_bsp3d_node), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "back child*" },
	{ _field_long_integer, "front child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_leaves_block, "leaf", MAXIMUM_LEAVES_PER_BSP3D, sizeof(struct large_collision_leaf), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags*", &collision_leaf_flags },
	{ _field_short_integer, "bsp2d reference count*" },
	{ _field_long_integer, "first bsp2d reference*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_bsp2d_references_block, "bsp2d reference", MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP, sizeof(struct large_bsp2d_reference), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "bsp2d node*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_bsp2d_nodes_block, "bsp2d node", MAXIMUM_NODES_PER_BSP2D, sizeof(struct large_bsp2d_node), NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_long_integer, "left child*" },
	{ _field_long_integer, "right child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_surfaces_block, "surface", MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(struct large_collision_surface), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "first edge*" },
	{ _field_byte_flags, "flags*", &collision_surface_flags },
	{ _field_char_integer, "breakable surface*" },
	{ _field_short_integer, "material*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_edges_block, "edge", MAXIMUM_EDGES_PER_COLLISION_BSP, sizeof(struct large_collision_edge), NULL, NULL, NULL)
{
	{ _field_long_integer, "start vertex*" },
	{ _field_long_integer, "end vertex*" },
	{ _field_long_integer, "forward edge*" },
	{ _field_long_integer, "reverse edge*" },
	{ _field_long_integer, "left surface*" },
	{ _field_long_integer, "right surface*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_vertices_block, "vertex", MAXIMUM_VERTICES_PER_COLLISION_BSP, sizeof(struct large_collision_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	{ _field_long_integer, "first edge*" },
	FIELD_TERMINATOR
};

static tag_field large_collision_bsp_fields[] =
{
	{ _field_block, "bsp3d nodes*", &large_bsp3d_nodes_block },
	{ _field_block, "planes*", &planes_block },
	{ _field_block, "leaves*", &large_leaves_block },
	{ _field_block, "bsp2d references*", &large_bsp2d_references_block },
	{ _field_block, "bsp2d nodes*", &large_bsp2d_nodes_block },
	{ _field_block, "surfaces*", &large_surfaces_block },
	{ _field_block, "edges*", &large_edges_block },
	{ _field_block, "vertices*", &large_vertices_block },
	FIELD_TERMINATOR
};

static tag_field_set global_collision_bsp_field_sets[] =
{
	TAG_FIELD_SET_FULL(large_collision_bsp_fields, 0, shrink_collision_bsp, sizeof(struct collision_bsp), sizeof(struct collision_bsp), 0, 0),
	TAG_FIELD_SET(small_collision_bsp_fields, 1, convert_small_collision_bsp, sizeof(struct collision_bsp)),
	TAG_FIELD_SET(collision_bsp_fields, 2, NULL, sizeof(struct collision_bsp))
};

TAG_BLOCK_WITH_FIELD_SETS(global_collision_bsp_struct_block, "global_collision_bsp_struct", 1, global_collision_bsp_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition global_collision_bsp_struct = { "global_collision_bsp_struct", 'cbsp', "", &global_collision_bsp_struct_block };

TAG_BLOCK_WITH_FIELD_SETS(global_collision_bsp_block, "global_collision_bsp_block", 1, global_collision_bsp_field_sets, NULL, NULL, NULL, NULL);

/* ---------- code */

static bool convert_small_collision_bsp(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;
	struct collision_bsp *small_collision_bsp = (struct collision_bsp *)old_elements;
	struct collision_bsp *collision_bsp = (struct collision_bsp *)new_elements;

	match_assert(THIS_FILE, 584, version==1);
	match_assert(THIS_FILE, 585, old_fields==small_collision_bsp_fields);
	match_assert(THIS_FILE, 586, old_element_size==sizeof(struct collision_bsp));
	match_assert(THIS_FILE, 587, new_fields==collision_bsp_fields);
	match_assert(THIS_FILE, 588, new_element_size==sizeof(struct collision_bsp));
	match_assert(THIS_FILE, 589, old_count==new_count);

	match_assert(THIS_FILE, 593, collision_bsp->bsp3d.nodes.count==0);
	match_assert(THIS_FILE, 594, collision_bsp->bsp3d.nodes.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 595, collision_bsp->bsp3d.nodes.definition==&bsp3d_nodes_block);
	match_assert(THIS_FILE, 596, small_collision_bsp->bsp3d.nodes.definition==&small_bsp3d_nodes_block);
	if (!tag_block_resize(&collision_bsp->bsp3d.nodes, small_collision_bsp->bsp3d.nodes.count))
	{
		error(_error_silent, "### ERROR couldn't resize %d bsp3d nodes for shrinking", small_collision_bsp->bsp3d.nodes.count);
		success = false;
	}
	else
	{
		bsp3d_node *nodes = (bsp3d_node *)tag_block_get_address(&collision_bsp->bsp3d.nodes);
		small_bsp3d_node const *small_nodes = (small_bsp3d_node const *)tag_block_get_address(&small_collision_bsp->bsp3d.nodes);

		for (long node_index = 0; node_index < collision_bsp->bsp3d.nodes.count; node_index++)
		{
			bsp3d_node *node = &nodes[node_index];
			small_bsp3d_node const *small_node = &small_nodes[node_index];

			node->plane_index = small_node->plane_index;
			node->below_child_index = small_node->child_indices[0] == NONE ? NONE : (small_node->child_indices[0] & FLAG(15)) ? ((small_node->child_indices[0] & MASK(15)) | k_bsp3d_leaf_flag) : (small_node->child_indices[0] & MASK(15));
			node->above_child_index = small_node->child_indices[1] == NONE ? NONE : (small_node->child_indices[1] & FLAG(15)) ? ((small_node->child_indices[1] & MASK(15)) | k_bsp3d_leaf_flag) : (small_node->child_indices[1] & MASK(15));
		}
	}
	tag_block_resize(&small_collision_bsp->bsp3d.nodes, 0);

	match_assert(THIS_FILE, 625, collision_bsp->bsp3d.planes.count==0);
	match_assert(THIS_FILE, 626, collision_bsp->bsp3d.planes.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 627, collision_bsp->bsp3d.planes.definition==&planes_block);
	match_assert(THIS_FILE, 628, small_collision_bsp->bsp3d.planes.definition==&planes_block);
	collision_bsp->bsp3d.planes = small_collision_bsp->bsp3d.planes;

	match_assert(THIS_FILE, 634, collision_bsp->leaves.count==0);
	match_assert(THIS_FILE, 635, collision_bsp->leaves.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 636, collision_bsp->leaves.definition==&leaves_block);
	match_assert(THIS_FILE, 637, small_collision_bsp->leaves.definition==&leaves_block);
	collision_bsp->leaves = small_collision_bsp->leaves;

	match_assert(THIS_FILE, 643, collision_bsp->bsp2d_references.count==0);
	match_assert(THIS_FILE, 644, collision_bsp->bsp2d_references.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 645, collision_bsp->bsp2d_references.definition==&bsp2d_references_block);
	match_assert(THIS_FILE, 646, small_collision_bsp->bsp2d_references.definition==&bsp2d_references_block);
	collision_bsp->bsp2d_references = small_collision_bsp->bsp2d_references;

	match_assert(THIS_FILE, 652, collision_bsp->bsp2d.nodes.count==0);
	match_assert(THIS_FILE, 653, collision_bsp->bsp2d.nodes.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 654, collision_bsp->bsp2d.nodes.definition==&bsp2d_nodes_block);
	match_assert(THIS_FILE, 655, small_collision_bsp->bsp2d.nodes.definition==&bsp2d_nodes_block);
	collision_bsp->bsp2d.nodes = small_collision_bsp->bsp2d.nodes;

	match_assert(THIS_FILE, 661, collision_bsp->surfaces.count==0);
	match_assert(THIS_FILE, 662, collision_bsp->surfaces.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 663, collision_bsp->surfaces.definition==&surfaces_block);
	match_assert(THIS_FILE, 664, small_collision_bsp->surfaces.definition==&surfaces_block);
	collision_bsp->surfaces = small_collision_bsp->surfaces;

	match_assert(THIS_FILE, 670, collision_bsp->edges.count==0);
	match_assert(THIS_FILE, 671, collision_bsp->edges.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 672, collision_bsp->edges.definition==&edges_block);
	match_assert(THIS_FILE, 673, small_collision_bsp->edges.definition==&edges_block);
	collision_bsp->edges = small_collision_bsp->edges;

	match_assert(THIS_FILE, 679, collision_bsp->vertices.count==0);
	match_assert(THIS_FILE, 680, collision_bsp->vertices.offset_from_base_address==NONE);
	match_assert(THIS_FILE, 681, collision_bsp->vertices.definition==&vertices_block);
	match_assert(THIS_FILE, 682, small_collision_bsp->vertices.definition==&vertices_block);
	collision_bsp->vertices = small_collision_bsp->vertices;

	return success;
}

static bool shrink_collision_bsp(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;
	struct collision_bsp *large_collision_bsp = (struct collision_bsp *)old_elements;
	struct collision_bsp *collision_bsp = (struct collision_bsp *)new_elements;

	match_assert(THIS_FILE, 705, version==0);
	match_assert(THIS_FILE, 706, old_fields==large_collision_bsp_fields);
	match_assert(THIS_FILE, 707, old_element_size==sizeof(struct collision_bsp));
	match_assert(THIS_FILE, 708, new_fields==collision_bsp_fields);
	match_assert(THIS_FILE, 709, new_element_size==sizeof(struct collision_bsp));
	match_assert(THIS_FILE, 710, old_count==new_count);

	if (!shrinkable_bsp3d(large_collision_bsp->bsp3d.nodes.count, large_collision_bsp->bsp3d.planes.count, large_collision_bsp->leaves.count))
	{
		error(_error_silent, "### ERROR collision bsp3d is too large to shrink (%d nodes, %d planes, %d leaves)", large_collision_bsp->bsp3d.nodes.count, large_collision_bsp->bsp3d.planes.count, large_collision_bsp->leaves.count);
		success = false;
	}
	else if (!shrinkable_bsp2d(large_collision_bsp->bsp2d_references.count, large_collision_bsp->bsp2d.nodes.count, false))
	{
		error(_error_silent, "### ERROR collision bsp2d is too large to shrink (%d 2d-references, %d 2d-nodes)", large_collision_bsp->bsp2d_references.count, large_collision_bsp->bsp2d.nodes.count);
		success = false;
	}
	else if (!shrinkable_geometry(large_collision_bsp->surfaces.count, large_collision_bsp->edges.count, large_collision_bsp->vertices.count))
	{
		error(_error_silent, "### ERROR collision geometry is too large to shrink (%d surfaces, %d edges, %d vertices)", large_collision_bsp->surfaces.count, large_collision_bsp->edges.count, large_collision_bsp->vertices.count);
		success = false;
	}
	else
	{
		match_assert(THIS_FILE, 734, collision_bsp->bsp3d.nodes.count==0);
		match_assert(THIS_FILE, 735, collision_bsp->bsp3d.nodes.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 736, collision_bsp->bsp3d.nodes.definition==&bsp3d_nodes_block);
		match_assert(THIS_FILE, 737, large_collision_bsp->bsp3d.nodes.definition==&large_bsp3d_nodes_block);
		if (!tag_block_resize(&collision_bsp->bsp3d.nodes, large_collision_bsp->bsp3d.nodes.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d bsp3d nodes for shrinking", large_collision_bsp->bsp3d.nodes.count);
			success = false;
		}
		else
		{
			bsp3d_node *nodes = (bsp3d_node *)tag_block_get_address(&collision_bsp->bsp3d.nodes);
			large_bsp3d_node const *large_nodes = (large_bsp3d_node const *)tag_block_get_address(&large_collision_bsp->bsp3d.nodes);

			if (!shrink_bsp3d_nodes(collision_bsp->bsp3d.nodes.count, nodes, large_nodes))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->bsp3d.nodes, 0);

		match_assert(THIS_FILE, 762, collision_bsp->bsp3d.planes.count==0);
		match_assert(THIS_FILE, 763, collision_bsp->bsp3d.planes.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 764, collision_bsp->bsp3d.planes.definition==&planes_block);
		match_assert(THIS_FILE, 765, large_collision_bsp->bsp3d.planes.definition==&planes_block);
		collision_bsp->bsp3d.planes = large_collision_bsp->bsp3d.planes;

		match_assert(THIS_FILE, 771, collision_bsp->leaves.count==0);
		match_assert(THIS_FILE, 772, collision_bsp->leaves.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 773, collision_bsp->leaves.definition==&leaves_block);
		match_assert(THIS_FILE, 774, large_collision_bsp->leaves.definition==&large_leaves_block);
		if (!tag_block_resize(&collision_bsp->leaves, large_collision_bsp->leaves.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d leaves for shrinking", large_collision_bsp->leaves.count);
			success = false;
		}
		else
		{
			collision_leaf *leaves = (collision_leaf *)tag_block_get_address(&collision_bsp->leaves);
			large_collision_leaf const *large_leaves = (large_collision_leaf const *)tag_block_get_address(&large_collision_bsp->leaves);

			if (!shrink_collision_leaves(collision_bsp->leaves.count, leaves, large_leaves))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->leaves, 0);

		match_assert(THIS_FILE, 799, collision_bsp->bsp2d_references.count==0);
		match_assert(THIS_FILE, 800, collision_bsp->bsp2d_references.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 801, collision_bsp->bsp2d_references.definition==&bsp2d_references_block);
		match_assert(THIS_FILE, 802, large_collision_bsp->bsp2d_references.definition==&large_bsp2d_references_block);
		if (!tag_block_resize(&collision_bsp->bsp2d_references, large_collision_bsp->bsp2d_references.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d bsp2d references for shrinking", large_collision_bsp->bsp2d_references.count);
			success = false;
		}
		else
		{
			bsp2d_reference *references = (bsp2d_reference *)tag_block_get_address(&collision_bsp->bsp2d_references);
			large_bsp2d_reference const *large_references = (large_bsp2d_reference const *)tag_block_get_address(&large_collision_bsp->bsp2d_references);

			if (!shrink_bsp2d_references(collision_bsp->bsp2d_references.count, references, large_references))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->bsp2d_references, 0);

		match_assert(THIS_FILE, 827, collision_bsp->bsp2d.nodes.count==0);
		match_assert(THIS_FILE, 828, collision_bsp->bsp2d.nodes.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 829, collision_bsp->bsp2d.nodes.definition==&bsp2d_nodes_block);
		match_assert(THIS_FILE, 830, large_collision_bsp->bsp2d.nodes.definition==&large_bsp2d_nodes_block);
		if (!tag_block_resize(&collision_bsp->bsp2d.nodes, large_collision_bsp->bsp2d.nodes.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d bsp2d nodes for shrinking", large_collision_bsp->bsp2d.nodes.count);
			success = false;
		}
		else
		{
			bsp2d_node *nodes = (bsp2d_node *)tag_block_get_address(&collision_bsp->bsp2d.nodes);
			large_bsp2d_node const *large_nodes = (large_bsp2d_node const *)tag_block_get_address(&large_collision_bsp->bsp2d.nodes);

			if (!shrink_bsp2d_nodes_absolute(collision_bsp->bsp2d.nodes.count, nodes, large_nodes))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->bsp2d.nodes, 0);

		match_assert(THIS_FILE, 856, collision_bsp->surfaces.count==0);
		match_assert(THIS_FILE, 857, collision_bsp->surfaces.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 858, collision_bsp->surfaces.definition==&surfaces_block);
		match_assert(THIS_FILE, 859, large_collision_bsp->surfaces.definition==&large_surfaces_block);
		if (!tag_block_resize(&collision_bsp->surfaces, large_collision_bsp->surfaces.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d surfaces for shrinking", large_collision_bsp->surfaces.count);
			success = false;
		}
		else
		{
			collision_surface *surfaces = (collision_surface *)tag_block_get_address(&collision_bsp->surfaces);
			large_collision_surface const *large_surfaces = (large_collision_surface const *)tag_block_get_address(&large_collision_bsp->surfaces);

			if (!shrink_collision_surfaces(collision_bsp->surfaces.count, surfaces, large_surfaces))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->surfaces, 0);

		match_assert(THIS_FILE, 885, collision_bsp->edges.count==0);
		match_assert(THIS_FILE, 886, collision_bsp->edges.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 887, collision_bsp->edges.definition==&edges_block);
		match_assert(THIS_FILE, 888, large_collision_bsp->edges.definition==&large_edges_block);
		if (!tag_block_resize(&collision_bsp->edges, large_collision_bsp->edges.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d edges for shrinking", large_collision_bsp->edges.count);
			success = false;
		}
		else
		{
			collision_edge *edges = (collision_edge *)tag_block_get_address(&collision_bsp->edges);
			large_collision_edge const *large_edges = (large_collision_edge const *)tag_block_get_address(&large_collision_bsp->edges);

			if (!shrink_collision_edges(collision_bsp->edges.count, edges, large_edges))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->edges, 0);

		match_assert(THIS_FILE, 914, collision_bsp->vertices.count==0);
		match_assert(THIS_FILE, 915, collision_bsp->vertices.offset_from_base_address==NONE);
		match_assert(THIS_FILE, 916, collision_bsp->vertices.definition==&vertices_block);
		match_assert(THIS_FILE, 917, large_collision_bsp->vertices.definition==&large_vertices_block);
		if (!tag_block_resize(&collision_bsp->vertices, large_collision_bsp->vertices.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d vertices for shrinking", large_collision_bsp->vertices.count);
			success = false;
		}
		else
		{
			collision_vertex *vertices = (collision_vertex *)tag_block_get_address(&collision_bsp->vertices);
			large_collision_vertex const *large_vertices = (large_collision_vertex const *)tag_block_get_address(&large_collision_bsp->vertices);

			if (!shrink_collision_vertices(collision_bsp->vertices.count, vertices, large_vertices))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->vertices, 0);
	}

	return success;
}

bool shrinkable_bsp3d(long node_count, long plane_count, long leaf_count)
{
	bool shrinkable = true;

	shrinkable = shrinkable && node_count < FLAG(23);
	shrinkable = shrinkable && plane_count < FLAG(15);
	shrinkable = shrinkable && leaf_count < FLAG(23);

	return shrinkable;
}

bool shrinkable_bsp2d(long reference_count, long node_count, bool node_offsets)
{
	bool success = true;

	if (node_offsets)
	{
		match_vassert(THIS_FILE, 968, false, "node offsets are not implemented yet");
	}
	else
	{
		success = success && reference_count <= UNSIGNED_SHORT_MAX;
		success = success && node_count <= SHORT_MAX;
	}

	return success;
}

bool shrinkable_geometry(long surface_count, long edge_count, long vertex_count)
{
	bool shrinkable = true;

	shrinkable = shrinkable && surface_count <= SHORT_MAX;
	shrinkable = shrinkable && edge_count <= UNSIGNED_SHORT_MAX;
	shrinkable = shrinkable && vertex_count <= UNSIGNED_SHORT_MAX;

	return shrinkable;
}

/* These return false when the value does not fit. */

static bool shrink_index_byte(byte &small_value, word large_value)
{
	small_value = (byte)large_value;

	return large_value <= UNSIGNED_CHAR_MAX;
}

/* An unsigned index, where UNSIGNED_SHORT_MAX stands for NONE. */
static bool shrink_index_word(word &small_value, long large_value)
{
	small_value = (word)large_value;

	return large_value >= 0 && large_value < UNSIGNED_SHORT_MAX;
}

static bool shrink_index_short(short &small_value, long large_value)
{
	small_value = (short)large_value;

	return large_value >= SHORT_MIN && large_value <= SHORT_MAX;
}

/* An index with a flag in the highest bit. */
static bool shrink_designator(short &small_value, long large_value)
{
	bool success;

	if (large_value != NONE)
	{
		bool flag = TEST_FLAG(large_value, 31);
		long index = large_value & MASK(31);

		short small_index;

		success = shrink_index_short(small_index, index);
		small_value = (small_index & MASK(15)) | (flag ? FLAG(15) : 0);
	}
	else
	{
		success = true;
		small_value = NONE;
	}

	return success;
}

bool shrink_bsp3d_nodes(long count, bsp3d_node *nodes, large_bsp3d_node const *large_nodes)
{
	bool success = true;

	for (long node_index = 0; node_index < count; node_index++)
	{
		bsp3d_node *node = &nodes[node_index];
		large_bsp3d_node const *large_node = &large_nodes[node_index];

		long below_index = large_node->child_indices[0] & MASK(31);
		long above_index = large_node->child_indices[1] & MASK(31);

		if (large_node->plane_index < FLAG(16) &&
			(large_node->child_indices[0] == NONE || below_index < FLAG(24)) &&
			(large_node->child_indices[1] == NONE || above_index < FLAG(24)))
		{
			node->plane_index = large_node->plane_index;
			node->below_child_index = large_node->child_indices[0] == NONE ? NONE : TEST_FLAG(large_node->child_indices[0], 31) ? (below_index | k_bsp3d_leaf_flag) : below_index;
			node->above_child_index = large_node->child_indices[1] == NONE ? NONE : TEST_FLAG(large_node->child_indices[1], 31) ? (above_index | k_bsp3d_leaf_flag) : above_index;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

bool shrink_collision_leaves(long count, collision_leaf *leaves, large_collision_leaf const *large_leaves)
{
	bool success = true;

	for (long leaf_index = 0; leaf_index < count; leaf_index++)
	{
		collision_leaf *leaf = &leaves[leaf_index];
		large_collision_leaf const *large_leaf = &large_leaves[leaf_index];

		if (shrink_index_byte(leaf->flags, large_leaf->flags) &&
			shrink_index_byte(leaf->bsp2d_reference_count, large_leaf->bsp2d_reference_count) &&
			(leaf->bsp2d_reference_count == 0 || shrink_index_word(leaf->first_bsp2d_reference_index, large_leaf->first_bsp2d_reference_index)))
		{
			if (leaf->bsp2d_reference_count == 0)
			{
				leaf->first_bsp2d_reference_index = (word)NONE;
			}
		}
		else
		{
			success = false;
		}
	}

	return success;
}

bool shrink_bsp2d_references(long count, bsp2d_reference *references, large_bsp2d_reference const *large_references)
{
	bool success = true;

	for (long reference_index = 0; reference_index < count; reference_index++)
	{
		bsp2d_reference *reference = &references[reference_index];
		large_bsp2d_reference const *large_reference = &large_references[reference_index];

		if (shrink_designator(reference->plane_designator, large_reference->plane_designator) &&
			shrink_designator(reference->root_index, large_reference->root_index))
		{
		}
		else
		{
			success = false;
		}
	}

	return success;
}

bool shrink_bsp2d_nodes_absolute(long count, bsp2d_node *nodes, large_bsp2d_node const *large_nodes)
{
	bool success = true;

	for (long node_index = 0; node_index < count; node_index++)
	{
		bsp2d_node *node = &nodes[node_index];
		large_bsp2d_node const *large_node = &large_nodes[node_index];

		if (shrink_designator(node->child_indices[0], large_node->child_indices[0]) &&
			shrink_designator(node->child_indices[1], large_node->child_indices[1]))
		{
			node->plane = large_node->plane;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

/* The nodes are indexed from the node itself. */
bool shrink_bsp2d_nodes_node_offset(long count, bsp2d_node *nodes, large_bsp2d_node const *large_nodes)
{
	bool success = true;

	for (long node_index = 0; node_index < count; node_index++)
	{
		bsp2d_node *node = &nodes[node_index];
		large_bsp2d_node const *large_node = &large_nodes[node_index];

		node->plane = large_node->plane;

		for (long child = 0; child < (long)NUMBEROF(large_node->child_indices); child++)
		{
			long large_child_index = large_node->child_indices[child];
			short child_index = NONE;

			if (!TEST_FLAG(large_child_index, 31))
			{
				long absolute_index = large_child_index;
				long node_offset = absolute_index - node_index;

				if (node_offset < SHORT_MAX)
				{
					child_index = (short)(node_offset & MASK(15));
				}
				else
				{
					match_vwarn(THIS_FILE, 1158, false, "bsp2d shrinking failed, shrinkable_bsp2d() has failed or wasn't called");
					success = false;
				}
			}
			else
			{
				long leaf_index = large_child_index & MASK(31);

				if (leaf_index < SHORT_MAX)
				{
					child_index = (short)((leaf_index & MASK(15)) | FLAG(15));
				}
				else
				{
					match_vwarn(THIS_FILE, 1172, false, "bsp2d shrinking failed, shrinkable_bsp2d() has failed or wasn't called");
					success = false;
				}
			}

			node->child_indices[child] = child_index;
		}
	}

	return success;
}

bool shrink_collision_surfaces(long count, collision_surface *surfaces, large_collision_surface const *large_surfaces)
{
	bool success = true;

	for (long surface_index = 0; surface_index < count; surface_index++)
	{
		collision_surface *surface = &surfaces[surface_index];
		large_collision_surface const *large_surface = &large_surfaces[surface_index];

		if (shrink_designator(surface->plane_designator, large_surface->plane_designator) &&
			shrink_index_word(surface->first_edge_index, large_surface->first_edge_index) &&
			shrink_index_short(surface->material_index, large_surface->material_index))
		{
			surface->flags = large_surface->flags;
			surface->breakable_surface_index = large_surface->breakable_surface_index;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

bool shrink_collision_edges(long count, collision_edge *edges, large_collision_edge const *large_edges)
{
	bool success = true;

	for (long edge_index = 0; edge_index < count; edge_index++)
	{
		collision_edge *edge = &edges[edge_index];
		large_collision_edge const *large_edge = &large_edges[edge_index];

		if (shrink_index_word(edge->vertex_indices[0], large_edge->vertex_indices[0]) &&
			shrink_index_word(edge->vertex_indices[1], large_edge->vertex_indices[1]) &&
			shrink_index_word(edge->edge_indices[0], large_edge->edge_indices[0]) &&
			shrink_index_word(edge->edge_indices[1], large_edge->edge_indices[1]) &&
			shrink_index_short(edge->surface_indices[0], large_edge->surface_indices[0]) &&
			shrink_index_short(edge->surface_indices[1], large_edge->surface_indices[1]))
		{
		}
		else
		{
			success = false;
		}
	}

	return success;
}

bool shrink_collision_vertices(long count, collision_vertex *vertices, large_collision_vertex const *large_vertices)
{
	bool success = true;

	for (long vertex_index = 0; vertex_index < count; vertex_index++)
	{
		collision_vertex *vertex = &vertices[vertex_index];
		large_collision_vertex const *large_vertex = &large_vertices[vertex_index];

		if (shrink_index_word(vertex->first_edge_index, large_vertex->first_edge_index))
		{
			vertex->point = large_vertex->point;
			vertex->sink = 0;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

static bool convert_stupid_edge(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	stupid_edge const *old_edge = (stupid_edge const *)old_elements;
	collision_edge *new_edge = (collision_edge *)new_elements;

	match_assert(THIS_FILE, 1347, version==0);
	match_assert(THIS_FILE, 1348, old_fields==stupid_edge_fields);
	match_assert(THIS_FILE, 1349, old_element_size==sizeof(struct stupid_edge));
	match_assert(THIS_FILE, 1350, new_fields==collision_edge_fields);
	match_assert(THIS_FILE, 1351, new_element_size==sizeof(struct collision_edge));
	match_assert(THIS_FILE, 1352, old_count==new_count);

	*new_edge = old_edge->edge;

	return true;
}

/* A surface is bad when an edge goes on in nearly the direction of the edge before it. */
long collision_bsp_count_bad_surfaces(collision_bsp const *bsp)
{
	real minimum_cosine = 0.99984771f;
	long bad_surface_count = 0;

	if (!bsp)
	{
		return NONE;
	}

	for (long surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

		if (!TEST_FLAG(surface->flags, _collision_surface_invalid_bit))
		{
			bool bad = false;
			real_point3d points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			long point_count = collision_surface_polygon(bsp, surface_index, points);

			if (point_count < k_vertices_per_triangle_count)
			{
				return NONE;
			}

			match_assert(THIS_FILE, 1387, point_count>=k_vertices_per_triangle_count);

			real_plane3d plane;
			real_plane3d *surface_plane = bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &plane);

			if (!surface_plane)
			{
				return NONE;
			}

			for (long point_index = 0; point_index < point_count; point_index++)
			{
				real_point3d const *point0 = &points[point_index % point_count];
				real_point3d const *point1 = &points[(point_index + 1) % point_count];
				real_point3d const *point2 = &points[(point_index + 2) % point_count];
				real_vector3d e0;
				real_vector3d e1;
				real_vector3d n;

				vector_from_points3d(point0, point1, &e0);
				vector_from_points3d(point1, point2, &e1);
				cross_product3d(&e0, &e1, &n);

				if (dot_product3d(&e0, &e1) > (real)(magnitude3d(&e0) * minimum_cosine * magnitude3d(&e1)))
				{
					bad = true;
				}
			}

			if (bad)
			{
				bad_surface_count++;
			}
		}
	}

	return bad_surface_count;
}

#endif // TAG_BUILD
