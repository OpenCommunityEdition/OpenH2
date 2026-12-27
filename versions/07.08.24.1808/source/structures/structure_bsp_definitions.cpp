/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "effects/decals.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_precomputed_lighting.h"
#ifdef TAG_BUILD
#include "physics/havok_memory_interface.h"
#endif
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "decorators/decorators.h"
#include "game/game.h"
#include "geometry/geometry_definitions_new.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_portal_activation.h"

#ifdef TAG_BUILD
#include "editor/editor_stubs.h"
#include "cseries/runtime_platform.h"
#include "game/materials.h"
#include "geometry/geometry_section_mopp.h"
#include "objects/lights.h"
#include "objects/object_lights.h"
#include "objects/object_types.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok.h"
#include "physics/havok_memory.h"
#include "physics/havok_utilities.h"
#include "objects/objects.h"
#include "render/render_water.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_clusters.h"
#include "structures/detail_object_definitions.h"
#include "structures/structure_audibility.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_import_definitions.h"
#include "visibility/visibility.h"

#include <stddef.h>
#include <stdlib.h>

#include <hkbase/hkBase.h>
#include <hkbase/memory/hkLocalArray.h>
#include <hkcollide2/hkCollide2.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/algorithms/mopp/machine/hkMoppMachine.h>
#include <hkcollide2/shape/mopp/hkMoppFitToleranceRequirements.h>
#include <hkcollide2/shape/mopp/hkMoppUtility.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\structures\\structure_bsp_definitions.cpp"

#ifdef TAG_BUILD

#define DECAL_YAW_SCALE ((2.0f * _pi) / (2 * CHAR_MAX))
#define DECAL_PITCH_SCALE (_pi / (2 * CHAR_MAX))

/* a decal is moved this far out of its surface, to find the cluster it is in */
#define DECAL_CLUSTER_TEST_DISTANCE 0.1f

enum
{
	k_maximum_parts_per_cluster = 255,
	MAXIMUM_INDICES_PER_OLD_CLUSTER = 65535
};

enum
{
	k_kilo = 1024,
	k_meg = k_kilo * k_kilo
};

enum
{
	k_havok_alignment_bits = 4
};

enum
{
	MAXIMUM_CLUSTER_DATA_SIZE = 65536,
	MAXIMUM_COLLISION_MATERIALS_PER_STRUCTURE = 512,
	MAXIMUM_SURFACE_REFERENCES_PER_STRUCTURE = 262144,
	MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE = 32,
	MAXIMUM_PLANES_PER_WEATHER_POLYHEDRON = 16,
	k_maximum_structure_bsp_cluster_visibility_mopp_size = 393216,
	k_maximum_structure_bsp_subclusters_per_cluster = 32768,
	MAXIMUM_STRIP_SEGMENTS_PER_STRUCTURE_CLUSTER = 16384,
	MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_STRUCTURE_CLUSTER = 16384,
	MAXIMUM_SUBCLUSTERS_PER_CLUSTER = 32768,
	MAXIMUM_CLUSTER_PORTALS_PER_CLUSTER = 512,
	MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION = 16384,
	MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION = 512,
	MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_STRUCTURE_CLUSTER = 6144,
	MAXIMUM_LIGHTMAP_GROUPS_PER_STRUCTURE = 128,
	MAXIMUM_INDICES_PER_LIGHTMAP_GROUP = 20000,
	MAXIMUM_LIGHTMAP_BSP_LEAVES_PER_STRUCTURE_CLUSTER = 4096,
	MAXIMUM_LIGHTMAP_SURFACES_PER_STRUCTURE_CLUSTER = 4096,
	k_maximum_structure_bsp_leaves_per_cluster = 32768,
	k_maximum_instance_geometry_instances_per_cluster = 1024,
	MAXIMUM_SKIES_PER_SCENARIO = 32,
	k_maximum_cluster_sound_palette_entries_per_structure = 64,
	MAXIMUM_MARKERS_PER_STRUCTURE = 1024,
	MAXIMUM_DECALS_PER_STRUCTURE = 6144,
	MAXIMUM_ENVIRONMENT_OBJECT_PALETTE_ENTRIES_PER_STRUCTURE = 100,
	MAXIMUM_ENVIRONMENT_OBJECTS_PER_STRUCTURE = 16384,
	MAXIMUM_FOG_ZONES_PER_STRUCTURE = 127,
	MAXIMUM_SURFACES_PER_STRUCTURE = 131072,
	k_maximum_fake_lightprobes_per_structure_bsp = 2048
};

/* Constants, not enumerators: the compiler fills the tables that use them at run time. The names are ours. */
static long const k_vertices_per_edge_count = 2;
static long const k_weather_palette_entry_unused_size = 32;

/* ---------- macros */

/* 2007 has the number of a string resource as the name of a field. In tables that are filled at run time the number stands in the code; the other tables here still have the text of 2004. */
#define FIELD_NAME_RESOURCE(number, text) ((char const *)(number))

/* ---------- types */

struct scenario_decal
{
	short palette_index;
	char yaw;
	char pitch;
	real_point3d position;
};

struct scenario_comment
{
	real_point3d position;
	long type;
	char name[32];
	char comment[256];
};

/* what the scenario keeps of the clusters of a structure, so that it survives when that is imported again */
struct scenario_cluster_data
{
	tag_reference structure_bsp;
	tag_block background_sounds;                  /* scenario_cluster_property */
	tag_block sound_environments;                 /* scenario_cluster_property */
	long structure_bsp_checksum;
	tag_block cluster_centroids;                  /* real_point3d */
	tag_block weather_properties;                 /* scenario_cluster_property */
	tag_block atmospheric_fog_properties;         /* scenario_cluster_property */
};

struct scenario_cluster_property
{
	short palette_index;
	word pad;
};

struct UNUSED_structure_node
{
	short unused[3];
};

struct structure_leaf_v1
{
	short unused[4];
	short cluster_index;
	short surface_reference_count;
	long first_surface_reference_index;
};

/* with long indices */
struct structure_surface_reference_v1
{
	long index;
	long bsp3d_node_index;
	long lightmap_triangle_index;
	long unused[3];
};

struct structure_cluster_lightmap_data
{
	short type;
	word flags;
	long lightmap_group_index;
	long lightmap_section_index;
	tag_block indices;                            /* word */
	tag_block texture_coordinates;                /* real_point2d */
	tag_block duplicate_indices;                  /* long */
};

struct structure_lightmap_bsp_leaf
{
	char bounds_minimum[3];
	char bounds_maximum[3];
	short first_surface_index;
	short surface_count;
};

struct structure_lightmap_surface
{
	long plane_designator;
	short strip_segment_reference_index;
	short strip_triangle_index;
};

struct structure_lightmap_sampling_info
{
	tag_block leaves;                             /* structure_lightmap_bsp_leaf */
	tag_block surfaces;                           /* structure_lightmap_surface */
};

/* with the geometry in the cluster itself */
struct structure_cluster_v1
{
	geometry_section section;
	geometry_section_info section_info;
	real_rectangle3d bounds;
	short sky_index;
	short visible_sky_index;
	short planar_fog_designator;
	short background_sound_palette_index;
	short sound_environment_palette_index;
	short weather_palette_index;
	short transition_structure_bsp;
	word pad;
	short first_runtime_decal_index;
	word runtime_decal_count;
	long unused;
	tag_block strip_segments;                     /* structure_indices_segment */
	tag_block strip_segment_references;           /* structure_indices_segment_reference */
	tag_block subclusters;                        /* structure_subcluster */
	tag_block predicted_resources;
	tag_block portal_indices;
	structure_cluster_isq_info isq_info;
	tag_block lightmap_fragments;                 /* structure_cluster_lightmap_data */
	tag_block lightmap_sampling_info;             /* structure_lightmap_sampling_info */
	long checksum_from_structure;
	long pad2;
};

struct s_cluster_mopp_shape
{
	long unused[5];
};

struct s_structure_cluster_shape
{
	long unused[6];
};

struct structure_cluster_visibility_mopp_leaf
{
	long identifier;
};

/* with subclusters */
struct structure_cluster_v2
{
	geometry_section_info section_info;
	geometry_block_info block_info;
	tag_block cluster_data;                       /* structure_cluster_data_old */
	real_rectangle3d bounds;
	char scenario_sky_index;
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
	tag_block subclusters;                        /* structure_subcluster */
	tag_block predicted_resources;
	tag_block portal_indices;
	long checksum_from_structure;
	tag_data visibility_mopp_code;
	s_cluster_mopp_shape mopp_shape;
	tag_block visibility_mopp_leaves;             /* structure_cluster_visibility_mopp_leaf */
	tag_data visibility_subcluster_bitvector;
	s_structure_cluster_shape cluster_shape;
	tag_block instanced_geometry_indices;
	tag_block visibility_mopp_reorder_table;      /* word */
};

struct structure_breakable_surface
{
	short instanced_geometry_instance_index;
	short breakable_surface_index;
	real_point3d centroid;
	real radius;
	long collision_surface_index;
};

struct structure_lightmap_data
{
	tag_reference bitmap_group;
};

struct structure_precomputed_lighting_visiblity
{
	short projection_count;
	short cluster_count;
	short volume_count;
	word pad;
	tag_data projections;
	tag_data clusters;
	tag_data cluster_remap_table;
	tag_data volumes;
};

struct structure_precomputed_lighting
{
	long index;
	short light_type;
	char attachment_index;
	char object_type;
	structure_precomputed_lighting_visiblity visibility;
};

struct s_structure_portal_device_machine_association
{
	c_object_identifier device_id;
	short first_game_portal_index;
	short game_portal_count;
};

/* ---------- prototypes */

bool scenario_cluster_data_is_out_of_date(long scenario_index, long cluster_data_index);
void scenario_attach_structure_bsp(long scenario_index, long structure_bsp_index, short structure_bsp_reference_index);
bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
bool geometry_postprocess_check_material_transparency(long tag_index, geometry_section const *geometry, tag_block *materials);
void geometry_postprocess_materials(long tag_index, tag_block *materials);
void geometry_section_move(geometry_section *destination, geometry_section *source);
void geometry_delete(geometry_section *geometry);
void geometry_block_info_initialize(geometry_block_info *block_info);
bool geometry_section_verify_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
bool geometry_section_prepare_for_cache(long tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *block_info, long cache_file_type, c_tag_file_cache_writer *cache_interface);
long collision_bsp_count_bad_surfaces(collision_bsp const *bsp);
void collision_bsp_physics_build(s_collision_bsp_physics_definition *definition, collision_bsp const *bsp, long model_definition_index);
void collision_instanced_geometry_build_mopp_codes(long structure_bsp_index);
void mopp_code_data_byte_swap(void *block_element, void *address, long size);

static void structure_cluster_delete(tag_block *block, long element_index);
static void adjust_decal_position(scenario_decal const *decal, real_point3d *position);
static int __cdecl compare_decals(void const *lhs, void const *rhs);
static bool structure_bsp_postprocess(long tag_index, bool for_editing);
static bool structure_cluster_postprocess(long tag_index, structure_cluster *cluster, bool for_editing);
static void structure_cluster_data_old_delete(tag_block *block, long element_index);
static void structure_cluster_data_delete(tag_block *block, long element_index);
static bool load_old_structure_bsp_leaf(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_structure_bsp_surface_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_structure_bsp_cluster(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static int __cdecl compare_subparts(void const *lhs, void const *rhs);
static bool load_old_structure_bsp_cluster_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

/* for compare_decals() */
structure_bsp *sort_structure_bsp = NULL;

extern tag_block_definition UNUSED_structure_bsp_node_block;
extern tag_block_definition decorator_placement_definition_block;
extern tag_block_definition game_portal_to_portal_mapping_block;
extern tag_block_definition global_collision_bsp_block;
extern tag_block_definition global_detail_object_block;
extern tag_block_definition global_detail_object_cells_block;
extern tag_block_definition global_detail_object_counts_block;
extern tag_block_definition global_error_report_categories_block;
extern tag_block_definition global_geometry_material_block;
extern tag_block_definition global_geometry_section_strip_index_block;
extern tag_block_definition global_leaf_connection_block;
extern tag_block_definition global_map_leaf_block;
extern tag_block_definition global_tag_import_info_block;
extern tag_block_definition global_water_definitions_block;
extern tag_block_definition global_z_reference_vector_block;
extern tag_block_definition pathfinding_data_block;
extern tag_block_definition predicted_resource_block;
extern tag_block_definition structure_bsp_audibility_block;
extern tag_block_definition structure_bsp_background_sound_palette_block;
extern tag_block_definition structure_bsp_breakable_surface_block;
extern tag_block_definition structure_bsp_cluster_block;
extern tag_block_definition structure_bsp_cluster_data_block;
extern tag_block_definition structure_bsp_cluster_data_block_new;
extern tag_block_definition structure_bsp_cluster_debug_info_block;
extern tag_block_definition structure_bsp_cluster_instanced_geometry_index_block;
extern tag_block_definition structure_bsp_cluster_lightmap_data_block;
extern tag_block_definition structure_bsp_cluster_lightmap_duplicate_index_block;
extern tag_block_definition structure_bsp_cluster_lightmap_index_block;
extern tag_block_definition structure_bsp_cluster_lightmap_texture_coordinate_block;
extern tag_block_definition structure_bsp_cluster_portal_block;
extern tag_block_definition structure_bsp_cluster_portal_index_block;
extern tag_block_definition structure_bsp_cluster_portal_vertex_block;
extern tag_block_definition structure_bsp_cluster_visibility_mopp_leaf_block;
extern tag_block_definition structure_bsp_conveyor_surface_block;
extern tag_block_definition structure_bsp_debug_info_block;
extern tag_block_definition structure_bsp_debug_info_indices_block;
extern tag_block_definition structure_bsp_debug_info_render_line_block;
extern tag_block_definition structure_bsp_detail_object_data_block;
extern tag_block_definition structure_bsp_environment_object_block;
extern tag_block_definition structure_bsp_environment_object_palette_block;
extern tag_block_definition structure_bsp_fake_lightprobes_block;
extern tag_block_definition structure_bsp_fog_plane_block;
extern tag_block_definition structure_bsp_fog_plane_debug_info_block;
extern tag_block_definition structure_bsp_fog_zone_debug_info_block;
extern tag_block_definition structure_bsp_instanced_geometry_definition_block;
extern tag_block_definition structure_bsp_instanced_geometry_instances_block;
extern tag_block_definition structure_bsp_leaf_block;
extern tag_block_definition structure_bsp_lightmap_data_block;
extern tag_block_definition structure_bsp_marker_block;
extern tag_block_definition structure_bsp_pathfinding_edges_block;
extern tag_block_definition structure_bsp_precomputed_lighting_block;
extern tag_block_definition structure_bsp_runtime_decal_block;
extern tag_block_definition structure_bsp_sky_owner_cluster_block;
extern tag_block_definition structure_bsp_sound_cluster_block;
extern tag_block_definition structure_bsp_sound_environment_palette_block;
extern tag_block_definition structure_bsp_surface_reference_block;
extern tag_block_definition structure_bsp_weather_palette_block;
extern tag_block_definition structure_bsp_weather_polyhedron_block;
extern tag_block_definition structure_bsp_weather_polyhedron_plane_block;
extern tag_block_definition structure_collision_materials_block;
extern tag_block_definition structure_device_portal_association_block;
extern tag_block_definition structure_indices_segment_block;
extern tag_block_definition structure_indices_segment_reference_block;
extern tag_block_definition structure_lightmap_bsp_leaf_block;
extern tag_block_definition structure_lightmap_sampling_info_block;
extern tag_block_definition structure_lightmap_surface_block;
extern tag_block_definition structure_portal_device_mapping_block;
extern tag_block_definition structure_shared_edge_block;
extern tag_block_definition structure_shared_edge_group_block;
extern tag_block_definition structure_sound_cluster_interior_cluster_indices;
extern tag_block_definition structure_sound_cluster_portal_designators;
extern tag_block_definition structure_strip_segment_first_triangle_index_block;
extern tag_block_definition structure_subcluster_block;
extern tag_block_definition structure_subcluster_boundary_block;
extern tag_block_definition transparent_planes_block;
extern tag_block_definition visibility_mopp_reorder_table_block;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition global_geometry_isq_info_struct;
extern tag_struct_definition global_geometry_section_info_struct;
extern tag_struct_definition global_geometry_section_struct;
extern tag_struct_definition global_structure_physics_struct;
extern tag_struct_definition scenario_object_id_struct;
static TAG_DATA_DEFINITION(structure_bsp_cluster_data_definition, 0, 0, MAXIMUM_CLUSTER_DATA_SIZE, NULL, NULL);

static TAG_DATA_DEFINITION(structure_bsp_cluster_encoded_sound_data, 0, 0, (MAXIMUM_CLUSTERS_PER_STRUCTURE*MAXIMUM_CLUSTERS_PER_STRUCTURE/2)*sizeof(byte), NULL, NULL);

static TAG_DATA_DEFINITION(structure_bsp_cluster_visibility_mopp_code_data, 0, 4, k_maximum_structure_bsp_cluster_visibility_mopp_size, mopp_code_data_byte_swap, NULL);

static TAG_DATA_DEFINITION(structure_bsp_cluster_visibility_subcluster_bitvector, 0, 0, BIT_VECTOR_SIZE_IN_LONGS(k_maximum_structure_bsp_subclusters_per_cluster), NULL, NULL);

static TAG_DATA_DEFINITION(cluster_mopp_code_data, 0, 4, k_meg, mopp_code_data_byte_swap, NULL);

static TAG_DATA_DEFINITION(projection_tag_data_definition, 0, 0, sizeof(struct visibility_projection)*MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION, NULL, NULL);

static TAG_DATA_DEFINITION(visibility_clusters_tag_data_definition, 0, 0, sizeof(struct visibility_cluster)*MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION, NULL, NULL);

static TAG_DATA_DEFINITION(cluster_remap_table_tag_data_definition, 0, 0, sizeof(long)*MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION, NULL, NULL);

static TAG_DATA_DEFINITION(visibility_volumes_table_tag_data_definition, 0, 0, sizeof(struct visibility_volume)*MAXIMUM_VOLUMES_PER_VISIBILITY_REGION, NULL, NULL);

GLOBAL_TAG_BLOCK(structure_bsp_conveyor_surface_block, MAXIMUM_COLLISION_MATERIALS_PER_STRUCTURE, sizeof(struct structure_conveyor_surface), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "u" },
	{ _field_real_vector3d, "v" },
	FIELD_TERMINATOR
};

extern tag_reference_definition global_shader_reference;

GLOBAL_TAG_BLOCK(structure_collision_materials_block, MAXIMUM_COLLISION_MATERIALS_PER_STRUCTURE, sizeof(struct structure_collision_material), NULL, NULL, NULL)
{
	{ _field_tag_reference, "old shader*", &global_shader_reference },
	FIELD_PAD(2),
	{ _field_short_block_index, "conveyor surface index*", &structure_bsp_conveyor_surface_block },
	{ _field_tag_reference, "new shader*", &global_shader_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_plane_designator_block, MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane designator*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(UNUSED_structure_bsp_node_block, MAXIMUM_NODES_PER_BSP3D, sizeof(struct UNUSED_structure_node), NULL, NULL, NULL)
{
	FIELD_SKIP(6),
	FIELD_TERMINATOR
};

tag_field structure_bsp_leaf_tags_v1[] =
{
	FIELD_SKIP(6),
	FIELD_PAD(2),
	{ _field_short_integer, "cluster*" },
	{ _field_short_integer, "surface reference count*" },
	{ _field_long_integer, "first surface reference index*" },
	FIELD_TERMINATOR
};

tag_field structure_bsp_leaf_tags_v2[] =
{
	{ _field_short_integer, "cluster*" },
	{ _field_short_integer, "surface reference count*" },
	{ _field_long_integer, "first surface reference index*" },
	FIELD_TERMINATOR
};

static tag_field_set structure_bsp_leaf_field_sets[] =
{
	TAG_FIELD_SET(structure_bsp_leaf_tags_v1, 0, load_old_structure_bsp_leaf, sizeof(struct structure_leaf_v1)),
	TAG_FIELD_SET(structure_bsp_leaf_tags_v2, 0, NULL, sizeof(struct structure_leaf))
};

TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_leaf_block, "structure_bsp_leaf_block", MAXIMUM_LEAVES_PER_BSP3D, structure_bsp_leaf_field_sets, NULL, NULL, NULL, NULL);

tag_field structure_bsp_surface_reference_tags_v1[] =
{
	{ _field_long_integer, "strip index*" },
	{ _field_long_integer, "bsp node index*" },
	{ _field_long_integer, "lightmap triangle index*" },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

tag_field structure_bsp_surface_reference_tags_v2[] =
{
	{ _field_short_integer, "strip index*" },
	{ _field_short_integer, "lightmap triangle index*" },
	{ _field_long_integer, "bsp node index*" },
	FIELD_TERMINATOR
};

static tag_field_set structure_bsp_surface_reference_field_sets[] =
{
	TAG_FIELD_SET(structure_bsp_surface_reference_tags_v1, 0, load_old_structure_bsp_surface_reference, sizeof(struct structure_surface_reference_v1)),
	TAG_FIELD_SET(structure_bsp_surface_reference_tags_v2, 0, NULL, sizeof(struct structure_surface_reference))
};

TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_surface_reference_block, "structure_bsp_surface_reference_block", MAXIMUM_SURFACE_REFERENCES_PER_STRUCTURE, structure_bsp_surface_reference_field_sets, NULL, NULL, NULL, NULL);

GLOBAL_TAG_BLOCK(structure_bsp_cluster_portal_vertex_block, MAXIMUM_VERTICES_PER_CLUSTER_PORTAL, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(cluster_portal_flags, 6)
{
	"ai can't hear through this shit",
	"one-way",
	"door",
	"no-way",
	"one-way-reversed",
	"no one can hear through this"
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_portal_block, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE, sizeof(struct cluster_portal), NULL, NULL, NULL)
{
	{ _field_short_integer, "back cluster*", &structure_bsp_cluster_block },
	{ _field_short_integer, "front cluster*", &structure_bsp_cluster_block },
	{ _field_long_integer, "plane index*" },
	{ _field_real_point3d, "centroid*" },
	{ _field_real, "bounding radius*" },
	{ _field_long_flags, "flags*", &cluster_portal_flags },
	{ _field_block, "vertices*", &structure_bsp_cluster_portal_vertex_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(fog_plane_flags, 3)
{
	"extend infinitely while visible",
	"don't floodfill",
	"aggressive floodfill"
};

GLOBAL_TAG_BLOCK(structure_bsp_fog_plane_block, MAXIMUM_FOG_PLANES_PER_STRUCTURE, sizeof(s_structure_fog_plane), NULL, NULL, NULL)
{
	{ _field_short_integer, "scenario planar fog index*" },
	FIELD_PAD(2),
	{ _field_real_plane3d, "plane*" },
	{ _field_word_flags, "flags*", &fog_plane_flags },
	{ _field_short_integer, "priority*" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(weather_palette_weather_system_reference, 'weat');

static TAG_REFERENCE_DEFINITION(weather_palette_wind_reference, 'wind');

GLOBAL_TAG_BLOCK(structure_bsp_weather_palette_block, MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(struct structure_weather_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, FIELD_NAME_RESOURCE(816, "name^") },
	{ _field_tag_reference, FIELD_NAME_RESOURCE(817, "weather system"), &weather_palette_weather_system_reference },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(k_weather_palette_entry_unused_size),
	{ _field_tag_reference, FIELD_NAME_RESOURCE(818, "wind"), &weather_palette_wind_reference },
	{ _field_real_vector3d, FIELD_NAME_RESOURCE(1317, "wind direction") },
	{ _field_real, FIELD_NAME_RESOURCE(819, "wind magnitude") },
	FIELD_PAD(4),
	{ _field_string, FIELD_NAME_RESOURCE(820, "wind scale function") },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_weather_polyhedron_plane_block, MAXIMUM_PLANES_PER_WEATHER_POLYHEDRON, sizeof(real_plane3d), NULL, NULL, NULL)
{
	{ _field_real_plane3d, "plane*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_weather_polyhedron_block, MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE, sizeof(struct structure_weather_polyhedron), NULL, NULL, NULL)
{
	{ _field_real_point3d, "bounding sphere center*" },
	{ _field_real, "bounding sphere radius*" },
	{ _field_block, "planes*", &structure_bsp_weather_polyhedron_plane_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_detail_object_data_block, 1, sizeof(struct structure_detail_object_data), NULL, NULL, NULL)
{
	{ _field_block, "cells", &global_detail_object_cells_block },
	{ _field_block, "instances", &global_detail_object_block },
	{ _field_block, "counts", &global_detail_object_counts_block },
	{ _field_block, "z reference vectors", &global_z_reference_vector_block },
	FIELD_PAD(1),
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

static tag_reference_definition background_sound_reference = { 4, 'lsnd' };

TAG_FLAGS(background_sound_palette_scale_flags, 4)
{
	"override default scale",
	"use adjacent cluster as portal scale",
	"use adjacent cluster as exterior scale",
	"scale with weather intensity"
};

GLOBAL_TAG_BLOCK(structure_bsp_background_sound_palette_block, k_maximum_cluster_sound_palette_entries_per_structure, sizeof(struct structure_background_sound_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_tag_reference, "background sound", &background_sound_reference },
	{ _field_tag_reference, "inside cluster sound#play this only when the player is inside the cluster", &background_sound_reference },
	FIELD_PAD(20),
	{ _field_real, "cutoff distance" },
	{ _field_long_flags, "scale flags", &background_sound_palette_scale_flags },
	{ _field_real_fraction, "interior scale" },
	{ _field_real_fraction, "portal scale" },
	{ _field_real_fraction, "exterior scale" },
	{ _field_real, "interpolation speed:1/sec" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(sound_environment_palette_sound_environment_reference, 'snde');

GLOBAL_TAG_BLOCK(structure_bsp_sound_environment_palette_block, k_maximum_cluster_sound_palette_entries_per_structure, sizeof(struct structure_sound_environment_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_tag_reference, "sound environment", &sound_environment_palette_sound_environment_reference },
	{ _field_real, "cutoff distance" },
	{ _field_real, "interpolation speed:1/sec" },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_indices_segment_block, MAXIMUM_STRIP_SEGMENTS_PER_STRUCTURE_CLUSTER, sizeof(struct structure_indices_segment), NULL, NULL, NULL)
{
	{ _field_short_integer, "strip start index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_indices_segment_reference_block, MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_STRUCTURE_CLUSTER, sizeof(struct structure_indices_segment_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "strip segment index*" },
	{ _field_char_integer, "part index*" },
	{ _field_char_integer, "lightmap fragment index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_subcluster_block, MAXIMUM_SUBCLUSTERS_PER_CLUSTER, sizeof(struct structure_subcluster), NULL, NULL, NULL)
{
	{ _field_real_bounds, "bounds x*" },
	{ _field_real_bounds, "bounds y*" },
	{ _field_real_bounds, "bounds z*" },
	{ _field_short_integer, "first strip reference index*" },
	{ _field_short_integer, "strip reference count*" },
	{ _field_short_integer, "first explicit edge index*" },
	{ _field_short_integer, "explicit edge count*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_portal_index_block, MAXIMUM_CLUSTER_PORTALS_PER_CLUSTER, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "portal index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_shared_edge_block, MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION, sizeof(struct structure_shared_edge), NULL, NULL, NULL)
{
	{ _field_array_start, FIELD_NAME_RESOURCE(907, "vertex indices*"), (void *)k_vertices_per_edge_count },
	{ _field_short_integer, FIELD_NAME_RESOURCE(1331, "vertex index*") },
	FIELD_ARRAY_END,
	{ _field_short_integer, FIELD_NAME_RESOURCE(1320, "triangle index*") },
	{ _field_short_integer, FIELD_NAME_RESOURCE(1332, "adjacent cluster shared edge index*") },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_shared_edge_group_block, MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION, sizeof(struct structure_shared_edge_group), NULL, NULL, NULL)
{
	{ _field_short_integer, "first shared edge index*" },
	{ _field_short_integer, "shared edge count*" },
	{ _field_short_integer, "adjacent cluster index*" },
	{ _field_short_integer, "subcluster index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_subcluster_boundary_block, MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_STRUCTURE_CLUSTER, sizeof(struct structure_subcluster_boundary), NULL, NULL, NULL)
{
	{ _field_short_integer, "lower subcluster index*" },
	{ _field_short_integer, "upper subcluster index*" },
	{ _field_short_integer, "first explicit edge index*" },
	{ _field_short_integer, "explicit edge count*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_strip_segment_first_triangle_index_block, MAXIMUM_STRIP_SEGMENTS_PER_STRUCTURE_CLUSTER, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_lightmap_index_block, MAXIMUM_INDICES_PER_LIGHTMAP_GROUP, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_lightmap_texture_coordinate_block, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(real_point2d), NULL, NULL, NULL)
{
	{ _field_real_point2d, "texture coordinate*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_lightmap_duplicate_index_block, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "duplicate vertex index*" },
	FIELD_TERMINATOR
};

TAG_ENUM(cluster_lightmap_data_type_enum, 1)
{
	"single texture"
};

TAG_FLAGS(cluster_lightmap_data_flags, 1)
{
	"use cluster vertex buffer"
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_lightmap_data_block, MAXIMUM_LIGHTMAP_GROUPS_PER_STRUCTURE, sizeof(struct structure_cluster_lightmap_data), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &cluster_lightmap_data_type_enum },
	{ _field_word_flags, "flags*", &cluster_lightmap_data_flags },
	{ _field_long_integer, "lightmap group index*" },
	{ _field_long_integer, "lightmap group index*" },
	{ _field_block, "indices*", &structure_bsp_cluster_lightmap_index_block },
	{ _field_block, "texture coordinates*", &structure_bsp_cluster_lightmap_texture_coordinate_block },
	{ _field_block, "duplicate indices*", &structure_bsp_cluster_lightmap_duplicate_index_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_lightmap_bsp_leaf_block, MAXIMUM_LIGHTMAP_BSP_LEAVES_PER_STRUCTURE_CLUSTER, sizeof(struct structure_lightmap_bsp_leaf), NULL, NULL, NULL)
{
	{ _field_char_integer, "bounds min x*" },
	{ _field_char_integer, "bounds min y*" },
	{ _field_char_integer, "bounds min z*" },
	{ _field_char_integer, "bounds max x*" },
	{ _field_char_integer, "bounds max y*" },
	{ _field_char_integer, "bounds max z*" },
	{ _field_short_integer, "first surface index*" },
	{ _field_short_integer, "surface count*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_lightmap_surface_block, MAXIMUM_LIGHTMAP_SURFACES_PER_STRUCTURE_CLUSTER, sizeof(struct structure_lightmap_surface), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane designator*" },
	{ _field_short_integer, "strip segment reference index*" },
	{ _field_short_integer, "strip triangle index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_lightmap_sampling_info_block, 1, sizeof(struct structure_lightmap_sampling_info), NULL, NULL, NULL)
{
	{ _field_block, "leaves*", &structure_lightmap_bsp_leaf_block },
	{ _field_block, "surfaces*", &structure_lightmap_surface_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_data_block, 1, sizeof(struct structure_cluster_data_old), NULL, NULL, structure_cluster_data_old_delete)
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	{ _field_block, "strip segments*", &structure_indices_segment_block },
	{ _field_block, "strip segment references*", &structure_indices_segment_reference_block },
	FIELD_EXPLANATION("ISQ INFO", ""),
	{ _field_struct, "isq info*", &global_geometry_isq_info_struct },
	{ _field_block, "forward edges*", &structure_shared_edge_block },
	{ _field_block, "forward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "backward edges*", &structure_shared_edge_block },
	{ _field_block, "backward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "subcluster boundaries*", &structure_subcluster_boundary_block },
	{ _field_block, "first triangle indices*", &structure_strip_segment_first_triangle_index_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_STRUCT(structure_bsp_cluster_mopp_shape, 'scms', "", sizeof(s_cluster_mopp_shape))
{
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_visibility_mopp_leaf_block, k_maximum_structure_bsp_leaves_per_cluster, sizeof(struct structure_cluster_visibility_mopp_leaf), NULL, NULL, NULL)
{
	{ _field_long_integer, "identifier*" },
	FIELD_TERMINATOR
};

TAG_STRUCT(structure_bsp_cluster_havok_shape, 'schs', "", sizeof(hkShapeCollection)+3*sizeof(long))
{
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_instanced_geometry_index_block, k_maximum_instance_geometry_instances_per_cluster, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "instanced geometry index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(visibility_mopp_reorder_table_block, k_maximum_structure_bsp_leaves_per_cluster, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "mopp leaf index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_data_block_new, 1, sizeof(struct structure_cluster_data), NULL, NULL, structure_cluster_data_delete)
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(cluster_flags, 4)
{
	"one way portal",
	"door portal",
	"postprocessed geometry",
	"is the sky"
};

tag_field structure_bsp_cluster_tags_v1[] =
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	{ _field_struct, "section info*", &global_geometry_section_info_struct },
	FIELD_EXPLANATION("CLUSTER INFO", ""),
	{ _field_real_bounds, "bounds x*" },
	{ _field_real_bounds, "bounds y*" },
	{ _field_real_bounds, "bounds z*" },
	{ _field_short_integer, "sky index*" },
	{ _field_short_integer, "visible sky index*" },
	{ _field_short_integer, "planar fog designator*" },
	{ _field_short_block_index, "background sound*", &structure_bsp_background_sound_palette_block },
	{ _field_short_block_index, "sound environment*", &structure_bsp_sound_environment_palette_block },
	{ _field_short_block_index, "weather*", &structure_bsp_weather_palette_block },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_PAD(4),
	{ _field_block, "strip segments*", &structure_indices_segment_block },
	{ _field_block, "strip segment references*", &structure_indices_segment_reference_block },
	{ _field_block, "subclusters*", &structure_subcluster_block },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "portals*", &structure_bsp_cluster_portal_index_block },
	FIELD_EXPLANATION("ISQ INFO", ""),
	{ _field_struct, "isq info*", &global_geometry_isq_info_struct },
	{ _field_block, "forward edges*", &structure_shared_edge_block },
	{ _field_block, "forward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "backward edges*", &structure_shared_edge_block },
	{ _field_block, "backward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "subcluster boundaries*", &structure_subcluster_boundary_block },
	{ _field_block, "first triangle indices*", &structure_strip_segment_first_triangle_index_block },
	{ _field_block, "lightmap fragments*", &structure_bsp_cluster_lightmap_data_block },
	{ _field_block, "lightmap sampling info*", &structure_lightmap_sampling_info_block },
	{ _field_long_integer, "checksum from structure*" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

tag_field structure_bsp_cluster_tags_v2[] =
{
	{ _field_struct, "section info*", &global_geometry_section_info_struct },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "cluster data*", &structure_bsp_cluster_data_block },
	FIELD_EXPLANATION("CLUSTER INFO", ""),
	{ _field_real_bounds, "bounds x*" },
	{ _field_real_bounds, "bounds y*" },
	{ _field_real_bounds, "bounds z*" },
	{ _field_char_integer, "scenario sky index*" },
	{ _field_char_integer, "media index*" },
	{ _field_char_integer, "scenario visible sky index*" },
	{ _field_char_integer, "scenario atmospheric fog index*" },
	{ _field_char_integer, "planar fog designator*" },
	{ _field_char_integer, "visible fog plane index*" },
	{ _field_short_block_index, "background sound*", &structure_bsp_background_sound_palette_block },
	{ _field_short_block_index, "sound environment*", &structure_bsp_sound_environment_palette_block },
	{ _field_short_block_index, "weather*", &structure_bsp_weather_palette_block },
	{ _field_short_integer, "transition structure bsp" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_word_flags, "flags", &cluster_flags },
	FIELD_PAD(2),
	{ _field_block, "subclusters*", &structure_subcluster_block },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "portals*", &structure_bsp_cluster_portal_index_block },
	{ _field_long_integer, "checksum from structure*" },
	{ _field_data, "visibility mopp code*", &structure_bsp_cluster_visibility_mopp_code_data },
	{ _field_struct, "mopp shape*", &structure_bsp_cluster_mopp_shape },
	{ _field_block, "visibility mopp leaves*", &structure_bsp_cluster_visibility_mopp_leaf_block },
	{ _field_data, "visibility subcluster bitvector*", &structure_bsp_cluster_visibility_subcluster_bitvector },
	{ _field_struct, "cluster mopp shape*", &structure_bsp_cluster_havok_shape },
	{ _field_block, "instanced geometry indices*", &structure_bsp_cluster_instanced_geometry_index_block },
	{ _field_block, "visibility mopp reorder table*", &visibility_mopp_reorder_table_block },
	FIELD_TERMINATOR
};

tag_field structure_bsp_cluster_tags_v3[] =
{
	{ _field_struct, "section info*", &global_geometry_section_info_struct },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "cluster data*", &structure_bsp_cluster_data_block_new },
	FIELD_EXPLANATION("CLUSTER INFO", ""),
	{ _field_real_bounds, "bounds x*" },
	{ _field_real_bounds, "bounds y*" },
	{ _field_real_bounds, "bounds z*" },
	{ _field_char_integer, "scenario sky index*" },
	{ _field_char_integer, "media index*" },
	{ _field_char_integer, "scenario visible sky index*" },
	{ _field_char_integer, "scenario atmospheric fog index*" },
	{ _field_char_integer, "planar fog designator*" },
	{ _field_char_integer, "visible fog plane index*" },
	{ _field_short_block_index, "background sound*", &structure_bsp_background_sound_palette_block },
	{ _field_short_block_index, "sound environment*", &structure_bsp_sound_environment_palette_block },
	{ _field_short_block_index, "weather*", &structure_bsp_weather_palette_block },
	{ _field_short_integer, "transition structure bsp" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_word_flags, "flags", &cluster_flags },
	FIELD_PAD(2),
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "portals*", &structure_bsp_cluster_portal_index_block },
	{ _field_long_integer, "checksum from structure*" },
	{ _field_block, "instanced geometry indices*", &structure_bsp_cluster_instanced_geometry_index_block },
	{ _field_block, "index reorder table*", &global_geometry_section_strip_index_block },
	{ _field_data, "collision mopp code*", &cluster_mopp_code_data },
	FIELD_TERMINATOR
};

static tag_field_set structure_bsp_cluster_field_sets[] =
{
	TAG_FIELD_SET(structure_bsp_cluster_tags_v1, 0, load_old_structure_bsp_cluster, sizeof(struct structure_cluster_v1)),
	TAG_FIELD_SET(structure_bsp_cluster_tags_v2, 0, load_old_structure_bsp_cluster_v2, sizeof(struct structure_cluster_v2)),
	TAG_FIELD_SET(structure_bsp_cluster_tags_v3, 0, NULL, sizeof(struct structure_cluster))
};

TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_cluster_block, "structure_bsp_cluster_block", MAXIMUM_CLUSTERS_PER_STRUCTURE, structure_bsp_cluster_field_sets, structure_cluster_postprocess, NULL, structure_cluster_delete, NULL);

GLOBAL_TAG_BLOCK(structure_bsp_sky_owner_cluster_block, MAXIMUM_SKIES_PER_SCENARIO, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "cluster owner*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_breakable_surface_block, k_maximum_breakable_surfaces_per_structure_bsp+k_maximum_instance_geometry_instances_per_structure_bsp*k_maximum_breakable_surfaces_per_instanced_geometry_instance, sizeof(struct structure_breakable_surface), NULL, NULL, NULL)
{
	{ _field_short_block_index, "instanced geometry instance*", &structure_bsp_instanced_geometry_instances_block },
	{ _field_short_integer, "breakable surface index*" },
	{ _field_real_point3d, "centroid*" },
	{ _field_real, "radius*" },
	{ _field_long_integer, "collision surface index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_pathfinding_surfaces_block, MAXIMUM_SURFACES_PER_STRUCTURE, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "data*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_pathfinding_edges_block, MAXIMUM_EDGES_PER_COLLISION_BSP, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "midpoint*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_marker_block, MAXIMUM_MARKERS_PER_STRUCTURE, sizeof(struct structure_marker), NULL, NULL, NULL)
{
	{ _field_string, "name*" },
	{ _field_real_quaternion, "rotation" },
	{ _field_real_point3d, "position*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_runtime_decal_block, MAXIMUM_DECALS_PER_STRUCTURE, sizeof(struct structure_runtime_decal), NULL, NULL, NULL)
{
	FIELD_SKIP(16),
	FIELD_TERMINATOR
};

static tag_reference_definition definition_reference = { 2, 'scen' };

static tag_reference_definition model_reference = { 2, 'mode' };

GLOBAL_TAG_BLOCK(structure_bsp_environment_object_palette_block, MAXIMUM_ENVIRONMENT_OBJECT_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(struct structure_environment_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "definition", &definition_reference },
	{ _field_tag_reference, "model", &model_reference },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_environment_object_block, MAXIMUM_ENVIRONMENT_OBJECTS_PER_STRUCTURE, sizeof(struct structure_environment_object), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_quaternion, "rotation" },
	{ _field_real_point3d, "translation" },
	{ _field_short_block_index, "palette_index", &structure_bsp_environment_object_palette_block },
	FIELD_PAD(2),
	{ _field_long_integer, "unique id*" },
	{ _field_tag, "exported object type" },
	{ _field_string, "scenario object name" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(lightmap_data_bitmap_group_reference, 'bitm');

GLOBAL_TAG_BLOCK(structure_bsp_lightmap_data_block, MAXIMUM_LIGHTMAP_GROUPS_PER_STRUCTURE, sizeof(struct structure_lightmap_data), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bitmap group", &lightmap_data_bitmap_group_reference },
	FIELD_TERMINATOR
};

TAG_STRUCT(visibility_struct, 'svis', "", sizeof(struct structure_precomputed_lighting_visiblity))
{
	{ _field_short_integer, "projection count*" },
	{ _field_short_integer, "cluster count*" },
	{ _field_short_integer, "volume count*" },
	FIELD_PAD(2),
	{ _field_data, "projections*", &projection_tag_data_definition },
	{ _field_data, "visibility clusters*", &visibility_clusters_tag_data_definition },
	{ _field_data, "cluster remap table*", &cluster_remap_table_tag_data_definition },
	{ _field_data, "visibility volumes*", &visibility_volumes_table_tag_data_definition },
	FIELD_TERMINATOR
};

TAG_ENUM(precomputed_lighting_light_type_enum, 3)
{
	"free standing",
	"attached to editor object",
	"attached to structure object"
};

GLOBAL_TAG_BLOCK(structure_bsp_precomputed_lighting_block, MAXIMUM_LIGHTS_PER_MAP, sizeof(struct structure_precomputed_lighting), NULL, NULL, NULL)
{
	{ _field_long_integer, "index*" },
	{ _field_enum, "light type*", &precomputed_lighting_light_type_enum },
	{ _field_char_integer, "attachment index*" },
	{ _field_char_integer, "object type*" },
	{ _field_struct, "visibility*", &visibility_struct },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_sound_cluster_portal_designators, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "portal designator*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_sound_cluster_interior_cluster_indices, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "interior cluster index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_sound_cluster_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(s_structure_sound_cluster), NULL, NULL, NULL)
{
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_block, "enclosing portal designators", &structure_sound_cluster_portal_designators },
	{ _field_block, "interior cluster indices", &structure_sound_cluster_interior_cluster_indices },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(transparent_planes_block, 32*k_kilo, sizeof(s_transparent_plane), NULL, NULL, NULL)
{
	{ _field_short_integer, "section index" },
	{ _field_short_integer, "part index" },
	{ _field_real_plane3d, "plane" },
	FIELD_TERMINATOR
};

TAG_ENUM(debug_info_render_line_type_enum, 7)
{
	"fog plane boundary edge",
	"fog plane internal edge",
	"fog zone floodfill",
	"fog zone cluster centroid",
	"fog zone cluster geometry",
	"fog zone portal centroid",
	"fog zone portal geometry"
};

GLOBAL_TAG_BLOCK(structure_bsp_debug_info_render_line_block, SHORT_MAX, sizeof(s_structure_debug_info_render_line), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &debug_info_render_line_type_enum },
	{ _field_short_integer, "code*" },
	{ _field_short_integer, "pad thai*" },
	FIELD_PAD(2),
	{ _field_real_point3d, "point 0*" },
	{ _field_real_point3d, "point 1*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_debug_info_indices_block, SHORT_MAX, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(cluster_debug_info_errors_flags, 3)
{
	"multiple fog planes",
	"fog zone collision",
	"fog zone immersion"
};

TAG_FLAGS(cluster_debug_info_warnings_flags, 3)
{
	"multiple visible fog planes",
	"visible fog cluster omission",
	"fog plane missed render-bsp"
};

GLOBAL_TAG_BLOCK(structure_bsp_cluster_debug_info_block, MAXIMUM_CLUSTERS_PER_STRUCTURE, sizeof(s_structure_cluster_debug_info), NULL, NULL, NULL)
{
	{ _field_word_flags, "errors*", &cluster_debug_info_errors_flags },
	{ _field_word_flags, "warnings*", &cluster_debug_info_warnings_flags },
	FIELD_PAD(28),
	{ _field_block, "lines*", &structure_bsp_debug_info_render_line_block },
	{ _field_block, "fog plane indices*", &structure_bsp_debug_info_indices_block },
	{ _field_block, "visible fog plane indices*", &structure_bsp_debug_info_indices_block },
	{ _field_block, "vis-fog omission cluster indices*", &structure_bsp_debug_info_indices_block },
	{ _field_block, "containing fog zone indices*", &structure_bsp_debug_info_indices_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_fog_plane_debug_info_block, MAXIMUM_FOG_PLANES_PER_STRUCTURE, sizeof(s_structure_fog_plane_debug_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "fog zone index*" },
	FIELD_PAD(24),
	{ _field_long_integer, "connected plane designator*" },
	{ _field_block, "lines*", &structure_bsp_debug_info_render_line_block },
	{ _field_block, "intersected cluster indices*", &structure_bsp_debug_info_indices_block },
	{ _field_block, "inf. extent cluster indices*", &structure_bsp_debug_info_indices_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_fog_zone_debug_info_block, MAXIMUM_FOG_ZONES_PER_STRUCTURE, sizeof(s_structure_fog_zone_debug_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "media index:scenario fog plane*" },
	{ _field_long_integer, "base fog plane index*" },
	FIELD_PAD(24),
	{ _field_block, "lines*", &structure_bsp_debug_info_render_line_block },
	{ _field_block, "immersed cluster indices*", &structure_bsp_debug_info_indices_block },
	{ _field_block, "bounding fog plane indices*", &structure_bsp_debug_info_indices_block },
	{ _field_block, "collision fog plane indices*", &structure_bsp_debug_info_indices_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_debug_info_block, 1, sizeof(s_structure_debug_info), NULL, NULL, NULL)
{
	FIELD_PAD(64),
	{ _field_block, "clusters*", &structure_bsp_cluster_debug_info_block },
	{ _field_block, "fog planes*", &structure_bsp_fog_plane_debug_info_block },
	{ _field_block, "fog zones*", &structure_bsp_fog_zone_debug_info_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_device_portal_association_block, k_maximum_machine_door_portal_associations, sizeof(s_structure_portal_device_machine_association), NULL, NULL, NULL)
{
	{ _field_struct, "device id", &scenario_object_id_struct },
	{ _field_short_integer, "first game portal index" },
	{ _field_short_integer, "game portal count" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_portal_to_portal_mapping_block, k_maximum_machine_door_portal_associations, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "portal index" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_portal_device_mapping_block, 1, sizeof(s_structure_portal_device_map), NULL, NULL, NULL)
{
	{ _field_block, "device portal associations", &structure_device_portal_association_block },
	{ _field_block, "game portal to portal map", &game_portal_to_portal_mapping_block },
	FIELD_TERMINATOR
};

TAG_STRUCT(render_lighting_struct, 'rnli', "", sizeof(struct render_lighting))
{
	{ _field_real_rgb_color, "ambient" },
	{ _field_real_vector3d, "shadow direction" },
	{ _field_real, "lighting_accuracy" },
	{ _field_real, "shadow opacity" },
	{ _field_real_rgb_color, "primary direction color" },
	{ _field_real_vector3d, "primary direction" },
	{ _field_real_rgb_color, "secondary direction color" },
	{ _field_real_vector3d, "secondary direction" },
	{ _field_short_integer, "sh index" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_fake_lightprobes_block, k_maximum_fake_lightprobes_per_structure_bsp, sizeof(struct s_object_fake_lightprobe), NULL, NULL, NULL)
{
	{ _field_struct, "object identifier*", &scenario_object_id_struct },
	{ _field_struct, "render lighting*", &render_lighting_struct },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(structure_bsp_decorators_reference, 'DECP');

static tag_field scenario_structure_bsp_fieldset_old[] =
{
	{ _field_block, "import info*", &global_tag_import_info_block },
	FIELD_PAD(4),
	{ _field_block, "collision materials*", &structure_collision_materials_block },
	{ _field_block, "collision bsp*", &global_collision_bsp_block },
	{ _field_real, "vehicle floor:world units#height below which vehicles get pushed up by an unstoppable force" },
	{ _field_real, "vehicle ceiling:world units#height above which vehicles get pushed down by an unstoppable force" },
	{ _field_block, "UNUSED nodes*", &UNUSED_structure_bsp_node_block },
	{ _field_block, "leaves*", &structure_bsp_leaf_block },
	{ _field_real_bounds, "world bounds x*" },
	{ _field_real_bounds, "world bounds y*" },
	{ _field_real_bounds, "world bounds z*" },
	{ _field_block, "surface references*", &structure_bsp_surface_reference_block },
	{ _field_data, "cluster data*", &structure_bsp_cluster_data_definition },
	{ _field_block, "cluster portals*", &structure_bsp_cluster_portal_block },
	{ _field_block, "fog planes*", &structure_bsp_fog_plane_block },
	FIELD_PAD(24),
	{ _field_block, "weather palette*", &structure_bsp_weather_palette_block },
	{ _field_block, "weather polyhedra*", &structure_bsp_weather_polyhedron_block },
	{ _field_block, "detail objects*", &structure_bsp_detail_object_data_block },
	{ _field_block, "clusters*", &structure_bsp_cluster_block },
	{ _field_block, "materials*", &global_geometry_material_block },
	{ _field_block, "sky owner cluster*", &structure_bsp_sky_owner_cluster_block },
	{ _field_block, "conveyor surfaces*", &structure_bsp_conveyor_surface_block },
	{ _field_block, "breakable surfaces*", &structure_bsp_breakable_surface_block },
	{ _field_block, "pathfinding data", &pathfinding_data_block },
	{ _field_block, "pathfinding edges*", &structure_bsp_pathfinding_edges_block },
	{ _field_block, "background sound palette*", &structure_bsp_background_sound_palette_block },
	{ _field_block, "sound environment palette*", &structure_bsp_sound_environment_palette_block },
	{ _field_data, "sound PAS data*", &structure_bsp_cluster_encoded_sound_data },
	{ _field_block, "markers*", &structure_bsp_marker_block },
	{ _field_block, "runtime decals*", &structure_bsp_runtime_decal_block },
	{ _field_block, "environment object palette*", &structure_bsp_environment_object_palette_block },
	{ _field_block, "environment objects*", &structure_bsp_environment_object_block },
	{ _field_block, "lightmaps*", &structure_bsp_lightmap_data_block },
	FIELD_PAD(4),
	{ _field_block, "leaf map leaves*", &global_map_leaf_block },
	{ _field_block, "leaf map connections*", &global_leaf_connection_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	{ _field_block, "precomputed lighting*", &structure_bsp_precomputed_lighting_block },
	{ _field_block, "instanced geometries definitions*", &structure_bsp_instanced_geometry_definition_block },
	{ _field_block, "instanced geometry instances*", &structure_bsp_instanced_geometry_instances_block },
	{ _field_block, "", &structure_bsp_sound_cluster_block },
	{ _field_block, "", &structure_bsp_sound_cluster_block },
	{ _field_block, "transparent planes*", &transparent_planes_block },
	FIELD_PAD(96),
	{ _field_real, "vehicle sperical limit radius#distances this far from the limit origin and greater will pull you the fuck back in." },
	{ _field_real_point3d, "vehicle sperical limit center#center of the space in which the vehicle can move." },
	{ _field_block, "debug info*", &structure_bsp_debug_info_block },
	{ _field_tag_reference, "decorators", &structure_bsp_decorators_reference },
	{ _field_struct, "structure_physics*", &global_structure_physics_struct },
	{ _field_block, "water definitions", &global_water_definitions_block },
	{ _field_block, "", &structure_portal_device_mapping_block },
	{ _field_block, "", &structure_bsp_audibility_block },
	{ _field_block, "", &structure_bsp_fake_lightprobes_block },
	{ _field_block, "decorators", &decorator_placement_definition_block },
	FIELD_TERMINATOR
};

static tag_field_set scenario_structure_bsp_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_structure_bsp_fieldset_old, 0, NULL, sizeof(struct structure_bsp))
};

static TAG_BLOCK_WITH_FIELD_SETS(scenario_structure_bsp_block, "scenario_structure_bsp", 1, scenario_structure_bsp_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_DEFINITION(scenario_structure_bsp, STRUCTURE_BSP_TAG, 5, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, structure_bsp_postprocess, NULL, structure_bsp_build_geometry, 8, scenario_structure_bsp_block);

#endif

/* ---------- private code */

#ifdef TAG_BUILD

static void structure_cluster_delete(tag_block *block, long element_index)
{
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_cluster);

	geometry_cache_block_delete(&cluster->block_info);
}

static void adjust_decal_position(scenario_decal const *decal, real_point3d *position)
{
	real_euler_angles2d angles;
	real_vector3d direction;

	angles.yaw = decal->yaw * DECAL_YAW_SCALE;
	angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
	vector3d_from_euler_angles2d(&direction, &angles);
	point_from_line3d(&decal->position, &direction, -DECAL_CLUSTER_TEST_DISTANCE, position);
}

/* the name is ours */
static long structure_bsp_cluster_index_from_point(structure_bsp const *structure, real_point3d const *point)
{
	long leaf_index = bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 265, structure)->collision_bsp, 0, collision_bsp)->bsp3d, 0, point);

	return leaf_index == NONE ? NONE : TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 266, structure)->leaves, leaf_index, structure_leaf)->cluster_index;
}

static int __cdecl compare_decals(void const *a, void const *b)
{
	scenario_decal const *lhs = (scenario_decal const *)a;
	scenario_decal const *rhs = (scenario_decal const *)b;
	real_point3d lhs_pos;
	real_point3d rhs_pos;

	match_assert(THIS_FILE, 293, sort_structure_bsp);
	match_assert(THIS_FILE, 294, lhs);
	match_assert(THIS_FILE, 295, rhs);

	adjust_decal_position(lhs, &lhs_pos);
	adjust_decal_position(rhs, &rhs_pos);

	return structure_bsp_cluster_index_from_point(sort_structure_bsp, &lhs_pos) - structure_bsp_cluster_index_from_point(sort_structure_bsp, &rhs_pos);
}

static bool structure_bsp_postprocess(long tag_index, bool for_editing)
{
	structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	bool success = true;

	if (!for_editing)
	{
		tag_block_resize(&structure->nodes, 0);

		{
			c_tag_group_dependencies_tracking_suspender shader_suppressor;
			long material_index;

			geometry_postprocess_materials(tag_index, &structure->materials);

			for (material_index = 0; material_index < structure->materials.count; material_index++)
			{
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 453, structure)->materials, material_index, geometry_material);

				if (material->shader.index != NONE)
				{
					s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

					if (!shader->material_name)
					{
						error(_error_category_environment_materials, _error_silent, "### WARNING structure '%s' material #%d shader '%s' has no material name",
							tag_get_name(tag_index), material_index, tag_get_name(material->shader.index));
					}
				}
			}

			if (success)
			{
				long cluster_index;

				for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
				{
					structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 479, structure)->clusters, cluster_index, structure_cluster);

					if (cluster->cluster_data.count > 0)
					{
						structure_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 483, cluster)->cluster_data, 0, structure_cluster_data);

						geometry_postprocess_check_material_transparency(tag_index, &cluster_data->section, &structure->materials);
					}
					else if (!cluster->block_info.flags.test(_geometry_block_cached_bit))
					{
						error(_error_silent, "### ERROR structure bsp '%s' cluster #%d has no section data", tag_get_name(tag_index), cluster_index);
						success = false;
					}
				}
			}

			if (success)
			{
				long material_index;

				for (material_index = 0; material_index < structure->collision_materials.count; material_index++)
				{
					structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 504, structure)->collision_materials, material_index, structure_collision_material);

					material->runtime_global_material_type = k_global_material_type_invalid;

					if (material->shader.index != NONE)
					{
						s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

						material->runtime_global_material_type = global_material_name_resolve(shader->material_name);
					}

					if (!global_get_material(material->runtime_global_material_type))
					{
						material->runtime_global_material_type = k_global_material_type_default;
					}
				}
			}
		}

		if (success)
		{
			{
				long object_index;

				for (object_index = 0; object_index < structure->environment_objects.count; object_index++)
				{
					structure_environment_object *object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 529, structure)->environment_objects, object_index, structure_environment_object);
					long object_type = object_type_from_group_tag(object->exported_object_type);

					if (object_type == NONE)
					{
						object_type = _object_type_scenery;
						object->exported_object_type = object_type_definition_get(_object_type_scenery)->group_tag;
					}

					if (object->palette_index != NONE)
					{
						structure_environment_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 540, structure)->environment_object_palette, object->palette_index, structure_environment_object_palette_entry);

						SET_FLAG(palette_entry->runtime_object_type_flags, object_type, true);
					}
				}
			}

			{
				scenario *scenario = global_scenario_try_and_get();

				if (scenario)
				{
					c_tag_group_dependencies_tracking_suspender structure_object_suppressor;
					short reference_index = scenario_get_structure_bsp_reference_index_by_name(scenario, tag_get_name(tag_index), false);

					match_assert(THIS_FILE, 556, reference_index!=NONE);
					scenario_attach_structure_bsp(global_scenario_index, tag_index, reference_index);
				}
			}

			{
				structure_detail_object_data *detail_object_data = match_assert_return(THIS_FILE, 563, structure)->detail_object_data.count ? TAG_BLOCK_GET_ELEMENT(&structure->detail_object_data, 0, structure_detail_object_data) : NULL;
				scenario *scenario = global_scenario_try_and_get();
				bool valid;

				if (!detail_object_data)
				{
					tag_block_add_element(&structure->detail_object_data);
					detail_object_data = match_assert_return(THIS_FILE, 570, structure)->detail_object_data.count ? TAG_BLOCK_GET_ELEMENT(&structure->detail_object_data, 0, structure_detail_object_data) : NULL;
					match_assert(THIS_FILE, 572, detail_object_data);
				}

				valid = scenario && scenario->detail_object_collection_palette.count && detail_object_data->cells.count && detail_object_data->detail_objects.count && detail_object_data->detail_objects_counts.count;
				SET_FLAG(detail_object_data->flags, _structure_detail_object_data_valid_bit, valid);
				SET_FLAG(detail_object_data->flags, _structure_detail_object_data_dirty_bit, false);

				if (!valid && (detail_object_data->cells.count || detail_object_data->detail_objects.count || detail_object_data->detail_objects_counts.count))
				{
					tag_block_resize(&detail_object_data->cells, 0);
					tag_block_resize(&detail_object_data->detail_objects, 0);
					tag_block_resize(&detail_object_data->detail_objects_counts, 0);
					error(_error_silent, "invalid detail object data in structure %s", tag_get_name(tag_index));
				}

				if (valid)
				{
					postprocess_detail_objects(scenario, detail_object_data);
				}
			}

			{
				scenario *scenario = global_scenario_try_and_get();

				if (scenario)
				{
					long fog_plane_index;

					for (fog_plane_index = 0; fog_plane_index < structure->fog_planes.count; fog_plane_index++)
					{
						s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 611, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

						fog_plane->runtime_global_material_type = k_global_material_type_invalid;

						if (IN_RANGE(fog_plane->scenario_planar_fog_index, 0, scenario->planar_fog_palette.count - 1))
						{
							s_scenario_planar_fog_palette_entry *planar_fog = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 617, scenario)->planar_fog_palette, fog_plane->scenario_planar_fog_index, s_scenario_planar_fog_palette_entry);

							fog_plane->runtime_global_material_type = planar_fog->runtime_global_material_type;
						}
					}
				}
			}

			{
				scenario *scenario = global_scenario_try_and_get();

				if (scenario)
				{
					long cluster_data_index = NONE;
					long index;

					for (index = 0; index < scenario->cluster_data.count; index++)
					{
						scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 635, scenario)->cluster_data, index, scenario_cluster_data);

						if (tag_loaded(cluster_data->structure_bsp.group_tag, cluster_data->structure_bsp.name) == tag_index)
						{
							cluster_data_index = index;
							break;
						}
					}

					if (cluster_data_index != NONE && cluster_data_index < scenario->cluster_data.count)
					{
						scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 647, scenario)->cluster_data, cluster_data_index, scenario_cluster_data);
						bool structure_changed = scenario_cluster_data_is_out_of_date(global_scenario_index, cluster_data_index);
						long centroid_count;
						long cluster_index;

						tag_block_delete_all_elements(&structure->background_sound_palette);
						tag_block_delete_all_elements(&structure->sound_environment_palette);
						tag_block_delete_all_elements(&structure->weather_palette);

						centroid_count = cluster_data->cluster_centroids.count;
						tag_block_resize(&cluster_data->background_sounds, centroid_count);
						tag_block_resize(&cluster_data->sound_environments, centroid_count);
						tag_block_resize(&cluster_data->weather_properties, centroid_count);
						tag_block_resize(&cluster_data->atmospheric_fog_properties, centroid_count);

						for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
						{
							structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 668, structure)->clusters, cluster_index, structure_cluster);
							long source_index = NONE;

							if (!structure_changed)
							{
								source_index = cluster_index;
							}
							else
							{
								real_point3d cluster_centroid;
								real closest_distance_squared;
								long point_index;

								rectangle3d_center(&cluster->bounds, &cluster_centroid);
								closest_distance_squared = REAL_MAX;

								for (point_index = 0; point_index < cluster_data->cluster_centroids.count; point_index++)
								{
									real_point3d const *centroid = TAG_BLOCK_GET_ELEMENT(&cluster_data->cluster_centroids, point_index, real_point3d);
									real distance_squared = distance_squared3d(&cluster_centroid, centroid);

									if (distance_squared < closest_distance_squared)
									{
										closest_distance_squared = distance_squared;
										source_index = point_index;
									}
								}
							}

							if (source_index != NONE
								&& IN_RANGE(source_index, 0, cluster_data->background_sounds.count - 1)
								&& IN_RANGE(source_index, 0, cluster_data->sound_environments.count - 1)
								&& IN_RANGE(source_index, 0, cluster_data->weather_properties.count - 1)
								&& IN_RANGE(source_index, 0, cluster_data->atmospheric_fog_properties.count - 1))
							{
								scenario_cluster_property *background_sound = TAG_BLOCK_GET_ELEMENT(&cluster_data->background_sounds, source_index, scenario_cluster_property);
								scenario_cluster_property *sound_environment = TAG_BLOCK_GET_ELEMENT(&cluster_data->sound_environments, source_index, scenario_cluster_property);
								scenario_cluster_property *weather = TAG_BLOCK_GET_ELEMENT(&cluster_data->weather_properties, source_index, scenario_cluster_property);
								scenario_cluster_property *atmospheric_fog = TAG_BLOCK_GET_ELEMENT(&cluster_data->atmospheric_fog_properties, source_index, scenario_cluster_property);

								cluster->background_sound_palette_index = background_sound->palette_index;
								cluster->sound_environment_palette_index = sound_environment->palette_index;
								cluster->weather_palette_index = weather->palette_index;
								cluster->scenario_atmospheric_fog_index = (char)atmospheric_fog->palette_index;
							}
							else
							{
								cluster->background_sound_palette_index = NONE;
								cluster->sound_environment_palette_index = NONE;
								cluster->weather_palette_index = NONE;
								cluster->scenario_atmospheric_fog_index = NONE;
							}
						}

						duplicate_recursive_tag_block_elements(&scenario->background_sound_palette, &structure->background_sound_palette);
						duplicate_recursive_tag_block_elements(&scenario->sound_environment_palette, &structure->sound_environment_palette);
						duplicate_recursive_tag_block_elements(&scenario->weather_palette, &structure->weather_palette);
					}

					tag_block_delete_all_elements(&structure->ambience_sound_clusters);
					structure_sound_clusters_build(tag_index, &structure_cluster::background_sound_palette_index, &structure_cluster::ambience_sound_cluster_index, &structure->ambience_sound_clusters);
					tag_block_delete_all_elements(&structure->reverb_sound_clusters);
					structure_sound_clusters_build(tag_index, &structure_cluster::sound_environment_palette_index, &structure_cluster::reverb_sound_cluster_index, &structure->reverb_sound_clusters);
				}
			}

			if (!game_in_editor())
			{
				scenario *scenario = global_scenario_try_and_get();
				long index;

				for (index = 0; index < structure->clusters.count; index++)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 752, structure)->clusters, index, structure_cluster);

					cluster->first_runtime_decal_index = NONE;
					cluster->runtime_decal_count = 0;
				}

				tag_block_resize(&structure->runtime_decals, 0);

				if (scenario && scenario->decals.count)
				{
					long last_cluster_index = NONE;
					long next_index = 0;
					unsigned long touched_clusters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)] = { 0 };

					sort_structure_bsp = structure;
					qsort(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 768, scenario)->decals, 0, scenario_decal), scenario->decals.count, sizeof(scenario_decal), compare_decals);

					for (index = 0; index < scenario->decals.count; index++)
					{
						scenario_decal *decal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 772, scenario)->decals, index, scenario_decal);
						scenario_decal_palette_entry *palette_entry = decal->palette_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 773, scenario)->decal_palette, decal->palette_index, scenario_decal_palette_entry);

						if (palette_entry && palette_entry->reference.index != NONE)
						{
							long current_cluster_index;
							real_point3d position;

							adjust_decal_position(decal, &position);
							current_cluster_index = structure_bsp_cluster_index_from_point(structure, &position);

							match_vassert(THIS_FILE, 784, current_cluster_index==last_cluster_index || (current_cluster_index!=NONE && !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 784, touched_clusters), current_cluster_index)),
								"current_cluster_index==last_cluster_index || (current_cluster_index!=NONE && !BIT_VECTOR_TEST_FLAG(touched_clusters, current_cluster_index))");

							if (current_cluster_index != NONE)
							{
								structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 788, structure)->clusters, current_cluster_index, structure_cluster);
								long new_index = tag_block_add_element(&structure->runtime_decals);
								structure_runtime_decal *runtime_decal;
								real_euler_angles2d angles;
								real_vector3d direction;

								match_assert(THIS_FILE, 791, new_index==next_index);

								if (cluster->first_runtime_decal_index == NONE)
								{
									cluster->first_runtime_decal_index = (short)next_index;
								}

								cluster->runtime_decal_count++;

								runtime_decal = structure_bsp_get_runtime_decal(structure, next_index);
								runtime_decal->position = decal->position;
								runtime_decal->palette_index = (byte)decal->palette_index;
								runtime_decal->yaw = decal->yaw;
								runtime_decal->pitch = decal->pitch;

								angles.yaw = decal->yaw * DECAL_YAW_SCALE;
								angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
								vector3d_from_euler_angles2d(&direction, &angles);
								point_from_line3d(&runtime_decal->position, &direction, -DECAL_CLUSTER_TEST_DISTANCE, &runtime_decal->position);

								next_index++;
								BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 822, touched_clusters), current_cluster_index, true);
							}

							last_cluster_index = current_cluster_index;
						}
					}
				}
			}

			{
				short index;
				short silent_cluster_count = 0;

				for (index = 0; index < structure->clusters.count; index++)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 838, structure)->clusters, index, structure_cluster);

					if (cluster->background_sound_palette_index == NONE || cluster->sound_environment_palette_index == NONE)
					{
						silent_cluster_count++;
					}
				}

				if (silent_cluster_count != 0 && silent_cluster_count < structure->clusters.count)
				{
					error(_error_category_sound, _error_silent, "WARNING: %d of %d clusters in structure_bsp %s have no background sound or sound environment.", silent_cluster_count, structure->clusters.count, tag_get_name(tag_index));
				}
			}

		}

		if (success)
		{
			success = structure_bsp_prepare_for_cache(tag_index, NULL);
		}

		if (success)
		{
			long definition_index;

			for (definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
			{
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

				if (definition->bsp.surfaces.count > 0)
				{
					if (tag_block_resize(&definition->bsp_physics, 1))
					{
						s_collision_bsp_physics_definition *physics = TAG_BLOCK_GET_ELEMENT(&definition->bsp_physics, 0, s_collision_bsp_physics_definition);

						collision_bsp_physics_build(physics, &definition->bsp, NONE);
					}
					else
					{
						error(_error_log, "### OUT OF MEMORY failed to add bsp physics for instance definition #%d", definition_index);
						success = false;
					}
				}
			}
		}

		if (success)
		{
			long instance_index;

			for (instance_index = 0; instance_index < structure->instanced_geometry_instances.count; instance_index++)
			{
				structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

				matrix4x3_transform_point(&instance->world_transform, &definition->bounding_sphere_center, &instance->world_bounding_sphere_center);
				instance->world_bounding_sphere_radius = instance->world_transform.scale * definition->bounding_sphere_radius;
			}
		}

		{
			long leaf_index;

			for (leaf_index = 0; leaf_index < structure->leaves.count; leaf_index++)
			{
				structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 896, structure)->leaves, leaf_index, structure_leaf);
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 897, structure)->clusters, leaf->cluster_index, structure_cluster);

				if (cluster->index_reorder_table.count > 0)
				{
					long reference_index;

					for (reference_index = 0; reference_index < leaf->surface_reference_count; reference_index++)
					{
						structure_surface_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 903, structure)->surface_references, reference_index + leaf->first_surface_reference_index, structure_surface_reference);
						word const *strip_index = TAG_BLOCK_GET_ELEMENT(&cluster->index_reorder_table, reference->strip_index, word);
						reference->strip_index = *strip_index;
						reference->lightmap_triangle_index = *strip_index / 3;
					}
				}
			}
		}

		{
			long cluster_index;

			for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 914, structure)->clusters, cluster_index, structure_cluster);

				tag_block_delete_all_elements(&cluster->index_reorder_table);
			}
		}

		{
			long definition_index;

			for (definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
			{
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

				if (definition->index_reorder_table.count > 0)
				{
					long leaf_index;

					for (leaf_index = 0; leaf_index < definition->render_leaves.count; leaf_index++)
					{
						structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&definition->render_leaves, leaf_index, structure_leaf);
						long reference_index;

						for (reference_index = 0; reference_index < leaf->surface_reference_count; reference_index++)
						{
							structure_surface_reference *reference = TAG_BLOCK_GET_ELEMENT(&definition->surface_references, reference_index + leaf->first_surface_reference_index, structure_surface_reference);
							word const *strip_index = TAG_BLOCK_GET_ELEMENT(&definition->index_reorder_table, reference->strip_index, word);
							reference->strip_index = *strip_index;
							reference->lightmap_triangle_index = *strip_index / 3;
						}
					}

					tag_block_delete_all_elements(&definition->index_reorder_table);
				}
			}
		}

		{
			scenario *scenario = global_scenario_try_and_get();

			if (scenario)
			{
				long portal_index;

				for (portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
				{
					cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 949, structure)->cluster_portals, portal_index, cluster_portal);

					if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
					{
						long comment_index = tag_block_add_element(&scenario->comments);

						if (comment_index != NONE)
						{
							scenario_comment *comment = TAG_BLOCK_GET_ELEMENT(&scenario->comments, comment_index, scenario_comment);

							comment->position = portal->centroid;
							csstrnzcpy(comment->name, "door portal", sizeof(comment->name));
						}
					}
				}
			}
		}

		collision_instanced_geometry_build_mopp_codes(tag_index);

		{
			long bad_surface_count = structure_bsp_count_bad_surfaces(tag_index);

			if (bad_surface_count > 0)
			{
				error(_error_category_environment, _error_silent, "### WARNING structure bsp '%s' has %d nonconvex surfaces", tag_get_name(tag_index), bad_surface_count);
			}
		}

		if (!structure->audibility.count)
		{
			error(_error_category_environment, _error_silent, "### WARNING structure bsp '%s' needs to be reimported for new audibility", tag_get_name(tag_index));
		}
	}

	return success;
}

bool structure_bsp_prepare_for_cache(long tag_index, c_tag_file_cache_writer *cache_interface)
{
	bool success = true;
	structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

	match_assert(THIS_FILE, 362, structure);

	if (structure->import_info.count)
	{
		structure->import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 368, structure)->import_info, 0, tag_import_info));
		tag_block_delete_all_elements(&structure->import_info);
	}

	if (success)
	{
		long cluster_index;

		for (cluster_index = 0; success && cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 376, structure)->clusters, cluster_index, structure_cluster);

			success = success && geometry_section_prepare_for_cache(tag_index, cluster, sizeof(structure_cluster), &cluster->cluster_data, &cluster->block_info, 3, cache_interface);
		}
	}

	if (success)
	{
		long definition_index;

		for (definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
		{
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

			/* the size is that of the render info, which is the beginning of the definition */
			success = success && geometry_section_prepare_for_cache(tag_index, definition, offsetof(structure_instanced_geometry_definition, geometry_checksum), &definition->render_data, &definition->block_info, 3, cache_interface);
		}
	}

	if (success && structure->water_definitions.count > 0)
	{
		s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&structure->water_definitions, 0, s_water_definition);

		success = success && geometry_section_prepare_for_cache(tag_index, water, sizeof(s_water_definition), &water->section, &water->block_info, 3, cache_interface);
	}

	return success;
}

long structure_bsp_count_bad_surfaces(long tag_index)
{
	structure_bsp const *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	long bad_surface_count = collision_bsp_count_bad_surfaces(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 991, structure)->collision_bsp, 0, collision_bsp));
	long definition_index;

	for (definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
	{
		bad_surface_count = collision_bsp_count_bad_surfaces(&TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition)->bsp) + bad_surface_count;
	}

	return bad_surface_count;
}

static bool structure_cluster_postprocess(long tag_index, structure_cluster *cluster, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (!cluster->block_info.flags.test(_geometry_block_cached_bit))
		{
			structure_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 191, cluster)->cluster_data, 0, structure_cluster_data);
			bool empty = cluster_data->section.raw_vertices.count == 0;

			geometry_block_info_initialize(&cluster->block_info);

			if (geometry_postprocess(tag_index, &cluster_data->section, &cluster->section_info))
			{
				get_runtime_platform_type();
			}
			else
			{
				success = empty;
			}

			success = success && geometry_section_build_block_info(tag_index, &cluster->cluster_data, &cluster->block_info);
		}
		else
		{
			success = success && geometry_section_verify_block_info(tag_index, &cluster->cluster_data, &cluster->block_info);
		}
	}

	return success;
}

bool structure_bsp_build_geometry(long tag_index, c_tag_file_cache_writer *cache_interface)
{
	bool success = true;
	structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

	match_assert(THIS_FILE, 315, structure);

	if (success)
	{
		long cluster_index;

		for (cluster_index = 0; success && cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 321, structure)->clusters, cluster_index, structure_cluster);

			success = success && structure_cluster_postprocess(tag_index, cluster, false);
		}
	}

	if (success)
	{
		long definition_index;

		for (definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
		{
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

			success = success && structure_instanced_geometry_definition_postprocess(tag_index, definition, false);
		}
	}

	if (success && structure->water_definitions.count > 0)
	{
		s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&structure->water_definitions, 0, s_water_definition);

		success = success && water_definition_postprocess(tag_index, water, false);
	}

	if (success)
	{
		success = structure_bsp_prepare_for_cache(tag_index, cache_interface);
	}

	return success;
}

static void structure_cluster_data_old_delete(tag_block *block, long element_index)
{
	structure_cluster_data_old *cluster_data = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_cluster_data_old);

	geometry_delete(&cluster_data->section);
}

static void structure_cluster_data_delete(tag_block *block, long element_index)
{
	structure_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_cluster_data);

	geometry_delete(&cluster_data->section);
}

static bool load_old_structure_bsp_leaf(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0)
	{
		match_vwarn(THIS_FILE, 2037, false, "unknown structure_bsp leaf version");
		return false;
	}

	long count = MIN(old_count, new_count);
	structure_leaf_v1 *old_leaves = (structure_leaf_v1 *)old_elements;
	structure_leaf *new_leaves = (structure_leaf *)new_elements;
	long index;

	for (index = 0; index < count; index++)
	{
		structure_leaf_v1 *old_leaf = &old_leaves[index];
		structure_leaf *new_leaf = &new_leaves[index];

		new_leaf->cluster_index = old_leaf->cluster_index;
		new_leaf->first_surface_reference_index = old_leaf->first_surface_reference_index;
		new_leaf->surface_reference_count = old_leaf->surface_reference_count;
	}

	return true;
}

static bool load_old_structure_bsp_surface_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0)
	{
		match_vwarn(THIS_FILE, 2120, false, "unknown structure_bsp surface reference version");
		return false;
	}

	long count = MIN(old_count, new_count);
	structure_surface_reference_v1 *old_refs = (structure_surface_reference_v1 *)old_elements;
	structure_surface_reference *new_refs = (structure_surface_reference *)new_elements;
	long index;

	for (index = 0; index < count; index++)
	{
		structure_surface_reference_v1 *old_ref = &old_refs[index];
		structure_surface_reference *new_ref = &new_refs[index];

		if (!VALID_INDEX(old_ref->lightmap_triangle_index, UNSIGNED_SHORT_MAX))
		{
			return false;
		}

		new_ref->lightmap_triangle_index = (word)old_ref->lightmap_triangle_index;

		if (!VALID_INDEX(old_ref->index, UNSIGNED_SHORT_MAX))
		{
			return false;
		}

		new_ref->strip_index = (word)old_ref->index;
		new_ref->bsp3d_node_index = old_ref->bsp3d_node_index;
	}

	return true;
}

static bool load_old_structure_bsp_cluster(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	if (version != 0)
	{
		match_vwarn(THIS_FILE, 2927, false, "unknown structure_bsp cluster version");
		return false;
	}

	long count = MIN(old_count, new_count);
	structure_cluster_v1 *old_clusters = (structure_cluster_v1 *)old_elements;
	structure_cluster_v2 *new_clusters = (structure_cluster_v2 *)new_elements;
	long index;

	for (index = 0; index < count; index++)
	{
		structure_cluster_v1 *old_cluster = &old_clusters[index];
		structure_cluster_v2 *new_cluster = &new_clusters[index];
		structure_cluster_data_old *cluster_data;

		if (tag_block_resize(&new_cluster->cluster_data, 1))
		{
			tag_block const *cluster_data_block = &new_cluster->cluster_data;
			long const element_size = sizeof(structure_cluster_data_old);

			if (!cluster_data_block->definition
				|| !cluster_data_block->definition->current_field_set
				|| cluster_data_block->definition->current_field_set->element_size != element_size)
			{
				success = false;
				break;
			}

			cluster_data = TAG_BLOCK_GET_ELEMENT(&new_cluster->cluster_data, 0, structure_cluster_data_old);
		}
		else
		{
			success = false;
			break;
		}

		csmemcpy(&cluster_data->section, &old_cluster->section, sizeof(cluster_data->section));
		cluster_data->strip_segments = old_cluster->strip_segments;
		cluster_data->strip_segment_references = old_cluster->strip_segment_references;
		csmemcpy(&cluster_data->isq_info, &old_cluster->isq_info, sizeof(cluster_data->isq_info));

		csmemcpy(&new_cluster->section_info, &old_cluster->section_info, sizeof(new_cluster->section_info));
		new_cluster->bounds = old_cluster->bounds;
		new_cluster->scenario_sky_index = (char)old_cluster->sky_index;
		new_cluster->scenario_visible_sky_index = (char)old_cluster->visible_sky_index;
		new_cluster->planar_fog_designator = (char)old_cluster->planar_fog_designator;
		new_cluster->background_sound_palette_index = old_cluster->background_sound_palette_index;
		new_cluster->sound_environment_palette_index = old_cluster->sound_environment_palette_index;
		new_cluster->weather_palette_index = old_cluster->weather_palette_index;
		new_cluster->ambience_sound_cluster_index = NONE;
		new_cluster->reverb_sound_cluster_index = NONE;
		new_cluster->first_runtime_decal_index = old_cluster->first_runtime_decal_index;
		new_cluster->runtime_decal_count = old_cluster->runtime_decal_count;
		csmemcpy(&new_cluster->subclusters, &old_cluster->subclusters, sizeof(new_cluster->subclusters));
		csmemcpy(&new_cluster->predicted_resources, &old_cluster->predicted_resources, sizeof(new_cluster->predicted_resources));
		csmemcpy(&new_cluster->portal_indices, &old_cluster->portal_indices, sizeof(new_cluster->portal_indices));
		new_cluster->checksum_from_structure = old_cluster->checksum_from_structure;
	}

	return success;
}

static int __cdecl compare_subparts(void const *lhs, void const *rhs)
{
	geometry_subpart const *a = (geometry_subpart const *)lhs;
	geometry_subpart const *b = (geometry_subpart const *)rhs;

	if ((short)a->part_index < (short)b->part_index)
	{
		return -1;
	}
	else if ((short)a->part_index > (short)b->part_index)
	{
		return 1;
	}
	else if (a->indices_start_index < b->indices_start_index)
	{
		return -1;
	}
	else
	{
		return 1;
	}
}

void geometry_section_sort_subparts(tag_block *subparts, tag_block *parts)
{
	if (subparts->count > 0)
	{
		void *tag_block_address = tag_block_get_address(subparts);
		long subpart_index;

		match_assert(THIS_FILE, 3029, tag_block_address);
		qsort(tag_block_address, subparts->count, sizeof(geometry_subpart), compare_subparts);

		for (subpart_index = 0; subpart_index < subparts->count; subpart_index++)
		{
			geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(subparts, subpart_index, geometry_subpart);
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(parts, (short)subpart->part_index, geometry_part);

			if (part->first_subpart_index == k_maximum_parts_per_cluster)
			{
				part->first_subpart_index = (short)subpart_index;
				part->subpart_count = 1;
			}
			else
			{
				part->subpart_count++;
			}
		}
	}
}

/* The strips of a part are brought together, and every part of a subcluster becomes a subpart. */
void geometry_section_build_subparts_from_subclusters(geometry_section *section, structure_cluster_data_old *old_cluster_data, tag_block *subclusters, tag_block *index_reorder_table)
{
	geometry_section *new_section = section;
	tag_block *new_parts = &new_section->parts;
	tag_block *new_subparts = &new_section->subparts;
	tag_block *new_indices = &new_section->indices;
	word old_indices[MAXIMUM_INDICES_PER_OLD_CLUSTER];

	tag_block_resize(index_reorder_table, new_indices->count);
	match_assert(THIS_FILE, 3058, _countof(old_indices) >= new_indices->count);

	for (long index = 0; index < new_indices->count; index++)
	{
		word *new_index = TAG_BLOCK_GET_ELEMENT(new_indices, index, word);

		old_indices[index] = *new_index;

		word *reordered_index = TAG_BLOCK_GET_ELEMENT(index_reorder_table, index, word);

		*reordered_index = (word)index;
	}

	tag_block_resize(new_subparts, 0);

	for (long part_index = 0; part_index < new_parts->count; part_index++)
	{
		geometry_part *part = TAG_BLOCK_GET_ELEMENT(new_parts, part_index, geometry_part);

		part->first_subpart_index = k_maximum_parts_per_cluster;
		part->subpart_count = 0;
		part->indices_length = 0;
	}

	long const maximum_part_count = k_maximum_parts_per_cluster;
	struct
	{
		long part_index;
		long strip_start_index;
		long strip_length;
	} helpers[maximum_part_count];
	short used_part_count;

	for (long subcluster_index = 0; subcluster_index < subclusters->count; subcluster_index++)
	{
		for (long index = 0; index < maximum_part_count; index++)
		{
			helpers[index].part_index = NONE;
			helpers[index].strip_start_index = 0;
			helpers[index].strip_length = 0;
		}

		used_part_count = 0;

		structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(subclusters, subcluster_index, structure_subcluster);

		for (long reference_index = 0; reference_index < subcluster->strip_reference_count; reference_index++)
		{
			structure_indices_segment_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3099, old_cluster_data)->strip_segment_references, subcluster->first_strip_reference_index + reference_index, structure_indices_segment_reference);
			structure_indices_segment *segment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3101, old_cluster_data)->strip_segments, reference->strip_segment_index, structure_indices_segment);
			structure_indices_segment *next_segment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3103, old_cluster_data)->strip_segments, reference->strip_segment_index + 1, structure_indices_segment);
			long start_index = segment->strip_start_index;
			long end_index = next_segment->strip_start_index;
			long index_count = end_index - start_index;
			short part_index = reference->part_index;
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(new_parts, part_index, geometry_part);

			if (helpers[part_index].part_index == NONE)
			{
				helpers[part_index].part_index = part_index;
				helpers[part_index].strip_start_index = part->indices_length + part->indices_start_index;

				for (long index = start_index; index < end_index; index++)
				{
					word *new_index = TAG_BLOCK_GET_ELEMENT(new_indices, part->indices_start_index + part->indices_length + (index - start_index), word);

					*new_index = old_indices[index];

					word *reordered_index = TAG_BLOCK_GET_ELEMENT(index_reorder_table, index, word);

					*reordered_index = (word)(part->indices_start_index + part->indices_length + (index - start_index));
				}

				part->indices_length += index_count;
				helpers[part_index].strip_length += index_count;
				used_part_count++;
			}
			else
			{
				for (long index = start_index; index < end_index; index++)
				{
					word *new_index = TAG_BLOCK_GET_ELEMENT(new_indices, part->indices_start_index + part->indices_length + (index - start_index), word);

					*new_index = old_indices[index];

					word *reordered_index = TAG_BLOCK_GET_ELEMENT(index_reorder_table, index, word);

					*reordered_index = (word)(part->indices_start_index + part->indices_length + (index - start_index));
				}

				part->indices_length += index_count;
				helpers[part_index].strip_length += index_count;
			}
		}

		for (short index = 0; index < maximum_part_count; index++)
		{
			if (helpers[index].part_index != NONE && helpers[index].strip_length >= 3)
			{
				long subpart_index = tag_block_add_element(new_subparts);
				geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(new_subparts, subpart_index, geometry_subpart);

				subpart->indices_start_index = (word)helpers[index].strip_start_index;
				subpart->indices_length = (word)helpers[index].strip_length;
				subpart->part_index = (word)helpers[index].part_index;
			}
		}
	}

	geometry_section_sort_subparts(new_subparts, new_parts);
}

/* The mopp code gives the subparts back in the order in which it was built. The first half of the table leads from there to the subpart,
   the second half back. */
void geometry_section_write_subpart_mopp(c_geometry_section_shape const *cluster_shape, hkMoppCode const *mopp_code, hkArray<hkShapeKey> *order_table)
{
	match_assert(THIS_FILE, 3178, cluster_shape && order_table);

	geometry_section *section = cluster_shape->m_section;
	long total_entries = order_table->getSize();

	tag_data_resize(&section->visibility_mopp_code, 0);
	tag_block_resize(&section->mopp_reorder_table, 2 * total_entries);

	if (total_entries > 0)
	{
		match_assert(THIS_FILE, 3189, mopp_code!=NULL);

		if (mopp_code_data_add_mopp_code(&section->visibility_mopp_code, mopp_code) == NONE)
		{
			match_vassert(THIS_FILE, 3192, false, "couldn't write the mopp code data to the section (ben should increase the tag data size)");
		}

		match_assert(THIS_FILE, 3194, section->visibility_mopp_code.size>0);
		match_assert(THIS_FILE, 3195, mopp_code_data_get_mopp_code(&section->visibility_mopp_code, 0)->getReferenceCount()==1);
	}

	for (long entry_index = 0; entry_index < total_entries; entry_index++)
	{
		word *reorder_element = geometry_section_get_mopp_subpart_reorder_element(section, (short)(*order_table)[entry_index]);
		word *order_element = geometry_section_get_mopp_subpart_order_element(section, (short)entry_index);

		*order_element = (word)(*order_table)[entry_index];
		*reorder_element = (word)entry_index;
	}
}

/* The tables of the parts follow those of the subparts. */
long geometry_section_write_part_mopp(c_geometry_section_shape const *cluster_shape, hkMoppCode const *mopp_code, hkArray<hkShapeKey> *order_table)
{
	long offset;

	match_assert(THIS_FILE, 3213, cluster_shape && order_table);

	long total_entries = order_table->getSize();
	long previous_element_count = 0;
	geometry_section *section = cluster_shape->m_section;

	previous_element_count = section->mopp_reorder_table.count;
	tag_block_resize(&section->mopp_reorder_table, previous_element_count + 2 * total_entries);
	match_assert(THIS_FILE, 3224, total_entries>0);

	if (total_entries > 0)
	{
		long previous_size;

		match_assert(THIS_FILE, 3228, mopp_code!=NULL);

		previous_size = section->visibility_mopp_code.size;
		offset = mopp_code_data_add_mopp_code(&section->visibility_mopp_code, mopp_code);

		match_assert(THIS_FILE, 3232, offset==previous_size);
		match_assert(THIS_FILE, 3233, align_address(offset, k_havok_alignment_bits)==offset);

		if (offset == NONE)
		{
			match_vassert(THIS_FILE, 3237, false, "couldn't write the mopp code data to the section (ben should increase the tag data size)");
		}

		match_assert(THIS_FILE, 3239, section->visibility_mopp_code.size>0);
		match_assert(THIS_FILE, 3240, mopp_code_data_get_mopp_code(&section->visibility_mopp_code, 0)->getReferenceCount()==1);
	}

	for (long entry_index = 0; entry_index < total_entries; entry_index++)
	{
		word reordered_index = (word)(*order_table)[entry_index];

		match_assert(THIS_FILE, 3246, reordered_index>=0 && reordered_index<total_entries);

		word *reorder_element = geometry_section_get_mopp_part_reorder_element(section, reordered_index);
		word *order_element = geometry_section_get_mopp_part_order_element(section, (short)entry_index);

		*reorder_element = (word)entry_index;
		*order_element = reordered_index;
	}

	return offset;
}

/* Every element has to be found by a query for the whole section, through both halves of the table. */
void geometry_section_verify_visibility_mopp(hkMoppCode const *mopp_code, hkArray<hkShapeKey> &ordered_elements, tag_block const *mopp_reorder_table, long starting_mopp_reorder_table_tag_block_offset, long element_count, hkAabb const *aabb)
{
	c_static_array<unsigned long, 2 * k_kilo> element_bitvector;

	match_assert(THIS_FILE, 3267, element_count>0 && element_count<2*k_kilo);
	match_assert(THIS_FILE, 3270, ordered_elements.getSize()==element_count);

	element_bitvector.set_all(0);

	for (long hit_index = 0; hit_index < ordered_elements.getSize(); hit_index++)
	{
		match_assert(THIS_FILE, 3276, ordered_elements[hit_index]>=0 && ordered_elements[hit_index]<element_count);
		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3277, &element_bitvector[0]), ordered_elements[hit_index], true);
	}

	for (long element_index = 0; element_index < element_count; element_index++)
	{
		match_vassert(THIS_FILE, 3282, BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3282, &element_bitvector[0]), element_index), "BIT_VECTOR_TEST_FLAG(&element_bitvector[0], element_index)");
	}

	for (long table_index = 0; table_index < 2; table_index++)
	{
		long table_offset = table_index ? element_count : 0;

		element_bitvector.set_all(0);

		for (long element_index = 0; element_index < element_count; element_index++)
		{
			long block_element_offset = starting_mopp_reorder_table_tag_block_offset + element_index + table_offset;

			match_assert(THIS_FILE, 3294, block_element_offset>=starting_mopp_reorder_table_tag_block_offset && block_element_offset<starting_mopp_reorder_table_tag_block_offset+2*element_count);

			word const *reordered_index = TAG_BLOCK_GET_ELEMENT(mopp_reorder_table, block_element_offset, word);

			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3296, &element_bitvector[0]), *reordered_index, true);
		}

		for (long element_index = 0; element_index < element_count; element_index++)
		{
			match_vassert(THIS_FILE, 3301, BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3301, &element_bitvector[0]), element_index), "BIT_VECTOR_TEST_FLAG(&element_bitvector[0], element_index)");
		}
	}

	element_bitvector.set_all(0);

	real_rectangle3d bounds;
	hkSphere sphere;
	hkVector4 position;
	real_point3d center;
	real_vector3d half_extent;

	real_rectangle3d_from_hkAabb(&bounds, aabb);
	center.x = (bounds.x1 + bounds.x0) / 2.0f;
	center.y = (bounds.y1 + bounds.y0) / 2.0f;
	center.z = (bounds.z1 + bounds.z0) / 2.0f;
	half_extent.i = (bounds.x1 - bounds.x0) / 2.0f;
	half_extent.j = (bounds.y1 - bounds.y0) / 2.0f;
	half_extent.k = (bounds.z1 - bounds.z0) / 2.0f;
	position.set(center.x, center.y, center.z);
	sphere.setPosition(position);
	sphere.setRadius(half_extent.i * half_extent.i + half_extent.j * half_extent.j + half_extent.k * half_extent.k);

	{
		hkArray<hkShapeKey> hits;
		hkArray<hkShapeKey> partial_hits;

		hkMoppUsingFloatAabbVirtualMachine_querySphereOptimized(mopp_code, sphere, &partial_hits, &hits);

		for (long hit_index = 0; hit_index < hits.getSize(); hit_index += 2)
		{
			match_assert(THIS_FILE, 3330, hit_index+1<hits.getSize());

			long start_offset = starting_mopp_reorder_table_tag_block_offset + hits[hit_index] + element_count;
			long end_offset = starting_mopp_reorder_table_tag_block_offset + hits[hit_index + 1] + element_count;

			match_assert(THIS_FILE, 3335, start_offset>=starting_mopp_reorder_table_tag_block_offset+element_count && start_offset<starting_mopp_reorder_table_tag_block_offset+2*element_count);
			match_assert(THIS_FILE, 3336, end_offset>=starting_mopp_reorder_table_tag_block_offset+element_count && end_offset<starting_mopp_reorder_table_tag_block_offset+2*element_count);

			word start_index = *TAG_BLOCK_GET_ELEMENT(mopp_reorder_table, start_offset, word);
			word end_index = *TAG_BLOCK_GET_ELEMENT(mopp_reorder_table, end_offset, word);

			match_assert(THIS_FILE, 3342, start_index<=end_index);

			for (long index = start_index; index <= end_index; index++)
			{
				long order_offset = starting_mopp_reorder_table_tag_block_offset + index;

				match_assert(THIS_FILE, 3347, order_offset>=starting_mopp_reorder_table_tag_block_offset && order_offset<starting_mopp_reorder_table_tag_block_offset+element_count);

				word element_index = *TAG_BLOCK_GET_ELEMENT(mopp_reorder_table, order_offset, word);

				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3350, &element_bitvector[0]), element_index, true);
			}
		}

		for (long hit_index = 0; hit_index < partial_hits.getSize(); hit_index++)
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3356, &element_bitvector[0]), partial_hits[hit_index], true);
		}

		for (long element_index = 0; element_index < element_count; element_index++)
		{
			match_vassert(THIS_FILE, 3361, BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3361, &element_bitvector[0]), element_index), "BIT_VECTOR_TEST_FLAG(&element_bitvector[0], element_index)");
		}
	}
}

void geometry_section_build_visibility_mopp(geometry_section *geometry_section, geometry_section_info const *section_info)
{
	havok_prepare_fpu_for_update();

	bool allocator_was_initialized = havok_memory_allocator_is_initialized();
	bool update_memory_was_initialized = is_havok_update_memory_initialized();
	e_memory_allocator_type active_allocator = allocator_was_initialized ? havok_get_active_memory_allocator() : _memory_allocator_type_none;

	if (update_memory_was_initialized)
	{
		havok_memory_update_dispose();
	}
	allocator_was_initialized
		? (havok_set_active_memory_allocator(_memory_allocator_type_system), 0)
		: (havok_memory_temporary_initialize_system_allocator(), 0);

	{
		hkMoppCode *mopp_code = NULL;
		hkLocalArray<hkShapeKey> allHits(geometry_section->subparts.count);
		hkMoppFitToleranceRequirements requirements;

		requirements.setAbsoluteFitToleranceOfTriangles(0.000001f);
		requirements.m_useShapeKeys = false;
		requirements.m_enablePrimitiveSplitting = false;

		{
			c_geometry_section_shape *cluster_shape = new c_geometry_section_shape(geometry_section, section_info, _geometry_section_shape_type_subpart);

			if (geometry_section->subparts.count > 0)
			{
				mopp_code = hkMoppUtility::buildCode(cluster_shape, requirements);
				match_vassert(THIS_FILE, 3392, mopp_code, "havok couldn't create mopp code for geometry section subparts");
				hkMoppFindAllVirtualMachine_getAllKeys(mopp_code, &allHits);
			}

			match_assert(THIS_FILE, 3398, allHits.getSize()==geometry_section->subparts.count);
			geometry_section_write_subpart_mopp(cluster_shape, mopp_code, &allHits);

			if (mopp_code)
			{
				match_assert(THIS_FILE, 3403, mopp_code->getReferenceCount()==1);
				mopp_code->removeReference();
				mopp_code = NULL;
			}

			match_assert(THIS_FILE, 3408, cluster_shape->getReferenceCount()==1);
			cluster_shape->removeReference();
			cluster_shape = NULL;
		}

		if (geometry_section->parts.count > 0)
		{
			c_geometry_section_shape *cluster_shape = new c_geometry_section_shape(geometry_section, section_info, _geometry_section_shape_type_part);

			allHits.clear();
			mopp_code = hkMoppUtility::buildCode(cluster_shape, requirements);
			match_vassert(THIS_FILE, 3422, mopp_code, "havok couldn't create mopp code for geometry section parts");
			hkMoppFindAllVirtualMachine_getAllKeys(mopp_code, &allHits);

			match_assert(THIS_FILE, 3427, allHits.getSize()==geometry_section->parts.count);
			geometry_section_write_part_mopp(cluster_shape, mopp_code, &allHits);

			match_assert(THIS_FILE, 3431, mopp_code->getReferenceCount()==1);
			mopp_code->removeReference();
			mopp_code = NULL;

			match_assert(THIS_FILE, 3435, cluster_shape->getReferenceCount()==1);
			cluster_shape->removeReference();
			cluster_shape = NULL;
		}
	}

	allocator_was_initialized
		? (havok_set_active_memory_allocator(active_allocator), 0)
		: (havok_memory_temporary_dispose_system_allocator(), 0);
	if (update_memory_was_initialized)
	{
		havok_memory_update_initialize();
	}
	havok_restore_fpu_from_update();
}

static bool load_old_structure_bsp_cluster_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	structure_cluster_v2 *old_cluster = (structure_cluster_v2 *)old_elements;
	structure_cluster *new_cluster = (structure_cluster *)new_elements;
	structure_cluster_data *cluster_data;
	structure_cluster_data_old *old_cluster_data;

	new_cluster->section_info = old_cluster->section_info;
	new_cluster->block_info = old_cluster->block_info;
	new_cluster->bounds = old_cluster->bounds;
	new_cluster->scenario_sky_palette_index = old_cluster->scenario_sky_index;
	new_cluster->media_index = old_cluster->media_index;
	new_cluster->scenario_visible_sky_index = old_cluster->scenario_visible_sky_index;
	new_cluster->scenario_atmospheric_fog_index = old_cluster->scenario_atmospheric_fog_index;
	new_cluster->planar_fog_designator = old_cluster->planar_fog_designator;
	new_cluster->visible_fog_plane_index = old_cluster->visible_fog_plane_index;
	new_cluster->background_sound_palette_index = old_cluster->background_sound_palette_index;
	new_cluster->sound_environment_palette_index = old_cluster->sound_environment_palette_index;
	new_cluster->weather_palette_index = old_cluster->weather_palette_index;
	new_cluster->ambience_sound_cluster_index = old_cluster->ambience_sound_cluster_index;
	new_cluster->reverb_sound_cluster_index = old_cluster->reverb_sound_cluster_index;
	new_cluster->first_runtime_decal_index = old_cluster->first_runtime_decal_index;
	new_cluster->runtime_decal_count = old_cluster->runtime_decal_count;
	new_cluster->flags = old_cluster->flags;
	tag_block_move(&new_cluster->predicted_resources, &old_cluster->predicted_resources);
	tag_block_move(&new_cluster->portal_indices, &old_cluster->portal_indices);
	new_cluster->checksum_from_structure = old_cluster->checksum_from_structure;
	tag_block_move(&new_cluster->instanced_geometry_indices, &old_cluster->instanced_geometry_indices);

	tag_block_resize(&new_cluster->cluster_data, 1);
	cluster_data = TAG_BLOCK_GET_ELEMENT(&new_cluster->cluster_data, 0, structure_cluster_data);
	old_cluster_data = TAG_BLOCK_GET_ELEMENT(&old_cluster->cluster_data, 0, structure_cluster_data_old);

	if (!old_cluster_data)
	{
		return false;
	}

	geometry_section_move(&cluster_data->section, &old_cluster_data->section);
	geometry_section_build_subparts_from_subclusters(&cluster_data->section, old_cluster_data, &old_cluster->subclusters, &new_cluster->index_reorder_table);
	tag_block_resize(&old_cluster_data->strip_segment_references, 0);
	tag_block_resize(&old_cluster_data->strip_segments, 0);
	tag_block_resize(&old_cluster->cluster_data, 0);

	geometry_section *section = &cluster_data->section;
	geometry_section_info *section_info = &new_cluster->section_info;

	section_info->total_subpart_count = (word)section->subparts.count;

	tag_data *visibility_mopp_code = &old_cluster->visibility_mopp_code;

	tag_block_delete_all_elements(&old_cluster->subclusters);
	tag_block_delete_all_elements(&old_cluster->visibility_mopp_leaves);
	tag_data_resize(visibility_mopp_code, 0);
	geometry_section_build_visibility_mopp(section, section_info);

	return true;
}

#endif

/* ---------- classes */

/* Both assertions have the same line: the class comes out of a macro, whose name the programs do not hold. */
class c_bit_vector_iterator
{
public:
	void begin(unsigned long *bit_vector, long size_in_bits)
	{
		match_assert(THIS_FILE, 4194, bit_vector);
		match_assert(THIS_FILE, 4194, size_in_bits>0);

		m_bit_vector = bit_vector;
		m_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(size_in_bits);
		m_current_long_index = 0;
		m_current_long = m_bit_vector[0];
	}

	bool next_index(long *index)
	{
		while (!m_current_long && ++m_current_long_index < m_size_in_longs)
		{
			m_current_long = m_bit_vector[m_current_long_index];
		}

		if (m_current_long_index < m_size_in_longs)
		{
			long bit_index = least_significant_bit(m_current_long);

			*index = m_current_long_index * LONG_BITS + bit_index;
			SET_BIT(m_current_long, bit_index, false);

			return true;
		}

		return false;
	}

private:
	__forceinline long least_significant_bit(long value)
	{
		long bit_index;

		__asm
		{
			mov ecx, NONE
			bsf ecx, value
			mov bit_index, ecx
		}

		return bit_index;
	}

	short m_size_in_longs;
	short m_current_long_index;
	unsigned long m_current_long;
	unsigned long *m_bit_vector;
};

/* ---------- public code */

void structure_bsp_compute_cluster_active_pvs(structure_bsp const *structure_bsp, short cluster_index, unsigned long *destination_pvs, short destination_size_in_bytes)
{
	structure_cluster const *starting_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4237, structure_bsp)->clusters, cluster_index, structure_cluster);
	long pvs_size_in_elements = structure_bsp->clusters.count;
	long pvs_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
	long pvs_size_in_bytes = pvs_size_in_longs * sizeof(unsigned long);
	unsigned long *open_door_pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);

	match_assert(THIS_FILE, 4243, destination_size_in_bytes==pvs_size_in_bytes);

	if (TEST_BIT(starting_cluster->flags, _structure_cluster_pvs_affected_by_door_portal_bit))
	{
		unsigned long visited_portal_indices[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE)];
		unsigned long expanded_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		bool expanding_pvs = false;

		csmemcpy(destination_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, cluster_index), pvs_size_in_bytes);
		csmemcpy(expanded_pvs, destination_pvs, pvs_size_in_bytes);
		csmemset(visited_portal_indices, 0, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->cluster_portals.count) * sizeof(unsigned long));

		do
		{
			c_bit_vector_iterator iterator;
			long iterated_cluster_index;

			expanding_pvs = false;
			iterator.begin(destination_pvs, pvs_size_in_elements);

			while (iterator.next_index(&iterated_cluster_index))
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4271, structure_bsp)->clusters, iterated_cluster_index, structure_cluster);

				for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
				{
					long structure_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4275, cluster)->portal_indices, cluster_portal_index, short);

					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4277, visited_portal_indices), structure_portal_index))
					{
						cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4279, structure_bsp)->cluster_portals, structure_portal_index, cluster_portal);

						if (TEST_BIT(portal->flags, _cluster_portal_door_bit) && portal_activation_portal_is_active(structure_portal_index))
						{
							unsigned long local_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];

							csmemcpy(local_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, portal->cluster_indices[0]), pvs_size_in_bytes);
							bit_vector_or(pvs_size_in_elements, local_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, portal->cluster_indices[1]), local_pvs);
							bit_vector_and(pvs_size_in_elements, local_pvs, open_door_pvs, local_pvs);
							bit_vector_or(pvs_size_in_elements, local_pvs, expanded_pvs, expanded_pvs);
						}

						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4295, visited_portal_indices), structure_portal_index, true);
					}
				}
			}

			if (csmemcmp(expanded_pvs, destination_pvs, pvs_size_in_bytes) != 0)
			{
				match_assert(THIS_FILE, 4303, pvs_size_in_bytes <= sizeof(expanded_pvs));
				csmemcpy(destination_pvs, expanded_pvs, pvs_size_in_bytes);
				expanding_pvs = true;
			}
		}
		while (expanding_pvs);
	}
	else
	{
		if (game_mode_get() != _game_mode_multiplayer
			&& (csmemcmp(open_door_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, cluster_index), pvs_size_in_bytes) == 0) == false)
		{
			static bool x_warned = false;

			if (!x_warned)
			{
				error(_error_silent, "close door pvs not same as regular pvs");
				x_warned = true;
			}
		}

		csmemcpy(destination_pvs, open_door_pvs, pvs_size_in_bytes);
	}
}

unsigned long *structure_bsp_get_cluster_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 4334, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 4335, (cluster_index+1)*BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count)<=structure_bsp->cluster_pvs_data.size);

	return TAG_DATA_GET_POINTER(&structure_bsp->cluster_pvs_data, cluster_index * (BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long)), sizeof(unsigned long), unsigned long);
}

/* The bit vectors for closed doors follow those for open doors, unless the structure has none. */
unsigned long *structure_bsp_get_cluster_closed_door_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 4350, structure_bsp);

	long pvs_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
	long total_regular_pvs_data_size_in_longs = pvs_size_in_longs * structure_bsp->clusters.count;

	match_assert(THIS_FILE, 4355, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 4356, total_regular_pvs_data_size_in_longs <= LONG_MAX/sizeof(long));

	if (total_regular_pvs_data_size_in_longs * sizeof(unsigned long) < structure_bsp->cluster_pvs_data.size)
	{
		return TAG_DATA_GET_POINTER(&structure_bsp->cluster_pvs_data, 0, structure_bsp->cluster_pvs_data.size, unsigned long) + total_regular_pvs_data_size_in_longs + cluster_index * pvs_size_in_longs;
	}
	else
	{
		return structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);
	}
}

void structure_bsp_find_material_for_strip_index(structure_cluster_data const *cluster_data, long section_strip_index, long *lightmap_group_index, long *part_index, long *part_strip_index)
{
	long index;

	match_assert(THIS_FILE, 4385, cluster_data && lightmap_group_index && part_index && part_strip_index);

	*lightmap_group_index = 0;

	for (index = 0; index < cluster_data->section.parts.count; index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, index, geometry_part);

		if (part->indices_start_index <= section_strip_index && part->indices_length + part->indices_start_index > section_strip_index)
		{
			*part_strip_index = section_strip_index - part->indices_start_index;
			break;
		}
	}

	if (index == cluster_data->section.parts.count)
	{
		*part_index = NONE;
	}
	else
	{
		*part_index = index;
	}
}

bool structure_bsp_cluster_has_planar_fog(long cluster_index, long expected_planar_fog_definition_index)
{
	scenario const *scenario = global_scenario_get();
	structure_bsp const *structure = global_structure_bsp_get();
	bool has_planar_fog = false;

	if (scenario && structure && cluster_index != NONE)
	{
		if (scenario_fog_override_is_active(true))
		{
			has_planar_fog = true;
		}
		else
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4437, structure)->clusters, cluster_index, structure_cluster);

			match_assert(THIS_FILE, 4439, cluster);

			if (cluster->planar_fog_designator != NONE)
			{
				if (expected_planar_fog_definition_index != NONE && rasterizer_debug_options.fog_planar_give_a_shit)
				{
					long scenario_planar_fog_index = NONE;

					if (cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag)
					{
						long fog_plane_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
						s_structure_fog_plane const *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4451, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

						match_assert(THIS_FILE, 4453, fog_plane);
						scenario_planar_fog_index = fog_plane->scenario_planar_fog_index;
					}
					else
					{
						scenario_planar_fog_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
					}

					if (scenario_planar_fog_index != NONE)
					{
						s_scenario_planar_fog_palette_entry const *planar_fog_palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4463, scenario)->planar_fog_palette, scenario_planar_fog_index, s_scenario_planar_fog_palette_entry);

						match_assert(THIS_FILE, 4465, planar_fog_palette_entry);

						if (planar_fog_palette_entry->planar_fog.index == expected_planar_fog_definition_index)
						{
							has_planar_fog = true;
						}
					}
				}
				else
				{
					has_planar_fog = true;
				}
			}
		}
	}

	return has_planar_fog;
}

bool structure_bsp_cluster_data_available(structure_cluster const *cluster)
{
	match_assert(THIS_FILE, 4491, cluster);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&cluster->block_info);
}

structure_cluster_data const *structure_bsp_cluster_get_cached_data(structure_cluster const *cluster)
{
	structure_cluster_data const *cluster_data = NULL;

	if (structure_bsp_cluster_data_available(cluster))
	{
		cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4503, cluster)->cluster_data, 0, structure_cluster_data);
	}

	match_vassert(THIS_FILE, 4506, cluster_data, "structure_bsp_cluster_data is unavailable (you must load it using geometry_cache_block_load!)");

	return cluster_data;
}

void structure_bsp_fixup(long structure_bsp_definition_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_definition_index);

	for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
	{
		structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

		if (definition->bsp.surfaces.count > 0)
		{
			s_collision_bsp_physics_definition *bsp_physics = TAG_BLOCK_GET_ELEMENT(&definition->bsp_physics, 0, s_collision_bsp_physics_definition);

			collision_bsp_physics_fixup(bsp_physics, &definition->bsp);
		}
	}
}

char const *structure_bsp_cluster_debug_info_get_error_string_const(long flag_index)
{
	switch (flag_index)
	{
	case _structure_cluster_debug_info_error_multiple_fog_plane_bit:
		return "multiple fog planes";
	case _structure_cluster_debug_info_error_fog_zone_collision_bit:
		return "fog plane / zone different media";
	case _structure_cluster_debug_info_error_fog_zone_immersion_bit:
		return "multiple immersed fog zones";
	default:
		return "unknown";
	}
}

char const *structure_bsp_cluster_debug_info_get_warning_string_const(long flag_index)
{
	switch (flag_index)
	{
	case _structure_cluster_debug_info_warning_multiple_visible_fog_plane_bit:
		return "multiple visible fog planes";
	case _structure_cluster_debug_info_warning_visible_fog_plane_omission_bit:
		return "visible fog plane omission";
	case _structure_cluster_debug_info_warning_fog_plane_missed_bit:
		return "fog plane missed BSP";
	default:
		return "unknown";
	}
}
