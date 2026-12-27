#ifndef __STRUCTURE_LIGHTMAP_DEFINITIONS_H__
#define __STRUCTURE_LIGHTMAP_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/geometry_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_structure_lightmap_geometry_bucket_incident_direction_bit = 0,
	_structure_lightmap_geometry_bucket_color_bit
};

#ifdef TAG_BUILD
/* structure_lightmap_lighting_environment.procedural_override */
enum
{
	_procedural_override_none = 0,
	_procedural_override_cie_clear_sky,
	_procedural_override_cie_partly_cloudy,
	_procedural_override_cie_cloudy,
	_procedural_override_directional_light,
	_procedural_override_cone_light,
	_procedural_override_sphere_light,
	_procedural_override_hemisphere_light
};
#endif

enum e_structure_lightmap_group_flags
{
	_structure_lightmap_group_unused_bit = 0,

	/* the structure bsp took over the geometry of the sections, see scenario_structure_bsp_load() */
	_structure_lightmap_group_geometry_moved_bit,
	k_number_of_structure_lightmap_group_flags
};

/* ---------- types */

struct structure_lightmap
{
#ifdef TAG_BUILD
	/* zero stands for the lightmapper's own value */
	real search_distance_lower_bound;
	real search_distance_upper_bound;
	real luminels_per_world_unit;
	real output_white_reference;
	real output_black_reference;
	real output_schlick_parameter;
	real diffuse_map_scale;
	real sun_scale;
	real sky_scale;
	real indirect_scale;
	real prt_scale;
	real surface_light_scale;
	real scenario_light_scale;
#else
	byte unknown0[52];
#endif
	real light_probe_interpolation_override;
	byte unknown38[72];
	tag_block groups;
#ifdef TAG_BUILD
	byte unknown8c[12];
	tag_block errors;                                /* error_report_category */
	byte unknowna4[104];
#endif
};

struct structure_lightmap_group
{
	short type;
	c_flags<e_structure_lightmap_group_flags, word, k_number_of_structure_lightmap_group_flags> flags;
	long structure_checksum;
	tag_block section_palettes;
	tag_block writable_palettes;
	tag_reference bitmap_group;
	tag_block clusters;                           /* lightmap_geometry_section */
	tag_block cluster_render_infos;
	tag_block poop_definitions;
	tag_block lighting_environments;
	tag_block geometry_buckets;
	tag_block instance_render_infos;
	tag_block instance_bucket_references;
	tag_block scenery_object_infos;
	tag_block scenery_object_bucket_references;
};

/* An element of structure_lightmap_group.scenery_object_infos. */
struct lightmap_scenery_object_info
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
#ifdef TAG_BUILD
	short procedural_override;
	word flags;
#else
	byte procedural_override;
	byte flags;
	byte unknownbe[2];
#endif
	real_vector3d procedural_parameter0;          /* mostly the color */
	real_vector4d procedural_parameter1;          /* mostly the direction, and the intensity or the radius */
};

#ifdef TAG_BUILD
/* An element of structure_lightmap_group.clusters and poop_definitions, in the tag programs. */
struct lightmap_geometry_section
{
	geometry_section_info section_info;
	geometry_block_info block_info;
	tag_block section_data;                       /* geometry_section */
};
#endif

struct structure_lightmap_section
{
#ifdef TAG_BUILD
	short type;
	word flags;

	/* of the render model, when it is one of an object */
	long section_index;

	long bitmap_index;
#else
	byte unknown0[12];
#endif
	tag_block palette_colors;
	byte unknown14[4];
	geometry_block_info block_info;
	tag_block section_data;
#ifdef TAG_BUILD
	/* only the second version of the block had fields for these */
	real white_reference;
	real black_reference;
	real schlick_parameter;
	tag_block parts;                              /* structure_lightmap_section_part */
#endif
};

struct structure_lightmap_section_data
{
#ifdef TAG_BUILD
	tag_block raw_indices;                        /* word: three for each triangle */
	tag_block raw_texcoords;                      /* real_point2d */
	tag_block raw_vertex_map;                     /* long: the vertices of the geometry that the added ones are copies of */
	tag_block raw_incident_radiosity;             /* unsigned long: compressed vectors */
	tag_block raw_fake_direct_illumination;       /* word */
	tag_block raw_vertex_colors;                  /* pixel32 */
#else
	byte unknown0[48];
#endif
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

struct lightmap_geometry_render_info
{
	short bitmap_index;
	char palette_index;
	byte unknown3;
};

struct lightmap_vertex_buffer_bucket
{
	word flags;
	word pad2;
	tag_block raw_vertices;
	geometry_block_info block_info;
	tag_block bucket_data;
};

struct lightmap_bucket_reference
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
