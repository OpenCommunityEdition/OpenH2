#ifndef __RENDER_MODEL_DEFINITIONS_H__
#define __RENDER_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/geometry_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math_types.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_NODES_PER_MODEL = 255,
	MAXIMUM_REGIONS_PER_MODEL = 16,
	MAXIMUM_PERMUTATIONS_PER_MODEL_REGION = 32,
	MAXIMUM_SECTIONS_PER_RENDER_MODEL = 3072,
	MAXIMUM_NODES_PER_RENDER_MODEL_SECTION = 36,
	MAXIMUM_DSQ_VERTICES_PER_RENDER_MODEL_SECTION = 65536,
	MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_MODEL_SECTION = 262144,
	MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_MODEL_SECTION = 65536,
	MAXIMUM_MARKER_GROUPS_PER_RENDER_MODEL = 4096,
	MAXIMUM_MARKERS_PER_RENDER_MODEL_MARKER_GROUP = 256,
	NUMBER_OF_GEOMETRY_DETAIL_LEVELS = 6
};

enum
{
	_render_model_unused_bit = 0,
	_render_model_force_carmack_reverse_bit,
	NUMBER_OF_RENDER_MODEL_FLAGS
};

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
	word pad22;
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
	word pad76;
	unsigned long node_list_checksum;

	/* render_model_node */
	tag_block nodes;

	/* byte: empty since each section has its own */
	tag_block node_map;

	/* render_model_marker_group */
	tag_block marker_groups;

	/* geometry_material */
	tag_block materials;

	/* error_report_category */
	tag_block errors;
	byte padb8[4];
};

struct render_model_region
{
	c_old_string_id name;
	short node_map_offset_OLD;
	word node_map_size_OLD;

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
	word pad2e;

	/* render_model_section_data */
	tag_block section_data;

	geometry_block_info block_info;
};

/* What the stencil shadows are built from, with the edges that the sections of other regions also have. */
struct render_model_shadow_info :
	geometry_isq_info
{
	/* render_model_forward_shared_edge */
	tag_block forward_shared_edges;

	/* render_model_shared_edge_group */
	tag_block forward_shared_edge_groups;

	/* render_model_backward_shared_edge */
	tag_block backward_shared_edges;

	/* render_model_shared_edge_group */
	tag_block backward_shared_edge_groups;
};

/* The same for shadows from the silhouette. */
struct render_model_dsq_info
{
	/* render_model_dsq_raw_vertex */
	tag_block raw_vertices;

	/* word */
	tag_block strip_indices;

	/* render_model_dsq_silhouette_quad */
	tag_block silhouette_quads;

	word carmack_silhouette_quad_count;
	word pad26;
};

/* Loaded by the geometry cache. */
struct render_model_section_data
{
	geometry_section geometry;
	geometry_point_data point_data;

	/* byte: the index in the model of every node the section uses */
	tag_block node_map;

	render_model_shadow_info shadow_info;
	render_model_dsq_info dsq_info;

	void *runtime_dx8_index_buffer;
};

/* An edge that the section of another region also has. */
struct render_model_forward_shared_edge
{
	word triangle_index;
};

struct render_model_backward_shared_edge
{
	word vertex_indices[2];
	word triangle_index;
};

struct render_model_shared_edge_group
{
	word first_shared_edge_index;
	word shared_edge_count;
	byte pad04;
	byte adjacent_region_index;
	byte pad06;
	byte section_set_index;
};

struct render_model_dsq_raw_vertex
{
	real_point3d position;
	real_plane3d plane;
	long node_index;
};

struct render_model_dsq_silhouette_quad
{
	word vertex_indices[4];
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
	word import_node_index;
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
};

/* ---------- prototypes */

render_model_section_data const *render_model_section_get_cached_section_data(render_model_section const *section);

#endif // __RENDER_MODEL_DEFINITIONS_H__
