#ifndef __GEOMETRY_DEFINITIONS_NEW_H__
#define __GEOMETRY_DEFINITIONS_NEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_geometry_classification_world = 0,
	_geometry_classification_rigid,
	_geometry_classification_rigid_boned,
	_geometry_classification_skinned,
#ifdef TAG_BUILD
	_geometry_classification_unsupported_reimport,
#endif
	NUMBER_OF_GEOMETRY_CLASSIFICATIONS
};

enum
{
	_geometry_part_type_not_drawn = 0,
	_geometry_part_type_opaque_shadow_only,
	_geometry_part_type_opaque_shadow_casting,
	_geometry_part_type_opaque_non_shadowing,
	_geometry_part_type_transparent,
	_geometry_part_type_lightmap_only,
	NUMBER_OF_GEOMETRY_PART_TYPES
};

enum
{
	_geometry_material_property_lightmap_resolution = 0,
	_geometry_material_property_lightmap_power,
	_geometry_material_property_lightmap_half_life,
	_geometry_material_property_lightmap_diffuse_scale,
	NUMBER_OF_GEOMETRY_MATERIAL_PROPERTIES
};

enum
{
	MAXIMUM_NODES_PER_GEOMETRY_VERTEX = 4
};

enum e_geometry_compression_flags
{
	_geometry_compression_position_bit = 0,
	_geometry_compression_texcoord_bit,
	_geometry_compression_secondary_texcoord_bit,
	NUMBER_OF_GEOMETRY_COMPRESSION_FLAGS
};

#ifdef TAG_BUILD

enum
{
	_geometry_part_decalable_bit = 0,
	_geometry_part_new_part_types_bit,
	_geometry_part_dislikes_photons_bit,
	_geometry_part_override_triangle_list_bit,

	/* it has no name in the definition of the tag; this one is from what the lightmapper does with it */
	_geometry_part_ignored_by_lightmapper_bit,
	NUMBER_OF_GEOMETRY_PART_FLAGS
};

enum
{
	/* a shader pass of it needs the texture of the active camouflage */
	_geometry_material_runtime_uses_active_camo_bit = 0
};

enum
{
	MAXIMUM_PROPERTIES_PER_MATERIAL = 16,
	MAXIMUM_MATERIALS_PER_GEOMETRY = 1024,
	MAXIMUM_VERTICES_PER_GEOMETRY_SECTION = 32767,
	MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_SECTION = 512,
	MAXIMUM_STRIP_INDICES_PER_GEOMETRY_SECTION = 65535,
	MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION = 65535,
	MAXIMUM_EXPLICIT_EDGES_PER_GEOMETRY_SECTION = 65535,
	MAXIMUM_PARTS_PER_GEOMETRY_SECTION = 255,
	MAXIMUM_SUBPARTS_PER_SECTION = 32768,
	MAXIMUM_RIGID_POINT_GROUPS_PER_GEOMETRY_SECTION = MAXIMUM_VERTICES_PER_GEOMETRY_SECTION,
	MAXIMUM_RIGID_PLANE_GROUPS_PER_GEOMETRY_SECTION = 65280,
	MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_POINT_DATA = 1048544,
	MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_ISQ_PLANE_DATA = 2097120
};

enum
{
	_geometry_section_has_lightmap_texcoords_bit = 0,
	_geometry_section_has_lightmap_incident_radiosity_bit,
	_geometry_section_has_lightmap_colors_bit,
	_geometry_section_has_lightmap_prt_bit,
	NUMBER_OF_GEOMETRY_SECTION_LIGHTING_FLAGS
};

#endif

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct rasterizer_vertex_buffer;
struct rasterizer_vertex_declaration;
#endif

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
	long imported_material_index;
	char breakable_surface_index;
#ifdef TAG_BUILD
	byte pad;
	word runtime_flags;
#else
	byte pad[3];
#endif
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
	word opaque_point_count;
	word opaque_vertex_count;
	word opaque_part_count;
	char opaque_maximum_nodes_per_vertex;
	char transparent_maximum_nodes_per_vertex;
	word shadow_casting_rigid_triangle_count;
	word geometry_classification_OLD;
	word geometry_compression_flags;

	/* geometry_compression_info */
	tag_block compression_info;

	byte hardware_node_count;
	byte node_map_size;
	word software_plane_count;
	word total_subpart_count;
	word section_lighting_flags;
};

struct geometry_part
{
	word type;
	word flags;
	short material_index;
	word indices_start_index;
	word indices_length;
	short first_subpart_index;
	short subpart_count;
	char maximum_nodes_per_vertex;
	char contributing_compound_node_count;
	real_point3d position;
	byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX - 1];
	real lod_mipmap_magic_number;
	real_rectangle3d bounds;
};

struct geometry_subpart
{
	word indices_start_index;
	word indices_length;
	word visibility_bounds_index;
	word part_index;
};

struct geometry_visibility
{
	real_point3d position;
	real radius;
	byte node_index;
	byte pad[3];
};

#ifdef TAG_BUILD

struct geometry_point
{
	real_point3d position;
	long node_indices_OLD[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	long node_indices_NEW[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	long use_new_node_indices;
	long adjusted_compound_node_index;
};

/* What the importer has before there are vertex buffers. */
struct geometry_vertex
{
	geometry_point point;
	real_point2d texcoord;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_vector3d anisotropic_binormal;
	real_point2d secondary_texcoord;
	real primary_lightmap_color[3];
	real_point2d primary_lightmap_texcoord;
	real_vector3d primary_lightmap_incident_direction;
	byte unknownA4[0x20];
};

#else

struct geometry_raw_vertex
{
	real_point3d position;
	byte unknownC[0xB8];
};

#endif

/* The lowest and the highest vertex that a part or subpart uses. The names of this structure and the next are ours. */
struct geometry_index_range
{
	long first_vertex_index;
	long last_vertex_index;
};

struct geometry_section_index_buffer
{
	long hardware_index_buffer;
	geometry_index_range *part_ranges;
	geometry_index_range *subpart_ranges;
};

struct geometry_section
{
	/* geometry_part */
	tag_block parts;

	/* geometry_subpart */
	tag_block subparts;

	/* geometry_visibility */
	tag_block visibility_bounds;

	/* geometry_vertex */
	tag_block raw_vertices;

	/* word */
	tag_block indices;

	tag_data visibility_mopp_code;

	/* word: the order and the reorder element of every subpart, and then of every part. */
	tag_block mopp_reorder_table;

	/* rasterizer_vertex_buffer */
	tag_block vertex_buffers;

	/* only on the PC */
	geometry_section_index_buffer *index_buffer;
};

#ifdef TAG_BUILD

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
	/* true: the tag already has its geometry block, which only has to be verified. May be NULL. */
	bool (*geometry_is_prebuilt)(void);
	bool (*vertex_buffer_new)(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long tag_index);
	void (*vertex_buffer_delete)(rasterizer_vertex_buffer *vertex_buffer);
	bool (*vertex_buffer_lock)(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size);
	bool (*vertex_buffer_unlock)(rasterizer_vertex_buffer *vertex_buffer);
};
#endif

union real_rgb_color;

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition global_geometry_section_raw_vertex_block;
extern tag_block_definition global_geometry_section_vertex_buffer_block;
extern tag_block_definition global_geometry_section_strip_index_block;
extern tag_block_definition global_geometry_material_block;
extern tag_block_definition global_geometry_part_block_new;
extern tag_block_definition global_geometry_compression_info_block;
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
real geometry_postprocess_analyze_uv_space_per_world_unit(real *uv_space_per_world_unit_list, long list_size);
bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
void geometry_section_move(geometry_section *destination, geometry_section *source);
void geometry_delete(geometry_section *geometry);
#endif
void geometry_section_index_buffer_new(geometry_section *geometry);
void geometry_section_index_buffer_delete(geometry_section_index_buffer **index_buffer);

long geometry_classification_get_max_nodes_per_vertex(long classification);
bool geometry_classification_is_software_skinned(long classification);
bool geometry_classification_is_hardware_skinned(long classification);
bool geometry_part_type_is_opaque(long part_type);
bool geometry_part_type_is_shadow_casting(long part_type);
bool geometry_part_type_is_shadow_only(long part_type);
bool geometry_part_type_is_renderable(long part_type);
bool geometry_part_type_is_transparent(long part_type);
long geometry_material_get_diffuse_map_index(geometry_material const *material);
long geometry_material_get_lightmap_alphatest_map_index(geometry_material const *material);
long geometry_material_get_lightmap_translucent_map_index(geometry_material const *material);
void geometry_material_get_lightmap_translucent_color(geometry_material const *material, real_rgb_color *color);
real geometry_material_get_lightmap_translucent_alpha(geometry_material const *material);
long geometry_material_get_lightmap_emissive_map_index(geometry_material const *material);
void geometry_material_get_lightmap_emissive_color(geometry_material const *material, real_rgb_color *color);
real geometry_material_get_lightmap_emissive_power(geometry_material const *material);
real geometry_material_get_lightmap_resolution_scale(geometry_material const *material);
real geometry_material_get_lightmap_half_life(geometry_material const *material);
real geometry_material_get_lightmap_diffuse_scale(geometry_material const *material);
real geometry_material_get_lightmap_foliage_scale(geometry_material const *material);
geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type);
bool geometry_section_has_subpart_mopp(geometry_section *geometry_section);
bool geometry_section_has_part_mopp(geometry_section *geometry_section);
word *geometry_section_get_mopp_subpart_order_element(geometry_section *geometry_section, short reorder_element_index);
word *geometry_section_get_mopp_subpart_reorder_element(geometry_section *geometry_section, short reorder_element_index);
word *geometry_section_get_mopp_part_order_element(geometry_section *geometry_section, short reorder_element_index);
word *geometry_section_get_mopp_part_reorder_element(geometry_section *geometry_section, short reorder_element_index);

#endif // __GEOMETRY_DEFINITIONS_NEW_H__
