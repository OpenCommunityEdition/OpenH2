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

#define THIS_FILE "\\prophets\\source\\physics\\collision_bsp_definitions.cpp"

/* ---------- prototypes */

static bool shrink_collision_bsp(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern tag_field large_collision_bsp_fields[];
extern tag_field small_collision_bsp_fields[];

/* ---------- large collision bsp */

/* Vertices, edges and surfaces are counted with 32 bits, as in Halo. */

TAG_BLOCK_NAMED(large_bsp3d_nodes_block, "bsp3d node", MAXIMUM_NODES_PER_BSP3D, sizeof(large_bsp3d_node), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "back child*" },
	{ _field_long_integer, "front child*" },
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

TAG_BLOCK_NAMED(large_leaves_block, "leaf", MAXIMUM_LEAVES_PER_BSP3D, sizeof(large_collision_leaf), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags*", &collision_leaf_flags },
	{ _field_short_integer, "bsp2d reference count*" },
	{ _field_long_integer, "first bsp2d reference*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_bsp2d_references_block, "bsp2d reference", MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP, sizeof(large_bsp2d_reference), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "bsp2d node*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_bsp2d_nodes_block, "bsp2d node", MAXIMUM_NODES_PER_BSP2D, sizeof(large_bsp2d_node), NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_long_integer, "left child*" },
	{ _field_long_integer, "right child*" },
	FIELD_TERMINATOR
};

/* The other flags are set by the game and the tools. */
TAG_FLAGS(collision_surface_flags, _collision_surface_breakable_bit + 1)
{
	"two sided",
	"invisible",
	"climbable",
	"breakable"
};

TAG_BLOCK_NAMED(large_surfaces_block, "surface", MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(large_collision_surface), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "first edge*" },
	{ _field_byte_flags, "flags*", &collision_surface_flags },
	{ _field_char_integer, "breakable surface*" },
	{ _field_short_integer, "material*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_edges_block, "edge", MAXIMUM_EDGES_PER_COLLISION_BSP, sizeof(large_collision_edge), NULL, NULL, NULL)
{
	{ _field_long_integer, "start vertex*" },
	{ _field_long_integer, "end vertex*" },
	{ _field_long_integer, "forward edge*" },
	{ _field_long_integer, "reverse edge*" },
	{ _field_long_integer, "left surface*" },
	{ _field_long_integer, "right surface*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(large_vertices_block, "vertex", MAXIMUM_VERTICES_PER_COLLISION_BSP, sizeof(large_collision_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	{ _field_long_integer, "first edge*" },
	FIELD_TERMINATOR
};

tag_field large_collision_bsp_fields[] =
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

/* ---------- small collision bsp */

TAG_BLOCK_ALIGNED(small_bsp3d_nodes_block, MAXIMUM_NODES_PER_BSP3D, sizeof(small_bsp3d_node), 3, NULL, NULL, NULL)
{
	{ _field_short_integer, "plane*" },
	FIELD_PAD(2),
	{ _field_short_integer, "back child*" },
	{ _field_short_integer, "front child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(small_leaves_block, MAXIMUM_LEAVES_PER_BSP3D, sizeof(small_collision_leaf), 2, NULL, NULL, NULL)
{
	{ _field_byte_flags, "flags*", &collision_leaf_flags },
	{ _field_char_integer, "bsp2d reference count*" },
	{ _field_short_integer, "first bsp2d reference*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(small_bsp2d_references_block, MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP, sizeof(small_bsp2d_reference), 2, NULL, NULL, NULL)
{
	{ _field_short_integer, "plane*" },
	{ _field_short_integer, "bsp2d node*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(small_bsp2d_nodes_block, MAXIMUM_NODES_PER_BSP2D, sizeof(small_bsp2d_node), 4, NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_short_integer, "left child*" },
	{ _field_short_integer, "right child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(small_surfaces_block, MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(small_collision_surface), 3, NULL, NULL, NULL)
{
	{ _field_short_integer, "plane*" },
	{ _field_short_integer, "first edge*" },
	{ _field_byte_flags, "flags*", &collision_surface_flags },
	{ _field_char_integer, "breakable surface*" },
	{ _field_short_integer, "material*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(small_edges_block, MAXIMUM_EDGES_PER_COLLISION_BSP, sizeof(small_collision_edge), 4, NULL, NULL, NULL)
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

TAG_BLOCK_ALIGNED(small_vertices_block, MAXIMUM_VERTICES_PER_COLLISION_BSP, sizeof(small_collision_vertex), 4, NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	{ _field_short_integer, "first edge*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

tag_field small_collision_bsp_fields[] =
{
	{ _field_block, "bsp3d nodes*", &small_bsp3d_nodes_block },
	{ _field_block, "planes*", &planes_block },
	{ _field_block, "leaves*", &small_leaves_block },
	{ _field_block, "bsp2d references*", &small_bsp2d_references_block },
	{ _field_block, "bsp2d nodes*", &small_bsp2d_nodes_block },
	{ _field_block, "surfaces*", &small_surfaces_block },
	{ _field_block, "edges*", &small_edges_block },
	{ _field_block, "vertices*", &small_vertices_block },
	FIELD_TERMINATOR
};

/* ---------- collision bsp */

static tag_field_set global_collision_bsp_field_sets[] =
{
	TAG_FIELD_SET_FULL(large_collision_bsp_fields, 0, shrink_collision_bsp, sizeof(collision_bsp), sizeof(collision_bsp), 0, 0),
	TAG_FIELD_SET(small_collision_bsp_fields, 1, NULL, sizeof(collision_bsp))
};

TAG_BLOCK_WITH_FIELD_SETS(global_collision_bsp_struct_block, "global_collision_bsp_struct", 1, global_collision_bsp_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition global_collision_bsp_struct = { "global_collision_bsp_struct", 'cbsp', "", &global_collision_bsp_struct_block };

TAG_BLOCK_WITH_FIELD_SETS(global_collision_bsp_block, "global_collision_bsp_block", 1, global_collision_bsp_field_sets, NULL, NULL, NULL, NULL);

/* ---------- code */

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

		success = index >= SHORT_MIN && index <= SHORT_MAX;
		small_value = (flag ? FLAG(15) : 0) | (index & MASK(15));
	}
	else
	{
		success = true;
		small_value = NONE;
	}

	return success;
}

bool shrink_bsp3d_nodes(long count, small_bsp3d_node *small_nodes, large_bsp3d_node const *large_nodes)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_bsp3d_node *small = &small_nodes[index];
		large_bsp3d_node const *large = &large_nodes[index];

		if (shrink_index_short(small->plane_index, large->plane_index) &&
			shrink_designator(small->child_indices[0], large->child_indices[0]) &&
			shrink_designator(small->child_indices[1], large->child_indices[1]))
		{
			small->pad = 0;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink bsp3d node #%d (p#%d bc#%d fc#%d)", index, large->plane_index, large->child_indices[0], large->child_indices[1]);
			success = false;
		}
	}

	return success;
}

/* A leaf without references has none that is the first. */
static bool shrink_first_bsp2d_reference(small_collision_leaf *small, large_collision_leaf const *large)
{
	bool success = true;

	if (small->bsp2d_reference_count != 0)
	{
		success = shrink_index_word(small->first_bsp2d_reference_index, large->first_bsp2d_reference_index);
	}
	else
	{
		small->first_bsp2d_reference_index = (word)NONE;
	}

	return success;
}

bool shrink_collision_leaves(long count, small_collision_leaf *small_leaves, large_collision_leaf const *large_leaves)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_collision_leaf *small = &small_leaves[index];
		large_collision_leaf const *large = &large_leaves[index];

		if (shrink_index_byte(small->flags, large->flags) &&
			shrink_index_byte(small->bsp2d_reference_count, large->bsp2d_reference_count) &&
			shrink_first_bsp2d_reference(small, large))
		{
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink leaf #%d (fl#%d rc#%d fr#%d)", index, large->flags, large->bsp2d_reference_count, large->first_bsp2d_reference_index);
			success = false;
		}
	}

	return success;
}

bool shrink_bsp2d_references(long count, small_bsp2d_reference *small_references, large_bsp2d_reference const *large_references)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_bsp2d_reference *small = &small_references[index];
		large_bsp2d_reference const *large = &large_references[index];

		if (shrink_designator(small->plane_designator, large->plane_designator) &&
			shrink_designator(small->root_index, large->root_index))
		{
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink reference #%d (p#%d r#%d)", index, large->plane_designator, large->root_index);
			success = false;
		}
	}

	return success;
}

/* The nodes of the small form are indexed from the node itself. */
bool shrink_bsp2d_nodes_node_offset(long count, large_bsp2d_node const *large_nodes, small_bsp2d_node *small_nodes)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		large_bsp2d_node const *large = &large_nodes[index];
		small_bsp2d_node *small = &small_nodes[index];

		small->plane = large->plane;

		for (long child = 0; child < NUMBEROF(large->child_indices); child++)
		{
			long large_index = large->child_indices[child];
			short small_index = NONE;

			if (!TEST_FLAG(large_index, 31))
			{
				long node_offset = large_index - index;

				if (node_offset < SHORT_MAX)
				{
					small_index = (short)(node_offset & MASK(15));
				}
				else
				{
					error(_error_silent, "### ERROR couldn't build small bsp2d node (#%d) because it referenced an out of range node (#%d)", index, large_index);
					success = false;
				}
			}
			else
			{
				long leaf_index = large_index & MASK(31);

				if (leaf_index < SHORT_MAX)
				{
					small_index = (short)(FLAG(15) | leaf_index);
				}
				else
				{
					error(_error_silent, "### ERROR couldn't build small bsp2d node (#%d) because it referenced an out of range leaf (#%d)", index, leaf_index);
					success = false;
				}
			}

			small->child_indices[child] = small_index;
		}
	}

	return success;
}

bool shrink_bsp2d_nodes_absolute(long count, small_bsp2d_node *small_nodes, large_bsp2d_node const *large_nodes)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_bsp2d_node *small = &small_nodes[index];
		large_bsp2d_node const *large = &large_nodes[index];

		if (shrink_designator(small->child_indices[0], large->child_indices[0]) &&
			shrink_designator(small->child_indices[1], large->child_indices[1]))
		{
			small->plane = large->plane;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink bsp2d node #%d (bc#%d fc#%d)", index, large->child_indices[0], large->child_indices[1]);
			success = false;
		}
	}

	return success;
}

bool shrink_collision_surfaces(long count, small_collision_surface *small_surfaces, large_collision_surface const *large_surfaces)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_collision_surface *small = &small_surfaces[index];
		large_collision_surface const *large = &large_surfaces[index];

		if (shrink_designator(small->plane_designator, large->plane_designator) &&
			shrink_index_word(small->first_edge_index, large->first_edge_index) &&
			shrink_index_short(small->material_index, large->material_index))
		{
			small->flags = large->flags;
			small->breakable_surface_index = large->breakable_surface_index;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink surface #%d (pl#%d fe#%d ma#%d)", index, large->plane_designator, large->first_edge_index, large->material_index);
			success = false;
		}
	}

	return success;
}

bool shrink_collision_edges(long count, small_collision_edge *small_edges, large_collision_edge const *large_edges)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_collision_edge *small = &small_edges[index];
		large_collision_edge const *large = &large_edges[index];

		if (shrink_index_word(small->vertex_indices[0], large->vertex_indices[0]) &&
			shrink_index_word(small->vertex_indices[1], large->vertex_indices[1]) &&
			shrink_index_word(small->edge_indices[0], large->edge_indices[0]) &&
			shrink_index_word(small->edge_indices[1], large->edge_indices[1]) &&
			shrink_index_short(small->surface_indices[0], large->surface_indices[0]) &&
			shrink_index_short(small->surface_indices[1], large->surface_indices[1]))
		{
			small->unknown_0C = 0;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink edge #%d (vs#%d ve#%d ef#%d er#%d sl#%d sr#%d)", index, large->vertex_indices[0], large->vertex_indices[1], large->edge_indices[0], large->edge_indices[1], large->surface_indices[0], large->surface_indices[1]);
			success = false;
		}
	}

	return success;
}

bool shrink_collision_vertices(long count, small_collision_vertex *small_vertices, large_collision_vertex const *large_vertices)
{
	bool success = true;

	for (long index = 0; index < count; index++)
	{
		small_collision_vertex *small = &small_vertices[index];
		large_collision_vertex const *large = &large_vertices[index];

		if (shrink_index_word(small->first_edge_index, large->first_edge_index))
		{
			small->point = large->point;
			small->sink = 0;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't shrink vertex #%d (fe #%d)", index, large->first_edge_index);
			success = false;
		}
	}

	return success;
}

static bool shrink_collision_bsp(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;
	collision_bsp *large_collision_bsp = (collision_bsp *)old_elements;
	collision_bsp *small_collision_bsp = (collision_bsp *)new_elements;

	match_assert(THIS_FILE, 364, version==0);
	match_assert(THIS_FILE, 365, old_fields==large_collision_bsp_fields);
	match_assert(THIS_FILE, 366, old_element_size==sizeof(struct collision_bsp));
	match_assert(THIS_FILE, 367, new_fields==small_collision_bsp_fields);
	match_assert(THIS_FILE, 368, new_element_size==sizeof(struct collision_bsp));
	match_assert(THIS_FILE, 369, old_count==new_count);

	match_assert(THIS_FILE, 372, small_collision_bsp->bsp3d.nodes.count==0);
	match_assert(THIS_FILE, 373, small_collision_bsp->bsp3d.nodes.address==NULL);
	if (small_collision_bsp->bsp3d.nodes.definition == large_collision_bsp->bsp3d.nodes.definition)
	{
		small_collision_bsp->bsp3d.nodes = large_collision_bsp->bsp3d.nodes;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->bsp3d.nodes, large_collision_bsp->bsp3d.nodes.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d bsp3d nodes for shrinking", large_collision_bsp->bsp3d.nodes.count);
			success = false;
		}
		else
		{
			small_bsp3d_node *small_nodes = (small_bsp3d_node *)small_collision_bsp->bsp3d.nodes.address;
			large_bsp3d_node const *large_nodes = (large_bsp3d_node const *)large_collision_bsp->bsp3d.nodes.address;

			if (!shrink_bsp3d_nodes(small_collision_bsp->bsp3d.nodes.count, small_nodes, large_nodes))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->bsp3d.nodes, 0);
	}

	match_assert(THIS_FILE, 399, small_collision_bsp->bsp3d.planes.count==0);
	match_assert(THIS_FILE, 400, small_collision_bsp->bsp3d.planes.address==NULL);
	small_collision_bsp->bsp3d.planes = large_collision_bsp->bsp3d.planes;

	match_assert(THIS_FILE, 404, small_collision_bsp->leaves.count==0);
	match_assert(THIS_FILE, 405, small_collision_bsp->leaves.address==NULL);
	if (small_collision_bsp->leaves.definition == large_collision_bsp->leaves.definition)
	{
		small_collision_bsp->leaves = large_collision_bsp->leaves;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->leaves, large_collision_bsp->leaves.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d leaves for shrinking", large_collision_bsp->leaves.count);
			success = false;
		}
		else
		{
			small_collision_leaf *small_leaves = (small_collision_leaf *)small_collision_bsp->leaves.address;
			large_collision_leaf const *large_leaves = (large_collision_leaf const *)large_collision_bsp->leaves.address;

			if (!shrink_collision_leaves(small_collision_bsp->leaves.count, small_leaves, large_leaves))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->leaves, 0);
	}

	match_assert(THIS_FILE, 431, small_collision_bsp->bsp2d_references.count==0);
	match_assert(THIS_FILE, 432, small_collision_bsp->bsp2d_references.address==NULL);
	if (small_collision_bsp->bsp2d_references.definition == large_collision_bsp->bsp2d_references.definition)
	{
		small_collision_bsp->bsp2d_references = large_collision_bsp->bsp2d_references;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->bsp2d_references, large_collision_bsp->bsp2d_references.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d bsp2d references for shrinking", large_collision_bsp->bsp2d_references.count);
			success = false;
		}
		else
		{
			small_bsp2d_reference *small_references = (small_bsp2d_reference *)small_collision_bsp->bsp2d_references.address;
			large_bsp2d_reference const *large_references = (large_bsp2d_reference const *)large_collision_bsp->bsp2d_references.address;

			if (!shrink_bsp2d_references(small_collision_bsp->bsp2d_references.count, small_references, large_references))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->bsp2d_references, 0);
	}

	match_assert(THIS_FILE, 458, small_collision_bsp->bsp2d.nodes.count==0);
	match_assert(THIS_FILE, 459, small_collision_bsp->bsp2d.nodes.address==NULL);
	if (small_collision_bsp->bsp2d.nodes.definition == large_collision_bsp->bsp2d.nodes.definition)
	{
		small_collision_bsp->bsp2d.nodes = large_collision_bsp->bsp2d.nodes;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->bsp2d.nodes, large_collision_bsp->bsp2d.nodes.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d bsp2d nodes for shrinking", large_collision_bsp->bsp2d.nodes.count);
			success = false;
		}
		else
		{
			small_bsp2d_node *small_nodes = (small_bsp2d_node *)small_collision_bsp->bsp2d.nodes.address;
			large_bsp2d_node const *large_nodes = (large_bsp2d_node const *)large_collision_bsp->bsp2d.nodes.address;

			if (!shrink_bsp2d_nodes_absolute(small_collision_bsp->bsp2d.nodes.count, small_nodes, large_nodes))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->bsp2d.nodes, 0);
	}

	match_assert(THIS_FILE, 485, small_collision_bsp->surfaces.count==0);
	match_assert(THIS_FILE, 486, small_collision_bsp->surfaces.address==NULL);
	if (small_collision_bsp->surfaces.definition == large_collision_bsp->surfaces.definition)
	{
		small_collision_bsp->surfaces = large_collision_bsp->surfaces;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->surfaces, large_collision_bsp->surfaces.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d surfaces for shrinking", large_collision_bsp->surfaces.count);
			success = false;
		}
		else
		{
			small_collision_surface *small_surfaces = (small_collision_surface *)small_collision_bsp->surfaces.address;
			large_collision_surface const *large_surfaces = (large_collision_surface const *)large_collision_bsp->surfaces.address;

			if (!shrink_collision_surfaces(small_collision_bsp->surfaces.count, small_surfaces, large_surfaces))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->surfaces, 0);
	}

	match_assert(THIS_FILE, 512, small_collision_bsp->edges.count==0);
	match_assert(THIS_FILE, 513, small_collision_bsp->edges.address==NULL);
	if (small_collision_bsp->edges.definition == large_collision_bsp->edges.definition)
	{
		small_collision_bsp->edges = large_collision_bsp->edges;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->edges, large_collision_bsp->edges.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d edges for shrinking", large_collision_bsp->edges.count);
			success = false;
		}
		else
		{
			small_collision_edge *small_edges = (small_collision_edge *)small_collision_bsp->edges.address;
			large_collision_edge const *large_edges = (large_collision_edge const *)large_collision_bsp->edges.address;

			if (!shrink_collision_edges(small_collision_bsp->edges.count, small_edges, large_edges))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->edges, 0);
	}

	match_assert(THIS_FILE, 539, small_collision_bsp->vertices.count==0);
	match_assert(THIS_FILE, 540, small_collision_bsp->vertices.address==NULL);
	if (small_collision_bsp->vertices.definition == large_collision_bsp->vertices.definition)
	{
		small_collision_bsp->vertices = large_collision_bsp->vertices;
	}
	else
	{
		if (!tag_block_resize(&small_collision_bsp->vertices, large_collision_bsp->vertices.count))
		{
			error(_error_silent, "### ERROR couldn't resize %d vertices for shrinking", large_collision_bsp->vertices.count);
			success = false;
		}
		else
		{
			small_collision_vertex *small_vertices = (small_collision_vertex *)small_collision_bsp->vertices.address;
			large_collision_vertex const *large_vertices = (large_collision_vertex const *)large_collision_bsp->vertices.address;

			if (!shrink_collision_vertices(small_collision_bsp->vertices.count, small_vertices, large_vertices))
			{
				success = false;
			}
		}
		tag_block_resize(&large_collision_bsp->vertices, 0);
	}

	return success;
}

#endif // TAG_BUILD
