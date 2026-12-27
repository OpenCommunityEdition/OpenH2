#ifndef __GEOMETRY_DEFINITIONS_NEW_H__
#define __GEOMETRY_DEFINITIONS_NEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION = 16384,
	MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION = 512
};

enum
{
	_geometry_classification_world = 0,
	_geometry_classification_rigid,
	_geometry_classification_rigid_boned,
	_geometry_classification_skinned,
	_geometry_classification_unsupported_reimport,
	NUMBER_OF_GEOMETRY_CLASSIFICATIONS
};

enum
{
	_geometry_part_type_not_drawn = 0,
	_geometry_part_type_opaque_shadow_only,
	_geometry_part_type_opaque_shadow_casting,
	_geometry_part_type_opaque_non_shadowing,
	_geometry_part_type_transparent,
	NUMBER_OF_GEOMETRY_PART_TYPES
};

enum
{
	_geometry_material_property_lightmap_resolution = 0,
	NUMBER_OF_GEOMETRY_MATERIAL_PROPERTIES
};

enum
{
	_geometry_subclassification_opaque_default = 0,
	_geometry_subclassification_opaque_faceted,
	_geometry_subclassification_transparent_default,
	_geometry_subclassification_transparent_normal,
	_geometry_subclassification_transparent_tangent_space,

	NUMBER_OF_GEOMETRY_SUBCLASSIFICATIONS
};

enum
{
	_geometry_vertex_buffer_position = 0,
	_geometry_vertex_buffer_texcoord,
	_geometry_vertex_buffer_tangent_space,

	NUMBER_OF_GEOMETRY_VERTEX_BUFFERS
};

enum
{
	_geometry_auxiliary_vertex_buffer_index_anisotropic_binormal = 0,
	_geometry_auxiliary_vertex_buffer_index_secondary_texcoord,

	NUMBER_OF_GEOMETRY_AUXILIARY_VERTEX_BUFFERS,

	_geometry_auxiliary_vertex_buffer_index_transparent_texcoord = 0
};

enum e_geometry_compression_flags
{
	_geometry_compression_position_bit = 0,
	_geometry_compression_texcoord_bit,
	_geometry_compression_secondary_texcoord_bit,
	NUMBER_OF_GEOMETRY_COMPRESSION_FLAGS
};

enum
{
	_geometry_part_decalable_bit = 0,
	_geometry_part_new_part_types_bit,
	NUMBER_OF_GEOMETRY_PART_FLAGS
};

enum
{
	_geometry_part_uses_position_software_transformed_bit = 0,
	_geometry_part_uses_texcoord_bit,
	_geometry_part_uses_normal_bit,
	_geometry_part_uses_binormal_tangent_bit,
	_geometry_part_uses_anisotropic_binormal_bit,
	_geometry_part_uses_secondary_texcoord_bit,
	NUMBER_OF_GEOMETRY_PART_VERTEX_USAGE_FLAGS
};

enum
{
	_geometry_isq_info_compressed_planes_bit = 0,
	_geometry_isq_info_swizzled_planes_bit,
	NUMBER_OF_GEOMETRY_ISQ_INFO_FLAGS
};

enum
{
	MAXIMUM_NODES_PER_GEOMETRY_VERTEX = 4,
	MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT = 4,
	MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_PART = 6,
	MAXIMUM_PROPERTIES_PER_MATERIAL = 16,
	MAXIMUM_MATERIALS_PER_GEOMETRY = 1024,
	MAXIMUM_VERTICES_PER_GEOMETRY_SECTION = 16383,
	MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_SECTION = 512,
	MAXIMUM_STRIP_INDICES_PER_GEOMETRY_SECTION = SHORT_MAX,
	MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION = SHORT_MAX,
	MAXIMUM_EXPLICIT_EDGES_PER_GEOMETRY_SECTION = SHORT_MAX,
	MAXIMUM_PARTS_PER_GEOMETRY_SECTION = 255,
	MAXIMUM_RIGID_POINT_GROUPS_PER_GEOMETRY_SECTION = MAXIMUM_VERTICES_PER_GEOMETRY_SECTION,
	MAXIMUM_RIGID_PLANE_GROUPS_PER_GEOMETRY_SECTION = MAXIMUM_PARTS_PER_GEOMETRY_SECTION * 256,
	MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_POINT_DATA = MAXIMUM_VERTICES_PER_GEOMETRY_SECTION * 32,
	MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_ISQ_PLANE_DATA = MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION * 32
};

/* ---------- forward declarations */

struct structure_lightmap_section;
struct structure_lightmap_section_data;
union real_rgb_color;

/* ---------- types */

struct geometry_material_property
{
	word type;
	short integer_value;
	real real_value;
};

struct geometry_material
{
	tag_reference old_shader;
	tag_reference shader;
	tag_block properties;
	real uv_space_per_world_unit_magic_number;
};

struct geometry_compression_info
{
	real_rectangle3d position_bounds;
	real_rectangle2d texcoord_bounds;
	real_rectangle2d secondary_texcoord_bounds;
};

struct geometry_section_info
{
	word total_vertex_count;
	word total_triangle_count;
	word total_part_count;
	word shadow_casting_triangle_count;
	word shadow_casting_part_count;
	word opaque_point_count_OLD;
	word opaque_vertex_count_OLD;
	word opaque_part_count;
	byte opaque_maximum_nodes_per_vertex;
	byte transparent_maximum_nodes_per_vertex;
	word shadow_casting_rigid_triangle_count_OLD;
	word geometry_classification_OLD;
	word geometry_compression_flags;

	/* geometry_compression_info */
	tag_block compression_info;

	byte hardware_node_count;
	byte node_map_size;
	word software_plane_count;
};

struct geometry_part
{
	word type;
	word flags;
	short material_index;
	word geometry_subclassification;
	word strip_start_index;
	word indices_length;
	word first_strip_segment_index;
	word strip_segment_count;
	word first_vertex_index;
	word vertex_count;
	word first_triangle_index;
	word triangle_count;
	byte maximum_nodes_per_vertex;
	byte pad19;
	word vertex_usage_flags;

	/* in the vertex buffers of the section */
	word vertex_buffer_indices[MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_PART];
	byte vertex_buffer_count;
	byte pad29[3];

	/* the centroid */
	real_point3d position;
	byte node_indices[4];
	real node_weights[3];

	real uv_space_per_world_unit_magic_number;
	real_rectangle3d bounds;
};

struct geometry_point
{
	real_point3d position;
	long node_indices_OLD[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];
	real node_weights[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];
	long node_indices_NEW[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];
	long use_new_node_indices;
	long adjusted_compound_node_index;
};

/* What the importer has before there are vertex buffers. */
struct geometry_vertex :
	geometry_point
{
	real_point2d texcoord;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_vector3d anisotropic_binormal;
	real_point2d secondary_texcoord;
	byte pad84[0x40];
};

struct geometry_section
{
	/* geometry_vertex */
	tag_block raw_vertices;

	/* of the opaque parts */
	rasterizer_vertex_buffer vertex_buffers_OLD[NUMBER_OF_GEOMETRY_VERTEX_BUFFERS];

	rasterizer_vertex_buffer transparent_position_vertex_buffer;

	/* rasterizer_vertex_buffer: what a transparent part needs besides */
	tag_block vertex_buffers;

	/* word */
	tag_block strip_indices;

	/* geometry_part */
	tag_block parts;

	rasterizer_vertex_buffer lightmap_texcoord_vertex_buffer;
	rasterizer_vertex_buffer incident_radiosity_vertex_buffer;
	rasterizer_vertex_buffer fake_direct_illumination_vertex_buffer;
};

/* The points that follow one node. The points of a group without a node have their node indices and weights in the point data. */
struct geometry_rigid_point_group
{
	byte rigid_node_index;
	byte nodes_per_point;
	word point_count;
};

/* The positions of the opaque vertices without duplicates, for skinning in software. */
struct geometry_point_data
{
	/* geometry_point */
	tag_block raw_points;

	tag_data runtime_point_data;

	/* geometry_rigid_point_group */
	tag_block rigid_point_groups;

	/* word: the point of each vertex */
	tag_block vertex_point_indices;
};

/* The planes of triangles that follow one node. The planes of a group without a node are computed after skinning. */
struct geometry_rigid_plane_group
{
	byte rigid_node_index;
	byte part_index;
	word triangle_count;
};

struct geometry_explicit_edge
{
	word vertex_indices[2];
	word triangle_indices[2];
};

/* What the stencil shadows are built from. */
struct geometry_isq_info
{
	word flags;
	word pad;

	/* real_plane3d */
	tag_block raw_planes;

	/* real_plane3d, four at a time turned into real_vector4d if the planes are swizzled */
	tag_data runtime_plane_data;

	/* geometry_rigid_plane_group */
	tag_block rigid_plane_groups;

	byte pad30[0x20];

	/* geometry_explicit_edge */
	tag_block explicit_edges;
};

/* How the postprocessing makes the vertex buffers: for the rasterizer, or for a cache file. */
struct geometry_vertex_buffer_interface
{
	bool (*vertex_buffer_new)(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long tag_index);
	void (*vertex_buffer_delete)(rasterizer_vertex_buffer *vertex_buffer);
	bool (*vertex_buffer_lock)(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size);
	bool (*vertex_buffer_unlock)(rasterizer_vertex_buffer *vertex_buffer);
};

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition global_geometry_classification_enum_definition;
extern tag_block_definition global_geometry_compression_info_block;
extern tag_block_definition global_geometry_material_block;
extern tag_block_definition global_geometry_section_raw_vertex_block;
extern tag_block_definition global_geometry_block_resource_block;
extern tag_struct_definition global_geometry_section_struct;
extern tag_struct_definition global_geometry_section_info_struct;
extern tag_struct_definition global_geometry_point_data_struct;
extern tag_struct_definition global_geometry_isq_info_struct;
extern tag_struct_definition global_geometry_block_info_struct;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
geometry_vertex_buffer_interface const *geometry_vertex_buffer_interface_set(geometry_vertex_buffer_interface const *vertex_buffer_interface);
geometry_vertex_buffer_interface const *geometry_vertex_buffer_interface_get(void);
bool geometry_postprocess_check_material_transparency(long tag_index, geometry_section const *geometry, tag_block *materials);
void geometry_postprocess_materials(long tag_index, tag_block *materials);
bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_point_data *point_data, geometry_isq_info *isq_info, geometry_section_info const *section_info, structure_lightmap_section const *lightmap_section);
bool lightmap_section_postprocess(long tag_index, structure_lightmap_section *section, structure_lightmap_section_data *section_data);
void geometry_section_initialize(geometry_section *geometry);
void geometry_delete(geometry_section *geometry);
#endif

long geometry_classification_get_max_nodes_per_vertex(long classification);
bool geometry_classification_is_software_skinned(long classification);
bool geometry_classification_is_hardware_skinned(long classification);
bool geometry_part_type_is_opaque(long part_type);
bool geometry_part_type_is_shadow_casting(long part_type);
bool geometry_part_type_is_shadow_only(long part_type);
bool geometry_part_type_is_transparent(long part_type);
long geometry_material_get_diffuse_map_index(geometry_material const *material);
long geometry_material_get_lightmap_emissive_map_index(geometry_material const *material);
void geometry_material_get_lightmap_emissive_color(geometry_material const *material, real_rgb_color *color);
real geometry_material_get_lightmap_emissive_power(geometry_material const *material);
real geometry_material_get_lightmap_resolution_scale(geometry_material const *material);
geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type);

#endif // __GEOMETRY_DEFINITIONS_NEW_H__
