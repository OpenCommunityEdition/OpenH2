#ifndef __RENDER_MODEL_DEFINITIONS_H__
#define __RENDER_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/geometry_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_NODES_PER_MODEL = 255,
	MAXIMUM_REGIONS_PER_MODEL = 16,
	NUMBER_OF_GEOMETRY_DETAIL_LEVELS = 6
};

#ifdef TAG_BUILD
enum
{
	_render_model_force_third_person_bit = 0,
	_render_model_force_carmack_reverse_bit,
	_render_model_force_node_maps_bit,
	_render_model_geometry_postprocessed_bit
};

enum e_render_model_section_flags
{
	_render_model_section_geometry_postprocessed_bit = 0,

	NUMBER_OF_RENDER_MODEL_SECTION_FLAGS
};
#else
enum
{
	_render_model_force_third_person_bit = 0,
	_render_model_force_node_maps_bit = 2
};
#endif

/* These index section_indices; the sixth level is never used by name. */
enum
{
	_geometry_detail_super_low = 0,
	_geometry_detail_low,
	_geometry_detail_medium,
	_geometry_detail_high,
	_geometry_detail_super_high
};

/* ---------- macros */

#define render_model_definition_get(index) ((struct render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, index))

/* ---------- types */

struct render_model_definition
{
	c_old_string_id name;
	word flags;
	word pad06;
	long runtime_import_info_checksum;
	tag_block import_info;

	/* geometry_compression_info */
	tag_block compression_info;

	/* render_model_region */
	tag_block regions;

	/* render_model_section */
	tag_block sections;

	/* dword: one bit for each pair of sections */
	tag_block invalid_section_pair_bits;

	/* render_model_section_group */
	tag_block section_groups;

	char section_group_indices[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	word pad42;
	long node_list_checksum;

	/* render_model_node */
	tag_block nodes;

	/* char */
	tag_block old_node_map;

	/* render_model_marker_group */
	tag_block marker_groups;

	/* geometry_material */
	tag_block materials;

	tag_block errors;
	real dont_draw_over_cosine_angle;

	/* prt_info */
	tag_block prt_info;

	/* render_model_section_render_leaves */
	tag_block section_render_leaves;
};

struct render_model_region
{
	c_old_string_id name;
	short old_node_map_bounds[2]; /* offset and size */

	/* render_model_permutation */
	tag_block permutations;
};

struct render_model_permutation
{
	c_old_string_id name;
	short section_indices[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
};

struct render_model_section
{
	short geometry_classification;
	word pad02;
	geometry_section_info section_info;
	short rigid_node_index;
#ifdef TAG_BUILD
	c_flags_no_init<e_render_model_section_flags, word, NUMBER_OF_RENDER_MODEL_SECTION_FLAGS> flags;
#else
	word pad2e;
#endif

	/* render_model_section_data */
	tag_block section_data;

	geometry_block_info block_info;
};

/* Loaded by the geometry cache. */
struct render_model_section_data
{
	geometry_section section;
#ifdef TAG_BUILD
	geometry_point_data point_data;
#else
	byte unknown44[32];
#endif

	/* byte: the index in the model of every node the section uses */
	tag_block node_map;

	long pad6c;
};

struct render_model_section_group
{
	word detail_level_flags;
	word pad02;

	/* render_model_compound_node */
	tag_block compound_nodes;
};

/* The last weight is what the others leave of 1. */
struct render_model_compound_node
{
	byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX - 1];
};

struct render_model_node
{
	c_old_string_id name;
	short parent_node_index;
	short first_child_node_index;
	short next_sibling_node_index;
	short import_node_index;
	real_point3d default_translation;
	real_quaternion default_rotation;
	real_matrix4x3 default_inverse_matrix;
	real distance_from_parent;
};

struct render_model_marker_group
{
	c_old_string_id name;

	/* render_model_marker */
	tag_block markers;
};

struct render_model_marker
{
	char region_index;
	char permutation_index;
	byte node_index;
	byte pad03;
	real_point3d translation;
	real_quaternion rotation;
	real scale;
};

struct render_model_section_render_leaves
{
	/* render_model_node_render_leaves */
	tag_block node_render_leaves;
};

struct render_model_node_render_leaves
{
	/* structure_leaf */
	tag_block leaves;

	/* structure_surface_reference */
	tag_block surface_references;
};

/* What precomputed radiance transfer needs. */
struct prt_info
{
	short m_sh_order;
	short number_of_clusters;
	short pca_vectors_per_cluster;
	short number_of_rays;
	short number_of_bounces;
	short subsurface_scattering_material_index;
	real length_scale;
	short number_of_lods_in_model;
	word pad12;

	/* prt_lod_info */
	tag_block lod_info;

	/* real */
	tag_block cluster_basis;

	/* real */
	tag_block raw_pca_data;

	/* rasterizer_vertex_buffer */
	tag_block vertex_buffers;

	geometry_block_info block_info;
};

struct prt_lod_info
{
	long cluster_offset;

	/* prt_section_info */
	tag_block section_info;
};

struct prt_section_info
{
	long section_index;
	long pca_data_offset;
};

/* ---------- prototypes */

render_model_section_data const *render_model_section_get_cached_section_data(render_model_section const *section);
void render_model_definition_get_node_orientation(render_model_definition const *definition, short node_index, real_orientation *output);
void render_model_flag_deterministic_nodes(long render_model_definition_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *flags);
void render_model_flag_sections_which_require_render_only_nodes(long render_model_definition_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *render_only_flags, c_static_flags<MAXIMUM_NODES_PER_MODEL> *section_flags);

/* ---------- inline code */

inline long render_model_get_rigid_node_index(long render_model_index, long section_index)
{
	long rigid_node_index = NONE;

	if (render_model_index != NONE)
	{
		render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
		if (render_model)
		{
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			match_assert("e:\\h2v\\main\\source\\models/render_model_definitions.h", 374, section);

			rigid_node_index = section->rigid_node_index;
		}
	}

	return rigid_node_index;
}

#endif // __RENDER_MODEL_DEFINITIONS_H__
