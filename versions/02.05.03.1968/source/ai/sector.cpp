/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_optimization.h"
#include "ai/sector_surface_bsp.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "models/render_model_definitions.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\sector.cpp"

#ifdef TAG_BUILD
#define MAXIMUM_ENVIRONMENT_OBJECT_REFERENCES 500
#endif

/* ---------- types */

#ifdef TAG_BUILD
struct sector_v1
{
	short flags;
	short hint_index;
	long source_object_index;
	long first_link_index;
};

struct sector_link_v1
{
	long index;
	long index2;
	short flags;
	short hint_index;
	long links[2];
	long sectors[2];
};
#endif

struct sector_bsp2d_node
{
	real_plane2d plane;
	long front_child;
	long back_child;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool create_pathfinding_data(scenario *scenario, short structure_bsp_index, bool verbose);
void initialize_link_constructor_from_edge(link_constructor *link, collision_bsp *bsp, long index);
void initialize_vertex_constructor_from_vertex(sector_vertex *vertex, collision_bsp *bsp, long index);
void set_ccw_vertex(long link_index, sector_constructor *sector, long vertex_index);
pathfinding_hint_data *get_hint(short hint_index);
#endif
static long recursive_traverse_sector_bsp2d_node(long ref, real_point2d const *point, pathfinding_data const *pf_data);
static short pathfinding_object_get_object_ref_index(long object_index);
static environment_object_bsp_reference const *pathfinding_object_ref_find_bsp_ref(environment_object_reference const *object_ref, unsigned long bsp_reference);

/* ---------- tag definitions */

#ifdef TAG_BUILD

static bool translate_links_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	sector_link_v1 *old_link = (sector_link_v1 *)old_elements;
	sector_link *new_link = (sector_link *)new_elements;

	if (version != 0 || old_element_size != sizeof(sector_link_v1))
	{
		match_assert(THIS_FILE, 97, 0);
		return false;
	}

	match_assert(THIS_FILE, 111, (old_link->index < UNSIGNED_SHORT_MAX) && (old_link->index2 < UNSIGNED_SHORT_MAX) && (old_link->links[0] < UNSIGNED_SHORT_MAX) && (old_link->links[1] < UNSIGNED_SHORT_MAX) && (old_link->sectors[0] < UNSIGNED_SHORT_MAX) && (old_link->sectors[1] < UNSIGNED_SHORT_MAX));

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

TAG_FLAGS(sector_link_flags, 7)
{
	"sector link from collision edge",
	"sector intersection link",
	"sector link bsp2d creation error",
	"sector link topology error",
	"sector link chain error",
	"sector link both sectors walkable",
	"sector link magic hanging link"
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

static tag_field_set sector_link_field_sets[] =
{
	TAG_FIELD_SET(links_v1, 0, translate_links_v1_v2, sizeof(sector_link_v1)),
	TAG_FIELD_SET(links_v2, 0, NULL, sizeof(sector_link))
};

TAG_BLOCK_WITH_FIELD_SETS(sector_link_block, "sector_link_block", UNSIGNED_SHORT_MAX, sector_link_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(sector_vertex_block, UNSIGNED_SHORT_MAX, sizeof(sector_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	FIELD_TERMINATOR
};

static bool translate_sectors_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	sector_v1 *old_sector = (sector_v1 *)old_elements;
	sector *new_sector = (sector *)new_elements;

	if (version != 0 || old_element_size != sizeof(sector_v1))
	{
		match_assert(THIS_FILE, 219, 0);
		return false;
	}

	match_assert(THIS_FILE, 227, old_sector->first_link_index < UNSIGNED_SHORT_MAX);

	new_sector->flags = old_sector->flags;
	new_sector->first_link_index = (word)old_sector->first_link_index;
	new_sector->hint_index = old_sector->hint_index;

	return true;
}

TAG_FLAGS(sector_flags, 10)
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
	"wall west"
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

static tag_field_set sector_field_sets[] =
{
	TAG_FIELD_SET(sectors_v1, 0, translate_sectors_v1_v2, sizeof(sector_v1)),
	TAG_FIELD_SET(sectors_v2, 0, NULL, sizeof(sector))
};

TAG_BLOCK_WITH_FIELD_SETS(sector_block, "sector_block", UNSIGNED_SHORT_MAX, sector_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(ref_block, MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(bsp2d_ref), NULL, NULL, NULL)
{
	{ _field_long_integer, "node ref or sector ref" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sector_bsp2d_nodes_block, MAXIMUM_NODES_PER_BSP2D, sizeof(sector_bsp2d_node), NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_long_integer, "left child*" },
	{ _field_long_integer, "right child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(surface_flags_block, BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP), sizeof(unsigned long), NULL, NULL, NULL)
{
	{ _field_long_integer, "flags*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(environment_object_bsp_refs, MAXIMUM_BSPS_PER_COLLISION_REGION*MAXIMUM_REGIONS_PER_MODEL, sizeof(environment_object_bsp_reference), NULL, NULL, NULL)
{
	{ _field_long_integer, "bsp reference*" },
	FIELD_PAD(56),
	{ _field_block, "bsp2d refs*", &ref_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(environment_object_refs, MAXIMUM_ENVIRONMENT_OBJECT_REFERENCES, sizeof(environment_object_reference), NULL, NULL, NULL)
{
	FIELD_PAD(60),
	{ _field_block, "bsps*", &environment_object_bsp_refs },
	FIELD_PAD(60),
	FIELD_TERMINATOR
};

TAG_ENUM(pathfinding_hint_type_enum, 1)
{
	"Intersection link"
};

TAG_BLOCK(pathfinding_hints_block, MAXIMUM_PATHFINDING_HINTS, sizeof(pathfinding_hint_data), NULL, NULL, NULL)
{
	{ _field_enum, "hint type", &pathfinding_hint_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(84),
	{ _field_short_integer, "Next hint index" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(pathfinding_data_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(pathfinding_data), NULL, NULL, NULL)
{
	{ _field_block, "sectors", &sector_block },
	{ _field_block, "links", &sector_link_block },
	{ _field_block, "refs", &ref_block },
	{ _field_block, "bsp2d nodes", &sector_bsp2d_nodes_block },
	{ _field_block, "surface flags", &surface_flags_block },
	{ _field_block, "vertices", &sector_vertex_block },
	{ _field_block, "object refs", &environment_object_refs },
	{ _field_block, "pathfinding hints", &pathfinding_hints_block },
	FIELD_PAD(12),
	{ _field_long_integer, "structure checksum*" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

#endif

/* ---------- globals */

#ifdef TAG_BUILD
long global_max_links;
long global_max_sectors;
long global_max_vertices;
long global_num_sectors;
long global_num_links;
long global_num_vertices;
long global_num_hints;
dynamic_array g_sector_array;
dynamic_array g_link_array;
dynamic_array g_vertex_array;
pathfinding_data *global_pathfinding_data;
pathfinding_hint_data *global_hints;
collision_bsp *global_sector_bsp;
#endif

/* ---------- code */

inline real_vector2d *add_vectors2d(real_vector2d const *a, real_vector2d const *b, real_vector2d *result)
{
	result->i = a->i + b->i;
	result->j = a->j + b->j;

	return result;
}

bool pathfinding_data_all_valid(long scenario_index)
{
	return pathfinding_data_valid(scenario_index, NONE);
}

bool pathfinding_data_valid(long scenario_index, short test_structure_index)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	bool valid = true;
	short bsp_index;

	if (scenario->ai_pathfinding_data.count != scenario->structure_bsp_references.count)
	{
		valid = false;
	}
	else
	{
		for (bsp_index = 0; bsp_index < scenario->structure_bsp_references.count; bsp_index++)
		{
			if (test_structure_index == NONE || bsp_index == test_structure_index)
			{
				scenario_structure_bsp_reference *structure_ref = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, bsp_index, scenario_structure_bsp_reference);

				if (structure_ref->structure_bsp.index != NONE)
				{
					structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_ref->structure_bsp.index);
					pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, bsp_index, pathfinding_data);

					if (structure->import_info_checksum != pf_data->structure_checksum)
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
#ifdef TAG_BUILD
	scenario *scenario = global_scenario_get();
	bool success = true;
	short old_structure_bsp_index = global_structure_bsp_index;
	short structure_bsp_index;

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

	return success;
#else
	error(_error_silent, "You can't generate pathfinding when running from a non-Tool build, dumbass!");

	return false;
#endif
}

bool pathfinding_data_generate(long scenario_index, short structure_bsp_index)
{
	bool success = false;

#ifdef TAG_BUILD
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	match_assert(THIS_FILE, 481, scenario_index==global_scenario_index);
	match_assert(THIS_FILE, 482, structure_bsp_index==global_structure_bsp_index);

	if (scenario->ai_pathfinding_data.count != scenario->structure_bsp_references.count)
	{
		tag_block_delete_all_elements(&scenario->ai_pathfinding_data);
		tag_block_resize(&scenario->ai_pathfinding_data, scenario->structure_bsp_references.count);
	}

	error(_error_silent, "----------------Regenerating pathfinding for structure %d-------------", structure_bsp_index);
	if (create_pathfinding_data(scenario, structure_bsp_index, false))
	{
		if (ai_debug.pathfinding_generation_verbose)
		{
			error(_error_silent, "Attaching sectors for structure_bsp %d", structure_bsp_index);
		}
		structure_attach_sectors();
		success = true;
	}
	else
	{
		error(_error_silent, "###ERROR: Pathfinding generation failed on out-of-date structure bsp %d\n", structure_bsp_index);
	}
#else
	error(_error_silent, "### ERROR pathfinding generation unavailable in cache file build");
#endif

	return success;
}

#ifdef TAG_BUILD

static bool create_pathfinding_data(scenario *scenario, short structure_bsp_index, bool verbose)
{
	char description[72];
	long *sector_indices;
	long *link_indices;
	long *vertex_indices;
	long *inverse_vertex_mapping;
	unsigned long *vertex_used_flags;
	long new_sector_count;
	long new_link_count;
	long new_vertex_count;
	long sector_index = NONE;
	long c;
	word index;

	printf("Creating pathfinding data ...\n");

	scenario_structure_bsp_reference *structure_ref = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_ref->structure_bsp.index);
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_bsp_index, pathfinding_data);
	collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp);

	if (structure->pathfinding_data.count != 0)
	{
		tag_block_resize(&structure->pathfinding_data, 0);
	}

	global_pathfinding_data = pf_data;
	global_max_sectors = MAX(MINIMUM_PATHFINDING_CONSTRUCTOR_COUNT, bsp->surfaces.count);
	global_max_links = MAX(MINIMUM_PATHFINDING_CONSTRUCTOR_COUNT, bsp->edges.count);
	global_max_vertices = MAX(MINIMUM_PATHFINDING_CONSTRUCTOR_COUNT, bsp->vertices.count);
	global_num_sectors = 0;
	global_num_links = 0;
	global_num_vertices = 0;
	global_num_hints = 0;

	tag_block_resize(&pf_data->sectors, 0);
	tag_block_resize(&pf_data->sector_links, 0);
	tag_block_resize(&pf_data->sector_vertices, 0);
	tag_block_resize(&pf_data->hints, MAXIMUM_PATHFINDING_HINTS);
	tag_block_resize(&pf_data->surface_flags, BIT_VECTOR_SIZE_IN_LONGS(bsp->surfaces.count));
	tag_block_resize(&pf_data->object_refs, 0);
	tag_block_resize(&pf_data->bsp2d_refs, 0);
	tag_block_resize(&pf_data->bsp2d_nodes, 0);

	dynamic_array_new(&g_sector_array, sizeof(sector_constructor));
	dynamic_array_new(&g_link_array, sizeof(link_constructor));
	dynamic_array_new(&g_vertex_array, sizeof(sector_vertex));
	dynamic_array_new(&bsp2d_node_array, sizeof(bsp2d_node_constructor));

	global_hints = (pathfinding_hint_data *)pf_data->hints.address;
	global_sector_bsp = bsp;

	printf("Initial surfaces: %i     Initial edges: %i\n", bsp->surfaces.count, bsp->edges.count);
	progress_new(csprintf(description, "Bsp %i: Replicating collision bsp", structure_bsp_index));

	for (c = 0; c < bsp->surfaces.count; c++)
	{
		long sector_index = create_sector(NONE);

		match_assert(THIS_FILE, 624, sector_index == c);

		sector_constructor *sector = sector_constructor_get(sector_index);

		initialize_sector_constructor_from_surface(sector, bsp, sector_index);
	}

	for (c = 0; c < bsp->edges.count; c++)
	{
		long link_index = create_link(c);

		match_assert(THIS_FILE, 632, link_index == c);
		link_constructor *link = link_constructor_get(link_index);

		initialize_link_constructor_from_edge(link, bsp, link_index);
	}

	for (c = 0; c < bsp->vertices.count; c++)
	{
		long vertex_index = create_vertex();

		match_assert(THIS_FILE, 640, vertex_index == c);
		sector_vertex *vertex = vertex_constructor_get(vertex_index);

		initialize_vertex_constructor_from_vertex(vertex, bsp, vertex_index);
	}

	progress_done();

	generate_sectors_from_environment_objects(scenario, structure_bsp_index);
	generate_intersection_links(scenario, structure_bsp_index);
	mark_interior_sectors();
	sectors_optimize(verbose);

	/* remove the unused sectors, links and vertices */
	new_sector_count = 0;
	new_link_count = 0;
	new_vertex_count = 0;
	sector_indices = (long *)match_malloc(THIS_FILE, 681, global_num_sectors * sizeof(long));
	link_indices = (long *)match_malloc(THIS_FILE, 682, global_num_links * sizeof(long));
	vertex_indices = (long *)match_malloc(THIS_FILE, 683, global_num_vertices * sizeof(long));
	vertex_used_flags = (unsigned long *)match_malloc(THIS_FILE, 685, BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices) * sizeof(long));
	csmemset(vertex_used_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices) * sizeof(long));

	for (c = 0; c < global_num_sectors; c++)
	{
		sector_constructor *old_sector = sector_constructor_get(c);

		if (old_sector->index != NONE)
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
			sector_indices[c] = NONE;
		}
	}

	for (c = 0; c < global_num_links; c++)
	{
		link_constructor *old_link = link_constructor_get(c);

		if (old_link->index != NONE)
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
			link_indices[c] = NONE;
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
			vertex_indices[c] = new_vertex_count;
			new_vertex_count++;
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
	}

	for (c = 0; c < new_link_count; c++)
	{
		link_constructor *new_link = link_constructor_get(c);

		if (link_indices[new_link->links[0]] != NONE)
		{
			new_link->links[0] = link_indices[new_link->links[0]];
		}
		if (link_indices[new_link->links[1]] != NONE)
		{
			new_link->links[1] = link_indices[new_link->links[1]];
		}
		sector_index = sector_indices[new_link->sectors[0]];
		new_link->sectors[0] = sector_index == NONE ? 0 : sector_index;
		sector_index = sector_indices[new_link->sectors[1]];
		new_link->sectors[1] = sector_index == NONE ? 0 : sector_index;

		match_assert(THIS_FILE, 771, new_link->index != NONE);
		match_assert(THIS_FILE, 772, new_link->index2 != NONE);
		new_link->index = vertex_indices[new_link->index];
		new_link->index2 = vertex_indices[new_link->index2];
	}

	global_num_sectors = new_sector_count;
	global_num_links = new_link_count;
	global_num_vertices = new_vertex_count;

	printf("Final surfaces: %i     Final edges: %i\t\tFinal vertices: %i\n", new_sector_count, new_link_count, new_vertex_count);
	match_warn(THIS_FILE, 784, global_num_sectors < UNSIGNED_SHORT_MAX);
	match_warn(THIS_FILE, 785, global_num_links < UNSIGNED_SHORT_MAX);
	match_warn(THIS_FILE, 786, global_num_vertices < UNSIGNED_SHORT_MAX);

	inverse_vertex_mapping = (long *)match_malloc(THIS_FILE, 789, new_vertex_count * sizeof(long));
	for (c = 0; c < new_vertex_count; c++)
	{
		inverse_vertex_mapping[c] = NONE;
	}
	for (c = 0; c < global_sector_bsp->vertices.count; c++)
	{
		if (vertex_indices[c] != NONE)
		{
			match_assert(THIS_FILE, 800, inverse_vertex_mapping[vertex_indices[c]] == NONE);
			inverse_vertex_mapping[vertex_indices[c]] = c;
		}
	}

	dynamic_array_resize(&g_sector_array, global_num_sectors);
	dynamic_array_resize(&g_link_array, global_num_links);
	dynamic_array_resize(&g_vertex_array, global_num_vertices);

	environment_objects_fix_sector_indices(pf_data, sector_indices);

	match_warn(THIS_FILE, 849, global_num_sectors < UNSIGNED_SHORT_MAX);
	match_warn(THIS_FILE, 850, global_num_links < UNSIGNED_SHORT_MAX);
	match_warn(THIS_FILE, 851, global_num_vertices < UNSIGNED_SHORT_MAX);

	match_free(THIS_FILE, 853, vertex_used_flags);
	match_free(THIS_FILE, 854, sector_indices);
	match_free(THIS_FILE, 855, link_indices);
	match_free(THIS_FILE, 856, vertex_indices);

	tag_block_resize(&pf_data->sectors, global_num_sectors);
	tag_block_resize(&pf_data->sector_links, global_num_links);
	tag_block_resize(&pf_data->sector_vertices, global_num_vertices);
	tag_block_resize(&pf_data->hints, global_num_hints);

	for (index = 0; index < global_num_sectors; index++)
	{
		sector_constructor *old_sector = sector_constructor_get(index);
		sector *new_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, index, sector);

		new_sector->flags = old_sector->flags;
		new_sector->hint_index = old_sector->hint_index;
		new_sector->first_link_index = (word)old_sector->first_link_index;
	}

	for (index = 0; index < global_num_links; index++)
	{
		link_constructor *old_link = link_constructor_get(index);
		sector_link *new_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, index, sector_link);

		new_link->index = (word)old_link->index;
		new_link->index2 = (word)old_link->index2;
		new_link->flags = old_link->flags;
		new_link->hint_index = old_link->hint_index;
		new_link->links[0] = (word)old_link->links[0];
		new_link->links[1] = (word)old_link->links[1];
		new_link->sectors[0] = (word)old_link->sectors[0];
		new_link->sectors[1] = (word)old_link->sectors[1];
	}

	for (index = 0; index < global_num_vertices; index++)
	{
		sector_vertex *old_vertex = vertex_constructor_get(index);
		sector_vertex *new_vertex = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, index, sector_vertex);

		new_vertex->point = old_vertex->point;
	}

	sector_generate_bsp2ds(pf_data, inverse_vertex_mapping, verbose);
	match_free(THIS_FILE, 905, inverse_vertex_mapping);
	pf_data->structure_checksum = structure->import_info_checksum;

	dynamic_array_delete(&g_sector_array);
	dynamic_array_delete(&g_link_array);
	dynamic_array_delete(&g_vertex_array);
	dynamic_array_delete(&bsp2d_node_array);

	return true;
}

bool characterize_sector_constructor(sector_constructor *sector, real_vector3d *normal)
{
	bool result = true;

	if (normal->k > 0.71f)
	{
		SET_FLAG(sector->flags, _sector_walkable, true);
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

	return result;
}

void initialize_sector_constructor_from_surface(sector_constructor *sect, collision_bsp *bsp, long index)
{
	small_collision_surface *surface;
	real_plane3d plane;
	real_vector3d normal;
	unsigned long *surface_flags;

	match_assert(THIS_FILE, 961, index >= 0);
	surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, index, small_collision_surface);

	sect->flags = 0;
	sect->hint_index = NONE;
	small_bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &plane);
	normal = plane.n;
	surface_flags = (unsigned long *)global_pathfinding_data->surface_flags.address;
	characterize_sector_constructor(sect, &normal);
	BIT_VECTOR_SET_FLAG(surface_flags, index, TEST_BIT(sect->flags, _sector_walkable));
	SET_FLAG(sect->flags, _sector_breakable, TEST_BIT(surface->flags, _collision_surface_breakable_bit));
	SET_FLAG(sect->flags, _sector_source_environment, true);
	sect->index = index;
	sect->first_link_index = surface->first_edge_index;

	match_assert(THIS_FILE, 989, sect->index >= 0);
}

void initialize_link_constructor_from_edge(link_constructor *link, collision_bsp *bsp, long index)
{
	small_collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, index, small_collision_edge);

	link->index = edge->vertex_indices[0];
	link->index2 = edge->vertex_indices[1];
	link->links[0] = edge->edge_indices[0];
	link->links[1] = edge->edge_indices[1];
	link->sectors[0] = edge->surface_indices[0];
	link->sectors[1] = edge->surface_indices[1];
	link->hint_index = NONE;
	link->flags = FLAG(_sector_link_environment_edge);
}

void initialize_vertex_constructor_from_vertex(sector_vertex *vertex, collision_bsp *bsp, long index)
{
	small_collision_vertex *collision_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, index, small_collision_vertex);

	vertex->point = collision_vertex->point;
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
		global_num_links++;
	}
	else
	{
		match_vassert(THIS_FILE, 1057, false, "###AI ERROR: Ran out of links in pathfinding data generation");
	}

	return link_index;
}

long create_sector(long index)
{
	long sector_index = dynamic_array_add_element(&g_sector_array);

	if (sector_index != NONE)
	{
		sector_constructor *sector = sector_constructor_get(sector_index);

		sector->index = index;
		sector->hint_index = NONE;
		global_num_sectors++;
	}
	else
	{
		match_vassert(THIS_FILE, 1080, false, "###AI ERROR: Ran out of sectors in pathfinding data generation");
	}

	return sector_index;
}

long create_vertex(void)
{
	long vertex_index = dynamic_array_add_element(&g_vertex_array);

	global_num_vertices++;
	match_vassert(THIS_FILE, 1112, vertex_index != NONE, "###AI ERROR: Ran out of vertices in pathfinding data generation");

	return vertex_index;
}

long create_hint(void)
{
	if (global_num_hints < MAXIMUM_PATHFINDING_HINTS)
	{
		long hint_index = global_num_hints;
		pathfinding_hint_data *hint = get_hint(hint_index);

		hint->next_hint = NONE;
		hint->type = NONE;
		global_num_hints++;

		return hint_index;
	}

	if (ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "WARNING: Ran out of hints! (Tell damian to increase MAXIMUM_PATHFINDING_HINTS)");
	}

	return NONE;
}

bool vector_plane_intersection(real_point3d const *point, real_vector3d const *vector, real_plane3d const *plane, real *t)
{
	bool result = true;
	real plane_dot_vector = dot_product3d(&plane->n, vector);

	if (fabs(plane_dot_vector) > 0.01)
	{
		*t = -plane3d_distance_to_point(plane, point) / plane_dot_vector;
	}
	else
	{
		result = false;
	}

	return result;
}

short clip_line_against_link(real_point3d const *point, real_vector3d const *vector, sector_constructor const *sector, link_constructor const *link, real_vector3d const *normal, real *t0, real *t1, bool *collinear)
{
	short result = _clip_line_none;
	real_point3d *p0;
	real_point3d *p1;
	real_vector3d link_vector;
	real_vector3d link_normal;
	real_plane3d link_plane;
	bool facing;
	bool intersects;
	real t;

	if (sector_constructor_get(link->sectors[1]) != sector)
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
			real difference;

			if (t < *t1)
			{
				*t1 = t;
				result = _clip_line_end;
			}
			difference = t - old_t;
			if (fabs(difference) < 0.005)
			{
				result = _clip_line_touches_end;
			}
		}
		else
		{
			real old_t = *t0;
			real difference;

			if (t > *t0)
			{
				*t0 = t;
				result = _clip_line_start;
			}
			difference = t - old_t;
			if (fabs(difference) < 0.005)
			{
				result = _clip_line_touches_start;
			}
		}
	}
	else
	{
		real_plane3d end_plane;
		real_point3d projection;
		real distance;
		bool projected;

		plane3d_from_point_and_normal(&end_plane, &vertex_constructor_get(link->index)->point, &link_vector);
		projected = vector_plane_intersection(point, vector, &end_plane, &t);
		match_assert(THIS_FILE, 1266, projected);

		point_from_line3d(point, vector, t, &projection);
		distance = plane3d_distance_to_point(&link_plane, &projection);
		if (distance < -0.01)
		{
			result = _clip_line_outside;
		}
		else if (distance < 0.01)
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
	sector_link_iterator iterator;
	link_constructor *link;
	bool temp_incident_link;
	bool last_collinear;
	short clip;
	real_point3d centroid;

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

	plane3d_from_point_and_normal(&plane1, &vertex_constructor_get(link_constructor_get(sector0->first_link_index)->index)->point, normal0);
	plane3d_from_point_and_normal(&plane2, &vertex_constructor_get(link_constructor_get(sector1->first_link_index)->index)->point, normal1);

	if (!line_from_planes3d(&plane1, &plane2, &anchor, &vector) && !intersect_coplanar_sectors(sector_index0, sector_index1, &anchor, &vector))
	{
		success = false;
	}

	if (success)
	{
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
				if (max_extent - 0.002f <= min_extent)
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
				if (max_extent - 0.002f <= min_extent)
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

bool intersect_coplanar_sectors(long sector_index0, long sector_index1, real_point3d *point, real_vector3d *vector)
{
	sector_link_iterator iterator1;
	link_constructor *link0;
	bool result = false;

	sector_link_iterator_new(&iterator1, sector_index0, NONE);
	while ((link0 = sector_link_iterator_next(&iterator1)) != NULL)
	{
		real_vector3d vector1;
		sector_link_iterator iterator2;
		link_constructor *link1;

		vector_from_points3d(&vertex_constructor_get(link0->index)->point, &vertex_constructor_get(link0->index2)->point, &vector1);
		if (normalize3d(&vector1) < 0.0001)
		{
			continue;
		}

		sector_link_iterator_new(&iterator2, sector_index1, NONE);
		while ((link1 = sector_link_iterator_next(&iterator2)) != NULL)
		{
			real_vector3d vector2;

			vector_from_points3d(&vertex_constructor_get(link1->index)->point, &vertex_constructor_get(link1->index2)->point, &vector2);
			if (normalize3d(&vector2) < 0.0001)
			{
				continue;
			}

			if (fabs(dot_product3d(&vector1, &vector2)) > 0.99)
			{
				real_vector3d between;
				real distance;

				vector_from_points3d(&vertex_constructor_get(link0->index)->point, &vertex_constructor_get(link1->index)->point, &between);
				distance = normalize3d(&between);
				if (distance < 0.0001)
				{
					vector_from_points3d(&vertex_constructor_get(link0->index)->point, &vertex_constructor_get(link1->index2)->point, &between);
					distance = normalize3d(&between);
				}
				if (distance < 0.0001)
				{
					continue;
				}

				if (fabs(dot_product3d(&vector1, &between)) > 0.99)
				{
					*point = vertex_constructor_get(link0->index)->point;
					*vector = vector1;

					result = true;
					break;
				}
			}
		}

		if (result)
		{
			break;
		}
	}

	return result;
}

long break_link(long link_index, real_point3d *point)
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
		iterator->first_link_index = sector_constructor_get(sector_index)->first_link_index;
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

void collision_surface_edge_iterator_new(collision_surface_edge_iterator *iterator, long surface_index)
{
	iterator->edge = NULL;
	iterator->edge_index = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	iterator->surface_index = surface_index;
}

small_collision_edge *collision_surface_edge_iterator_next(collision_surface_edge_iterator *iterator)
{
	if (iterator->edge == NULL)
	{
		iterator->edge = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->edges, iterator->edge_index, small_collision_edge);
		iterator->first_edge = iterator->edge;
	}
	else
	{
		iterator->edge_index = iterator->edge->edge_indices[iterator->reversed];
		iterator->edge = TAG_BLOCK_GET_ELEMENT(&global_sector_bsp->edges, iterator->edge_index, small_collision_edge);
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
		match_assert(THIS_FILE, 1877, link->links[0] != NONE);
		match_assert(THIS_FILE, 1878, link->links[1] != NONE);
		match_assert(THIS_FILE, 1879, (link->sectors[0] == sector_index) || (link->sectors[1] == sector_index));
		match_assert(THIS_FILE, 1880, link->links[0] != link->links[1]);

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
	match_assert(THIS_FILE, 2006, last_index != NONE);

	return last_index;
}

long runtime_ccw_link(pathfinding_data const *pf_data, long link_index, long sector_index)
{
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
	bool reversed = link->sectors[1] == sector_index;

	return link->links[reversed];
}

pathfinding_hint_data *get_hint(short hint_index)
{
	return &global_hints[hint_index];
}

long runtime_cw_link(pathfinding_data const *pf_data, long link_index, long sector_index)
{
	long last_index;
	runtime_link_iterator iterator;

	runtime_link_iterator_new(&iterator, pf_data, sector_index, link_index, false);
	last_index = NONE;
	runtime_link_iterator_next(&iterator);
	while (runtime_link_iterator_next(&iterator) && iterator.link_index != link_index)
	{
		last_index = iterator.link_index;
	}
	match_assert(THIS_FILE, 2037, last_index != NONE);

	return last_index;
}

#endif

long collision_surface_get_sector(long surface_index, long object_index, unsigned long bsp_reference, real_point3d const *point)
{
	scenario *scenario = global_scenario_get();
	pathfinding_data *pf_data = NULL;
	collision_bsp const *collision_bsp = NULL;
	long sector_index;
	bool transform = false;
	real_matrix4x3 object_matrix;

	sector_index = NONE;

	if (global_structure_bsp_index < scenario->ai_pathfinding_data.count)
	{
		pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

		if (object_index != NONE)
		{
			long node_index;
			collision_model_instance instance;

			if (collision_model_instance_new(&instance, object_index))
			{
				collision_bsp = collision_model_get_bsp(&instance, bsp_reference);
				node_index = collision_model_get_bsp_node_index(&instance, bsp_reference);
				object_matrix = instance.matrices[node_index];
				transform = true;
			}
		}
		else
		{
			collision_bsp = global_collision_bsp_get();
		}
	}

#ifdef TAG_BUILD
	if (sector_valid_flags != NULL && surface_index != NONE && !BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index))
	{
		surface_index = NONE;
	}
#endif

	if (pf_data != NULL && collision_bsp != NULL && surface_index != NONE)
	{
		bsp2d_ref const *bsp2d_ref = pathfinding_find_bsp2d_ref(pf_data, surface_index, object_index, bsp_reference);

		if (bsp2d_ref != NULL)
		{
			small_collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, small_collision_surface);
			real_plane3d real_plane;
			real_point2d point2d;
			bool sign;
			short projection_axis;

			small_bsp3d_get_plane_from_designator((bsp3d const *)collision_bsp, surface->plane_designator, &real_plane);

			if (transform)
			{
				matrix4x3_transform_plane(&object_matrix, &real_plane, &real_plane);
			}

			projection_axis = projection_from_vector3d(&real_plane.n);
			sign = projection_sign_from_vector3d(&real_plane.n, projection_axis);
			project_point3d(point, projection_axis, sign, &point2d);
			sector_index = recursive_traverse_sector_bsp2d_node(bsp2d_ref->index, &point2d, pf_data);
		}
	}

	return sector_index;
}

static long recursive_traverse_sector_bsp2d_node(long ref, real_point2d const *point, pathfinding_data const *pf_data)
{
	if (!TEST_BIT(ref, LONG_BITS - 1))
	{
		return ref;
	}

	long decoded_ref = ref & 0x7FFFFFFF;
	if (decoded_ref >= 0 && decoded_ref < pf_data->bsp2d_nodes.count)
	{
		sector_bsp2d_node *bnode = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_nodes, decoded_ref, sector_bsp2d_node);

		match_assert(THIS_FILE, 2176, bnode != NULL);

		if (dot_product2d((real_vector2d const *)point, &bnode->plane.n) - bnode->plane.d > 0.0)
		{
			return recursive_traverse_sector_bsp2d_node(bnode->front_child, point, pf_data);
		}
		else
		{
			return recursive_traverse_sector_bsp2d_node(bnode->back_child, point, pf_data);
		}
	}
	return NONE;
}

bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, unsigned long bsp_reference)
{
	bsp2d_ref const *result = NULL;

	match_assert(THIS_FILE, 2242, pf_data);
	match_assert(THIS_FILE, 2243, surface_index!=NONE);

	if (object_index == NONE)
	{
		if (surface_index >= 0 && surface_index < pf_data->bsp2d_refs.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_refs, surface_index, bsp2d_ref);
		}
	}
	else
	{
		short object_ref_index = pathfinding_object_get_object_ref_index(object_index);

		if (object_ref_index >= 0 && object_ref_index < pf_data->object_refs.count)
		{
			environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);
			environment_object_bsp_reference const *bsp_ref = pathfinding_object_ref_find_bsp_ref(object_ref, bsp_reference);

			if (bsp_ref != NULL && surface_index >= 0 && surface_index < bsp_ref->bsp2d_refs.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&bsp_ref->bsp2d_refs, surface_index, bsp2d_ref);
			}
		}
	}

	return result;
}

static short pathfinding_object_get_object_ref_index(long object_index)
{
	short result = NONE;
	object_datum *object = object_get(object_index);

	if (object->object.type == _object_type_scenery)
	{
		scenery_datum *scenery = (scenery_datum *)object;

		result = scenery->scenery.pathfinding_object_index;
	}

	return result;
}

static environment_object_bsp_reference const *pathfinding_object_ref_find_bsp_ref(environment_object_reference const *object_ref, unsigned long bsp_reference)
{
	environment_object_bsp_reference const *result = NULL;
	long bsp_index;

	for (bsp_index = 0; bsp_index < object_ref->bsps.count; bsp_index++)
	{
		environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);

		if (bsp_ref->bsp_reference == bsp_reference)
		{
			result = bsp_ref;
			break;
		}
	}

	return result;
}

void get_sector_normal(sector *sector, real_vector3d *normal)
{
	get_sector_flags_normal(sector->flags, normal);
}

void get_sector_flags_normal(long flags, real_vector3d *normal)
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
		match_assert(THIS_FILE, 2305, false);
	}
}

void get_sector_normal(sector_constructor *sector, real_vector3d *normal)
{
	get_sector_flags_normal(sector->flags, normal);
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, long first_link_index, bool include_hints)
{
	iterator->sector_index = sector_index;
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	iterator->link_index = NONE;
	iterator->vertex_index = NONE;
	iterator->next_link_index = first_link_index;
	iterator->first_link_index = first_link_index;
	iterator->pf_data = pf_data;
	if (pf_data->hints.count > 0 && include_hints)
	{
		iterator->next_hint_index = sect->hint_index;
	}
	else
	{
		iterator->next_hint_index = NONE;
	}
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, bool include_hints)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	runtime_link_iterator_new(iterator, pf_data, sector_index, sect->first_link_index, include_hints);
}

sector_link *runtime_link_iterator_next(runtime_link_iterator *iterator)
{
	sector_link *link = NULL;
	if (iterator->next_hint_index != NONE)
	{
		iterator->link_index = NONE;
		iterator->hint_index = iterator->next_hint_index;
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&iterator->pf_data->hints, iterator->hint_index, pathfinding_hint_data);
		iterator->next_hint_index = hint->next_hint;
		if (hint->type == _hint_type_intersection)
		{
			iterator->link_index = hint->intersection.link_index;
			link = TAG_BLOCK_GET_ELEMENT(&iterator->pf_data->sector_links, iterator->link_index, sector_link);
			iterator->reversed = link->sectors[1] == iterator->sector_index;
		}
		else
		{
			return runtime_link_iterator_next(iterator);
		}
	}
	else if (iterator->next_link_index != NONE)
	{
		iterator->link_index = iterator->next_link_index;
		link = TAG_BLOCK_GET_ELEMENT(&iterator->pf_data->sector_links, iterator->link_index, sector_link);
		iterator->reversed = link->sectors[1] == iterator->sector_index;
		iterator->next_link_index = link->links[iterator->reversed];
		if (iterator->next_link_index == iterator->first_link_index)
		{
			iterator->next_link_index = NONE;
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
			iterator->vertex_index = link->index;
		}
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
	long sector_index;

	if (collision->type == _collision_result_structure)
	{
		collision->object_index = NONE;
	}

	sector_index = collision_surface_get_sector(
		collision->surface_index,
		collision->object_index,
		collision->bsp_reference,
		&collision->point);

	if (sector_index != NONE)
	{
		real dist = distance3d(&render.camera.position, &collision->point);
		real radius = dist * 0.01;
		OLD_render_debug_point(true, &collision->point, radius, color_table[sector_index % 8]);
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
	unsigned long flags = 0;
	scenario *scenario;
	pathfinding_data *pf_data;
	real k_collision_debug_length;
	real_vector3d v;
	collision_result collision;

	SET_FLAG(flags, _collision_test_structure_bit, true);
	SET_FLAG(flags, _collision_test_objects_bit, true);
	SET_FLAG(flags, _collision_test_ignore_nonpathfindable_objects_bit, true);

	scenario = global_scenario_get();
	if (scenario->ai_pathfinding_data.count <= global_structure_bsp_index)
	{
		return;
	}
	pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

	render_debug_spray(sector_bsps_debug_spray_proc, flags, 60, 45, NULL);
	k_collision_debug_length = 100.0f;
	set_real_vector3d(&v, 0.0f, 0.0f, -k_collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);
	if (collision_test_vector(flags, &render.camera.position, &v, NONE, &collision))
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
			collision.object_index,
			collision.bsp_reference,
			&collision.point);
		if (sector_index != NONE)
		{
			sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
			if (TEST_BIT(sect->flags, _sector_floor))
			{
				_snprintf(charstring2, sizeof(charstring2), "Floor\n");
			}
			else if (TEST_BIT(sect->flags, _sector_ceiling))
			{
				_snprintf(charstring2, sizeof(charstring2), "Ceiling\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_north))
			{
				_snprintf(charstring2, sizeof(charstring2), "North wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_south))
			{
				_snprintf(charstring2, sizeof(charstring2), "South wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_east))
			{
				_snprintf(charstring2, sizeof(charstring2), "East wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_west))
			{
				_snprintf(charstring2, sizeof(charstring2), "West wall\n");
			}
		}
		else
		{
			_snprintf(charstring2, sizeof(charstring2), "");
		}
		if (sector_index != NONE)
		{
			_snprintf(textstring, sizeof(textstring), "Sector: %i %s", sector_index, charstring2);
		}
		else
		{
			_snprintf(textstring, sizeof(textstring), "Sector: NONE\n%s", charstring2);
		}
		OLD_render_debug_sphere(true, &collision.point, 0.1f, color_table[(sector_index + 1) % 8]);
		if (sector_index != NONE)
		{
			sector_render_debug(sector_index, pf_data);
		}
		OLD_render_debug_string(textstring);
	}
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data)
{
	sector_render_debug(sector_index, pf_data, NULL);
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	long link_index = sect->first_link_index;
	sector_link *link;

	while (link_index != NONE)
	{
		link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		bool rev = link->sectors[1] == sector_index;
		real_point3d *pt1;
		real_point3d *v1;

		match_assert(THIS_FILE, 2579, link->index != NONE);
		pt1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		if (color == NULL)
		{
			if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error))
			{
				OLD_render_debug_line(true, pt1, v1, global_real_argb_red);
			}
			else
			{
				OLD_render_debug_line(true, pt1, v1, global_real_argb_blue);
			}
		}
		else
		{
			OLD_render_debug_line(true, pt1, v1, color);
		}
		link_index = link->links[rev];
		if (link_index == sect->first_link_index)
		{
			link_index = NONE;
		}
	}
}

void sector_link_render_debug(long link_index, pathfinding_data const *pf_data)
{
	char string[20];
	short sphere_index;
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
	real_point3d *v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
	real_point3d *v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
	real_vector3d vector;
	real_vector3d normal;
	real length;
	real_point3d center;

	vector_from_points3d(v0, v1, &vector);
	normal = vector;
	length = normalize3d(&normal);

	sector_render_debug(link->sectors[0], pf_data, global_real_argb_red);
	sector_render_debug(link->sectors[1], pf_data, global_real_argb_blue);

	for (sphere_index = 1; sphere_index < 4; sphere_index++)
	{
		point_from_line3d(v0, &normal, length - sphere_index * length / 20.0f, &center);
		OLD_render_debug_sphere(true, &center, sphere_index * length / 40.0f, global_real_argb_green);
	}

	OLD_render_debug_line(true, v0, v1, global_real_argb_green);
	point_from_line3d(v0, &normal, (length / 2.0f), &center);
	OLD_render_debug_string_at_point(&center, csprintf(string, "Link %i", link_index), global_real_argb_green);
}

void sector_render_links(pathfinding_data const *pf_data)
{
	real collision_debug_length = 100.0f;
	unsigned long flags;
	real_vector3d v;
	collision_result collision;
	real_rectangle2d frustum_bounds = render.projection.projection_bounds;

	frustum_bounds.x0 /= 2.0f;
	frustum_bounds.x1 /= 2.0f;
	frustum_bounds.y0 /= 2.0f;
	frustum_bounds.y1 /= 2.0f;

	set_real_vector3d(&v, collision_debug_length * frustum_bounds.x0, collision_debug_length * frustum_bounds.y0, -collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);

	flags = 0;
	SET_FLAG(flags, _collision_test_structure_bit, true);
	SET_FLAG(flags, _collision_test_objects_bit, true);
	SET_FLAG(flags, _collision_test_ignore_nonpathfindable_objects_bit, true);

	if (collision_test_vector(flags, &render.camera.position, &v, NONE, &collision))
	{
		long sector_index;

		if (collision.type == _collision_result_structure)
		{
			collision.object_index = NONE;
		}
		sector_index = collision_surface_get_sector(
			collision.surface_index,
			collision.object_index,
			collision.bsp_reference,
			&collision.point);
		if (sector_index != NONE)
		{
			OLD_render_debug_sphere(true, &collision.point, 0.1f, global_real_argb_white);

			real closest_distance = REAL_MAX;
			long best_link_index = NONE;
			runtime_link_iterator iterator;
			sector_link *link;
			real_point3d *v0;
			real_point3d *v1;

			runtime_link_iterator_new(&iterator, pf_data, sector_index, false);
			while ((link = runtime_link_iterator_next(&iterator)) != NULL)
			{
				v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
				v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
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
				sector_link_render_debug(best_link_index, pf_data);
			}
		}
	}
}

long sector_link_between(long sector_index0, long sector_index1)
{
	long result = NONE;
	pathfinding_data *path_data = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
	long link_index;
	sector *sect = TAG_BLOCK_GET_ELEMENT(&path_data->sectors, sector_index0, sector);
	sector_link *link;

	link_index = sect->first_link_index;

	while (true)
	{
		bool rev;

		link = TAG_BLOCK_GET_ELEMENT(&path_data->sector_links, link_index, sector_link);

		if ((link->sectors[0] == sector_index0 && link->sectors[1] == sector_index1) ||
			(link->sectors[1] == sector_index0 && link->sectors[0] == sector_index1))
		{
			result = link_index;
			break;
		}

		rev = link->sectors[1] == sector_index0;
		link_index = link->links[rev];

		if (link_index == sect->first_link_index)
		{
			break;
		}
	}

	if (result == NONE)
	{
		short hint_index = sect->hint_index;

		while (hint_index != NONE)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&path_data->hints, hint_index, pathfinding_hint_data);

			if (hint->type == _hint_type_intersection)
			{
				long hint_link_index = hint->intersection.link_index;

				link = TAG_BLOCK_GET_ELEMENT(&path_data->sector_links, hint_link_index, sector_link);

				if ((link->sectors[0] == sector_index0 && link->sectors[1] == sector_index1) ||
					(link->sectors[1] == sector_index0 && link->sectors[0] == sector_index1))
				{
					result = hint_link_index;
					break;
				}
			}

			hint_index = hint->next_hint;
		}
	}

	return result;
}
