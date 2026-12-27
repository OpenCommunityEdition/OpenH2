/* ---------- headers */

#ifdef TAG_BUILD
#include <stdio.h>
#endif

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/path.h"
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

#define THIS_FILE "..\\ai\\sector.cpp"

enum
{
	k_maximum_runtime_link_iterations = 2000,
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
void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp);
bool scenario_block_writeable(long scenario_index, tag_block_definition const *definition, bool *block_in_resource);
void test_link(pathfinding_data *pf_data, long link_index);
static bool create_pathfinding_data(scenario *scenario, short structure_bsp_index, bool verbose);
static bool initialize_sector_constructor_from_surface(sector_constructor *sect, collision_bsp *bsp, long index, bool *out_open_edge_detected);
static bool initialize_link_constructor_from_edge(link_constructor *link, collision_bsp *bsp, long index);
static bool initialize_vertex_constructor_from_vertex(sector_vertex *vertex, collision_bsp *bsp, long index);
void set_ccw_vertex(long link_index, sector_constructor *sector, long vertex_index);
#endif

#ifndef TAG_BUILD
bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference);
#endif
static long recursive_traverse_sector_bsp2d_node(long ref, pathfinding_data const *pf_data, real_point2d const *point);

#ifdef TAG_BUILD

/* ---------- globals */

extern bool g_suppress_pathfinding_generation;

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

/* steps of the generation of pathfinding data that a programmer can turn off */
static bool pathfinding_generation_optimize_result = true;
static bool pathfinding_generation_optimize = true;
static bool pathfinding_generation_reject_opposite_sectors = true;

/* ---------- tag definitions */

extern tag_block_definition scenario_scenery_block;
extern tag_block_definition scenario_machine_block;
extern tag_block_definition zone_block;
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
	if (version == 0 && old_element_size == sizeof(sector_link_v1))
	{
		sector_link_v1 *old_link = (sector_link_v1 *)old_elements;
		sector_link *new_link = (sector_link *)new_elements;

		match_assert(THIS_FILE, 121, (old_link->index < UNSIGNED_SHORT_MAX) && (old_link->index2 < UNSIGNED_SHORT_MAX) && (old_link->links[0] < UNSIGNED_SHORT_MAX) && (old_link->links[1] < UNSIGNED_SHORT_MAX) && (old_link->sectors[0] < UNSIGNED_SHORT_MAX) && (old_link->sectors[1] < UNSIGNED_SHORT_MAX));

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
	else
	{
		match_assert(THIS_FILE, 107, 0);
		return false;
	}
}

bool translate_links_v3_v4(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 2 && old_element_size == sizeof(sector_link_v3))
	{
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
	else
	{
		match_assert(THIS_FILE, 182, 0);
		return false;
	}
}

bool translate_sectors_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(sector_v1))
	{
		sector_v1 *old_sector = (sector_v1 *)old_elements;
		sector *new_sector = (sector *)new_elements;

		match_assert(THIS_FILE, 340, old_sector->first_link_index < UNSIGNED_SHORT_MAX);

		new_sector->flags = old_sector->flags;
		new_sector->first_link_index = old_sector->first_link_index;
		new_sector->hint_index = old_sector->hint_index;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 332, 0);
		return false;
	}
}

bool translate_sectors_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 1 && old_element_size == sizeof(sector_v2))
	{
		sector_v2 *old_sector = (sector_v2 *)old_elements;
		sector *new_sector = (sector *)new_elements;

		match_assert(THIS_FILE, 370, old_sector->first_link_index < UNSIGNED_SHORT_MAX);

		new_sector->flags = old_sector->flags;
		new_sector->first_link_index = old_sector->first_link_index;
		new_sector->hint_index = old_sector->hint_index;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 362, 0);
		return false;
	}
}

bool translate_environment_object_bsp_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(environment_object_bsp_reference_v1))
	{
		environment_object_bsp_reference_v1 *old_reference = (environment_object_bsp_reference_v1 *)old_elements;
		environment_object_bsp_reference *new_reference = (environment_object_bsp_reference *)new_elements;

		new_reference->bsp_reference = old_reference->bsp_reference;
		new_reference->first_sector_index = old_reference->first_sector_index;
		new_reference->last_sector_index = old_reference->last_sector_index;
		new_reference->node_index = old_reference->node_index;
		tag_block_delete_all_elements(&old_reference->bsp2d_refs);

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 473, 0);
		return false;
	}
}

bool translate_environment_object_nodes_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(environment_object_node_reference_v1))
	{
		environment_object_node_reference_v1 *old_reference = (environment_object_node_reference_v1 *)old_elements;
		environment_object_node_reference *new_reference = (environment_object_node_reference *)new_elements;

		new_reference->reference_frame_index = old_reference->reference_frame_index;
		new_reference->projection_axis = _z;
		new_reference->projection_sign = true;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 557, 0);
		return false;
	}
}

bool translate_environment_object_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(environment_object_reference_v1))
	{
		environment_object_reference_v1 *old_reference = (environment_object_reference_v1 *)old_elements;
		environment_object_reference *new_reference = (environment_object_reference *)new_elements;

		new_reference->flags = old_reference->flags;
		new_reference->first_sector_index = old_reference->first_sector_index;
		new_reference->last_sector_index = old_reference->last_sector_index;
		tag_block_move(&new_reference->bsps, &old_reference->bsps);
		tag_block_move(&new_reference->nodes, &old_reference->nodes);

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 628, 0);
		return false;
	}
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
	match_assert(THIS_FILE, 767, scenario);
	bool valid = true;
	short bsp_index;

#ifdef TAG_BUILD
	if (scenario->ai_pathfinding_data.count != scenario->structure_bsp_references.count)
	{
		valid = false;
	}
	else
#endif
	for (bsp_index = 0; bsp_index < scenario->structure_bsp_references.count; bsp_index++)
	{
		if (test_structure_index == NONE || bsp_index == test_structure_index)
		{
			scenario_structure_bsp_reference *structure_ref = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, bsp_index, scenario_structure_bsp_reference);
			if (structure_ref->structure_bsp.index != NONE)
			{
				structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_ref->structure_bsp.index);
#ifdef TAG_BUILD
				pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, bsp_index, pathfinding_data);
#else
				pathfinding_data *pf_data = NULL;
				if (structure->pathfinding_data.count > 0)
				{
					pf_data = TAG_BLOCK_GET_ELEMENT(&structure->pathfinding_data, 0, pathfinding_data);
				}
#endif
				if (pf_data == NULL || structure->import_info_checksum != pf_data->structure_checksum)
				{
					valid = false;
					break;
				}
			}
		}
	}
	return valid;
}

bool pathfinding_data_generate_all(void)
{
#ifdef TAG_BUILD
	bool success = true;
	scenario *scenario = global_scenario_get();
	short old_structure_bsp_index;
	short structure_bsp_index;
	bool old_suppress_pathfinding_generation;

	if (game_in_editor())
	{
		bool block_in_resource;

		if (tag_read_only(global_scenario_index) ||
			tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index)))
		{
			error(_error_silent, "PATHFINDING FAILURE: Scenario is not writeable");
			return false;
		}
		else if (!scenario_block_writeable(global_scenario_index, &scenario_scenery_block, &block_in_resource) && block_in_resource)
		{
			error(_error_silent, "PATHFINDING FAILURE: Scenery resource is not writeable");
			return false;
		}
		else if (!scenario_block_writeable(global_scenario_index, &scenario_machine_block, &block_in_resource) && block_in_resource)
		{
			error(_error_silent, "PATHFINDING FAILURE: Devices resource is not writeable");
			return false;
		}
		else if (!scenario_block_writeable(global_scenario_index, &zone_block, &block_in_resource) && block_in_resource)
		{
			error(_error_silent, "PATHFINDING FAILURE: AI resources are not writeable");
			return false;
		}
	}

	old_structure_bsp_index = global_structure_bsp_index;
	old_suppress_pathfinding_generation = g_suppress_pathfinding_generation;
	g_suppress_pathfinding_generation = true;

	for (structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
	{
		if (!scenario_switch_structure_bsp(structure_bsp_index) || !pathfinding_data_generate(global_scenario_index, structure_bsp_index))
		{
			success = false;
		}
	}

	if (old_structure_bsp_index != NONE && old_structure_bsp_index != global_structure_bsp_index)
	{
		scenario_switch_structure_bsp(old_structure_bsp_index);
	}

	ai_refresh_reference_frames();
	g_suppress_pathfinding_generation = old_suppress_pathfinding_generation;

	return success;
#else
	bool success = true;
	error(_error_silent, "### ERROR pathfinding generation unavailable in cache file build");
	success = false;
	return success;

#endif
}

bool pathfinding_data_generate(long scenario_index, short structure_index)
{
#ifdef TAG_BUILD
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	bool success = false;
	bool read_only = false;
	short structure_bsp_index = structure_index;

	match_assert(THIS_FILE, 920, scenario_index==global_scenario_index);
	match_assert(THIS_FILE, 921, structure_bsp_index==global_structure_bsp_index);

	if (game_in_editor())
	{
		bool block_in_resource;

		if (tag_read_only(global_scenario_index) ||
			tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index)))
		{
			error(_error_silent, "PATHFINDING FAILURE: Scenario is not writeable");
			read_only = true;
		}
		else if (!scenario_block_writeable(global_scenario_index, &scenario_scenery_block, &block_in_resource) && block_in_resource)
		{
			error(_error_silent, "PATHFINDING FAILURE: Scenery resource is not writeable");
			read_only = true;
		}
		else if (!scenario_block_writeable(global_scenario_index, &scenario_machine_block, &block_in_resource) && block_in_resource)
		{
			error(_error_silent, "PATHFINDING FAILURE: Devices resource is not writeable");
			read_only = true;
		}
		else if (!scenario_block_writeable(global_scenario_index, &zone_block, &block_in_resource) && block_in_resource)
		{
			error(_error_silent, "PATHFINDING FAILURE: AI resources are not writeable");
			read_only = true;
		}
	}

	if (environment_objects_pathfinding_possible(scenario, structure_bsp_index) && !read_only)
	{
		if (scenario->ai_pathfinding_data.count != scenario->structure_bsp_references.count)
		{
			tag_block_resize(&scenario->ai_pathfinding_data, scenario->structure_bsp_references.count);
		}

		ai_scenario_attach_structure_bsp(global_scenario_get(), global_structure_bsp_index, global_structure_bsp_get());

		if (create_pathfinding_data(scenario, structure_bsp_index, false))
		{
			if (ai_debug.pathfinding_generation_verbose)
			{
				error(_error_silent, "Attaching sectors for structure_bsp %d", structure_bsp_index);
			}
			structure_attach_sectors();
			ai_scenario_attach_structure_bsp(global_scenario_get(), global_structure_bsp_index, global_structure_bsp_get());
			success = true;
		}
	}

	return success;
#else
	bool success = false;
	error(_error_silent, "### ERROR pathfinding out of date, but pathfinding generation is unavailable in cache file build");
	return success;
#endif
}

#ifdef TAG_BUILD

static bool create_pathfinding_data(scenario *scenario, short structure_bsp_index, bool verbose)
{
	bool success = true;
	bool open_edge_detected;
	long *inverse_vertex_mapping;
	char description[70];
	long c;
	word index;

	printf("Creating pathfinding data ...\n");

	scenario_structure_bsp_reference *structure_ref = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_ref->structure_bsp.index);
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_bsp_index, pathfinding_data);
	collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp);

	inverse_vertex_mapping = NULL;
	open_edge_detected = false;

	if (structure->pathfinding_data.count != 0)
	{
		tag_block_resize(&structure->pathfinding_data, 0);
	}

	global_pathfinding_data = pf_data;
	global_num_sectors = 0;
	global_num_links = 0;
	global_num_vertices = 0;
	global_num_hints = 0;

	tag_block_resize(&pf_data->sectors, 0);
	tag_block_resize(&pf_data->sector_links, 0);
	tag_block_resize(&pf_data->sector_vertices, 0);
	tag_block_resize(&pf_data->hints, 0);
	tag_block_resize(&pf_data->surface_flags, 0);
	tag_block_resize(&pf_data->bsp2d_refs, 0);
	tag_block_resize(&pf_data->bsp2d_nodes, 0);

	dynamic_array_new(&g_sector_array, sizeof(sector_constructor));
	dynamic_array_new(&g_link_array, sizeof(link_constructor));
	dynamic_array_new(&g_vertex_array, sizeof(sector_vertex));
	dynamic_array_new(&g_hint_array, sizeof(hint_constructor));
	dynamic_array_new(&bsp2d_node_array, sizeof(bsp2d_node_constructor));

	g_environment_object_used = NULL;
	g_environment_object_first_sector_index = NULL;
	g_environment_object_last_sector_index = NULL;
	g_environment_object_pathfinding_policy = NULL;
	g_environment_object_bounds = NULL;
	global_sector_bsp = bsp;

	printf("Initial surfaces: %i     Initial edges: %i\n", bsp->surfaces.count, bsp->edges.count);
	progress_new(csnzprintf(description, sizeof(description), "PATHFINDING: Bsp %i: Replicating collision bsp", structure_bsp_index));

	for (c = 0; c < bsp->surfaces.count; c++)
	{
		long sector_index = create_sector(NONE);

		match_assert(THIS_FILE, 1073, sector_index == c);
		sector_constructor *sector = sector_constructor_get(sector_index);

		success = success && initialize_sector_constructor_from_surface(sector, bsp, sector_index, &open_edge_detected);
	}

	for (c = 0; c < bsp->edges.count; c++)
	{
		long link_index = create_link(c);

		match_assert(THIS_FILE, 1081, link_index == c);
		link_constructor *link = link_constructor_get(link_index);

		success = success && initialize_link_constructor_from_edge(link, bsp, link_index);
	}

	for (c = 0; c < bsp->vertices.count; c++)
	{
		long vertex_index = create_vertex();

		match_assert(THIS_FILE, 1089, vertex_index == c);
		success = success && initialize_vertex_constructor_from_vertex(vertex_constructor_get(vertex_index), bsp, vertex_index);
	}

	progress_done();

	if (success)
	{
		long runtime_object_indices[k_maximum_runtime_environment_objects];
		long runtime_object_count;
		long new_sector_count;
		long new_link_count;
		long new_vertex_count;
		long new_hint_count;
		long discarded_sector_count = 0;
		long discarded_link_count;
		long discarded_vertex_count;
		long *sector_indices;
		long *link_indices;
		long *vertex_indices;
		long *hint_indices;
		unsigned long *vertex_used_flags;

		g_environment_object_used = (bool *)match_malloc(THIS_FILE, 1102, k_maximum_runtime_environment_objects * sizeof(bool));
		g_environment_object_first_sector_index = (long *)match_malloc(THIS_FILE, 1103, k_maximum_runtime_environment_objects * sizeof(long));
		g_environment_object_last_sector_index = (long *)match_malloc(THIS_FILE, 1104, k_maximum_runtime_environment_objects * sizeof(long));
		g_environment_object_pathfinding_policy = (short *)match_malloc(THIS_FILE, 1105, k_maximum_runtime_environment_objects * sizeof(short));
		g_environment_object_bounds = (environment_object_bounds *)match_malloc(THIS_FILE, 1106, k_maximum_runtime_environment_objects * sizeof(environment_object_bounds));

		runtime_object_count = find_runtime_environment_objects(scenario, runtime_object_indices, k_maximum_runtime_environment_objects);
		ai_reference_frames_initialize_for_new_structure_bsp();
		environment_objects_initialize_pathfinding(scenario, structure_bsp_index, runtime_object_indices, runtime_object_count);
		tag_block_resize(&pf_data->object_refs, 0);
		generate_sectors_from_environment_objects(scenario, structure_bsp_index, runtime_object_indices, runtime_object_count);
		ai_reference_frames_rebuild(scenario, true);
		generate_intersection_links(scenario, structure_bsp_index, runtime_object_indices, runtime_object_count);
		mark_interior_sectors();
		sector_analysis_begin();
		if (pathfinding_generation_optimize)
		{
			sectors_optimize(verbose);
		}
		sector_analysis_end();

		/* remove the unused sectors, links, vertices and hints */
		new_sector_count = 0;
		new_link_count = 0;
		new_vertex_count = 0;
		new_hint_count = 0;
		discarded_sector_count = 0;
		discarded_link_count = 0;
		discarded_vertex_count = 0;
		sector_indices = (long *)match_malloc(THIS_FILE, 1179, global_num_sectors * sizeof(long));
		link_indices = (long *)match_malloc(THIS_FILE, 1180, global_num_links * sizeof(long));
		vertex_indices = (long *)match_malloc(THIS_FILE, 1181, global_num_vertices * sizeof(long));
		hint_indices = NULL;
		if (global_num_hints > 0)
		{
			hint_indices = (long *)match_malloc(THIS_FILE, 1183, global_num_hints * sizeof(long));
		}
		vertex_used_flags = (unsigned long *)match_malloc(THIS_FILE, 1185, BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices) * sizeof(long));
		csmemset(vertex_used_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices) * sizeof(long));

		for (c = 0; c < global_num_hints; c++)
		{
			hint_constructor *hint = hint_constructor_get(c);

			if (!hint->deleted)
			{
				long next_hint_index = hint->next_hint_index;

				while (next_hint_index != NONE)
				{
					hint_constructor *next_hint = hint_constructor_get(next_hint_index);

					if (!next_hint->deleted)
					{
						break;
					}
					next_hint_index = next_hint->next_hint_index;
					hint->next_hint_index = next_hint_index;
				}
			}
		}

		for (c = 0; c < global_num_sectors; c++)
		{
			sector_constructor *old_sector = sector_constructor_get(c);

			if (old_sector->surface_index != NONE && !old_sector->deleted)
			{
				if (new_sector_count < UNSIGNED_SHORT_MAX - 1)
				{
					if (c != new_sector_count)
					{
						csmemcpy(sector_constructor_get(new_sector_count), old_sector, sizeof(sector_constructor));
					}
					sector_indices[c] = new_sector_count;
					new_sector_count++;
				}
				else
				{
					discarded_sector_count++;
					sector_indices[c] = NONE;
				}
			}
			else
			{
				sector_indices[c] = NONE;
			}
		}

		for (c = 0; c < global_num_links; c++)
		{
			link_constructor *old_link = link_constructor_get(c);

			if (old_link->index != NONE && !old_link->deleted)
			{
				if (new_link_count < UNSIGNED_SHORT_MAX - 1)
				{
					if (c != new_link_count)
					{
						csmemcpy(link_constructor_get(new_link_count), old_link, sizeof(link_constructor));
					}
					link_indices[c] = new_link_count;
					new_link_count++;
					BIT_VECTOR_SET_FLAG(vertex_used_flags, old_link->index, true);
					BIT_VECTOR_SET_FLAG(vertex_used_flags, old_link->index2, true);
				}
				else
				{
					discarded_link_count++;
					link_indices[c] = NONE;
				}
			}
			else
			{
				link_indices[c] = NONE;
			}
		}

		for (c = 0; c < global_num_hints; c++)
		{
			hint_constructor *old_hint = hint_constructor_get(c);

			if (!old_hint->deleted)
			{
				if (c != new_hint_count)
				{
					csmemcpy(hint_constructor_get(new_hint_count), old_hint, sizeof(hint_constructor));
				}
				hint_indices[c] = new_hint_count;
				new_hint_count++;
			}
			else
			{
				hint_indices[c] = NONE;
			}
		}

		for (c = 0; c < global_num_vertices; c++)
		{
			if (BIT_VECTOR_TEST_FLAG(vertex_used_flags, c))
			{
				if (c != new_vertex_count)
				{
					sector_vertex *old_vertex = vertex_constructor_get(c);
					sector_vertex *new_vertex = vertex_constructor_get(new_vertex_count);

					*new_vertex = *old_vertex;
				}
				if (new_vertex_count < UNSIGNED_SHORT_MAX)
				{
					vertex_indices[c] = new_vertex_count;
					new_vertex_count++;
				}
				else
				{
					discarded_vertex_count++;
					vertex_indices[c] = NONE;
				}
			}
			else
			{
				vertex_indices[c] = NONE;
			}
		}

		for (c = 0; c < new_sector_count; c++)
		{
			sector_constructor *new_sector = sector_constructor_get(c);

			new_sector->first_link_index = link_indices[new_sector->first_link_index];
			if (new_sector->hint_index != NONE)
			{
				new_sector->hint_index = hint_indices[new_sector->hint_index];
			}
		}

		for (c = 0; c < new_link_count; c++)
		{
			link_constructor *new_link = link_constructor_get(c);
			long sector_index;

			if (new_link->links[0] >= 0 && new_link->links[0] < global_num_links && link_indices[new_link->links[0]] != NONE)
			{
				new_link->links[0] = link_indices[new_link->links[0]];
			}
			else
			{
				new_link->links[0] = NONE;
			}
			if (new_link->links[1] >= 0 && new_link->links[1] < global_num_links && link_indices[new_link->links[1]] != NONE)
			{
				new_link->links[1] = link_indices[new_link->links[1]];
			}
			else
			{
				new_link->links[1] = NONE;
			}
			sector_index = sector_indices[new_link->sectors[0]];
			new_link->sectors[0] = sector_index == NONE ? 0 : sector_index;
			sector_index = sector_indices[new_link->sectors[1]];
			new_link->sectors[1] = sector_index == NONE ? 0 : sector_index;
			if (new_link->intersection_sector_index != NONE)
			{
				if (sector_indices[new_link->intersection_sector_index] != NONE)
				{
					new_link->intersection_sector_index = sector_indices[new_link->intersection_sector_index];
				}
				else
				{
					new_link->intersection_sector_index = NONE;
				}
			}

			match_assert(THIS_FILE, 1364, new_link->index != NONE);
			match_assert(THIS_FILE, 1365, new_link->index2 != NONE);
			new_link->index = vertex_indices[new_link->index];
			new_link->index2 = vertex_indices[new_link->index2];
			if (new_link->hint_index != NONE)
			{
				new_link->hint_index = hint_indices[new_link->hint_index];
			}
		}

		for (c = 0; c < new_hint_count; c++)
		{
			hint_constructor *new_hint = hint_constructor_get(c);

			if (new_hint->next_hint_index != NONE)
			{
				new_hint->next_hint_index = hint_indices[new_hint->next_hint_index];
			}
			if (new_hint->type == 0)
			{
				new_hint->data[0] = sector_indices[new_hint->data[0]];
			}
		}

		environment_objects_fix_sector_indices(pf_data, sector_indices);

		global_num_sectors = new_sector_count;
		global_num_links = new_link_count;
		global_num_vertices = new_vertex_count;
		global_num_hints = new_hint_count;

		printf("Final surfaces: %i     Final edges: %i\t\tFinal vertices: %i\n", new_sector_count, new_link_count, new_vertex_count);
		if (discarded_sector_count > 0)
		{
			error(_error_silent, "AI WARNING: Final sectors exceeded maximum allowable. %i sectors were discarded", discarded_sector_count);
			success = false;
		}
		if (discarded_link_count > 0)
		{
			error(_error_silent, "AI WARNING: Final links exceeded maximum allowable. %i links were discarded", discarded_link_count);
			success = false;
		}
		if (discarded_vertex_count > 0)
		{
			error(_error_silent, "AI WARNING: Final vertices exceeded maximum allowable. %i vertices were discarded", discarded_vertex_count);
			success = false;
		}

		if (success)
		{
			inverse_vertex_mapping = (long *)match_malloc(THIS_FILE, 1422, global_num_vertices * sizeof(long));
			for (c = 0; c < global_num_vertices; c++)
			{
				inverse_vertex_mapping[c] = NONE;
			}
			for (c = 0; c < global_sector_bsp->vertices.count; c++)
			{
				if (vertex_indices[c] != NONE)
				{
					match_assert(THIS_FILE, 1433, inverse_vertex_mapping[vertex_indices[c]] == NONE);
					inverse_vertex_mapping[vertex_indices[c]] = c;
				}
			}

			dynamic_array_resize(&g_sector_array, global_num_sectors);
			dynamic_array_resize(&g_link_array, global_num_links);
			dynamic_array_resize(&g_vertex_array, global_num_vertices);
			dynamic_array_resize(&g_hint_array, global_num_hints);

			generate_pathfinding_hints(pf_data);
		}

		match_free(THIS_FILE, 1452, vertex_used_flags);
		match_free(THIS_FILE, 1453, sector_indices);
		match_free(THIS_FILE, 1454, link_indices);
		if (hint_indices != NULL)
		{
			match_free(THIS_FILE, 1455, hint_indices);
		}
		match_free(THIS_FILE, 1456, vertex_indices);

		tag_block_resize(&pf_data->sectors, global_num_sectors);
		tag_block_resize(&pf_data->sector_links, global_num_links);
		tag_block_resize(&pf_data->sector_vertices, UNSIGNED_SHORT_MAX);
		tag_block_resize(&pf_data->hints, MAXIMUM_PATHFINDING_HINTS);

		for (index = 0; index < global_num_sectors; index++)
		{
			sector_constructor *old_sector = sector_constructor_get(index);
			sector *new_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, index, sector);

			new_sector->flags = old_sector->flags;
			new_sector->hint_index = (short)old_sector->hint_index;
			new_sector->first_link_index = old_sector->first_link_index;
		}

		for (c = 0; c < global_num_links; c++)
		{
			link_constructor *old_link = link_constructor_get(c);
			sector_link *new_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, c, sector_link);

			new_link->index = (word)old_link->index;
			new_link->index2 = (word)old_link->index2;
			new_link->flags = old_link->flags;
			new_link->hint_index = (short)old_link->hint_index;
			new_link->sectors[0] = (word)old_link->sectors[0];
			new_link->sectors[1] = (word)old_link->sectors[1];
			new_link->links[0] = (word)old_link->links[0];
			new_link->links[1] = (word)old_link->links[1];
		}

		for (index = 0; index < global_num_vertices; index++)
		{
			sector_vertex *old_vertex = vertex_constructor_get(index);
			sector_vertex *new_vertex = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, index, sector_vertex);

			new_vertex->point = old_vertex->point;
		}

		for (index = 0; index < global_num_hints; index++)
		{
			hint_constructor *old_hint = hint_constructor_get(index);
			pathfinding_hint_data *new_hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, index, pathfinding_hint_data);

			new_hint->type = old_hint->type;
			new_hint->next_hint = (short)old_hint->next_hint_index;
			if (new_hint->type == 0)
			{
				new_hint->intersection.link_index = old_hint->intersection.links.link_index;
				new_hint->intersection.environment_link_index = old_hint->intersection.links.environment_link_index;
				new_hint->intersection.adjacent_object_links[0] = old_hint->intersection.links.adjacent_object_links[0];
				new_hint->intersection.adjacent_object_links[1] = old_hint->intersection.links.adjacent_object_links[1];
			}
		}

		if (success)
		{
			sector_generate_bsp2ds(pf_data, inverse_vertex_mapping, verbose);
			ai_create_user_hints();
			sector_analysis_store(pf_data);
			tag_block_resize(&pf_data->hints, global_num_hints);
			tag_block_resize(&pf_data->sector_vertices, global_num_vertices);
			if (pathfinding_generation_optimize_result)
			{
				success = pathfinding_data_optimize(pf_data);
			}
		}
	}

	if (!success)
	{
		short object_index;
		char const *structure_name = tag_name_strip_path(tag_get_name(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index));

		global_num_sectors = 0;
		global_num_links = 0;
		global_num_vertices = 0;
		global_num_hints = 0;
		tag_block_resize(&pf_data->sectors, 0);
		tag_block_resize(&pf_data->sector_links, 0);
		tag_block_resize(&pf_data->sector_vertices, 0);
		tag_block_resize(&pf_data->hints, 0);
		tag_block_resize(&pf_data->surface_flags, 0);
		tag_block_resize(&pf_data->bsp2d_refs, 0);
		tag_block_resize(&pf_data->bsp2d_nodes, 0);

		for (object_index = 0; object_index < pf_data->object_refs.count; object_index++)
		{
			environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_index, environment_object_reference);
			short bsp_index;

			object_ref->first_sector_index = NONE;
			object_ref->last_sector_index = NONE;
			for (bsp_index = 0; bsp_index < object_ref->bsps.count; bsp_index++)
			{
				environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);

				bsp_ref->first_sector_index = NONE;
				bsp_ref->last_sector_index = NONE;
			}
		}

		sector_analysis_clear();

		if (open_edge_detected)
		{
			error(_error_category_design, _error_silent, "structure bsp #%d (%s) has open edges, pathfinding is unavailable.", structure_bsp_index, structure_name);
		}
		else
		{
			error(_error_category_ai, _error_silent, "###AI ERROR: Fatal error building pathfinding for structure bsp #%d (%s), pathfinding is unavailable!", structure_bsp_index, structure_name);
		}
	}

	pf_data->structure_checksum = structure->import_info_checksum;

	if (inverse_vertex_mapping != NULL)
	{
		match_free(THIS_FILE, 1605, inverse_vertex_mapping);
	}
	if (g_environment_object_first_sector_index != NULL)
	{
		match_free(THIS_FILE, 1607, g_environment_object_first_sector_index);
	}
	if (g_environment_object_last_sector_index != NULL)
	{
		match_free(THIS_FILE, 1608, g_environment_object_last_sector_index);
	}
	if (g_environment_object_used != NULL)
	{
		match_free(THIS_FILE, 1609, g_environment_object_used);
	}
	if (g_environment_object_pathfinding_policy != NULL)
	{
		match_free(THIS_FILE, 1610, g_environment_object_pathfinding_policy);
	}
	if (g_environment_object_bounds != NULL)
	{
		match_free(THIS_FILE, 1611, g_environment_object_bounds);
	}

	dynamic_array_delete(&g_sector_array);
	dynamic_array_delete(&g_link_array);
	dynamic_array_delete(&g_vertex_array);
	dynamic_array_delete(&g_hint_array);
	dynamic_array_delete(&bsp2d_node_array);

	return success;
}

bool characterize_sector_constructor(sector_constructor *sector, real_vector3d *normal)
{
	bool result = true;

	SET_FLAG(sector->flags, _sector_walkable, normal->k > 0.71f);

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

static bool initialize_sector_constructor_from_surface(sector_constructor *sect, collision_bsp *bsp, long index, bool *out_open_edge_detected)
{
	collision_surface *surface;
	bool success = true;

	match_assert(THIS_FILE, 1680, index >= 0);
	match_assert(THIS_FILE, 1681, out_open_edge_detected!=NULL);
	surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, index, collision_surface);

	if (!TEST_BIT(surface->flags, _collision_surface_invalid_bit))
	{
		real_plane3d plane;
		real_vector3d normal;

		bsp3d_get_plane_from_designator((bsp3d const *)bsp, surface->plane_designator, &plane);
		normal = plane.n;
		sect->flags = 0;
		sect->surface_index = index;
		sect->hint_index = NONE;
		sect->first_link_index = surface->first_edge_index;
		sect->normal = plane.n;
		sect->source_object = NONE;
		characterize_sector_constructor(sect, &normal);
		SET_FLAG(sect->flags, _sector_breakable, TEST_BIT(surface->flags, _collision_surface_breakable_bit));
		SET_FLAG(sect->flags, _sector_source_environment, true);
		sect->two_sided_ceiling = TEST_BIT(surface->flags, _collision_surface_two_sided_bit) && sect->normal.k <= 0.0f;

		match_assert(THIS_FILE, 1707, sect->surface_index >= 0);
	}
	else
	{
		*out_open_edge_detected = true;
		success = false;
	}

	return success;
}

static bool initialize_link_constructor_from_edge(link_constructor *link, collision_bsp *bsp, long index)
{
	collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, index, collision_edge);

	link->index = edge->vertex_indices[0];
	link->index2 = edge->vertex_indices[1];
	link->links[0] = edge->edge_indices[0];
	link->links[1] = edge->edge_indices[1];
	link->sectors[0] = edge->surface_indices[0];
	link->sectors[1] = edge->surface_indices[1];
	link->hint_index = NONE;
	link->flags = FLAG(_sector_link_environment_edge);

	return true;
}

static bool initialize_vertex_constructor_from_vertex(sector_vertex *vertex, collision_bsp *bsp, long index)
{
	collision_vertex *bsp_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, index, collision_vertex);

	vertex->point = bsp_vertex->point;

	return true;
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
		match_vassert(THIS_FILE, 1776, false, "###AI ERROR: Ran out of links in pathfinding data generation");
	}

	return link_index;
}

long create_sector(long index)
{
	long sector_index = dynamic_array_add_element(&g_sector_array);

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
		match_vassert(THIS_FILE, 1805, false, "###AI ERROR: Ran out of sectors in pathfinding data generation");
	}

	return sector_index;
}

long create_vertex(void)
{
	long vertex_index = dynamic_array_add_element(&g_vertex_array);

	global_num_vertices++;
	match_vassert(THIS_FILE, 1815, vertex_index != NONE, "###AI ERROR: Ran out of vertices in pathfinding data generation");

	return vertex_index;
}

long create_runtime_vertex(void)
{
	long vertex_index = NONE;

	if (global_num_vertices < UNSIGNED_SHORT_MAX)
	{
		vertex_index = global_num_vertices;
		global_num_vertices++;
	}
	else if (ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "AI WARNING: Ran out of vertices generating pathfinding data!");
	}

	return vertex_index;
}

long create_hint(void)
{
	long hint_index = NONE;

	if (global_num_hints < MAXIMUM_PATHFINDING_HINTS)
	{
		hint_index = dynamic_array_add_element(&g_hint_array);

		if (hint_index != NONE)
		{
			hint_constructor *hint = hint_constructor_get(hint_index);

			hint->next_hint_index = NONE;
			hint->type = NONE;
			hint->deleted = false;
			global_num_hints++;

			return hint_index;
		}
	}

	if (ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "WARNING: Ran out of hints!");
	}

	return hint_index;
}

long create_hint(pathfinding_data *pf_data)
{
	long hint_index = NONE;

	if (global_num_hints < MAXIMUM_PATHFINDING_HINTS)
	{
		pathfinding_hint_data *hint;

		hint_index = global_num_hints;
		hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
		hint->next_hint = NONE;
		hint->type = NONE;
		global_num_hints++;
	}
	else if (ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "WARNING: Ran out of hints!");
	}

	return hint_index;
}

short clip_line_against_link(real_point3d const *point, real_vector3d const *vector, sector_constructor const *sector, link_constructor const *link, real_vector3d const *normal, real *t0, real *t1, bool *collinear)
{
	short result = _clip_line_none;
	real_point3d *p0;
	real_point3d *p1;
	real_vector3d link_vector;
	real_vector3d link_normal;
	real_plane3d link_plane;
	bool reversed;
	bool facing;
	bool intersects;
	real t;

	reversed = link->sectors[1] != NONE && sector_constructor_get(link->sectors[1]) == sector;
	if (!reversed)
	{
		p1 = &vertex_constructor_get(link->index2)->point;
		p0 = &vertex_constructor_get(link->index)->point;
	}
	else
	{
		p1 = &vertex_constructor_get(link->index)->point;
		p0 = &vertex_constructor_get(link->index2)->point;
	}

	vector_from_points3d(p0, p1, &link_vector);
	if (normalize3d(&link_vector) < 0.002)
	{
		return _clip_line_none;
	}

	cross_product3d(normal, &link_vector, &link_normal);
	normalize3d(&link_normal);
	plane3d_from_point_and_normal(&link_plane, &vertex_constructor_get(link->index)->point, &link_normal);
	facing = dot_product3d(vector, &link_normal) < 0.0f;
	*collinear = false;
	intersects = vector_plane_intersection(point, vector, &link_plane, &t);

	if (intersects)
	{
		if (facing)
		{
			real old_t = *t1;

			if (t < *t1)
			{
				*t1 = t;
				result = _clip_line_end;
			}
			if (fabs(t - old_t) < 0.005)
			{
				result = _clip_line_touches_end;
			}
		}
		else
		{
			real old_t = *t0;

			if (t > *t0)
			{
				*t0 = t;
				result = _clip_line_start;
			}
			if (fabs(t - old_t) < 0.005)
			{
				result = _clip_line_touches_start;
			}
		}
	}
	else
	{
		/* the line runs along the link: its distances where it passes both ends of the link */
		real_plane3d plane0;
		real_plane3d plane1;
		real_point3d projection0;
		real_point3d projection1;
		real distance0;
		real distance1;

		plane3d_from_point_and_normal(&plane0, &vertex_constructor_get(link->index)->point, vector);
		plane3d_from_point_and_normal(&plane1, &vertex_constructor_get(link->index2)->point, vector);
		point_from_line3d(point, vector, -plane3d_distance_to_point(&plane0, point), &projection0);
		point_from_line3d(point, vector, -plane3d_distance_to_point(&plane1, point), &projection1);
		distance0 = plane3d_distance_to_point(&link_plane, &projection0);
		distance1 = plane3d_distance_to_point(&link_plane, &projection1);

		if (distance0 < -0.005 || distance1 < -0.005)
		{
			result = _clip_line_outside;
		}
		else if (fabs(distance0) < 0.005 && fabs(distance1) < 0.005)
		{
			*collinear = true;
		}
	}

	return result;
}

bool plane_line_segment_intersection(real_plane3d const *plane, real_point3d const *p0, real_point3d const *p1, real_point3d *intersection)
{
	real distance0 = plane3d_distance_to_point(plane, p0);
	real distance1 = plane3d_distance_to_point(plane, p1);
	real t;
	real total;
	real_vector3d vector;

	if (distance0 * distance1 > 0.0)
	{
		return false;
	}

	total = fabs(distance0) + fabs(distance1);
	if (total == 0.0f)
	{
		return false;
	}

	t = fabs(distance0) / total;
	vector_from_points3d(p0, p1, &vector);
	scale_vector3d(&vector, t, &vector);
	intersection->x = vector.i + p0->x;
	intersection->y = vector.j + p0->y;
	intersection->z = vector.k + p0->z;

	return true;
}

bool plane_line_segment_intersection2d(real_plane2d const *plane, real_point2d const *p0, real_point2d const *p1, real_point2d *intersection)
{
	real distance0 = plane2d_distance_to_point(plane, p0);
	real distance1 = plane2d_distance_to_point(plane, p1);
	real t;
	real_vector2d vector;

	if (distance0 * distance1 > 0.0)
	{
		return false;
	}

	t = fabs(distance0) / (fabs(distance0) + fabs(distance1));
	vector_from_points2d(p0, p1, &vector);
	scale_vector2d(&vector, t, &vector);
	add_vectors2d(&vector, (real_vector2d const *)p0, (real_vector2d *)intersection);

	return true;
}

bool quick_intersection(long sector_index0, long sector_index1)
{
	real x0_min = REAL_MAX;
	real x0_max = -REAL_MAX;
	real y0_min = REAL_MAX;
	real y0_max = -REAL_MAX;
	real z0_min = REAL_MAX;
	real z0_max = -REAL_MAX;
	real x1_min = REAL_MAX;
	real x1_max = -REAL_MAX;
	real y1_min = REAL_MAX;
	real y1_max = -REAL_MAX;
	real z1_min = REAL_MAX;
	real z1_max = -REAL_MAX;
	sector_link_iterator iterator;

	sector_link_iterator_new(&iterator, sector_index0, NONE);
	while (sector_link_iterator_next(&iterator))
	{
		real_point3d *point = &vertex_constructor_get(iterator.vertex_index)->point;

		x0_min = MIN(x0_min, point->x);
		x0_max = MAX(x0_max, point->x);
		y0_min = MIN(y0_min, point->y);
		y0_max = MAX(y0_max, point->y);
		z0_min = MIN(z0_min, point->z);
		z0_max = MAX(z0_max, point->z);
	}

	sector_link_iterator_new(&iterator, sector_index1, NONE);
	while (sector_link_iterator_next(&iterator))
	{
		real_point3d *point = &vertex_constructor_get(iterator.vertex_index)->point;

		x1_min = MIN(x1_min, point->x);
		x1_max = MAX(x1_max, point->x);
		y1_min = MIN(y1_min, point->y);
		y1_max = MAX(y1_max, point->y);
		z1_min = MIN(z1_min, point->z);
		z1_max = MAX(z1_max, point->z);
	}

	if (x0_max + 0.01f < x1_min || x0_min - 0.01f > x1_max ||
		y0_max + 0.01f < y1_min || y0_min - 0.01f > y1_max ||
		z0_max + 0.01f < z1_min || z0_min - 0.01f > z1_max)
	{
		return false;
	}

	return true;
}

bool intersect_coplanar_sectors(long sector_index0, long sector_index1, real_vector3d const *normal0, real_vector3d const *normal1, real_point3d *point, real_vector3d *vector)
{
	real best_dot = 1.0f;

	if (dot_product3d(normal0, normal1) > 0.0f)
	{
		sector_link_iterator iterator1;
		link_constructor *link0;
		real_point3d centroid2;

		sector_centroid(sector_index1, &centroid2);
		sector_link_iterator_new(&iterator1, sector_index0, NONE);
		while ((link0 = sector_link_iterator_next(&iterator1)) != NULL)
		{
			real_point3d *point0 = &vertex_constructor_get(link0->index)->point;
			real_point3d *point1 = &vertex_constructor_get(link0->index2)->point;
			real_vector3d vector1;
			real_vector3d internal_vector1;
			real_vector3d link_to_centroid;
			sector_link_iterator iterator2;
			link_constructor *link1;

			vector_from_points3d(point0, point1, &vector1);
			if (normalize3d(&vector1) < 0.0001)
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
			if (dot_product3d(&internal_vector1, &link_to_centroid) < 0.0f)
			{
				sector_link_iterator_new(&iterator2, sector_index1, NONE);
				while ((link1 = sector_link_iterator_next(&iterator2)) != NULL)
				{
					real_vector3d vector2;
					real_vector3d internal_vector2;
					real dot;

					vector_from_points3d(&vertex_constructor_get(link1->index)->point, &vertex_constructor_get(link1->index2)->point, &vector2);
					if (normalize3d(&vector2) < 0.0001)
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
	real min_extent;
	real max_extent;
	real_plane3d plane1;
	real_plane3d plane2;
	real_point3d anchor;
	real_vector3d vector;
	real_point3d centroid;
	link_constructor *link;
	bool temp_incident_link;
	bool last_collinear;
	bool coplanar;
	bool line_found = true;
	short clip;

	if (!quick_intersection(sector_index0, sector_index1))
	{
		return false;
	}

	*collinear_link_index0 = NONE;
	*collinear_link_count0 = 0;
	*collinear_link_index1 = NONE;
	*collinear_link_count1 = 0;
	min_extent = -REAL_MAX;
	max_extent = REAL_MAX;
	coplanar = false;

	plane3d_from_point_and_normal(&plane1, &vertex_constructor_get(link_constructor_get(sector0->first_link_index)->index)->point, normal0);
	plane3d_from_point_and_normal(&plane2, &vertex_constructor_get(link_constructor_get(sector1->first_link_index)->index)->point, normal1);

	if (!line_from_planes3d(&plane1, &plane2, &anchor, &vector))
	{
		line_found = intersect_coplanar_sectors(sector_index0, sector_index1, normal0, normal1, &anchor, &vector);
		coplanar = true;
	}
	if (!line_found)
	{
		success = false;
	}

	if (success)
	{
		sector_link_iterator iterator;

		normalize3d(&vector);

		last_collinear = false;
		sector_link_iterator_new(&iterator, sector_index0, NONE);
		while ((link = sector_link_iterator_next(&iterator)) != NULL)
		{
			clip = clip_line_against_link(&anchor, &vector, sector0, link, normal0, &min_extent, &max_extent, &temp_incident_link);
			if (clip == _clip_line_outside)
			{
				success = false;
				break;
			}

			if (clip == _clip_line_none)
			{
				if (temp_incident_link)
				{
					(*collinear_link_count0)++;
					if (!last_collinear)
					{
						*collinear_link_index0 = iterator.link_index;
					}
				}
			}
			else
			{
				if (max_extent - 0.0002f <= min_extent)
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
	}

	if (success)
	{
		sector_link_iterator iterator;

		last_collinear = false;
		sector_link_iterator_new(&iterator, sector_index1, NONE);
		while ((link = sector_link_iterator_next(&iterator)) != NULL)
		{
			clip = clip_line_against_link(&anchor, &vector, sector1, link, normal1, &min_extent, &max_extent, &temp_incident_link);
			if (clip == _clip_line_outside)
			{
				success = false;
				break;
			}

			if (clip == _clip_line_none)
			{
				if (temp_incident_link)
				{
					(*collinear_link_count1)++;
					if (!last_collinear)
					{
						*collinear_link_index1 = iterator.link_index;
					}
				}
			}
			else
			{
				if (max_extent - 0.0002f <= min_extent)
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
			real_point3d centroid2;
			real distance0;
			real distance1;

			sector_centroid(sector_index0, &centroid);
			sector_centroid(sector_index1, &centroid2);
			distance1 = plane3d_distance_to_point(&plane1, &centroid2);
			distance0 = plane3d_distance_to_point(&plane2, &centroid);
			if ((distance1 > 0.002f && distance0 < -0.002f) || (distance1 < -0.002f && distance0 > 0.002f))
			{
				success = false;
			}
		}
	}

	if (success && (min_extent == -REAL_MAX || max_extent == REAL_MAX))
	{
		if (ai_debug.pathfinding_generation_verbose)
		{
			error(_error_silent, "### WARNING: Unable to find min/max clip bounds when intersecting surfaces");
		}
		success = false;
	}

	if (success)
	{
		point_from_line3d(&anchor, &vector, min_extent, p0);
		point_from_line3d(&anchor, &vector, max_extent, p1);

		bool on_both_planes = plane3d_distance_to_point(&plane1, p0) < 0.05 &&
			plane3d_distance_to_point(&plane1, p1) < 0.05 &&
			plane3d_distance_to_point(&plane2, p0) < 0.05 &&
			plane3d_distance_to_point(&plane2, p1) < 0.05;

		success = success && on_both_planes;
	}

	return success;
}

long break_link(long link_index, real_point3d *point, long *new_link_index_ref)
{
	long vertex_index = create_vertex();
	long new_link_index = create_link(0);
	link_constructor *link = link_constructor_get(link_index);
	link_constructor *new_link = link_constructor_get(new_link_index);
	long sector_index;
	sector_constructor *sector;

	vertex_constructor_get(vertex_index)->point = *point;

	sector_index = link->sectors[1];
	sector = sector_constructor_get(sector_index);
	set_ccw_link(cw_link(link_index, sector_index), sector, new_link_index);

	new_link->sectors[0] = link->sectors[0];
	new_link->sectors[1] = link->sectors[1];
	new_link->index = vertex_index;
	new_link->index2 = link->index2;
	link->index2 = vertex_index;
	new_link->links[0] = link->links[0];
	new_link->links[1] = link_index;
	link->links[0] = new_link_index;
	new_link->flags = link->flags;
	new_link->intersection_object_index = link->intersection_object_index;
	new_link->intersection_dot = link->intersection_dot;
	new_link->intersection_sector_index = link->intersection_sector_index;

	if (new_link_index_ref != NULL)
	{
		*new_link_index_ref = new_link_index;
	}

	test_link(global_pathfinding_data, new_link_index);
	test_link(global_pathfinding_data, link_index);

	return vertex_index;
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

		centroid->x += point->x;
		centroid->y += point->y;
		centroid->z += point->z;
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

	if (iterator->link_index == NONE)
	{
		iterator->link_index = iterator->first_link_index;
	}
	else
	{
		link = link_constructor_get(iterator->link_index);
		iterator->link_index = link->links[iterator->reversed];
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
	if (iterator->next_link_index != NONE && iterator->first_link_index != NONE)
	{
		link_constructor *link = link_constructor_get(iterator->next_link_index);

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

			return link;
		}

		iterator->next_link_index = NONE;
	}

	return NULL;
}

void collision_surface_edge_iterator_new(collision_surface_edge_iterator *iterator, long surface_index)
{
	collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->surfaces, surface_index, collision_surface);

	match_assert(THIS_FILE, 2725, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));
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
	sector_link_iterator iterator;
	link_constructor *link;
	link_constructor *last_link;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		last_link = link;
	}

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		match_assert(THIS_FILE, 2769, link->links[0] != NONE);
		match_assert(THIS_FILE, 2770, link->links[1] != NONE);
		match_assert(THIS_FILE, 2771, (link->sectors[0] == sector_index) || (link->sectors[1] == sector_index));
		match_assert(THIS_FILE, 2772, link->links[0] != link->links[1]);

		if (((link->sectors[0] == last_link->sectors[0] && link->sectors[1] == last_link->sectors[1]) ||
				(link->sectors[0] == last_link->sectors[1] && link->sectors[1] == last_link->sectors[0])) &&
			(link_constructor_get(link->links[0]) == last_link || link_constructor_get(link->links[1]) == last_link) &&
			(link_constructor_get(last_link->links[0]) == link || link_constructor_get(last_link->links[1]) == link))
		{
			long other_link_index = link_constructor_get(link->links[0]) == last_link ? link->links[1] : link->links[0];
			long last_other_link_index = link_constructor_get(last_link->links[0]) == link ? last_link->links[1] : last_link->links[0];

			if (other_link_index == last_other_link_index)
			{
				SET_FLAG(link->flags, _sector_link_topology_error, true);
				SET_FLAG(last_link->flags, _sector_link_topology_error, true);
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
		return true;
	}
	else if (sector_constructor_get(link->sectors[1]) == sector)
	{
		link->sectors[1] = sector_index;
		return true;
	}

	return false;
}

long get_ccw_vertex(long link_index, sector_constructor *sector)
{
	link_constructor *link = link_constructor_get(link_index);

	if (sector_constructor_get(link->sectors[1]) == sector)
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

	if (sector_constructor_get(link->sectors[1]) != sector)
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

	if (sector_constructor_get(link->sectors[1]) == sector)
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

	if (sector_constructor_get(link->sectors[1]) != sector)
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
	long last_index;
	sector_link_iterator iterator;

	sector_link_iterator_new(&iterator, sector_index, link_index);
	last_index = NONE;
	sector_link_iterator_next(&iterator);
	while (sector_link_iterator_next(&iterator) && iterator.link_index != link_index)
	{
		last_index = iterator.link_index;
	}
	match_assert(THIS_FILE, 2896, last_index != NONE);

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
	long last_index = NONE;
	runtime_link_iterator iterator;

	runtime_link_iterator_new(&iterator, pf_data, sector_index, link_index, false);
	runtime_link_iterator_next(&iterator);
	while (runtime_link_iterator_next(&iterator) && iterator.link_index != link_index)
	{
		last_index = iterator.link_index;
	}

	return (word)last_index;
}

void reverse_link(link_constructor *link)
{
	long temp;

	temp = link->index;
	link->index = link->index2;
	link->index2 = temp;
	temp = link->sectors[0];
	link->sectors[0] = link->sectors[1];
	link->sectors[1] = temp;
	temp = link->links[0];
	link->links[0] = link->links[1];
	link->links[1] = temp;
}

#endif // TAG_BUILD

long collision_surface_get_sector(long surface_index, long instanced_geometry_index, long object_index, dword bsp_reference, real_point3d const *point)
{
	pathfinding_data *pf_data = NULL;
	struct collision_bsp *collision_bsp = NULL;
	long sector_index;
	bool transform = false;
	real_matrix4x3 object_matrix;
	long type;

	sector_index = NONE;

	if (object_index != NONE)
	{
		type = _collision_result_object;
	}
	else if (instanced_geometry_index != NONE)
	{
		type = _collision_result_instanced_geometry;
	}
	else
	{
		type = _collision_result_structure;
	}

	pf_data = global_pathfinding_data_get();
	if (pf_data != NULL)
	{
		switch (type)
		{
		case _collision_result_structure:
			collision_bsp = global_collision_bsp_get();
#ifdef TAG_BUILD
			if (sector_valid_flags != NULL && surface_index != NONE && !BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index))
			{
				surface_index = NONE;
			}
#endif
			if (collision_bsp != NULL && surface_index != NONE)
			{
				bsp2d_ref const *bsp2d_ref = pathfinding_find_bsp2d_ref(pf_data, surface_index, object_index, bsp_reference);
				if (bsp2d_ref != NULL)
				{
					collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, collision_surface);
					real_plane3d real_plane;
					real_point2d point2d;
					bool sign;
					short projection_axis;

					match_assert(THIS_FILE, 3022, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));
					bsp3d_get_plane_from_designator((bsp3d const *)collision_bsp, surface->plane_designator, &real_plane);
					if (transform)
					{
						matrix4x3_transform_plane(&object_matrix, &real_plane, &real_plane);
					}
					projection_axis = projection_from_vector3d(&real_plane.n);
					sign = projection_sign_from_vector3d(&real_plane.n, projection_axis);
					project_point3d(point, projection_axis, sign, &point2d);
					sector_index = recursive_traverse_sector_bsp2d_node(bsp2d_ref->bsp2d_node_index, pf_data, &point2d);
				}
			}
			break;

		case _collision_result_object:
		{
			short object_ref_index = environment_object_get_object_ref_index(object_index);
			if (object_ref_index >= 0 && object_ref_index < pf_data->object_refs.count)
			{
				environment_object_reference *obj_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);
				short bsp_index;
				for (bsp_index = 0; bsp_index < obj_ref->bsps.count; bsp_index++)
				{
					environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&obj_ref->bsps, bsp_index, environment_object_bsp_reference);
					if (bsp_ref->bsp_reference == bsp_reference)
					{
						if (bsp_ref->first_sector_index == NONE)
						{
							sector_index = NONE;
						}
						else if (surface_index >= 0 && surface_index <= bsp_ref->last_sector_index - bsp_ref->first_sector_index)
						{
							sector_index = surface_index + bsp_ref->first_sector_index;
							if (sector_index < 0 || sector_index >= pf_data->sectors.count)
							{
								sector_index = NONE;
							}
						}
						else
						{
							error(_error_category_ai, _error_silent, "AI ERROR: surface index out of range for object bsp reference in collision_surface_get_sector");
							sector_index = NONE;
						}
						break;
					}
				}
			}
			break;
		}

		case _collision_result_instanced_geometry:
			if (instanced_geometry_index >= 0 && instanced_geometry_index < pf_data->instanced_geometry_refs.count)
			{
				instanced_geometry_reference *poop_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->instanced_geometry_refs, instanced_geometry_index, instanced_geometry_reference);
				short object_ref_index = poop_ref->environment_object_index;
				if (object_ref_index >= 0 && object_ref_index < pf_data->object_refs.count)
				{
					environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);
					if (object_ref->first_sector_index == NONE)
					{
						sector_index = NONE;
					}
					else if (surface_index >= 0 && surface_index <= object_ref->last_sector_index - object_ref->first_sector_index)
					{
						sector_index = object_ref->first_sector_index + surface_index;
						if (sector_index < 0 || sector_index >= pf_data->sectors.count)
						{
							sector_index = NONE;
						}
					}
					else
					{
						error(_error_category_ai, _error_silent, "AI ERROR: surface index out of range for object bsp reference in collision_surface_get_sector");
						sector_index = NONE;
					}
				}
			}
			else
			{
				error(_error_category_ai, _error_silent, "AI WARNING: surface index out of range in collision_surface_get_sector");
			}
			break;
		}
	}
	return sector_index;
}

static long recursive_traverse_sector_bsp2d_node(long ref, pathfinding_data const *pf_data, real_point2d const *point)
{
	if (ref == NONE)
	{
		return NONE;
	}
	if (!TEST_BIT(ref, LONG_BITS - 1))
	{
		return ref;
	}
	long decoded_ref = ref & 0x7FFFFFFF;
	if (decoded_ref >= 0 && decoded_ref < pf_data->bsp2d_nodes.count)
	{
		sector_bsp2d_node *bnode = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_nodes, decoded_ref, sector_bsp2d_node);
		match_assert(THIS_FILE, 3134, bnode != NULL);
		if (dot_product2d((real_vector2d const *)point, &bnode->plane.n) - bnode->plane.d > 0.0)
		{
			return recursive_traverse_sector_bsp2d_node(bnode->front_child, pf_data, point);
		}
		else
		{
			return recursive_traverse_sector_bsp2d_node(bnode->back_child, pf_data, point);
		}
	}
	return NONE;
}

bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference)
{
	bsp2d_ref const *result = NULL;
	match_assert(THIS_FILE, 3163, pf_data);
	match_assert(THIS_FILE, 3164, surface_index!=NONE);
	if (object_index == NONE)
	{
		if (surface_index >= 0 && surface_index < pf_data->bsp2d_refs.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_refs, surface_index, bsp2d_ref);
		}
	}
	else
	{
		match_assert(THIS_FILE, 3177, false);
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
		match_assert(THIS_FILE, 3211, false);
	}
}

void get_sector_normal(struct sector *sect, real_vector3d *normal)
{
	get_sector_flags_normal(match_assert_return(THIS_FILE, 3219, sect)->flags, normal);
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
	match_assert(THIS_FILE, 3241, TEST_BIT(sector->flags, _sector_breakable));
	long hint_index = sector->hint_index;
	while (hint_index != NONE)
	{
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3247, pf_data)->hints, hint_index, pathfinding_hint_data);
		if (match_assert_return(THIS_FILE, 3248, hint)->type == _hint_type_breakable_floor)
		{
			structure_bsp *structure = global_structure_bsp_get();
			collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3252, structure)->collision_bsp, 0, collision_bsp);
			struct collision_surface *collision_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, hint->breakable.surface_index, struct collision_surface);
			if (TEST_BIT(match_assert_return(THIS_FILE, 3255, collision_surface)->flags, _collision_surface_breakable_bit))
			{
				byte const *breakable_surface_flags = breakable_surface_flags_get(hint->breakable.instanced_geometry_index);
				result = !BIT_VECTOR_TEST_FLAG((dword const *)match_assert_return(THIS_FILE, 3259, breakable_surface_flags), collision_surface->breakable_surface_index);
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
	struct sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3283, pf_data)->sectors, sector_index, struct sector);
	iterator->link_index = (word)NONE;
	iterator->hint_index = NONE;
	iterator->vertex_index = NONE;
	iterator->next_link_index = (word)first_link_index;
	iterator->first_link_index = (word)first_link_index;
	iterator->pf_data = pf_data;
	if (pf_data->hints.count > 0 && include_hints)
	{
		iterator->next_hint_index = match_assert_return(THIS_FILE, 3294, sector)->hint_index;
	}
	else
	{
		iterator->next_hint_index = NONE;
	}
	iterator->iteration_count = 0;
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, bool include_hints)
{
	struct sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3311, pf_data)->sectors, sector_index, struct sector);
	runtime_link_iterator_new(iterator, pf_data, sector_index, match_assert_return(THIS_FILE, 3312, sector)->first_link_index, include_hints);
}

sector_link *runtime_link_iterator_next(runtime_link_iterator *iterator)
{
	sector_link *link = NULL;
	if (iterator->next_hint_index != NONE)
	{
		iterator->link_index = (word)NONE;
		iterator->hint_index = iterator->next_hint_index;
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3327, iterator->pf_data)->hints, iterator->hint_index, pathfinding_hint_data);
		iterator->next_hint_index = match_assert_return(THIS_FILE, 3328, hint)->next_hint;
		if (hint->type == _hint_type_intersection)
		{
			iterator->link_index = (word)hint->intersection.link_index;
			link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3334, iterator->pf_data)->sector_links, iterator->link_index, sector_link);
			iterator->reversed = match_assert_return(THIS_FILE, 3335, link)->sectors[1] == iterator->sector_index;
		}
		else
		{
			return runtime_link_iterator_next(iterator);
		}
	}
	else if (iterator->next_link_index != (word)NONE)
	{
		iterator->link_index = iterator->next_link_index;
		iterator->hint_index = NONE;
		link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3348, iterator->pf_data)->sector_links, iterator->link_index, sector_link);
		iterator->reversed = match_assert_return(THIS_FILE, 3349, link)->sectors[1] == iterator->sector_index;
		iterator->next_link_index = link->links[iterator->reversed];
		if (iterator->next_link_index == iterator->first_link_index)
		{
			iterator->next_link_index = (word)NONE;
		}
	}
	if (link != NULL)
	{
		if (iterator->reversed)
		{
			iterator->vertex_index = link->index;
		}
		else
		{
			iterator->vertex_index = link->index2;
		}
	}
	iterator->iteration_count++;
	if (iterator->iteration_count > k_maximum_runtime_link_iterations)
	{
		if (AI_DEBUG_ENABLED(naimad_spew))
		{
			error(_error_silent, "WARNING: Runtime link iterator ran for > 2000 iterations for sector %i!", iterator->sector_index);
		}
		link = NULL;
	}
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
	real k_collision_debug_length;
	real_vector3d v;

	render_debug_spray(sector_bsps_debug_spray_proc, _collision_test_pathfinding_flags, 60, 45, NULL);
	k_collision_debug_length = 100.0f;
	collision_result collision;
	set_real_vector3d(&v, 0.0f, 0.0f, -k_collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);
	if (collision_test_vector(_collision_test_pathfinding_flags, &render.camera.position, &v, NONE, NONE, &collision))
	{
		long sector_index;
		char charstring2[20];
		char textstring[100];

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
		match_assert(THIS_FILE, 3524, sector_index >= 0);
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
	sector *sect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3551, pf_data)->sectors, sector_index, sector);
	long link_index = match_assert_return(THIS_FILE, 3553, sect)->first_link_index;
	short reference_frame = NONE;
	sector_link *link;

	reference_frame = sector_find_reference_frame(sector_index);
	while (link_index != (word)NONE)
	{
		link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3565, pf_data)->sector_links, link_index, sector_link);
		bool rev = match_assert_return(THIS_FILE, 3566, link)->sectors[1] == sector_index;
		real_point3d pt1;
		real_point3d v1;

		match_assert(THIS_FILE, 3570, link->index != static_cast<unsigned short>(NONE));
		pt1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3572, pf_data)->sector_vertices, link->index, sector_vertex)->point;
		v1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3573, pf_data)->sector_vertices, link->index2, sector_vertex)->point;
		if (reference_frame != NONE)
		{
			ai_reference_frame_transform_point(reference_frame, &pt1, &pt1);
			ai_reference_frame_transform_point(reference_frame, &v1, &v1);
		}
		if (color == NULL)
		{
			if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error))
			{
				render_debug_line(true, &pt1, &v1, global_real_argb_red);
			}
			else
			{
				render_debug_line(true, &pt1, &v1, global_real_argb_blue);
			}
		}
		else
		{
			render_debug_line(true, &pt1, &v1, color);
		}
		link_index = link->links[rev];
		if (link_index == match_assert_return(THIS_FILE, 3553, sect)->first_link_index)
		{
			link_index = (word)NONE;
		}
	}
}

void sector_link_render_debug(long link_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
	if (link_index >= 0 && link_index < match_assert_return(THIS_FILE, 3609, pf_data)->sector_links.count)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_point3d *v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		real_point3d *v2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		real_point3d midpoint;

		add_vectors3d((real_vector3d const *)v1, (real_vector3d const *)v2, (real_vector3d *)&midpoint);
		scale_vector3d((real_vector3d const *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
		render_debug_line(true, v1, v2, color);
		render_debug_sphere(true, &midpoint, 0.01f, color);
	}
}

// path.h's sector_index_null compares against untyped NONE; matching the original
// unsigned short codegen requires casting NONE to t_type (static_cast<t_type>(NONE))
template<typename t_type>
static inline bool sector_index_null_local(t_type sector_index)
{
	return sector_index == static_cast<t_type>(NONE) || sector_index == UNSIGNED_SHORT_MAX;
}

void sector_link_render_debug_full(long link_index, pathfinding_data const *pf_data)
{
	if (link_index >= 0 && link_index < pf_data->sector_links.count)
	{
		char string[20];
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_point3d *v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		real_point3d *v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		real_vector3d vector;
		vector_from_points3d(v0, v1, &vector);
		real_vector3d normal = vector;
		real length = normalize3d(&normal);
		real_point3d center;

		if (!sector_index_null_local(link->sectors[0]))
		{
			sector_render_debug(link->sectors[0], pf_data, global_real_argb_red);
		}
		if (!sector_index_null_local(link->sectors[1]))
		{
			sector_render_debug(link->sectors[1], pf_data, global_real_argb_blue);
		}
		render_arrow(v0, &normal, length, global_real_argb_green);
		point_from_line3d(v0, &normal, (length / 2.0f), &center);
		render_debug_string_at_point(&center, csnzprintf(string, sizeof(string), "Link %i", link_index), global_real_argb_green);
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
				v0 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3694, pf_data)->sector_vertices, link->index, sector_vertex)->point;
				v1 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3695, pf_data)->sector_vertices, link->index2, sector_vertex)->point;
				real_vector3d line;
				real distance;

				vector_from_points3d(v0, v1, &line);
				distance = point_to_line_distance_squared3d(&collision.point, v0, &line);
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
	s_model_definition *model_definition = match_assert_return(THIS_FILE, 3725, object_definition)->object.model.index != NONE ? (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index) : NULL;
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
					real radius;
					real_point3d center;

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
		result = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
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
