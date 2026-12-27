/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#ifdef TAG_BUILD
#include "errors/error_report.h"
#include "models/model_definitions.h"
#include "physics/bsp3d.h"
#include "physics/collision_model_definitions.h"
#include "structures/structure_bsp_definitions.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\models\\render_model_definitions.cpp"

enum
{
	k_max_lod_to_include_in_deterministic_set = 3,
	k_geometry_classification_unsupported_reimport = 4
};

#ifdef TAG_BUILD
enum
{
	MAXIMUM_NODES_PER_RENDER_MODEL_SECTION = 40,
	MAXIMUM_SECTIONS_PER_RENDER_MODEL = 255,
	MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION = 16384,
	MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION = 512,
	MAXIMUM_DSQ_VERTICES_PER_RENDER_MODEL_SECTION = 65536,
	MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_MODEL_SECTION = 262144,
	MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_MODEL_SECTION = 65536,
	MAXIMUM_MARKERS_PER_RENDER_MODEL_MARKER_GROUP = 256,
	MAXIMUM_MARKER_GROUPS_PER_RENDER_MODEL = 4096,
	MAXIMUM_SURFACE_REFERENCES_PER_STRUCTURE = 262144,
	k_max_cluster_data_size = 34560,
	k_max_pca_per_vertex_data_size = 150405120
};

/* a constant, not an enumerator: the compiler fills the table that uses it at run time */
static long const k_vertices_per_edge_count = 2;
#endif

#ifdef TAG_BUILD
/* ---------- types */

struct render_model_forward_shared_edge
{
	word triangle_index;
};

struct render_model_shared_edge_group
{
	short first_shared_edge_index;
	short shared_edge_count;
	byte pad4;
	byte adjacent_region_index;
	byte pad6;
	byte section_set_index;
};

struct render_model_backward_shared_edge
{
	word vertex_indices[2];
	word triangle_index;
};

struct render_model_dsq_vertex
{
	real_point3d position;
	real_plane3d plane;
	long node_index;
};

struct render_model_dsq_silhouette_quad
{
	word vertex_indices[4];
};

/* It had what the stencil shadows are built from. */
struct render_model_section_data_old
{
	geometry_section section;
	geometry_point_data point_data;

	/* byte */
	tag_block node_map;

	geometry_isq_info isq_info;

	/* render_model_forward_shared_edge */
	tag_block forward_shared_edges;

	/* render_model_shared_edge_group */
	tag_block forward_shared_edge_groups;

	/* render_model_backward_shared_edge */
	tag_block backward_shared_edges;

	/* render_model_shared_edge_group */
	tag_block backward_shared_edge_groups;

	/* render_model_dsq_vertex */
	tag_block raw_vertices;

	/* word */
	tag_block strip_indices;

	/* render_model_dsq_silhouette_quad */
	tag_block silhouette_quads;

	short carmack_silhouette_quad_count;
	word pad162;
	long pad164;
};

struct node_render_leaves
{
	/* structure_leaf */
	tag_block collision_leaves;

	/* structure_surface_reference */
	tag_block surface_references;
};

struct section_render_leaves
{
	/* node_render_leaves */
	tag_block node_render_leaves;
};

struct s_prt_raw_vertex
{
	real cluster;
	real weights[4];
};

struct s_prt_compressed_vertex
{
	real cluster;
	short weights[4];
};
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
bool render_model_postprocess(long tag_index, bool for_editing);
bool render_model_postprocess_section(long tag_index, render_model_section *section, bool for_editing);
bool render_model_build_geometry_blocks(long tag_index, c_tag_file_cache_writer *block_cache_interface);
void render_model_section_delete(tag_block *block, long section_index);
void render_model_prt_info_delete(tag_block *block, long prt_info_index);

static void render_model_postprocess_unfuck_old_model(render_model_definition *render_model);
static bool render_model_postprocess_geometry(long tag_index, c_tag_file_cache_writer *block_cache_interface);
static bool render_model_marker_group_postprocess(long tag_index, render_model_marker_group *marker_group, bool for_editing);
static bool convert_render_model_section_data(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern enum_definition global_geometry_classification_enum_definition;

TAG_BLOCK_NAMED(render_model_permutation_block, "permutation", MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(struct render_model_permutation), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_short_integer, "L1 section index*:(super low)" },
	{ _field_short_integer, "L2 section index*:(low)" },
	{ _field_short_integer, "L3 section index*:(medium)" },
	{ _field_short_integer, "L4 section index*:(high)" },
	{ _field_short_integer, "L5 section index*:(super high)" },
	{ _field_short_integer, "L6 section index*:(hollywood)" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_region_block, "region", MAXIMUM_REGIONS_PER_MODEL, sizeof(struct render_model_region), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_short_integer, "node map offset (OLD)*" },
	{ _field_short_integer, "node map size (OLD)*" },
	{ _field_block, "permutations*", &render_model_permutation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_block, "node", MAXIMUM_NODES_PER_MODEL, sizeof(struct render_model_node), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_short_block_index, "parent node*", &render_model_node_block },
	{ _field_short_block_index, "first child node*", &render_model_node_block },
	{ _field_short_block_index, "next sibling node*", &render_model_node_block },
	{ _field_short_integer, "import node index*" },
	{ _field_real_point3d, "default translation*" },
	{ _field_real_quaternion, "default rotation*" },
	{ _field_real_vector3d, "inverse forward*" },
	{ _field_real_vector3d, "inverse left*" },
	{ _field_real_vector3d, "inverse up*" },
	{ _field_real_point3d, "inverse position*" },
	{ _field_real, "inverse scale*" },
	{ _field_real, "distance from parent*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_map_block, "index", MAXIMUM_NODES_PER_RENDER_MODEL_SECTION, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_forward_shared_edge_block, "forward shared edge", MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION, sizeof(struct render_model_forward_shared_edge), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_shared_edge_group_block, "shared edge group", MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION, sizeof(struct render_model_shared_edge_group), NULL, NULL, NULL)
{
	{ _field_short_integer, "first shared edge index*" },
	{ _field_short_integer, "shared edge count*" },
	FIELD_PAD(1),
	{ _field_char_integer, "adjacent region index*" },
	FIELD_PAD(1),
	{ _field_char_integer, "section set index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_table_block, "index", MAXIMUM_NODES_PER_RENDER_MODEL_SECTION*MAXIMUM_REGIONS_PER_MODEL, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_vertex_point_index_block, "index", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_strip_index_block, "index", MAXIMUM_STRIP_INDICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "vertex index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_backward_shared_edge_block, "backward shared edge", MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION, sizeof(struct render_model_backward_shared_edge), NULL, NULL, NULL)
{
	{ _field_array_start, "vertex indices*", (void *)(k_vertices_per_edge_count) },
		{ _field_short_integer, "vertex index*" },
	FIELD_ARRAY_END,
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_dsq_raw_vertex_block, "vertex", MAXIMUM_DSQ_VERTICES_PER_RENDER_MODEL_SECTION, sizeof(struct render_model_dsq_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real_plane3d, "plane*" },
	{ _field_long_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_dsq_strip_index_block, "index", MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_MODEL_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "vertex index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_dsq_silhouette_quad_block, "quad", MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_MODEL_SECTION, sizeof(struct render_model_dsq_silhouette_quad), NULL, NULL, NULL)
{
	{ _field_array_start, "vertex indices*", (void *)(k_vertices_per_quadrilateral_count) },
		{ _field_short_integer, "vertex index*" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

static tag_field render_model_section_data_tag_field_old[] =
{
	FIELD_STRUCT("section*", global_geometry_section_struct),
	FIELD_STRUCT("point data*", global_geometry_point_data_struct),
	{ _field_block, "node map*", &render_model_node_map_block },
	FIELD_EXPLANATION("ISQ INFO", ""),
	FIELD_STRUCT("isq info*", global_geometry_isq_info_struct),
	{ _field_block, "forward shared edges*", &render_model_forward_shared_edge_block },
	{ _field_block, "forward shared edge groups*", &render_model_shared_edge_group_block },
	{ _field_block, "backward shared edges*", &render_model_backward_shared_edge_block },
	{ _field_block, "backward shared edge groups*", &render_model_shared_edge_group_block },
	FIELD_EXPLANATION("DSQ INFO", ""),
	{ _field_block, "raw vertices*", &render_model_dsq_raw_vertex_block },
	{ _field_block, "strip indices*", &render_model_dsq_strip_index_block },
	{ _field_block, "silhouette quads*", &render_model_dsq_silhouette_quad_block },
	{ _field_short_integer, "Carmack-silhouette quad count*" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field render_model_section_data_tag_field_new[] =
{
	FIELD_STRUCT("section*", global_geometry_section_struct),
	FIELD_STRUCT("point data*", global_geometry_point_data_struct),
	{ _field_block, "node map*", &render_model_node_map_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field_set render_model_section_data_block_field_sets[] =
{
	TAG_FIELD_SET(render_model_section_data_tag_field_old, 0, convert_render_model_section_data, sizeof(struct render_model_section_data_old)),
	TAG_FIELD_SET(render_model_section_data_tag_field_new, 0, NULL, sizeof(struct render_model_section_data))
};

static TAG_BLOCK_WITH_FIELD_SETS(render_model_section_data_block, "render_model_section_data_block", 1, render_model_section_data_block_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(render_model_section_flags, 1)
{
	"geometry postprocessed"
};

TAG_BLOCK(render_model_section_block, MAXIMUM_SECTIONS_PER_RENDER_MODEL, sizeof(struct render_model_section), render_model_postprocess_section, NULL, render_model_section_delete)
{
	{ _field_enum, "", &global_geometry_classification_enum_definition },
	FIELD_PAD(2),
	FIELD_STRUCT("section info*", global_geometry_section_info_struct),
	{ _field_short_block_index, "rigid node*", &render_model_node_block },
	{ _field_word_flags, "flags", &render_model_section_flags },
	{ _field_block, "section data*", &render_model_section_data_block },
	FIELD_STRUCT("geometry block info*", global_geometry_block_info_struct),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_invalid_section_pairs_block, "bitvector", BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SECTIONS_PER_RENDER_MODEL*(MAXIMUM_SECTIONS_PER_RENDER_MODEL - 1)/2), sizeof(dword), NULL, NULL, NULL)
{
	{ _field_long_integer, "bits*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_compound_node_block, "compound node", MAXIMUM_NODES_PER_MODEL, sizeof(struct render_model_compound_node), NULL, NULL, NULL)
{
	{ _field_array_start, "node indices*", (void *)(4) },
		{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)(3) },
		{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_FLAGS(render_model_section_group_detail_levels_flags, 6)
{
	"L1 (super low)",
	"L2 (low)",
	"L3 (medium)",
	"L4 (high)",
	"L5 (super high)",
	"L6 (hollywood)"
};

TAG_BLOCK_NAMED(render_model_section_group_block, "section group", NUMBER_OF_GEOMETRY_DETAIL_LEVELS, sizeof(struct render_model_section_group), NULL, NULL, NULL)
{
	{ _field_word_flags, "detail levels*", &render_model_section_group_detail_levels_flags },
	FIELD_PAD(2),
	{ _field_block, "compound nodes*", &render_model_compound_node_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_map_block_OLD, "index", MAXIMUM_NODES_PER_RENDER_MODEL_SECTION*MAXIMUM_REGIONS_PER_MODEL, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_marker_block, "marker", MAXIMUM_MARKERS_PER_RENDER_MODEL_MARKER_GROUP, sizeof(struct render_model_marker), NULL, NULL, NULL)
{
	{ _field_char_integer, "region index*" },
	{ _field_char_integer, "permutation index*" },
	{ _field_char_integer, "node index*" },
	FIELD_PAD(1),
	{ _field_real_point3d, "translation*" },
	{ _field_real_quaternion, "rotation*" },
	{ _field_real, "scale" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_marker_group_block, "marker group", MAXIMUM_MARKER_GROUPS_PER_RENDER_MODEL, sizeof(struct render_model_marker_group), render_model_marker_group_postprocess, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_block, "markers*", &render_model_marker_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(prt_section_info_block, "prt section info", MAXIMUM_SECTIONS_PER_RENDER_MODEL, sizeof(struct prt_section_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "section index*" },
	{ _field_long_integer, "pca data offset*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(prt_lod_info_block, "prt lod info", NUMBER_OF_GEOMETRY_DETAIL_LEVELS, sizeof(struct prt_lod_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "cluster offset*" },
	{ _field_block, "section info*", &prt_section_info_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(prt_cluster_basis_block, "cluster basis", k_max_cluster_data_size, sizeof(real), NULL, NULL, NULL)
{
	{ _field_real, "basis data" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(prt_raw_pca_data_block, "raw pca data", k_max_pca_per_vertex_data_size, sizeof(real), NULL, NULL, NULL)
{
	{ _field_real, "raw pca data" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(prt_vertex_buffers_block, "vertex buffers", MAXIMUM_SECTIONS_PER_RENDER_MODEL, sizeof(rasterizer_vertex_buffer), NULL, NULL, NULL)
{
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(prt_info_block, 1, sizeof(struct prt_info), NULL, NULL, render_model_prt_info_delete)
{
	{ _field_short_integer, "SH Order*" },
	{ _field_short_integer, "num of clusters*" },
	{ _field_short_integer, "pca vectors per cluster*" },
	{ _field_short_integer, "number of rays*" },
	{ _field_short_integer, "number of bounces*" },
	{ _field_short_integer, "mat index for sbsfc scattering*" },
	{ _field_real, "length scale*" },
	{ _field_short_integer, "number of lods in model*" },
	FIELD_PAD(2),
	{ _field_block, "lod info*", &prt_lod_info_block },
	{ _field_block, "cluster basis*", &prt_cluster_basis_block },
	{ _field_block, "raw_pca_data*", &prt_raw_pca_data_block },
	{ _field_block, "vertex buffers*", &prt_vertex_buffers_block },
	FIELD_STRUCT("geometry block info*", global_geometry_block_info_struct),
	FIELD_TERMINATOR
};

TAG_BLOCK(bsp_leaf_block, MAXIMUM_LEAVES_PER_BSP3D, sizeof(struct structure_leaf), NULL, NULL, NULL)
{
	{ _field_short_integer, "cluster*" },
	{ _field_short_integer, "surface reference count*" },
	{ _field_long_integer, "first surface reference index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(bsp_surface_reference_block, MAXIMUM_SURFACE_REFERENCES_PER_STRUCTURE, sizeof(struct structure_surface_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "strip index*" },
	{ _field_short_integer, "lightmap triangle index*" },
	{ _field_long_integer, "bsp node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(node_render_leaves_block, MAXIMUM_BSPS_PER_COLLISION_REGION, sizeof(struct node_render_leaves), NULL, NULL, NULL)
{
	{ _field_block, "collision leaves*", &bsp_leaf_block },
	{ _field_block, "surface references*", &bsp_surface_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(section_render_leaves_block, MAXIMUM_SECTIONS_PER_RENDER_MODEL, sizeof(struct section_render_leaves), NULL, NULL, NULL)
{
	{ _field_block, "node render leaves*", &node_render_leaves_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(render_model_flags, 4)
{
	"UNUSED",
	"force carmack-reverse",
	"force node maps",
	"geometry postprocessed"
};

TAG_BLOCK_NAMED(render_model_block, "render_model", 1, sizeof(struct render_model_definition), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name*" },
	{ _field_word_flags, "flags*", &render_model_flags },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_block, "import info*", &global_tag_import_info_block },
	{ _field_block, "compression info*", &global_geometry_compression_info_block },
	{ _field_block, "regions*", &render_model_region_block },
	{ _field_block, "sections*", &render_model_section_block },
	{ _field_block, "invalid section pair bits*", &render_model_invalid_section_pairs_block },
	{ _field_block, "section groups*", &render_model_section_group_block },
	{ _field_char_integer, "L1 section group index*:(super low)" },
	{ _field_char_integer, "L2 section group index*:(low)" },
	{ _field_char_integer, "L3 section group index*:(medium)" },
	{ _field_char_integer, "L4 section group index*:(high)" },
	{ _field_char_integer, "L5 section group index*:(super high)" },
	{ _field_char_integer, "L6 section group index*:(hollywood)" },
	FIELD_PAD(2),
	{ _field_long_integer, "node list checksum*" },
	{ _field_block, "nodes*", &render_model_node_block },
	{ _field_block, "node map (OLD)*", &render_model_node_map_block_OLD },
	{ _field_block, "marker groups*", &render_model_marker_group_block },
	{ _field_block, "materials*", &global_geometry_material_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	{ _field_real, "don't draw over camera cosine angle#dont draw fp model when camera > this angle cosine (-1,1) Sugg. -0.2. 0 disables." },
	{ _field_block, "PRT info", &prt_info_block },
	{ _field_block, "section render leaves", &section_render_leaves_block },
	FIELD_TERMINATOR
};

TAG_GROUP_DEFINITION(render_model, RENDER_MODEL_DEFINITION_TAG, 5, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, render_model_postprocess, NULL, render_model_build_geometry_blocks, 4, render_model_block);
#endif

/* ---------- public code */

#ifdef TAG_BUILD
static bool convert_render_model_section_data(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;
	render_model_section_data_old *old_section_data = (render_model_section_data_old *)old_elements;
	render_model_section_data *section_data = (render_model_section_data *)new_elements;

	section_data->section = old_section_data->section;
	section_data->point_data = old_section_data->point_data;
	tag_block_move(&section_data->node_map, &old_section_data->node_map);

	tag_block_resize(&old_section_data->isq_info.raw_planes, 0);
	tag_data_resize(&old_section_data->isq_info.runtime_plane_data, 0);
	tag_block_resize(&old_section_data->isq_info.rigid_plane_groups, 0);
	tag_block_resize(&old_section_data->isq_info.explicit_edges, 0);
	tag_block_resize(&old_section_data->forward_shared_edges, 0);
	tag_block_resize(&old_section_data->forward_shared_edge_groups, 0);
	tag_block_resize(&old_section_data->backward_shared_edges, 0);
	tag_block_resize(&old_section_data->backward_shared_edge_groups, 0);
	tag_block_resize(&old_section_data->raw_vertices, 0);
	tag_block_resize(&old_section_data->strip_indices, 0);
	tag_block_resize(&old_section_data->silhouette_quads, 0);
	section_data->pad6c = old_section_data->pad164;

	return success;
}

/* The node maps were in the regions, before the sections had their own. */
static void render_model_postprocess_unfuck_old_model(render_model_definition *render_model)
{
	match_assert(THIS_FILE, 727, render_model);

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);

		if (render_model->section_groups.count == 0)
		{
			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				render_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);

				for (long detail_level = 0; detail_level < NUMBEROF(permutation->section_indices); detail_level++)
				{
					long section_index = permutation->section_indices[detail_level];

					if (section_index != NONE)
					{
						render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

						if (section->section_data.count > 0)
						{
							render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

							if ((word)region->old_node_map_bounds[1] > 0)
							{
								if (tag_block_resize(&section_data->node_map, (word)region->old_node_map_bounds[1]))
								{
									byte *node_map = TAG_BLOCK_GET_ELEMENT(&render_model->old_node_map, region->old_node_map_bounds[0], byte);

									csmemcpy(tag_block_get_address(&section_data->node_map), node_map, (word)region->old_node_map_bounds[1]);
								}
								else
								{
									error(_error_silent, "### ERROR tag_block_resize() failed on render model '%s'", render_model->name);
									match_unreachable(THIS_FILE, 768);
								}
							}
						}
					}
				}
			}
		}

		region->old_node_map_bounds[0] = NONE;
		region->old_node_map_bounds[1] = 0;
	}

	if (render_model->section_groups.count == 0)
	{
		if (tag_block_resize(&render_model->section_groups, 1))
		{
			render_model_section_group *section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, 0, render_model_section_group);

			section_group->detail_level_flags = MASK(NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
		}
		else
		{
			error(_error_silent, "### ERROR tag_block_resize() failed on render model '%s'", render_model->name);
			match_unreachable(THIS_FILE, 794);
		}
	}

	tag_block_delete_all_elements(&render_model->old_node_map);
}

static bool render_model_postprocess_geometry(long tag_index, c_tag_file_cache_writer *block_cache_interface)
{
	bool success = true;
	render_model_definition *render_model = render_model_definition_get(tag_index);

	render_model_postprocess_unfuck_old_model(render_model);

	for (long section_index = 0; section_index < render_model->sections.count; section_index++)
	{
		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

		if (section->section_data.count > 0)
		{
			render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

			match_assert(THIS_FILE, 864, section_data->node_map.count<=UNSIGNED_CHAR_MAX);
			section->section_info.node_map_size = (byte)section_data->node_map.count;

			for (long bounds_index = 0; bounds_index < section_data->section.visibility_bounds.count; bounds_index++)
			{
				geometry_visibility *visibility_bounds = TAG_BLOCK_GET_ELEMENT(&section_data->section.visibility_bounds, bounds_index, geometry_visibility);

				/* an original bug: a byte is never NONE */
				if (visibility_bounds->node_index != NONE)
				{
					if (section->rigid_node_index == NONE)
					{
						visibility_bounds->node_index = *TAG_BLOCK_GET_ELEMENT(&section_data->node_map, visibility_bounds->node_index, byte);
					}
					else
					{
						visibility_bounds->node_index = (byte)section->rigid_node_index;
					}
				}
			}
		}
		else
		{
			error(_error_silent, "### ERROR render model '%s' section #%d has no section data", tag_get_name(tag_index), section_index);
			success = false;
		}
	}

	render_model->runtime_import_info_checksum = NONE;
	if (render_model->import_info.count > 0)
	{
		render_model->runtime_import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&render_model->import_info, 0, tag_import_info));
		tag_block_delete_all_elements(&render_model->import_info);
	}

	if (success)
	{
		for (long section_index = 0; success && section_index < render_model->sections.count; section_index++)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

			success = success && geometry_section_prepare_for_cache(tag_index, section, sizeof(render_model_section), &section->section_data, &section->block_info, 2, block_cache_interface);
		}
	}

	if (render_model->prt_info.count != 0)
	{
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

		if (!vertex_buffer_interface->geometry_is_prebuilt || !vertex_buffer_interface->geometry_is_prebuilt())
		{
			prt_info *prt = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);

			tag_block_resize(&prt->vertex_buffers, 1);

			rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&prt->vertex_buffers, 0, rasterizer_vertex_buffer);
			real const *pca_data = TAG_BLOCK_GET_ELEMENT(&prt->raw_pca_data, 0, real);
			rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(56);

			geometry_block_info_initialize(&prt->block_info);

			long vertex_count = prt->raw_pca_data.count / 5;

			success = vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, vertex_count, 0, 0, false, NULL, 0, tag_index);
			if (success)
			{
				long buffer_size;
				s_prt_compressed_vertex *vertex_data = NULL;

				success = vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, vertex_count, (void **)&vertex_data, &buffer_size);
				if (success && vertex_data)
				{
					for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
					{
						s_prt_raw_vertex const *raw_vertex = (s_prt_raw_vertex const *)&pca_data[vertex_index * 5];

						vertex_data[vertex_index].cluster = raw_vertex->cluster;
						vertex_data[vertex_index].weights[0] = compress_real_to_int16_clamp(raw_vertex->weights[0]);
						vertex_data[vertex_index].weights[1] = compress_real_to_int16_clamp(raw_vertex->weights[1]);
						vertex_data[vertex_index].weights[2] = compress_real_to_int16_clamp(raw_vertex->weights[2]);
						vertex_data[vertex_index].weights[3] = compress_real_to_int16_clamp(raw_vertex->weights[3]);
					}
				}

				vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
			}

			geometry_section_build_block_info(tag_index, &prt->vertex_buffers, &prt->block_info);
			geometry_section_prepare_for_cache(tag_index, prt, sizeof(prt_info), &prt->vertex_buffers, &prt->block_info, 2, block_cache_interface);
			prt->block_info.flags.set(_geometry_block_is_not_section_bit, true);

			tag_block_delete_all_elements(&prt->raw_pca_data);
		}
	}

	return success;
}

bool render_model_postprocess(long tag_index, bool for_editing)
{
	render_model_definition *render_model = render_model_definition_get(tag_index);
	bool success = true;

	if (!for_editing)
	{
		geometry_postprocess_materials(tag_index, &render_model->materials);

		{
			c_tag_group_dependencies_tracking_suspender suppress_shader_dependency;

			for (long section_index = 0; section_index < render_model->sections.count; section_index++)
			{
				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				if (section->section_data.count > 0)
				{
					render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

					geometry_postprocess_check_material_transparency(tag_index, &section_data->section, &render_model->materials);
				}
			}
		}

		if (success)
		{
			if (!TEST_BIT(render_model->flags, _render_model_geometry_postprocessed_bit))
			{
				success = render_model_postprocess_geometry(tag_index, NULL);
				if (success)
				{
					SET_BIT(render_model->flags, _render_model_geometry_postprocessed_bit, true);
				}
			}
			else if (render_model->prt_info.count != 0)
			{
				prt_info *prt = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);

				success = success && geometry_section_verify_block_info(tag_index, &prt->vertex_buffers, &prt->block_info);
			}
		}
	}

	return success;
}

static bool render_model_marker_group_postprocess(long tag_index, render_model_marker_group *marker_group, bool for_editing)
{
	bool success = true;

	return success;
}

void render_model_section_delete(tag_block *block, long section_index)
{
	render_model_section *section = TAG_BLOCK_GET_ELEMENT(block, section_index, render_model_section);

	geometry_cache_block_delete(&section->block_info);
	if (section->section_data.count > 0)
	{
		render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

		geometry_delete(&section_data->section);
	}
}

void render_model_prt_info_delete(tag_block *block, long prt_info_index)
{
	if (block->count > 0)
	{
		prt_info *prt = TAG_BLOCK_GET_ELEMENT(block, 0, prt_info);

		geometry_cache_block_delete(&prt->block_info);
		if (prt->vertex_buffers.count > 0)
		{
			rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&prt->vertex_buffers, 0, rasterizer_vertex_buffer);

			geometry_vertex_buffer_interface_get()->vertex_buffer_delete(vertex_buffer);
		}
	}
}

bool render_model_postprocess_section(long tag_index, render_model_section *section, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (!section->flags.test(_render_model_section_geometry_postprocessed_bit))
		{
			geometry_block_info_initialize(&section->block_info);

			if (section->section_data.count > 0)
			{
				render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

				if (section->section_info.geometry_classification_OLD >= _geometry_classification_rigid_boned &&
					section_data->node_map.count == 0 &&
					section->section_info.hardware_node_count == 0)
				{
					for (long point_index = 0; point_index < section->section_info.total_vertex_count; point_index++)
					{
						geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&section_data->section.raw_vertices, point_index, geometry_vertex);
						geometry_point const *point = &vertex->point;

						match_assert(THIS_FILE, 1086, point->use_new_node_indices);

						if (point->adjusted_compound_node_index == NONE)
						{
							for (long node_index = 0; node_index < MAXIMUM_NODES_PER_GEOMETRY_VERTEX; node_index++)
							{
								if (point->node_indices_NEW[node_index] != NONE)
								{
									section->section_info.hardware_node_count = (byte)MAX(point->node_indices_NEW[node_index] + 1, section->section_info.hardware_node_count);
								}
								else
								{
									break;
								}
							}
						}
						else
						{
							section->section_info.hardware_node_count = (byte)MAX(point->adjusted_compound_node_index + 1, section->section_info.hardware_node_count);
						}
					}
				}

				section->section_info.geometry_classification_OLD = section->geometry_classification;
				if (section->section_info.geometry_classification_OLD == k_geometry_classification_unsupported_reimport)
				{
					section->section_info.geometry_classification_OLD = _geometry_classification_skinned;
				}

				if (!geometry_postprocess(tag_index, &section_data->section, &section->section_info))
				{
					success = false;
				}
				tag_block_delete_all_elements(&section->section_info.compression_info);

				success = success && geometry_section_build_block_info(tag_index, &section->section_data, &section->block_info);
			}
			else
			{
				success = false;
			}

			if (success)
			{
				section->flags.set(_render_model_section_geometry_postprocessed_bit, true);
			}
		}
		else
		{
			success = success && geometry_section_verify_block_info(tag_index, &section->section_data, &section->block_info);
		}
	}

	return success;
}

bool render_model_build_geometry_blocks(long tag_index, c_tag_file_cache_writer *block_cache_interface)
{
	bool success = true;
	render_model_definition *render_model = render_model_definition_get(tag_index);

	match_assert(THIS_FILE, 809, render_model);

	for (long section_index = 0; section_index < render_model->sections.count; section_index++)
	{
		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

		success &= render_model_postprocess_section(tag_index, section, false);
	}

	success &= render_model_postprocess_geometry(tag_index, block_cache_interface);
	if (success)
	{
		SET_BIT(render_model->flags, _render_model_geometry_postprocessed_bit, true);
	}

	return success;
}
#endif

render_model_section_data const *render_model_section_get_cached_section_data(render_model_section const *section)
{
	render_model_section_data const *section_data = NULL;

	if (!geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
	}

	match_vassert(THIS_FILE, 1233, section_data, "render_model_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

void render_model_definition_get_node_orientation(render_model_definition const *definition, short node_index, real_orientation *output)
{
	render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&definition->nodes, node_index, render_model_node);
	match_assert(THIS_FILE, 1244, node);

	output->rotation = node->default_rotation;
	output->translation = node->default_translation;
	output->scale = 1.0f;
}

void render_model_flag_deterministic_nodes(long render_model_definition_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *flags)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_definition_index);
	match_assert(THIS_FILE, 1258, render_model);

	for (long marker_group_index = 0; marker_group_index < render_model->marker_groups.count; marker_group_index++)
	{
		render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

		for (long marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
		{
			render_model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker);

			if (marker->node_index >= 0)
			{
				flags->set(marker->node_index, true);
			}
		}
	}

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		long permutation_index;
		byte node_usage_list[MAXIMUM_NODES_PER_MODEL];

		csmemset(node_usage_list, 0, sizeof(node_usage_list));

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
			long lod_number;

			for (lod_number = 0; lod_number < k_max_lod_to_include_in_deterministic_set; lod_number++)
			{
				long section_index = permutation->section_indices[lod_number];

				if (section_index != NONE)
				{
					render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

					if (section->section_data.count > 0)
					{
						render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
						long node_num;

						for (node_num = 0; node_num < section_data->node_map.count; node_num++)
						{
							byte const *node_index_ptr = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, node_num, byte);
							long node_index = *node_index_ptr;

							if (node_index != NONE)
							{
								node_usage_list[node_index]++;
							}
						}
					}
				}
			}
		}

		long min_permutation_count = region->permutations.count >> 1;

		for (long node_index = 0; node_index < MAXIMUM_NODES_PER_MODEL; node_index++)
		{
			if (node_usage_list[node_index] > min_permutation_count)
			{
				flags->set(node_index, true);
			}
		}
	}
}

void render_model_flag_sections_which_require_render_only_nodes(long render_model_definition_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *render_only_flags, c_static_flags<MAXIMUM_NODES_PER_MODEL> *section_flags)
{
	match_assert(THIS_FILE, 1340, render_only_flags);
	match_assert(THIS_FILE, 1341, section_flags);

	render_model_definition const *render_model = render_model_definition_get(render_model_definition_index);
	match_assert(THIS_FILE, 1344, render_model);
	long region_index;

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		long permutation_index;

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
			long lod_number;

			for (lod_number = 0; lod_number < NUMBEROF(permutation->section_indices); lod_number++)
			{
				long section_index = permutation->section_indices[lod_number];

				if (section_index != NONE && !section_flags->test(section_index))
				{
					render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
					match_assert(THIS_FILE, 1367, section);

					if (section->section_data.count > 0)
					{
						render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
						long node_num;

						for (node_num = 0; node_num < section_data->node_map.count; node_num++)
						{
							byte const *node_index_ptr = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, node_num, byte);
							long node_index = *node_index_ptr;

							if (node_index != NONE && node_index < MAXIMUM_NODES_PER_MODEL && render_only_flags->test(node_index))
							{
								if (!section_flags->test(section_index))
								{
									section_flags->set(section_index, true);

									if (lod_number < k_max_lod_to_include_in_deterministic_set)
									{
										render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

										error(_error_silent, "###PERF WARNING: Model:%s, Region:%s Perm:%s LOD:%i uses render-only node #%i (%s)\n",
											tag_get_name(render_model_definition_index),
											region->name.get_string(),
											permutation->name.get_string(),
											lod_number + 1,
											node_index,
											node->name.get_string());
									}
								}
							}
						}
					}
				}
			}
		}
	}
}
