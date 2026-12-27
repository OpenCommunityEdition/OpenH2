#ifndef __STRUCTURE_LIGHTMAP_DEFINITIONS_H__
#define __STRUCTURE_LIGHTMAP_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/geometry_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_structure_lightmap_geometry_bucket_incident_direction_bit = 0,
	_structure_lightmap_geometry_bucket_color_bit
};

/* ---------- types */

struct structure_lightmap
{
	byte unknown0[52];
	real light_probe_interpolation_override;
	byte unknown38[72];
	tag_block groups;
};

struct structure_lightmap_group
{
	short type;
	word flags;
	long structure_checksum;
	tag_block section_palettes;
	byte unknown10[8];
	tag_reference bitmap_group;
	tag_block clusters;
	tag_block cluster_render_infos;
	byte unknown30[8];
	tag_block lighting_environments;
	tag_block geometry_buckets;
	tag_block instance_render_infos;
	tag_block instance_bucket_references;
	tag_block scenery_object_infos;
	tag_block scenery_object_bucket_references;
};

/* An element of structure_lightmap_group.scenery_object_infos. */
struct structure_lightmap_scenery_object_info
{
	c_object_identifier object_identifier;
	long render_model_checksum;
};

/* A light probe: incident light as spherical harmonics of order 3. */
struct structure_lightmap_lighting_environment
{
	real_point3d sample_point;
	real red_coefficients[9];
	real green_coefficients[9];
	real blue_coefficients[9];
	real_vector3d mean_incoming_light_direction;
	real_point3d incoming_light_intensity;
	long specular_bitmap_index;
	real_vector3d rotation_axis;
	real rotation_speed;
	real_vector3d bump_direction;
	real_rgb_color color_tint;
	byte procedural_override;
	byte flags;
	byte unknownbe[2];
	real procedural_parameters0[4];
	real procedural_parameters1[3];
};

struct structure_lightmap_section
{
	byte unknown0[24];
	geometry_block_info block_info;
	tag_block section_data;
};

struct structure_lightmap_section_data
{
	byte unknown0[48];
	rasterizer_vertex_buffer texcoord_vertex_buffer;
	rasterizer_vertex_buffer incident_radiosity_vertex_buffer;
	rasterizer_vertex_buffer lightmap_color_vertex_buffer;
};

struct structure_lightmap_cluster_part
{
	word strip_length;
	byte unknown2[6];
};

struct structure_lightmap_cluster_info
{
	byte unknown0[4];
	char part_count;
	byte unknown5;
	word total_vertex_count;
	real_rectangle3d bounds;
	tag_block parts;
};

struct structure_lightmap_render_info
{
	short bitmap_index;
	char palette_index;
	byte unknown3;
};

struct structure_lightmap_geometry_bucket
{
	word flags;
	byte unknown2[10];
	geometry_block_info block_info;
	tag_block bucket_data;
};

struct structure_lightmap_bucket_reference
{
	word flags;
	word bucket_index;
	tag_block section_offsets;
};

/* ---------- forward declarations */

struct structure_cluster;

/* ---------- prototypes */

bool structure_lightmap_section_data_available(structure_lightmap_section const *section);
structure_lightmap_section_data const *structure_lightmap_section_get_cached_data(structure_lightmap_section const *section);
void structure_lightmap_test_expose(real, real, real);
bool runtime_lightmap_cluster_is_valid(structure_lightmap_group const *group, long cluster_index);
bool lightmap_cluster_validate(structure_cluster const *cluster, structure_lightmap_section const *section, structure_lightmap_cluster_info const *cluster_info);
void structure_lightmap_prepare_for_matching(long structure_bsp_index, long lightmap_index, structure_lightmap_group *group);
void structure_lightmap_finish_matching(long structure_bsp_index, long lightmap_index, structure_lightmap_group *group);
unsigned long generate_strip_crc(word *strip_indices, long strip_index_count);

/* ---------- globals */

extern bool lightmap_pointsample;

#endif // __STRUCTURE_LIGHTMAP_DEFINITIONS_H__
