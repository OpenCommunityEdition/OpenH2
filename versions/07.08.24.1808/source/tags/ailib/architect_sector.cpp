/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/sector_optimization.h"
#include "ai/sector_surface_bsp.h"
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "devices/device_machines.h"
#include "editor/editor_stubs.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_sector.cpp"

enum
{
	k_maximum_environment_objects_per_scenario = 2000,
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16
};

/* ---------- types */

#ifndef TAG_BUILD
struct bsp2d_ref
{
	long bsp2d_node_index;
};

struct sector_bsp2d_node
{
	real_plane2d plane;
	long front_child;
	long back_child;
};
#endif

#ifdef TAG_BUILD

struct sector_link_v1
{
	long index;
	long index2;
	short flags;
	short hint_index;
	long links[2];
	long sectors[2];
};

struct sector_link_v2
{
	word index;
	word index2;
	short flags;
	short hint_index;
	word links[2];
	word sectors[2];
};

struct sector_link_v3
{
	word index;
	word index2;
	short flags;
	short hint_index;
	long links[2];
	word sectors[2];
};

struct sector_v1
{
	short flags;
	short hint_index;
	long source_object_index;
	long first_link_index;
};

struct sector_v2
{
	short flags;
	short hint_index;
	word first_link_index;
	word pad;
};

struct long_surface_flags
{
	unsigned long flags;
};

struct environment_object_bsp_reference_v1
{
	dword bsp_reference;
	long first_sector_index;
	long last_sector_index;
	short node_index;
	short pad;
	byte unused[0x2C];
	tag_block bsp2d_refs;                          /* bsp2d_ref */
};

struct environment_object_node_reference_v1
{
	byte unused[0xC];
	short reference_frame_index;
	short pad;
};

struct environment_object_reference_v1
{
	short flags;
	short pad;
	long first_sector_index;
	long last_sector_index;
	byte unused0[0x30];
	tag_block bsps;                                /* environment_object_bsp_reference_v1 */
	tag_block nodes;                               /* environment_object_node_reference_v1 */
	byte unused1[0x30];
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
bool translate_links_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_links_v3_v4(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_sectors_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_sectors_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_environment_object_bsp_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_environment_object_nodes_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_environment_object_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
void set_ccw_vertex(long link_index, sector_constructor *sector, long vertex_index);
#endif

#ifndef TAG_BUILD
bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference);
#endif

#ifdef TAG_BUILD

/* ---------- globals */

long global_num_sectors;
long global_num_links;
long global_num_vertices;
long global_num_hints;
dynamic_array g_sector_array;
dynamic_array g_link_array;
dynamic_array g_vertex_array;
dynamic_array g_hint_array;
pathfinding_data *global_pathfinding_data;
collision_bsp *global_sector_bsp;

static bool pathfinding_generation_reject_opposite_sectors = true;

/* ---------- tag definitions */

extern tag_block_definition pathfinding_hints_block;
extern tag_block_definition user_hint_block;

TAG_FLAGS(sector_link_flags, NUMBER_OF_SECTOR_LINK_FLAGS)
{
	"sector link from collision edge",
	"sector intersection link",
	"sector link bsp2d creation error",
	"sector link topology error",
	"sector link chain error",
	"sector link both sectors walkable",
	"sector link magic hanging link",
	"sector link threshold",
	"sector link crouchable",
	"sector link wall base",
	"sector link ledge",
	"sector link leanable",
	"sector link start corner",
	"sector link end corner"
};

tag_field links_v1[] =
{
	{ _field_long_integer, "Index" },
	{ _field_long_integer, "Index2 (for vertex-indices)" },
	{ _field_word_flags, "link flags", &sector_link_flags },
	{ _field_short_integer, "hint index" },
	{ _field_long_integer, "forward link" },
	{ _field_long_integer, "reverse link" },
	{ _field_long_integer, "left sector" },
	{ _field_long_integer, "right sector" },
	FIELD_TERMINATOR
};

tag_field links_v2[] =
{
	{ _field_short_integer, "vertex 1" },
	{ _field_short_integer, "vertex 2" },
	{ _field_word_flags, "link flags", &sector_link_flags },
	{ _field_short_integer, "hint index" },
	{ _field_short_integer, "forward link" },
	{ _field_short_integer, "reverse link" },
	{ _field_short_integer, "left sector" },
	{ _field_short_integer, "right sector" },
	FIELD_TERMINATOR
};

tag_field links_v3[] =
{
	{ _field_short_integer, "vertex 1" },
	{ _field_short_integer, "vertex 2" },
	{ _field_word_flags, "link flags", &sector_link_flags },
	{ _field_short_integer, "hint index" },
	{ _field_long_integer, "forward link" },
	{ _field_long_integer, "reverse link" },
	{ _field_short_integer, "left sector" },
	{ _field_short_integer, "right sector" },
	FIELD_TERMINATOR
};

static tag_field_set sector_link_block_field_sets[] =
{
	TAG_FIELD_SET(links_v1, 0, translate_links_v1_v2, sizeof(sector_link_v1)),
	TAG_FIELD_SET(links_v2, 0, NULL, sizeof(sector_link_v2)),
	TAG_FIELD_SET(links_v3, 0, translate_links_v3_v4, sizeof(sector_link_v3)),
	TAG_FIELD_SET(links_v2, 0, NULL, sizeof(struct sector_link))
};

static TAG_BLOCK_WITH_FIELD_SETS(sector_link_block, "sector_link_block", MAXIMUM_EDGES_PER_COLLISION_BSP, sector_link_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(sector_vertex_block, UNSIGNED_SHORT_MAX, sizeof(struct sector_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(sector_flags, NUMBER_OF_SECTOR_FLAGS)
{
	"sector walkable",
	"sector breakable",
	"sector mobile",
	"sector bsp source",
	"floor",
	"ceiling",
	"wall north",
	"wall south",
	"wall east",
	"wall west",
	"crouchable",
	"aligned",
	"sector step",
	"sector interior"
};

tag_field sectors_v1[] =
{
	{ _field_word_flags, "Path-finding sector flags", &sector_flags },
	{ _field_short_integer, "hint index" },
	{ _field_long_integer, "source object (do not set manually)" },
	{ _field_long_integer, "first link (do not set manually)" },
	FIELD_TERMINATOR
};

tag_field sectors_v2[] =
{
	{ _field_word_flags, "Path-finding sector flags", &sector_flags },
	{ _field_short_integer, "hint index" },
	{ _field_short_integer, "first link (do not set manually)" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

tag_field sectors_v3[] =
{
	{ _field_word_flags, "Path-finding sector flags", &sector_flags },
	{ _field_short_integer, "hint index" },
	{ _field_long_integer, "first link (do not set manually)" },
	FIELD_TERMINATOR
};

static tag_field_set sector_block_field_sets[] =
{
	TAG_FIELD_SET(sectors_v1, 0, translate_sectors_v1_v3, sizeof(sector_v1)),
	TAG_FIELD_SET(sectors_v2, 0, translate_sectors_v2_v3, sizeof(sector_v2)),
	TAG_FIELD_SET(sectors_v3, 0, NULL, sizeof(struct sector))
};

static TAG_BLOCK_WITH_FIELD_SETS(sector_block, "sector_block", UNSIGNED_SHORT_MAX-1, sector_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(ref_block, MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(struct bsp2d_ref), NULL, NULL, NULL)
{
	{ _field_long_integer, "node ref or sector ref" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sector_bsp2d_nodes_block, MAXIMUM_NODES_PER_BSP2D, sizeof(struct large_bsp2d_node), NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_long_integer, "left child*" },
	{ _field_long_integer, "right child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(surface_flags_block, BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP), sizeof(struct long_surface_flags), NULL, NULL, NULL)
{
	{ _field_long_integer, "flags*" },
	FIELD_TERMINATOR
};

tag_field environment_object_bsp_ref_fields_v1[] =
{
	{ _field_long_integer, "bsp reference*" },
	{ _field_long_integer, "first sector*" },
	{ _field_long_integer, "last sector*" },
	{ _field_short_integer, "node_index*" },
	FIELD_PAD(2),
	FIELD_PAD(44),
	{ _field_block, "bsp2d refs*", &ref_block },
	FIELD_TERMINATOR
};

tag_field environment_object_bsp_ref_fields_v2[] =
{
	{ _field_long_integer, "bsp reference*" },
	{ _field_long_integer, "first sector*" },
	{ _field_long_integer, "last sector*" },
	{ _field_short_integer, "node_index*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set environment_object_bsp_refs_field_sets[] =
{
	TAG_FIELD_SET(environment_object_bsp_ref_fields_v1, 0, translate_environment_object_bsp_refs_v1_v2, sizeof(environment_object_bsp_reference_v1)),
	TAG_FIELD_SET(environment_object_bsp_ref_fields_v2, 0, NULL, sizeof(struct environment_object_bsp_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(environment_object_bsp_refs, "environment_object_bsp_refs", MAXIMUM_BSPS_PER_COLLISION_REGION*MAXIMUM_REGIONS_PER_MODEL, environment_object_bsp_refs_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(environment_object_node_projection_sign_flags, 1)
{
	"projection sign"
};

tag_field environment_object_node_ref_fields_v1[] =
{
	FIELD_PAD(12),
	{ _field_short_integer, "reference frame index" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

tag_field environment_object_node_ref_fields_v2[] =
{
	{ _field_short_integer, "reference frame index" },
	{ _field_char_integer, "projection axis" },
	{ _field_byte_flags, "projection sign", &environment_object_node_projection_sign_flags },
	FIELD_TERMINATOR
};

static tag_field_set environment_object_nodes_field_sets[] =
{
	TAG_FIELD_SET(environment_object_node_ref_fields_v1, 0, translate_environment_object_nodes_v1_v2, sizeof(environment_object_node_reference_v1)),
	TAG_FIELD_SET(environment_object_node_ref_fields_v2, 0, NULL, sizeof(struct environment_object_node_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(environment_object_nodes, "environment_object_nodes", MAXIMUM_NODES_PER_MODEL, environment_object_nodes_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(environment_object_refs_flags, 1)
{
	"mobile"
};

tag_field environment_object_ref_fields_v1[] =
{
	{ _field_word_flags, "flags", &environment_object_refs_flags },
	FIELD_PAD(2),
	{ _field_long_integer, "first sector*" },
	{ _field_long_integer, "last sector*" },
	FIELD_PAD(48),
	{ _field_block, "bsps*", &environment_object_bsp_refs },
	{ _field_block, "nodes*", &environment_object_nodes },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

tag_field environment_object_ref_fields_v2[] =
{
	{ _field_word_flags, "flags", &environment_object_refs_flags },
	FIELD_PAD(2),
	{ _field_long_integer, "first sector*" },
	{ _field_long_integer, "last sector*" },
	{ _field_block, "bsps*", &environment_object_bsp_refs },
	{ _field_block, "nodes*", &environment_object_nodes },
	FIELD_TERMINATOR
};

static tag_field_set environment_object_refs_field_sets[] =
{
	TAG_FIELD_SET(environment_object_ref_fields_v1, 0, translate_environment_object_refs_v1_v2, sizeof(environment_object_reference_v1)),
	TAG_FIELD_SET(environment_object_ref_fields_v2, 0, NULL, sizeof(struct environment_object_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(environment_object_refs, "environment_object_refs", k_maximum_environment_objects_per_scenario, environment_object_refs_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(instanced_geometry_reference_block, k_maximum_instance_geometry_instances_per_structure_bsp, sizeof(struct instanced_geometry_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "pathfinding object_index" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(pathfinding_data_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(struct pathfinding_data), NULL, NULL, NULL)
{
	{ _field_block, "sectors", &sector_block },
	{ _field_block, "links", &sector_link_block },
	{ _field_block, "refs", &ref_block },
	{ _field_block, "bsp2d nodes", &sector_bsp2d_nodes_block },
	{ _field_block, "surface flags", &surface_flags_block },
	{ _field_block, "vertices", &sector_vertex_block },
	{ _field_block, "object refs", &environment_object_refs },
	{ _field_block, "pathfinding hints", &pathfinding_hints_block },
	{ _field_block, "instanced geometry refs", &instanced_geometry_reference_block },
	{ _field_long_integer, "structure checksum*" },
	FIELD_PAD(32),
	{ _field_block, "user-placed hints", &user_hint_block },
	FIELD_TERMINATOR
};

/* ---------- loading of old versions */

bool translate_links_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(sector_link_v1))
	{
		match_assert(THIS_FILE, 111, 0);

		return false;
	}

	sector_link_v1 *old_link = (sector_link_v1 *)old_elements;
	sector_link *new_link = (sector_link *)new_elements;

	if (old_link->index >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	if (old_link->index2 >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	if (old_link->links[0] >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	if (old_link->links[1] >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	if (old_link->sectors[0] >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	if (old_link->sectors[1] >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	new_link->flags = old_link->flags;
	new_link->index = (word)old_link->index;
	new_link->index2 = (word)old_link->index2;
	new_link->hint_index = old_link->hint_index;
	new_link->links[0] = (word)old_link->links[0];
	new_link->links[1] = (word)old_link->links[1];
	new_link->sectors[0] = (word)old_link->sectors[0];
	new_link->sectors[1] = (word)old_link->sectors[1];

	return true;
}

bool translate_links_v3_v4(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 2 || old_element_size != sizeof(sector_link_v3))
	{
		match_assert(THIS_FILE, 194, 0);

		return false;
	}

	sector_link_v3 *old_link = (sector_link_v3 *)old_elements;
	sector_link *new_link = (sector_link *)new_elements;

	new_link->flags = old_link->flags;
	new_link->index = old_link->index;
	new_link->index2 = old_link->index2;
	new_link->hint_index = old_link->hint_index;
	if (old_link->links[0] < UNSIGNED_SHORT_MAX)
	{
		new_link->links[0] = (word)old_link->links[0];
	}
	else
	{
		new_link->links[0] = UNSIGNED_SHORT_MAX;
	}
	if (old_link->links[1] < UNSIGNED_SHORT_MAX)
	{
		new_link->links[1] = (word)old_link->links[1];
	}
	else
	{
		new_link->links[1] = UNSIGNED_SHORT_MAX;
	}
	new_link->sectors[0] = old_link->sectors[0];
	new_link->sectors[1] = old_link->sectors[1];

	return true;
}

bool translate_sectors_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(sector_v1))
	{
		match_assert(THIS_FILE, 344, 0);

		return false;
	}

	sector_v1 *old_sector = (sector_v1 *)old_elements;
	sector *new_sector = (sector *)new_elements;

	if (old_sector->first_link_index >= UNSIGNED_SHORT_MAX)
	{
		return false;
	}

	new_sector->flags = old_sector->flags;
	new_sector->first_link_index = old_sector->first_link_index;
	new_sector->hint_index = old_sector->hint_index;

	return true;
}

bool translate_sectors_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 1 || old_element_size != sizeof(sector_v2))
	{
		match_assert(THIS_FILE, 375, 0);

		return false;
	}

	sector_v2 *old_sector = (sector_v2 *)old_elements;
	sector *new_sector = (sector *)new_elements;

	match_assert(THIS_FILE, 383, old_sector->first_link_index < UNSIGNED_SHORT_MAX);

	new_sector->flags = old_sector->flags;
	new_sector->first_link_index = old_sector->first_link_index;
	new_sector->hint_index = old_sector->hint_index;

	return true;
}

bool translate_environment_object_bsp_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(environment_object_bsp_reference_v1))
	{
		match_assert(THIS_FILE, 486, 0);

		return false;
	}

	environment_object_bsp_reference_v1 *old_reference = (environment_object_bsp_reference_v1 *)old_elements;
	environment_object_bsp_reference *new_reference = (environment_object_bsp_reference *)new_elements;

	new_reference->bsp_reference = old_reference->bsp_reference;
	new_reference->first_sector_index = old_reference->first_sector_index;
	new_reference->last_sector_index = old_reference->last_sector_index;
	new_reference->node_index = old_reference->node_index;
	tag_block_delete_all_elements(&old_reference->bsp2d_refs);

	return true;
}

bool translate_environment_object_nodes_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(environment_object_node_reference_v1))
	{
		match_assert(THIS_FILE, 570, 0);

		return false;
	}

	environment_object_node_reference_v1 *old_reference = (environment_object_node_reference_v1 *)old_elements;
	environment_object_node_reference *new_reference = (environment_object_node_reference *)new_elements;

	new_reference->reference_frame_index = old_reference->reference_frame_index;
	new_reference->projection_axis = _z;
	new_reference->projection_sign = true;

	return true;
}

bool translate_environment_object_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(environment_object_reference_v1))
	{
		match_assert(THIS_FILE, 641, 0);

		return false;
	}

	environment_object_reference_v1 *old_reference = (environment_object_reference_v1 *)old_elements;
	environment_object_reference *new_reference = (environment_object_reference *)new_elements;

	new_reference->flags = old_reference->flags;
	new_reference->first_sector_index = old_reference->first_sector_index;
	new_reference->last_sector_index = old_reference->last_sector_index;
	tag_block_move(&new_reference->bsps, &old_reference->bsps);
	tag_block_move(&new_reference->nodes, &old_reference->nodes);

	return true;
}

#endif // TAG_BUILD

/* ---------- code */

bool pathfinding_data_all_valid(long scenario_index)
{
	return pathfinding_data_valid(scenario_index, NONE);
}

bool pathfinding_data_valid(long scenario_index, short test_structure_index)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	bool valid = true;

	if (scenario->ai_pathfinding_data.count != scenario->structure_bsp_references.count)
	{
		valid = false;
	}
	else
	{
		for (short bsp_index = 0; bsp_index < scenario->structure_bsp_references.count; bsp_index++)
		{
			if (test_structure_index == NONE || bsp_index == test_structure_index)
			{
				scenario_structure_bsp_reference *structure_ref = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 794, scenario)->structure_bsp_references, bsp_index, scenario_structure_bsp_reference);

				if (structure_ref->structure_bsp.index != NONE)
				{
					structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_ref->structure_bsp.index);
					pathfinding_data *pf_data = NULL;

					pf_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 802, scenario)->ai_pathfinding_data, bsp_index, pathfinding_data);
					if (pf_data == NULL || structure->import_info_checksum != pf_data->structure_checksum)
					{
						valid = false;
						break;
					}
				}
			}
		}
	}

	return valid;
}

bool pathfinding_data_generate_all(void)
{
	bool success = true;

	return success;
}

bool pathfinding_data_generate(long scenario_index, short structure_index)
{
	bool success = false;

	return success;
}

#ifdef TAG_BUILD

bool characterize_sector_constructor(sector_constructor *sector, real_vector3d *normal)
{
	bool result = true;

	if (normal->k > 0.71f)
	{
		SET_FLAG(sector->flags, _sector_walkable, true);
	}
	else
	{
		SET_FLAG(sector->flags, _sector_walkable, false);
	}

	if (normal->k > 0.577f)
	{
		SET_FLAG(sector->flags, _sector_floor, true);
	}
	else if (normal->k < -0.577f)
	{
		SET_FLAG(sector->flags, _sector_ceiling, true);
	}
	else if (normal->j > 0.577f)
	{
		SET_FLAG(sector->flags, _sector_wall_north, true);
	}
	else if (normal->j < -0.577f)
	{
		SET_FLAG(sector->flags, _sector_wall_south, true);
	}
	else if (normal->i > 0.577f)
	{
		SET_FLAG(sector->flags, _sector_wall_east, true);
	}
	else if (normal->i < -0.577f)
	{
		SET_FLAG(sector->flags, _sector_wall_west, true);
	}
	else
	{
		result = false;
	}

	if ((sector->flags & _sector_wall_mask) != 0)
	{
		if (fabs(normal->k) < 0.05f)
		{
			SET_FLAG(sector->flags, _sector_aligned, true);
		}
	}
	else if (TEST_BIT(sector->flags, _sector_ceiling))
	{
		if (normal->k < -0.95f)
		{
			SET_FLAG(sector->flags, _sector_aligned, true);
		}
	}

	return result;
}

long create_link(long index)
{
	long link_index = dynamic_array_add_element(&g_link_array);

	if (link_index != NONE)
	{
		link_constructor *link = link_constructor_get(link_index);

		link->index = index;
		link->flags = 0;
		link->hint_index = NONE;
		link->unknown28 = false;
		link->deleted = false;
		link->intersection_object_index = NONE;
		link->intersection_dot = -1.0f;
		link->intersection_sector_index = NONE;
		global_num_links++;
	}
	else
	{
		match_vassert(THIS_FILE, 1801, false, "###AI ERROR: Ran out of links in pathfinding data generation");
	}

	return link_index;
}

long create_sector(long index)
{
	long sector_index = NONE;

	sector_index = dynamic_array_add_element(&g_sector_array);

	if (sector_index != NONE)
	{
		sector_constructor *sector = sector_constructor_get(sector_index);

		sector->surface_index = index;
		sector->hint_index = NONE;
		sector->normal = *global_zero_vector3d;
		sector->unknown20 = false;
		sector->deleted = false;
		sector->source_object = NONE;
		sector->interior_object_index = NONE;
		sector->perch = false;
		global_num_sectors++;
	}
	else
	{
		match_vassert(THIS_FILE, 1830, false, "###AI ERROR: Ran out of sectors in pathfinding data generation");
	}

	return sector_index;
}

long create_vertex(void)
{
	long vertex_index = dynamic_array_add_element(&g_vertex_array);

	global_num_vertices++;
	match_vassert(THIS_FILE, 1840, vertex_index != NONE, "###AI ERROR: Ran out of vertices in pathfinding data generation");

	return vertex_index;
}

long create_runtime_vertex(void)
{
	long vertex_index = NONE;

	return vertex_index;
}

long create_hint(void)
{
	long hint_index = NONE;

	return hint_index;
}

long create_hint(pathfinding_data *pf_data)
{
	long hint_index = NONE;

	return hint_index;
}

short clip_line_against_link(real_point3d const *point, real_vector3d const *vector, sector_constructor const *sector, link_constructor const *link, real_vector3d const *normal, real *t0, real *t1, bool *collinear)
{
	short result = _clip_line_none;

	return result;
}

bool quick_intersection(long sector_index0, long sector_index1)
{
	bool result;
	real x0_min = REAL_MAX;
	real x0_max = REAL_MIN;
	real y0_min = REAL_MAX;
	real y0_max = REAL_MIN;
	real z0_min = REAL_MAX;
	real z0_max = REAL_MIN;
	real x1_min = REAL_MAX;
	real x1_max = REAL_MIN;
	real y1_min = REAL_MAX;
	real y1_max = REAL_MIN;
	real z1_min = REAL_MAX;
	real z1_max = REAL_MIN;
	real_point3d *point;
	sector_link_iterator iterator;
	link_constructor *link;

	sector_link_iterator_new(&iterator, sector_index0, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		point = &vertex_constructor_get(iterator.vertex_index)->point;

		x0_min = MIN(x0_min, point->x);
		x0_max = MAX(x0_max, point->x);
		y0_min = MIN(y0_min, point->y);
		y0_max = MAX(y0_max, point->y);
		z0_min = MIN(z0_min, point->z);
		z0_max = MAX(z0_max, point->z);
	}

	sector_link_iterator_new(&iterator, sector_index1, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		point = &vertex_constructor_get(iterator.vertex_index)->point;

		x1_min = MIN(x1_min, point->x);
		x1_max = MAX(x1_max, point->x);
		y1_min = MIN(y1_min, point->y);
		y1_max = MAX(y1_max, point->y);
		z1_min = MIN(z1_min, point->z);
		z1_max = MAX(z1_max, point->z);
	}

	if (x1_min > x0_max + 0.01f || x1_max < x0_min - 0.01f ||
		y1_min > y0_max + 0.01f || y1_max < y0_min - 0.01f ||
		z1_min > z0_max + 0.01f || z1_max < z0_min - 0.01f)
	{
		result = false;
	}
	else
	{
		result = true;
	}

	return result;
}

bool intersect_coplanar_sectors(long sector_index0, long sector_index1, real_vector3d const *normal0, real_vector3d const *normal1, real_point3d *point, real_vector3d *vector)
{
	real best_dot = 1.0f;
	sector_link_iterator iterator1;
	sector_link_iterator iterator2;
	link_constructor *link0;
	link_constructor *link1;
	real_vector3d vector1;
	real_vector3d vector2;
	real length1;
	real length2;
	real_point3d centroid2;

	if (dot_product3d(normal0, normal1) > 0.0f)
	{
		sector_centroid(sector_index1, &centroid2);
		sector_link_iterator_new(&iterator1, sector_index0, NONE);
		while ((link0 = sector_link_iterator_next(&iterator1)) != NULL)
		{
			real_vector3d internal_vector1;
			real_vector3d link_to_centroid;
			real_point3d *point0 = &vertex_constructor_get(link0->index)->point;

			vector_from_points3d(point0, &vertex_constructor_get(link0->index2)->point, &vector1);
			length1 = normalize3d(&vector1);
			if (length1 < 0.0001)
			{
				continue;
			}

			if (iterator1.reversed)
			{
				cross_product3d(&vector1, normal0, &internal_vector1);
			}
			else
			{
				cross_product3d(normal0, &vector1, &internal_vector1);
			}

			vector_from_points3d(point0, &centroid2, &link_to_centroid);
			if (dot_product3d(&link_to_centroid, &internal_vector1) < 0.0f)
			{
				sector_link_iterator_new(&iterator2, sector_index1, NONE);
				while ((link1 = sector_link_iterator_next(&iterator2)) != NULL)
				{
					real_vector3d internal_vector2;
					real dot;

					vector_from_points3d(&vertex_constructor_get(link1->index)->point, &vertex_constructor_get(link1->index2)->point, &vector2);
					length2 = normalize3d(&vector2);
					if (length2 < 0.0001)
					{
						continue;
					}

					if (iterator2.reversed)
					{
						cross_product3d(&vector2, normal1, &internal_vector2);
					}
					else
					{
						cross_product3d(normal1, &vector2, &internal_vector2);
					}

					dot = dot_product3d(&internal_vector1, &internal_vector2);
					if (dot < best_dot)
					{
						best_dot = dot;
						*point = *point0;
						*vector = vector1;
					}
				}
			}
		}
	}

	return best_dot < -0.99;
}

bool intersect_sectors(long sector_index0, long sector_index1, real_vector3d const *normal0, real_vector3d const *normal1, real_point3d *p0, real_point3d *p1, bool *sector0_bounds_p0, bool *sector0_bounds_p1, bool *sector1_bounds_p0, bool *sector1_bounds_p1, long *collinear_link_index0, short *collinear_link_count0, long *collinear_link_index1, short *collinear_link_count1)
{
	bool success = true;
	sector_constructor *sector0 = sector_constructor_get(sector_index0);
	sector_constructor *sector1 = sector_constructor_get(sector_index1);
	real_point3d anchor;
	real_vector3d vector;
	real min_extent;
	real max_extent;
	bool last_collinear;
	bool temp_incident_link;
	bool coplanar;
	real_plane3d plane1;
	real_plane3d plane2;
	bool line_found;
	sector_link_iterator iterator;
	link_constructor *link;

	if (!quick_intersection(sector_index0, sector_index1))
	{
		return false;
	}

	min_extent = REAL_MIN;
	max_extent = REAL_MAX;
	*collinear_link_index0 = NONE;
	*collinear_link_count0 = 0;
	*collinear_link_index1 = NONE;
	*collinear_link_count1 = 0;
	coplanar = false;

	plane3d_from_point_and_normal(&plane1, &vertex_constructor_get(link_constructor_get(sector0->first_link_index)->index)->point, normal0);
	plane3d_from_point_and_normal(&plane2, &vertex_constructor_get(link_constructor_get(sector1->first_link_index)->index)->point, normal1);

	line_found = line_from_planes3d(&plane1, &plane2, &anchor, &vector);
	if (!line_found)
	{
		line_found = intersect_coplanar_sectors(sector_index0, sector_index1, normal0, normal1, &anchor, &vector);
		coplanar = true;
	}

	if (line_found)
	{
		normalize3d(&vector);

		last_collinear = false;
		sector_link_iterator_new(&iterator, sector_index0, NONE);
		while ((link = sector_link_iterator_next(&iterator)) != NULL)
		{
			short clip = clip_line_against_link(&anchor, &vector, sector0, link, normal0, &min_extent, &max_extent, &temp_incident_link);

			if (clip == _clip_line_outside)
			{
				success = false;
				break;
			}
			else if (clip == _clip_line_none)
			{
				if (temp_incident_link)
				{
					*collinear_link_count0 += 1;
					if (!last_collinear)
					{
						*collinear_link_index0 = iterator.link_index;
					}
				}
			}
			else if (clip != _clip_line_none)
			{
				if (min_extent >= max_extent - 0.0002f)
				{
					success = false;
					break;
				}

				if (clip == _clip_line_start || clip == _clip_line_touches_start)
				{
					*sector0_bounds_p0 = true;
				}
				else if (clip == _clip_line_end || clip == _clip_line_touches_end)
				{
					*sector0_bounds_p1 = true;
				}
			}
			last_collinear = temp_incident_link;
		}

		if (success)
		{
			last_collinear = false;
			sector_link_iterator_new(&iterator, sector_index1, NONE);
			while ((link = sector_link_iterator_next(&iterator)) != NULL)
			{
				short clip = clip_line_against_link(&anchor, &vector, sector1, link, normal1, &min_extent, &max_extent, &temp_incident_link);

				if (clip == _clip_line_outside)
				{
					success = false;
					break;
				}
				else if (clip == _clip_line_none)
				{
					if (temp_incident_link)
					{
						*collinear_link_count1 += 1;
						if (!last_collinear)
						{
							*collinear_link_index1 = iterator.link_index;
						}
					}
				}
				else if (clip != _clip_line_none)
				{
					if (min_extent >= max_extent - 0.0002f)
					{
						success = false;
						break;
					}

					if (clip == _clip_line_start)
					{
						*sector0_bounds_p0 = false;
						*sector1_bounds_p0 = true;
					}
					else if (clip == _clip_line_touches_start)
					{
						*sector1_bounds_p0 = true;
					}
					else if (clip == _clip_line_end)
					{
						*sector0_bounds_p1 = false;
						*sector1_bounds_p1 = true;
					}
					else if (clip == _clip_line_touches_end)
					{
						*sector1_bounds_p1 = true;
					}
				}
				last_collinear = temp_incident_link;
			}
		}
	}
	else
	{
		success = false;
	}

	real_point3d centroid;
	real_point3d centroid2;

	if (max_extent - min_extent < 0.005 &&
		((*sector0_bounds_p0 && *sector1_bounds_p1 && !*sector0_bounds_p1 && !*sector1_bounds_p0) ||
			(*sector0_bounds_p1 && *sector1_bounds_p0 && !*sector0_bounds_p0 && !*sector1_bounds_p1)))
	{
		success = false;
	}

	if (success)
	{
		if (*collinear_link_index0 == NONE && *collinear_link_index1 != NONE)
		{
			sector_centroid(sector_index1, &centroid);
			if (plane3d_distance_to_point(&plane1, &centroid) < 0.0f)
			{
				success = false;
			}
		}
		else if (*collinear_link_index0 != NONE && *collinear_link_index1 == NONE)
		{
			sector_centroid(sector_index0, &centroid);
			if (plane3d_distance_to_point(&plane2, &centroid) < 0.0f)
			{
				success = false;
			}
		}
		else if (!coplanar && *collinear_link_index0 != NONE && *collinear_link_index1 != NONE && pathfinding_generation_reject_opposite_sectors)
		{
			sector_centroid(sector_index0, &centroid);
			sector_centroid(sector_index1, &centroid2);
			real distance1 = plane3d_distance_to_point(&plane1, &centroid2);
			real distance0 = plane3d_distance_to_point(&plane2, &centroid);
			if (distance1 > 0.002f && distance0 < -0.002f || distance1 < -0.002f && distance0 > 0.002f)
			{
				success = false;
			}
		}
	}

	if (success)
	{
		/* 2004 tested here whether both ends were found; only this empty test is left, as the registers show */
	}

	if (success)
	{
		point_from_line3d(&anchor, &vector, min_extent, p0);
		point_from_line3d(&anchor, &vector, max_extent, p1);

		success = plane3d_distance_to_point(&plane1, p0) < 0.05 &&
			plane3d_distance_to_point(&plane1, p1) < 0.05 &&
			plane3d_distance_to_point(&plane2, p0) < 0.05 &&
			plane3d_distance_to_point(&plane2, p1) < 0.05;
	}

	return success;
}

long break_link(long link_index, real_point3d *point, long *new_link_index_ref)
{
	long vertex_index = create_vertex();

	return vertex_index;
}

bool plane_line_segment_intersection(real_plane3d const *plane, real_point3d const *p0, real_point3d const *p1, real_point3d *intersection)
{
	real distance0 = plane3d_distance_to_point(plane, p0);
	real distance1 = plane3d_distance_to_point(plane, p1);

	if (distance0 * distance1 > 0.0f)
	{
		return false;
	}

	real total = fabs(distance0) + fabs(distance1);
	if (total == 0.0f)
	{
		return false;
	}

	real t = fabs(distance0) / total;
	real_vector3d tvect;

	vector_from_points3d(p0, p1, &tvect);
	scale_vector3d(&tvect, t, &tvect);
	add_vectors3d((real_vector3d const *)p0, &tvect, (real_vector3d *)intersection);

	return true;
}

bool plane_line_segment_intersection2d(real_plane2d const *plane, real_point2d const *p0, real_point2d const *p1, real_point2d *intersection)
{
	real distance0 = plane2d_distance_to_point(plane, p0);
	real distance1 = plane2d_distance_to_point(plane, p1);
	real t;
	real_vector2d tvect;

	if (distance0 * distance1 > 0.0)
	{
		return false;
	}

	t = fabs(distance0) / (fabs(distance0) + fabs(distance1));
	vector_from_points2d(p0, p1, &tvect);
	scale_vector2d(&tvect, t, &tvect);
	add_vectors2d((real_vector2d const *)p0, &tvect, (real_vector2d *)intersection);

	return true;
}

void sector_centroid(long sector_index, real_point3d *centroid)
{
	short count = 0;
	sector_link_iterator iterator;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	set_real_point3d(centroid, 0.0f, 0.0f, 0.0f);
	while (sector_link_iterator_next(&iterator))
	{
		real_point3d *point = &vertex_constructor_get(iterator.vertex_index)->point;

		add_vectors3d((real_vector3d const *)centroid, (real_vector3d const *)point, (real_vector3d *)centroid);
		count++;
	}

	scale_vector3d((real_vector3d *)centroid, 1.0f / count, (real_vector3d *)centroid);
}

void sector_link_iterator_new(sector_link_iterator *iterator, long sector_index, long first_link_index)
{
	iterator->sector_index = sector_index;
	iterator->link_index = NONE;
	if (first_link_index == NONE)
	{
		sector_constructor *sector = sector_constructor_get(sector_index);

		iterator->first_link_index = sector->first_link_index;
	}
	else
	{
		iterator->first_link_index = first_link_index;
	}
	iterator->done = false;
}

link_constructor *sector_link_iterator_next(sector_link_iterator *iterator)
{
	link_constructor *link;

	if (iterator->done)
	{
		return NULL;
	}
	else if (iterator->link_index == NONE)
	{
		iterator->link_index = iterator->first_link_index;
	}
	else
	{
		link_constructor *last_link = link_constructor_get(iterator->link_index);

		iterator->link_index = last_link->links[iterator->reversed];
		if (iterator->link_index == iterator->first_link_index)
		{
			iterator->done = true;
			return NULL;
		}
	}

	link = link_constructor_get(iterator->link_index);
	iterator->reversed = iterator->sector_index == link->sectors[1];
	if (iterator->reversed)
	{
		iterator->vertex_index = link->index;
	}
	else
	{
		iterator->vertex_index = link->index2;
	}

	return link;
}

void sector_vertex_link_iterator_new(sector_vertex_link_iterator *iterator, long vertex_index, long link_index)
{
	link_constructor *link = link_constructor_get(link_index);

	iterator->vertex_index = vertex_index;
	if (link->index == vertex_index || link->index2 == vertex_index)
	{
		iterator->first_link_index = link_index;
		iterator->next_link_index = link_index;
	}
	else
	{
		iterator->first_link_index = NONE;
		iterator->next_link_index = NONE;
	}
}

link_constructor *sector_vertex_link_iterator_next(sector_vertex_link_iterator *iterator)
{
	link_constructor *link = NULL;

	if (iterator->next_link_index == NONE || iterator->first_link_index == NONE)
	{
		link = NULL;
	}
	else
	{
		link = link_constructor_get(iterator->next_link_index);

		if (link->index == iterator->vertex_index || link->index2 == iterator->vertex_index)
		{
			iterator->link_index = iterator->next_link_index;
			iterator->reversed = link->index2 == iterator->vertex_index;
			iterator->other_vertex_index = iterator->reversed ? link->index : link->index2;
			iterator->sector_index = iterator->reversed ? link->sectors[0] : link->sectors[1];
			iterator->other_sector_index = iterator->reversed ? link->sectors[1] : link->sectors[0];
			iterator->next_link_index = iterator->reversed ? link->links[0] : link->links[1];
			if (iterator->next_link_index == iterator->first_link_index)
			{
				iterator->next_link_index = NONE;
			}
		}
		else
		{
			iterator->next_link_index = NONE;
			link = NULL;
		}
	}

	return link;
}

void collision_surface_edge_iterator_new(collision_surface_edge_iterator *iterator, long surface_index)
{
	collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->surfaces, surface_index, collision_surface);

	match_assert(THIS_FILE, 2767, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));
	iterator->edge = NULL;
	iterator->edge_index = surface->first_edge_index;
	iterator->surface_index = surface_index;
}

collision_edge *collision_surface_edge_iterator_next(collision_surface_edge_iterator *iterator)
{
	if (iterator->edge == NULL)
	{
		iterator->edge = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->edges, iterator->edge_index, collision_edge);
		iterator->first_edge = iterator->edge;
	}
	else
	{
		iterator->edge_index = iterator->edge->edge_indices[iterator->reversed];
		iterator->edge = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->edges, iterator->edge_index, collision_edge);
		if (iterator->edge == iterator->first_edge)
		{
			return NULL;
		}
	}

	iterator->reversed = iterator->edge->surface_indices[1] == iterator->surface_index;
	iterator->vertex_index = iterator->edge->vertex_indices[!iterator->reversed];

	return iterator->edge;
}

void verify_sector(long sector_index)
{
	link_constructor *link = NULL;
	sector_link_iterator iterator;
	link_constructor *last_link = NULL;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		last_link = link;
	}

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		match_assert(THIS_FILE, 2812, link->links[0] != NONE);
		match_assert(THIS_FILE, 2813, link->links[1] != NONE);
		match_assert(THIS_FILE, 2814, (link->sectors[0] == sector_index) || (link->sectors[1] == sector_index));
		match_assert(THIS_FILE, 2815, link->links[0] != link->links[1]);
		match_assert(THIS_FILE, 2820, link);
		match_assert(THIS_FILE, 2821, last_link);

		link_constructor *link0 = link;
		link_constructor *link1 = last_link;

		if (((link0->sectors[0] == link1->sectors[0] && link0->sectors[1] == link1->sectors[1]) ||
				(link0->sectors[0] == link1->sectors[1] && link0->sectors[1] == link1->sectors[0])) &&
			(link_constructor_get(link0->links[0]) == link1 || link_constructor_get(link0->links[1]) == link1) &&
			(link_constructor_get(link1->links[0]) == link0 || link_constructor_get(link1->links[1]) == link0))
		{
			if ((link_constructor_get(link0->links[0]) == link1 ? link0->links[1] : link0->links[0]) ==
				(link_constructor_get(link1->links[0]) == link0 ? link1->links[1] : link1->links[0]))
			{
				SET_FLAG(link0->flags, _sector_link_topology_error, true);
				SET_FLAG(link1->flags, _sector_link_topology_error, true);
			}
		}

		last_link = link;
	}
}

long opposite_surface(link_constructor *link, sector_constructor *sector)
{
	if (sector_constructor_get(link->sectors[0]) == sector)
	{
		return link->sectors[1];
	}
	else
	{
		return link->sectors[0];
	}
}

bool replace_sector_ref(link_constructor *link, sector_constructor *sector, long sector_index)
{
	if (sector_constructor_get(link->sectors[0]) == sector)
	{
		link->sectors[0] = sector_index;
	}
	else if (sector_constructor_get(link->sectors[1]) == sector)
	{
		link->sectors[1] = sector_index;
	}
	else
	{
		return false;
	}

	return true;
}

long get_ccw_vertex(long link_index, sector_constructor *sector)
{
	link_constructor *link = link_constructor_get(link_index);
	bool reversed = sector_constructor_get(link->sectors[1]) == sector;

	if (reversed)
	{
		return link->index;
	}
	else
	{
		return link->index2;
	}
}

long get_cw_vertex(long link_index, sector_constructor *sector)
{
	link_constructor *link = link_constructor_get(link_index);
	bool reversed = sector_constructor_get(link->sectors[1]) == sector;

	if (!reversed)
	{
		return link->index;
	}
	else
	{
		return link->index2;
	}
}

void set_ccw_vertex(long link_index, sector_constructor *sector, long vertex_index)
{
	link_constructor *link = link_constructor_get(link_index);
	bool reversed = sector_constructor_get(link->sectors[1]) == sector;

	if (reversed)
	{
		link->index = vertex_index;
	}
	else
	{
		link->index2 = vertex_index;
	}
}

void set_cw_vertex(long link_index, sector_constructor *sector, long vertex_index)
{
	link_constructor *link = link_constructor_get(link_index);
	bool reversed = sector_constructor_get(link->sectors[1]) == sector;

	if (!reversed)
	{
		link->index = vertex_index;
	}
	else
	{
		link->index2 = vertex_index;
	}
}

void set_ccw_link(long link_index, sector_constructor *sector, long new_link_index)
{
	link_constructor *link = link_constructor_get(link_index);
	bool reversed = sector_constructor_get(link->sectors[1]) == sector;

	link->links[reversed] = new_link_index;
}

long get_ccw_link(long link_index, long sector_index)
{
	link_constructor *link = link_constructor_get(link_index);
	bool reversed = link->sectors[1] == sector_index;

	return link->links[reversed];
}

long cw_link(long link_index, long sector_index)
{
	sector_link_iterator iterator;
	link_constructor *link;
	long last_index;

	sector_link_iterator_new(&iterator, sector_index, link_index);
	last_index = NONE;
	sector_link_iterator_next(&iterator);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		if (iterator.link_index == link_index)
		{
			break;
		}
		last_index = iterator.link_index;
	}
	match_assert(THIS_FILE, 2941, last_index != NONE);

	return last_index;
}

word runtime_ccw_link(pathfinding_data const *pf_data, long link_index, long sector_index)
{
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
	bool reversed = link->sectors[1] == sector_index;

	return link->links[reversed];
}

word runtime_cw_link(pathfinding_data const *pf_data, long link_index, long sector_index)
{
	sector_link *link;
	long last_index = NONE;
	runtime_link_iterator iterator;

	runtime_link_iterator_new(&iterator, pf_data, sector_index, link_index, false);
	runtime_link_iterator_next(&iterator);
	while ((link = runtime_link_iterator_next(&iterator)) != NULL)
	{
		if (iterator.link_index == link_index)
		{
			break;
		}
		last_index = iterator.link_index;
	}

	return (word)last_index;
}

void reverse_link(link_constructor *link)
{
	long temp_index = link->index;
	link->index = link->index2;
	link->index2 = temp_index;

	long temp_sector = link->sectors[0];
	link->sectors[0] = link->sectors[1];
	link->sectors[1] = temp_sector;

	long temp_link = link->links[0];
	link->links[0] = link->links[1];
	link->links[1] = temp_link;
}

#endif // TAG_BUILD

long collision_surface_get_sector(long surface_index, long instanced_geometry_index, long object_index, dword bsp_reference, real_point3d const *point)
{
	long sector_index = NONE;

	return sector_index;
}

bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference)
{
	bsp2d_ref const *result = NULL;
	match_assert(THIS_FILE, 3206, pf_data);
	match_assert(THIS_FILE, 3207, surface_index!=NONE);
	if (object_index == NONE)
	{
		if (surface_index >= 0 && surface_index < pf_data->bsp2d_refs.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_refs, surface_index, bsp2d_ref);
		}
	}
	else
	{
		match_assert(THIS_FILE, 3220, false);
	}
	return result;
}

inline void get_sector_flags_normal(long flags, real_vector3d *normal)
{
	if (TEST_BIT(flags, _sector_floor))
	{
		set_real_vector3d(normal, 0.0f, 0.0f, 1.0f);
	}
	else if (TEST_BIT(flags, _sector_ceiling))
	{
		set_real_vector3d(normal, 0.0f, 0.0f, -1.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_north))
	{
		set_real_vector3d(normal, 0.0f, 1.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_south))
	{
		set_real_vector3d(normal, 0.0f, -1.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_east))
	{
		set_real_vector3d(normal, 1.0f, 0.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_west))
	{
		set_real_vector3d(normal, -1.0f, 0.0f, 0.0f);
	}
	else
	{
		match_assert(THIS_FILE, 3254, false);
	}
}

void get_sector_normal(struct sector *sector, real_vector3d *normal)
{
	get_sector_flags_normal(sector->flags, normal);
}

#ifdef TAG_BUILD
void get_sector_normal(sector_constructor *sector, real_vector3d *normal)
{
	get_sector_flags_normal(sector->flags, normal);
}
#endif

bool sector_broken(pathfinding_data const *pf_data, sector *sector)
{
	bool result = false;
	match_assert(THIS_FILE, 3283, TEST_BIT(sector->flags, _sector_breakable));
	long hint_index = sector->hint_index;
	while (hint_index != NONE)
	{
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
		if (hint->type == _hint_type_breakable_floor)
		{
			structure_bsp const *structure = global_structure_bsp_get();
			collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3293, structure)->collision_bsp, 0, collision_bsp);
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, hint->breakable.surface_index, collision_surface);
			if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
			{
				byte const *breakable_surface_flags = breakable_surface_flags_get(hint->breakable.instanced_geometry_index);
				result = !BIT_VECTOR_TEST_FLAG((dword const *)match_assert_return(THIS_FILE, 3299, breakable_surface_flags), surface->breakable_surface_index);
			}
			break;
		}
		hint_index = hint->next_hint;
	}
	return result;
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, long first_link_index, bool include_hints)
{
	iterator->sector_index = sector_index;
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	iterator->link_index = (word)NONE;
	iterator->hint_index = NONE;
	iterator->vertex_index = NONE;
	iterator->next_link_index = (word)first_link_index;
	iterator->first_link_index = (word)first_link_index;
	iterator->pf_data = pf_data;
	if (pf_data->hints.count > 0 && include_hints)
	{
		iterator->next_hint_index = sect->hint_index;
	}
	else
	{
		iterator->next_hint_index = NONE;
	}
	iterator->iteration_count = 0;
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, bool include_hints)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	runtime_link_iterator_new(iterator, pf_data, sector_index, sect->first_link_index, include_hints);
}

sector_link *runtime_link_iterator_next(runtime_link_iterator *iterator)
{
	sector_link *link = NULL;

	return link;
}

void sector_bsps_debug_spray_proc(collision_result *collision, void *context)
{
	real_argb_color const *color_table[8] =
	{
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};

	if (collision->type == _collision_result_structure)
	{
		collision->object_index = NONE;
	}
	long sector_index = collision_surface_get_sector(
		collision->surface_index,
		collision->instanced_geometry_instance_index,
		collision->object_index,
		collision->bsp_reference,
		&collision->point);
	if (sector_index != NONE)
	{
		real dist = distance3d(&render.camera.position, &collision->point);
		real radius = dist * 0.01;
		render_debug_point(true, &collision->point, radius, color_table[sector_index % 8]);
	}
}

void sector_bsps_debug(void)
{
	real_argb_color const *color_table[8] =
	{
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data == NULL)
	{
		return;
	}
	render_debug_spray(sector_bsps_debug_spray_proc, _collision_test_pathfinding_flags, 60, 45, NULL);
	real k_collision_debug_length = 100.0f;
	collision_result collision;
	real_vector3d v;
	set_real_vector3d(&v, 0.0f, 0.0f, -k_collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);
	if (collision_test_vector(_collision_test_pathfinding_flags, &render.camera.position, &v, NONE, NONE, &collision))
	{
		long sector_index;
		char charstring2[20];

		if (collision.type == _collision_result_structure)
		{
			collision.object_index = NONE;
		}
		sector_index = collision_surface_get_sector(
			collision.surface_index,
			collision.instanced_geometry_instance_index,
			collision.object_index,
			collision.bsp_reference,
			&collision.point);
		if (sector_index >= 0 && sector_index < pf_data->sectors.count)
		{
			sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
			if (TEST_BIT(sect->flags, _sector_floor))
			{
				csnzprintf(charstring2, sizeof(charstring2), "Floor\n");
			}
			else if (TEST_BIT(sect->flags, _sector_ceiling))
			{
				csnzprintf(charstring2, sizeof(charstring2), "Ceiling\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_north))
			{
				csnzprintf(charstring2, sizeof(charstring2), "North wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_south))
			{
				csnzprintf(charstring2, sizeof(charstring2), "South wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_east))
			{
				csnzprintf(charstring2, sizeof(charstring2), "East wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_west))
			{
				csnzprintf(charstring2, sizeof(charstring2), "West wall\n");
			}
		}
		else
		{
			csnzprintf(charstring2, sizeof(charstring2), "");
		}

		char textstring[100];
		if (sector_index >= 0 && sector_index < pf_data->sectors.count)
		{
			sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
			if (TEST_BIT(sect->flags, _sector_walkable))
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s WALKABLE", sector_index, charstring2);
			}
			else if ((sect->flags & _sector_wall_mask) != 0 && TEST_BIT(sect->flags, _sector_aligned))
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s NONWALKABLE (vertical)", sector_index, charstring2);
			}
			else if (TEST_BIT(sect->flags, _sector_ceiling) && TEST_BIT(sect->flags, _sector_aligned))
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s NONWALKABLE (aligned)", sector_index, charstring2);
			}
			else
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s NONWALKABLE", sector_index, charstring2);
			}
		}
		else
		{
			csnzprintf(textstring, sizeof(textstring), "Sector: NONE\n%s", charstring2);
		}
		match_assert(THIS_FILE, 3562, (sector_index + 1) % 8 < 8 && (sector_index + 1) % 8 >= 0);
		render_debug_sphere(true, &collision.point, 0.1f, color_table[(sector_index + 1) % 8]);
		if (sector_index != NONE)
		{
			sector_render_debug(sector_index, pf_data);
		}
		render_debug_string(textstring);
	}
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data)
{
	sector_render_debug(sector_index, pf_data, NULL);
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
}

void sector_link_render_debug(long link_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
	real_point3d *v1;
	real_point3d *v2;
	real_point3d midpoint;

	if (link_index >= 0 && link_index < pf_data->sector_links.count)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);

		v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		v2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		add_vectors3d((real_vector3d const *)v1, (real_vector3d const *)v2, (real_vector3d *)&midpoint);
		scale_vector3d((real_vector3d const *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
		render_debug_line(true, v1, v2, color);
		render_debug_sphere(true, &midpoint, 0.01f, color);
	}
}

void sector_link_render_debug_full(long link_index, pathfinding_data const *pf_data)
{
	if (link_index >= 0 && link_index < pf_data->sector_links.count)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_point3d *v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		real_point3d *v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		real_vector3d vector;
		vector_from_points3d(v0, v1, &vector);
		real_vector3d normal = vector;
		real length = normalize3d(&normal);
		char buffer[20];
		real_point3d center;

		if (link->sectors[0] != NONE && link->sectors[0] != (word)NONE)
		{
			sector_render_debug(link->sectors[0], pf_data, global_real_argb_red);
		}
		if (link->sectors[1] != NONE && link->sectors[1] != (word)NONE)
		{
			sector_render_debug(link->sectors[1], pf_data, global_real_argb_blue);
		}
		render_arrow(v0, &normal, length, global_real_argb_green);
		point_from_line3d(v0, &normal, (length / 2.0f), &center);
		render_debug_string_at_point(&center, csnzprintf(buffer, sizeof(buffer), "Link %i", link_index), global_real_argb_green);
	}
}

void sector_render_links(pathfinding_data const *pf_data)
{
	real collision_debug_length = 100.0f;
	real_vector3d v;

	set_real_vector3d(&v, 0.0f, 0.0f, -collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);
	collision_result collision;
	if (collision_test_vector(_collision_test_pathfinding_flags, &render.camera.position, &v, NONE, NONE, &collision))
	{
		long sector_index;

		if (collision.type == _collision_result_structure)
		{
			collision.object_index = NONE;
		}
		sector_index = collision_surface_get_sector(
			collision.surface_index,
			collision.instanced_geometry_instance_index,
			collision.object_index,
			collision.bsp_reference,
			&collision.point);
		if (sector_index != NONE)
		{
			real closest_distance = k_real_max;
			long best_link_index = NONE;
			runtime_link_iterator iterator;
			sector_link *link;
			real_point3d *v0;
			real_point3d *v1;

			render_debug_sphere(true, &collision.point, 0.1f, global_real_argb_white);
			runtime_link_iterator_new(&iterator, pf_data, sector_index, false);
			while ((link = runtime_link_iterator_next(&iterator)) != NULL)
			{
				v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
				v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
				real_vector3d link_direction;
				real distance;

				vector_from_points3d(v0, v1, &link_direction);
				distance = point_to_line_distance_squared3d(&collision.point, v0, &link_direction);
				if (distance < closest_distance)
				{
					closest_distance = distance;
					best_link_index = iterator.link_index;
				}
			}
			if (best_link_index != NONE)
			{
				sector_link_render_debug_full(best_link_index, pf_data);
			}
		}
	}
}

void sector_debug_object_pathfinding(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_definition *model_definition = object_definition->object.model.index != NONE ? (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index) : NULL;
	short pathfinding_policy = _pathfinding_policy_dynamic;
	short object_type = object->object.object_identifier.get_type();

	if (!object_is_hidden(object_index))
	{
		if (object_type == _object_type_machine)
		{
			if (TEST_BIT(((machine_definition *)object_definition)->machine.flags, _machine_is_pathfinding_obstacle_bit)
				&& (!TEST_BIT(((machine_definition *)object_definition)->machine.flags, _machine_is_not_pathfinding_obstacle_when_open_bit)
					|| ((machine_datum *)object)->device.position != 1.0f))
			{
				pathfinding_policy = _pathfinding_policy_dynamic;
			}
			else
			{
				pathfinding_policy = _pathfinding_policy_none;
			}
		}
		else if (object_type == _object_type_biped)
		{
			if (object->object.damage_flags.test(_object_dead_bit))
			{
				pathfinding_policy = _pathfinding_policy_none;
			}
			else
			{
				pathfinding_policy = _pathfinding_policy_dynamic;
			}
		}
		else if (object_type == _object_type_scenery)
		{
			scenery_datum *scenery = (scenery_datum *)object;
			pathfinding_policy = scenery->scenery.pathfinding_policy;
		}

		switch (pathfinding_policy)
		{
		case _pathfinding_policy_dynamic:
			if (model_definition != NULL && model_definition->collision_model.index != NONE)
			{
				collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);
				real_matrix4x3 world_matrix;
				short sphere_index;

				object_get_world_matrix(object_index, &world_matrix);
				render_debug_string_at_point(&object->object.bounding_sphere_center, "Dynamic", global_real_argb_blue);

				for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
				{
					collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);
					real_point3d center;
					real radius;

					if (sphere->node_index != NONE)
					{
						real_matrix4x3 *matrix = object_get_node_matrix(object_index, sphere->node_index);
						matrix4x3_transform_point(matrix, &sphere->center, &center);
						radius = matrix->scale * sphere->radius;
					}
					else
					{
						matrix4x3_transform_point(&world_matrix, &sphere->center, &center);
						radius = world_matrix.scale * sphere->radius;
					}
					render_debug_sphere(true, &center, radius, global_real_argb_blue);
				}
			}
			break;

		case _pathfinding_policy_static:
			render_debug_string_at_point(&object->object.bounding_sphere_center, "Static", global_real_argb_green);
			break;

		case _pathfinding_policy_cut_out:
			render_debug_string_at_point(&object->object.bounding_sphere_center, "Cut-out", global_real_argb_yellow);
			break;

		default:
			break;
		}
	}
}

pathfinding_data *global_pathfinding_data_get(void)
{
	pathfinding_data *result = NULL;
#ifdef TAG_BUILD
	scenario *scenario = global_scenario_get();
	if (VALID_INDEX(global_structure_bsp_index, scenario->ai_pathfinding_data.count))
	{
		result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3865, scenario)->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
	}
#else
	structure_bsp *bsp = global_structure_bsp_get();
	if (bsp->pathfinding_data.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&bsp->pathfinding_data, 0, pathfinding_data);
	}
#endif
	return result;
}
