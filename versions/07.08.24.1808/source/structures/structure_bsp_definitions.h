#ifndef __STRUCTURE_BSP_DEFINITIONS_H__
#define __STRUCTURE_BSP_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/geometry_cache.h"
#include "game/materials.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_cluster_portal_bit
{
	_cluster_portal_ai_deafening_bit = 0,
	_cluster_portal_one_way_bit,
	_cluster_portal_door_bit,
	_cluster_portal_no_way_bit,
	_cluster_portal_one_way_reversed_bit,
	_cluster_portal_blocks_sound_bit,
	NUMBER_OF_CLUSTER_PORTAL_FLAGS
};

enum
{
	_structure_cluster_pvs_affected_by_one_way_portal_bit = 0,
	_structure_cluster_pvs_affected_by_door_portal_bit,
	_structure_cluster_postprocessed_geometry_bit,
	_structure_cluster_is_the_sky_bit,
	k_number_of_structure_cluster_flags
};

#ifdef TAG_BUILD
/* s_structure_fog_plane.flags */
enum
{
	_structure_fog_plane_extend_infinitely_while_visible_bit = 0,
	_structure_fog_plane_do_not_floodfill_bit,
	_structure_fog_plane_aggressive_floodfill_bit,
	k_number_of_structure_fog_plane_flags
};
#endif

enum
{
	_structure_cluster_debug_info_error_multiple_fog_plane_bit = 0,
	_structure_cluster_debug_info_error_fog_zone_collision_bit,
	_structure_cluster_debug_info_error_fog_zone_immersion_bit,
	k_structure_cluster_debug_info_error_flag_count
};

enum
{
	_structure_cluster_debug_info_warning_multiple_visible_fog_plane_bit = 0,
	_structure_cluster_debug_info_warning_visible_fog_plane_omission_bit,
	_structure_cluster_debug_info_warning_fog_plane_missed_bit,
	k_structure_cluster_debug_info_warning_flag_count
};

enum
{
	MAXIMUM_CLUSTERS_PER_STRUCTURE = 512,
	MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE = 512,
	MAXIMUM_VERTICES_PER_CLUSTER_PORTAL = 128
};

/* A cluster's planar_fog_designator is an index into the planar fog palette of the scenario, or into the fog planes of the
   structure if this is set. */
enum
{
	k_planar_fog_designator_index_mask = 0x7F,
	k_planar_fog_designator_fog_plane_flag = 0x80
};

/* The portal designators of a sound cluster. The flag is the side of the portal that is outside. */
enum
{
	k_sound_portal_designator_index_mask = 0x7FFF,
	k_sound_portal_designator_exterior_flag = 0x8000
};

enum
{
	MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE = 32
};

enum
{
	k_maximum_instance_geometry_instances_per_structure_bsp = 1024
};

enum e_structure_background_sound_scale_flags
{
	_structure_background_sound_override_scale_bit = 0,
	_structure_background_sound_use_adjacent_cluster_as_portal_scale_bit,
	_structure_background_sound_use_adjacent_cluster_as_external_scale_bit,
	_structure_background_sound_scale_with_weather_intensity_bit,
	k_number_of_structure_background_sound_scale_flags
};

/* structure_instanced_geometry_instance.lightmapping_policy */
enum
{
	_instanced_geometry_lightmapping_policy_per_pixel = 0,
	_instanced_geometry_lightmapping_policy_per_vertex
};

enum
{
	_structure_debug_info_render_line_type_fog_plane_boundary_edge = 0,
	_structure_debug_info_render_line_type_fog_plane_internal_edge,
	_structure_debug_info_render_line_type_fog_zone_floodfill,
	_structure_debug_info_render_line_type_fog_zone_cluster_centroid,
	_structure_debug_info_render_line_type_fog_zone_cluster_geometry,
	_structure_debug_info_render_line_type_fog_zone_portal_centroid,
	_structure_debug_info_render_line_type_fog_zone_portal_geometry,
	k_structure_debug_info_render_line_type_count
};

enum
{
	MAXIMUM_FOG_PLANES_PER_STRUCTURE = 127
};

/* ---------- types */

struct s_structure_physics
{
	tag_data mopp_code;
	real pad;
	real_point3d structure_bounds_min;
	real_point3d structure_bounds_max;
	tag_data breakable_surface_mopp_code;
	tag_block breakable_surface_key_table;
};

struct leaf_map
{
	long unused;
	tag_block leaves;
	tag_block connections;
};

struct structure_bsp
{
	tag_block import_info;
	long import_info_checksum;
	tag_block collision_materials;
	tag_block collision_bsp;
	real vehicle_floor;
	real vehicle_ceiling;
	tag_block nodes;
	tag_block leaves;
	real_rectangle3d world_bounds;
	tag_block surface_references;
	tag_data cluster_pvs_data;
	tag_block cluster_portals;
	tag_block fog_planes;
	long fog_unused[6];
	tag_block weather_palette;
	tag_block weather_polyhedra;
	tag_block detail_object_data;
	tag_block clusters;
	tag_block materials;
	tag_block structure_sky_to_owner_cluster_lookup;
	tag_block conveyor_surfaces;
	tag_block breakable_surfaces;
	tag_block pathfinding_data;
	tag_block pathfinding_edges;
	tag_block background_sound_palette;
	tag_block sound_environment_palette;
	tag_data sound_cluster_data;
#ifdef TAG_BUILD
	tag_block markers;                            /* structure_marker */
#else
	tag_block markers;
#endif
	tag_block runtime_decals;
	tag_block environment_object_palette;
	tag_block environment_objects;
	tag_block lightmaps;
	struct leaf_map leaf_map;
	tag_block errors;
	tag_block precomputed_lighting;
	tag_block instanced_geometry_definitions;
	tag_block instanced_geometry_instances;
	tag_block ambience_sound_clusters;
	tag_block reverb_sound_clusters;
	tag_block transparent_planes;
	byte unknown160[96];
	real vehicle_spherical_limit_radius;
	real_point3d vehicle_spherical_limit_center;
	tag_block debug_info;
	tag_reference decorators;
	s_structure_physics structure_physics;
	tag_block water_definitions;
	tag_block portal_device_mapping;
	tag_block audibility;
	tag_block object_fake_lightprobes;
	tag_block decorator_placement;
};

struct structure_collision_material
{
	tag_reference old_shader;
	c_global_material_type runtime_global_material_type;
	short conveyor_surface_index;
	tag_reference shader;
};

struct structure_leaf
{
	short cluster_index;
	short surface_reference_count;
	long first_surface_reference_index;
};

struct structure_surface_reference
{
	word strip_index;
	word lightmap_triangle_index;
	long bsp3d_node_index;
};

struct cluster_portal
{
	c_static_array<short, 2> cluster_indices;
	long plane_index;
	real_point3d centroid;
	real bounding_radius;
	unsigned long flags;
	tag_block vertices;
};

struct s_structure_fog_plane
{
	short scenario_planar_fog_index;
	c_global_material_type runtime_global_material_type;
	real_plane3d plane;
	word flags;
	short priority;
};

struct structure_weather_palette_entry
{
	char name[32];
	tag_reference weather_system;
	byte unknown28[36];
	tag_reference wind;
	real_vector3d wind_direction;
	real wind_magnitude;
	byte unknown64[4];
	char wind_scale_function_name[32];
};

struct structure_conveyor_surface
{
	real_vector3d u;
	real_vector3d v;
};

struct structure_background_sound_palette_entry
{
	char name[32];
	tag_reference background_sound;
	tag_reference active_cluster_sound;
	long unused1[5];
	real cutoff_distance;
	unsigned long scale_flags;
	real interior_scale;
	real portal_scale;
	real exterior_scale;
	real interpolation_time;
	long unused2[2];
};

struct structure_sound_environment_palette_entry
{
	char name[32];
	tag_reference sound_environment;
	real cutoff_distance;
	real interpolation_time;
	byte unknown30[24];
};

/* The clusters that share a background sound or a sound environment, and the portals around them. */
struct s_structure_sound_cluster
{
	short palette_index;
	word pad;
	tag_block portal_designators;
	tag_block interior_cluster_indices;
};

struct structure_runtime_decal
{
	real_point3d position;
	byte palette_index;
	byte unused;
	char yaw;
	char pitch;
};

struct s_transparent_plane
{
	short section_index;
	short instanced_geometry:1;
	short part_index:15;
	real_plane3d plane;
};

struct structure_cluster
{
	geometry_section_info section_info;
	geometry_block_info block_info;
	tag_block cluster_data;
	real_rectangle3d bounds;
	char scenario_sky_palette_index;
	char media_index;
	char scenario_visible_sky_index;
	char scenario_atmospheric_fog_index;
	char planar_fog_designator;
	char visible_fog_plane_index;
	short background_sound_palette_index;
	short sound_environment_palette_index;
	short weather_palette_index;
	short ambience_sound_cluster_index;
	short reverb_sound_cluster_index;
	short first_runtime_decal_index;
	word runtime_decal_count;
	word flags;
	word pad;
	tag_block predicted_resources;
	tag_block portal_indices;
	long checksum_from_structure;
	tag_block instanced_geometry_indices;
	tag_block index_reorder_table;
	tag_data collision_mopp_code;
};

/* Loaded by the geometry cache. */
struct structure_cluster_data
{
	geometry_section section;
};

struct structure_instanced_geometry_definition
{
	geometry_section_info section_info;
	geometry_block_info block_info;
	tag_block render_data;
	tag_block index_reorder_table;
	long geometry_checksum;
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	struct collision_bsp bsp;
	tag_block bsp_physics;
	tag_block render_leaves;
	tag_block surface_references;
};

struct structure_instanced_geometry_instance
{
	real_matrix4x3 world_transform;
	short definition_block_index;
	word flags;
	short runtime_subcluster_render_first_bitvector_index;
	short runtime_magic_render_number;
	real_point3d world_bounding_sphere_center;
	real world_bounding_sphere_radius;
	long transform_checksum;
	string_id name;
	short pathfinding_policy;
	short lightmapping_policy;
};

#ifdef TAG_BUILD
struct structure_marker
{
	char name[32];
	real_quaternion rotation;
	real_point3d position;
};

struct structure_environment_object_palette_entry
{
	tag_reference definition;
	tag_reference model;
	unsigned long runtime_object_type_flags;
};

struct structure_environment_object
{
	char name[32];
	real_quaternion rotation;
	real_point3d position;
	short palette_index;
	word pad;
	long unique_id;
	unsigned long exported_object_type;
	char scenario_object_name[32];
};
#endif

struct structure_weather_polyhedron
{
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	tag_block planes;
};

struct s_structure_debug_info_render_line
{
	short type;
	short code;
	short pad_thai;
	word pad;
	c_static_array<real_point3d, 2> points;
};

struct s_structure_cluster_debug_info
{
	word error_flags;
	word warning_flags;
	long unused[7];
	tag_block render_lines;
	tag_block fog_plane_indices;
	tag_block visible_fog_plane_indices;
	tag_block visible_fog_plane_omission_cluster_indices;
	tag_block containing_fog_zone_indices;
};

struct s_structure_fog_plane_debug_info
{
	long fog_zone_index;
	long unused[6];
	long connected_plane_designator;
	tag_block render_lines;
	tag_block intersected_cluster_indices;
	tag_block infinite_extent_intersected_cluster_indices;
};

struct s_structure_fog_zone_debug_info
{
	long media_index;
	long base_fog_plane_index;
	long unused[6];
	tag_block render_lines;
	tag_block immersed_cluster_indices;
	tag_block bounding_fog_plane_indices;
	tag_block collision_fog_plane_indices;
};

struct s_structure_debug_info
{
	long unused[16];
	tag_block clusters;
	tag_block fog_planes;
	tag_block fog_zones;
};

/* An element of structure_bsp.portal_device_mapping. */
struct s_structure_portal_device_map
{
	tag_block device_to_portal_map;               /* s_structure_portal_device_machine_association */
	tag_block game_portal_to_portal_map;          /* short */
};

#ifdef TAG_BUILD

struct structure_indices_segment
{
	word strip_start_index;
};

struct structure_indices_segment_reference
{
	word strip_segment_index;
	byte part_index;
	byte lightmap_fragment_index;
};

struct structure_subcluster
{
	real_rectangle3d bounds;
	word first_strip_reference_index;
	word strip_reference_count;
	word first_explicit_edge_index;
	word explicit_edge_count;
};

struct structure_shared_edge
{
	short vertex_indices[2];
	short triangle_index;
	short adjacent_cluster_shared_edge_index;
};

struct structure_shared_edge_group
{
	short first_shared_edge_index;
	short shared_edge_count;
	short adjacent_cluster_index;
	short subcluster_index;
};

struct structure_subcluster_boundary
{
	short lower_subcluster_index;
	short upper_subcluster_index;
	short first_explicit_edge_index;
	short explicit_edge_count;
};

/* what the silhouettes of shadow volumes needed */
struct structure_cluster_isq_info
{
	byte geometry[92];
	tag_block forward_edges;                      /* structure_shared_edge */
	tag_block forward_edge_groups;                /* structure_shared_edge_group */
	tag_block backward_edges;                     /* structure_shared_edge */
	tag_block backward_edge_groups;               /* structure_shared_edge_group */
	tag_block subcluster_boundaries;              /* structure_subcluster_boundary */
	tag_block first_triangle_indices;             /* word */
};

struct structure_cluster_data_old
{
	geometry_section section;
	tag_block strip_segments;                     /* structure_indices_segment */
	tag_block strip_segment_references;           /* structure_indices_segment_reference */
	structure_cluster_isq_info isq_info;
	void *runtime_index_buffer;
};

class c_tag_file_cache_writer;

#endif

/* ---------- prototypes */

void structure_bsp_compute_cluster_active_pvs(structure_bsp const *structure_bsp, short cluster_index, unsigned long *destination_pvs, short destination_size_in_bytes);
unsigned long *structure_bsp_get_cluster_pvs(structure_bsp const *structure_bsp, short cluster_index);
unsigned long *structure_bsp_get_cluster_closed_door_pvs(structure_bsp const *structure_bsp, short cluster_index);
void structure_bsp_find_material_for_strip_index(structure_cluster_data const *cluster_data, long section_strip_index, long *lightmap_group_index, long *part_index, long *part_strip_index);
bool structure_bsp_cluster_has_planar_fog(long cluster_index, long expected_planar_fog_definition_index);
bool structure_bsp_cluster_data_available(structure_cluster const *cluster);
structure_cluster_data const *structure_bsp_cluster_get_cached_data(structure_cluster const *cluster);
void structure_bsp_fixup(long structure_bsp_definition_index);
char const *structure_bsp_cluster_debug_info_get_error_string_const(long flag_index);
char const *structure_bsp_cluster_debug_info_get_warning_string_const(long flag_index);

#ifdef TAG_BUILD
bool structure_bsp_prepare_for_cache(long tag_index, c_tag_file_cache_writer *cache_interface);
long structure_bsp_count_bad_surfaces(long tag_index);
bool structure_bsp_build_geometry(long tag_index, c_tag_file_cache_writer *cache_interface);
void geometry_section_sort_subparts(tag_block *subparts, tag_block *parts);
void geometry_section_build_subparts_from_subclusters(geometry_section *section, structure_cluster_data_old *old_cluster_data, tag_block *subclusters, tag_block *index_reorder_table);
void geometry_section_build_visibility_mopp(geometry_section *geometry_section, geometry_section_info const *section_info);
bool structure_instanced_geometry_definition_postprocess(long tag_index, structure_instanced_geometry_definition *definition, bool for_editing);
#endif

/* ---------- inlines */

/* the name is ours */
inline structure_runtime_decal *structure_bsp_get_runtime_decal(structure_bsp const *structure, long runtime_decal_index)
{
	match_assert("e:\\h2v\\main\\source\\structures\\structure_bsp_definitions.h", 820, structure);

	return TAG_BLOCK_GET_ELEMENT(&match_assert_return("e:\\h2v\\main\\source\\structures\\structure_bsp_definitions.h", 821, structure)->runtime_decals, runtime_decal_index, structure_runtime_decal);
}

#endif // __STRUCTURE_BSP_DEFINITIONS_H__
