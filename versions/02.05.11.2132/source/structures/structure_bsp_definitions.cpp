/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "structures/structure_bsp_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "ai/ai_scenario_definitions.h"
#include "ai/sector.h"
#include "bitmaps/bitmap_group.h"
#include "cache/predicted_resources.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "editor/editor_stubs.h"
#include "effects/weather_particle_definitions.h"
#include "errors/error_report.h"
#include "game/game_globals.h"
#include "geometry/geometry_block.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/scenery_definitions.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario_definitions.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "structures/detail_object_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_import_definitions.h"
#include "visibility/visibility.h"
#include <stdlib.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\structure_bsp_definitions.cpp"

#ifdef TAG_BUILD

/* a decal is moved this far out of its surface, to find the cluster it is in */
#define DECAL_CLUSTER_TEST_DISTANCE 0.1f

enum
{
	MAXIMUM_SURFACES_PER_STRUCTURE = 131072
};

/* ---------- macros */

#define structure_bsp_leaf_index_from_point(structure_bsp, point) small_bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&(structure_bsp)->collision_bsp, 0, collision_bsp)->bsp3d, 0, point)
#define structure_bsp_cluster_index_from_leaf_index(structure_bsp, leaf_index) ((leaf_index) == NONE ? NONE : TAG_BLOCK_GET_ELEMENT(&(structure_bsp)->leaves, leaf_index, structure_leaf)->cluster_index)

/* ---------- types */

struct old_structure_bsp_node
{
	short unused[3];
};

/* version 0: with the planes of the leaf */
struct old_structure_leaf
{
	short unused0[4];
	short cluster_index;
	short surface_reference_count;
	long first_surface_reference_index;
};

/* version 0: with long indices */
struct old_structure_surface_reference
{
	long strip_index;
	long bsp3d_node_index;
	long lightmap_triangle_index;
	long unused[3];
};

/* version 0: with the geometry in the cluster itself */
struct old_structure_cluster
{
	geometry_section section;
	geometry_section_info section_info;
	real_rectangle3d bounds;
	short sky_index;
	short visible_sky_index;
	short fog_designator;
	short background_sound_palette_index;
	short sound_environment_palette_index;
	short weather_palette_index;
	short transitions_to_structure_bsp_index;
	word pad;
	short first_runtime_decal_index;
	word runtime_decal_count;
	word first_lens_flare_marker_index;
	word lens_flare_marker_count;
	tag_block strip_section_end_indices;
	tag_block strip_section_references;
	tag_block subclusters;
	tag_block predicted_resources;
	tag_block portal_indices;
	structure_cluster_isq_info isq_info;
	tag_block lightmap_data;                      /* structure_cluster_lightmap_data */
	tag_block lightmap_sampling_info;             /* structure_lightmap_sampling_info */
	long checksum_from_structure;
	long unused[1];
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
	short strip_section_reference_index;
	short strip_triangle_index;
};

struct structure_lightmap_sampling_info
{
	tag_block leaves;                             /* structure_lightmap_bsp_leaf */
	tag_block surfaces;                           /* structure_lightmap_surface */
};

struct structure_lightmap_data
{
	tag_reference bitmap_group;
};

/* ---------- prototypes */

static bool structure_bsp_postprocess_cluster_group(long tag_index, structure_cluster *cluster, bool for_editing);
static void adjust_decal_position(scenario_decal const *decal, real_point3d *position);
static int __cdecl compare_decals(void const *lhs, void const *rhs);
static bool structure_bsp_postprocess(long tag_index, bool for_editing);
static void structure_cluster_data_delete(tag_block *block, long element_index);
static bool load_old_structure_bsp_leaf(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_structure_bsp_surface_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_structure_bsp_cluster(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

/* while the clusters of a structure are postprocessed: its lightmap, and how many there have been already */
long global_lightmap_tag_index_HACK = NONE;
long global_postprocessed_cluster_count_HACK = 0;

/* for compare_decals() */
structure_bsp *sort_structure_bsp = NULL;

static TAG_REFERENCE_DEFINITION(structure_bsp_weather_palette_particle_system_reference, WEATHER_PARTICLE_SYSTEM_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(structure_bsp_weather_palette_wind_reference, WIND_DEFINITION_TAG);

TAG_BLOCK(structure_bsp_weather_palette_block, MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(structure_weather_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_tag_reference, "particle system", &structure_bsp_weather_palette_particle_system_reference },
	FIELD_PAD(4),
	{ _field_string, "particle system scale function" },
	FIELD_USELESS_PAD(44),
	{ _field_tag_reference, "wind", &structure_bsp_weather_palette_wind_reference },
	{ _field_real_vector3d, "wind direction" },
	{ _field_real, "wind magnitude" },
	FIELD_PAD(4),
	{ _field_string, "wind scale function" },
	FIELD_USELESS_PAD(44),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_weather_polyhedron_plane_block, MAXIMUM_PLANES_PER_WEATHER_POLYHEDRON, sizeof(real_plane3d), NULL, NULL, NULL)
{
	{ _field_real_plane3d, "plane*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_weather_polyhedron_block, MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE, sizeof(structure_weather_polyhedron), NULL, NULL, NULL)
{
	{ _field_real_point3d, "bounding sphere center*" },
	{ _field_real, "bounding sphere radius*" },
	FIELD_USELESS_PAD(4),
	{ _field_block, "planes*", &structure_bsp_weather_polyhedron_plane_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_fog_plane_vertex_block, MAXIMUM_VERTICES_PER_STRUCTURE_FOG_PLANE, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(structure_bsp_fog_palette_fog_reference, PLANAR_FOG_DEFINITION_TAG);

TAG_BLOCK(structure_bsp_fog_palette_block, MAXIMUM_FOG_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(structure_fog_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_tag_reference, "fog", &structure_bsp_fog_palette_fog_reference },
	FIELD_PAD(4),
	{ _field_string, "fog scale function" },
	FIELD_USELESS_PAD(52),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_fog_region_block, MAXIMUM_FOG_REGIONS_PER_STRUCTURE, sizeof(structure_fog_region), NULL, NULL, NULL)
{
	FIELD_USELESS_PAD(36),
	{ _field_short_block_index, "fog palette*", &structure_bsp_fog_palette_block },
	{ _field_short_block_index, "weather palette*", &structure_bsp_weather_palette_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_fog_plane_block, MAXIMUM_FOG_PLANES_PER_STRUCTURE, sizeof(structure_fog_plane), NULL, NULL, NULL)
{
	{ _field_short_block_index, "front region*", &structure_bsp_fog_region_block },
	FIELD_PAD(2),
	{ _field_real_plane3d, "plane*" },
	{ _field_block, "vertices*", &structure_bsp_fog_plane_vertex_block },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(structure_bsp_cluster_data_definition, 0, 0, MAXIMUM_CLUSTER_DATA_SIZE, NULL, NULL);

TAG_FLAGS(structure_bsp_cluster_portal_flags, 1)
{
	"ai can't hear through this shit"
};

TAG_BLOCK(structure_bsp_cluster_portal_vertex_block, MAXIMUM_VERTICES_PER_CLUSTER_PORTAL, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_background_sound_palette_block, MAXIMUM_BACKGROUND_SOUND_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(structure_background_sound_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_tag_reference, "background sound", &global_looping_sound_reference },
	FIELD_PAD(4),
	{ _field_string, "scale function" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_sound_environment_palette_block, MAXIMUM_SOUND_ENVIRONMENT_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(structure_sound_environment_palette_entry), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_tag_reference, "sound environment", &global_sound_environment_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_strip_segment_block, MAXIMUM_STRIP_SEGMENTS_PER_STRUCTURE_CLUSTER, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "strip start index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_strip_segment_reference_block, MAXIMUM_STRIP_SEGMENT_REFERENCES_PER_STRUCTURE_CLUSTER, sizeof(structure_strip_section_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "strip segment index*" },
	{ _field_char_integer, "part index*" },
	{ _field_char_integer, "lightmap fragment index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_subcluster_block, MAXIMUM_SUBCLUSTERS_PER_CLUSTER, sizeof(structure_subcluster), NULL, NULL, NULL)
{
	{ _field_real_bounds, "bounds x*" },
	{ _field_real_bounds, "bounds y*" },
	{ _field_real_bounds, "bounds z*" },
	{ _field_short_integer, "first strip reference index*" },
	{ _field_short_integer, "strip reference count*" },
	{ _field_short_integer, "first explicit edge index*" },
	{ _field_short_integer, "explicit edge count*" },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_cluster_portal_index_block, MAXIMUM_CLUSTER_PORTALS_PER_CLUSTER, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "portal index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_shared_edge_block, MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION, sizeof(structure_shared_edge), NULL, NULL, NULL)
{
	{ _field_array_start, "vertex indices*", (void *)2 },
	{ _field_short_integer, "vertex index*" },
	FIELD_ARRAY_END,
	{ _field_short_integer, "triangle index*" },
	{ _field_short_integer, "adjacent cluster shared edge index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_shared_edge_group_block, MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION, sizeof(structure_shared_edge_group), NULL, NULL, NULL)
{
	{ _field_short_integer, "first shared edge index*" },
	{ _field_short_integer, "shared edge count*" },
	{ _field_short_integer, "adjacent cluster index*" },
	{ _field_short_integer, "subcluster index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_subcluster_boundary_block, MAXIMUM_SUBCLUSTER_BOUNDARIES_PER_STRUCTURE_CLUSTER, sizeof(structure_subcluster_boundary), NULL, NULL, NULL)
{
	{ _field_short_integer, "lower subcluster index*" },
	{ _field_short_integer, "upper subcluster index*" },
	{ _field_short_integer, "first explicit edge index*" },
	{ _field_short_integer, "explicit edge count*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_strip_segment_first_triangle_index_block, MAXIMUM_STRIP_SEGMENTS_PER_STRUCTURE_CLUSTER, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_ENUM(structure_bsp_cluster_lightmap_data_type_enum, 1)
{
	"single texture"
};

TAG_FLAGS(structure_bsp_cluster_lightmap_data_flags, 1)
{
	"use cluster vertex buffer"
};

TAG_BLOCK(structure_bsp_cluster_lightmap_index_block, MAXIMUM_INDICES_PER_LIGHTMAP_GROUP, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_cluster_lightmap_texture_coordinate_block, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(real_point2d), NULL, NULL, NULL)
{
	{ _field_real_point2d, "texture coordinate*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_cluster_lightmap_duplicate_index_block, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "duplicate vertex index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_cluster_lightmap_data_block, MAXIMUM_LIGHTMAP_GROUPS_PER_STRUCTURE, sizeof(structure_cluster_lightmap_data), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &structure_bsp_cluster_lightmap_data_type_enum },
	{ _field_word_flags, "flags*", &structure_bsp_cluster_lightmap_data_flags },
	{ _field_long_integer, "lightmap group index*" },
	{ _field_long_integer, "lightmap group index*" },
	{ _field_block, "indices*", &structure_bsp_cluster_lightmap_index_block },
	{ _field_block, "texture coordinates*", &structure_bsp_cluster_lightmap_texture_coordinate_block },
	{ _field_block, "duplicate indices*", &structure_bsp_cluster_lightmap_duplicate_index_block },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_bsp_leaf_block, MAXIMUM_LIGHTMAP_BSP_LEAVES_PER_STRUCTURE_CLUSTER, sizeof(structure_lightmap_bsp_leaf), NULL, NULL, NULL)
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

TAG_BLOCK(structure_lightmap_surface_block, MAXIMUM_LIGHTMAP_SURFACES_PER_STRUCTURE_CLUSTER, sizeof(structure_lightmap_surface), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane designator*" },
	{ _field_short_integer, "strip segment reference index*" },
	{ _field_short_integer, "strip triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_sampling_info_block, 1, sizeof(structure_lightmap_sampling_info), NULL, NULL, NULL)
{
	{ _field_block, "leaves*", &structure_lightmap_bsp_leaf_block },
	{ _field_block, "surfaces*", &structure_lightmap_surface_block },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_cluster_data_block, 1, sizeof(structure_cluster_data), NULL, NULL, structure_cluster_data_delete)
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	{ _field_block, "strip segments*", &structure_strip_segment_block },
	{ _field_block, "strip segment references*", &structure_strip_segment_reference_block },
	FIELD_EXPLANATION("ISQ INFO", ""),
	{ _field_struct, "isq info*", &global_geometry_isq_info_struct },
	{ _field_block, "forward edges*", &structure_shared_edge_block },
	{ _field_block, "forward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "backward edges*", &structure_shared_edge_block },
	{ _field_block, "backward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "subcluster boundaries*", &structure_subcluster_boundary_block },
	FIELD_USELESS_PAD(12),
	{ _field_block, "first triangle indices*", &structure_strip_segment_first_triangle_index_block },
	FIELD_USELESS_PAD(116),
	FIELD_PAD(4),
	FIELD_TERMINATOR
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
	{ _field_short_integer, "fog designator*" },
	{ _field_short_block_index, "background sound*", &structure_bsp_background_sound_palette_block },
	{ _field_short_block_index, "sound environment*", &structure_bsp_sound_environment_palette_block },
	{ _field_short_block_index, "weather*", &structure_bsp_weather_palette_block },
	{ _field_short_integer, "transition structure bsp" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_short_integer, "first lens flare marker index*" },
	{ _field_short_integer, "lens flare marker count*" },
	FIELD_USELESS_PAD(16),
	{ _field_block, "strip segments*", &structure_strip_segment_block },
	{ _field_block, "strip segment references*", &structure_strip_segment_reference_block },
	{ _field_block, "subclusters*", &structure_subcluster_block },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "portals*", &structure_bsp_cluster_portal_index_block },
	FIELD_USELESS_PAD(40),
	FIELD_EXPLANATION("ISQ INFO", ""),
	{ _field_struct, "isq info*", &global_geometry_isq_info_struct },
	{ _field_block, "forward edges*", &structure_shared_edge_block },
	{ _field_block, "forward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "backward edges*", &structure_shared_edge_block },
	{ _field_block, "backward edge groups*", &structure_shared_edge_group_block },
	{ _field_block, "subcluster boundaries*", &structure_subcluster_boundary_block },
	FIELD_USELESS_PAD(12),
	{ _field_block, "first triangle indices*", &structure_strip_segment_first_triangle_index_block },
	FIELD_USELESS_PAD(116),
	{ _field_block, "lightmap fragments*", &structure_bsp_cluster_lightmap_data_block },
	{ _field_block, "lightmap sampling info*", &structure_lightmap_sampling_info_block },
	FIELD_USELESS_PAD(56),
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
	{ _field_short_integer, "sky index*" },
	{ _field_short_integer, "visible sky index*" },
	{ _field_short_integer, "fog designator*" },
	{ _field_short_block_index, "background sound*", &structure_bsp_background_sound_palette_block },
	{ _field_short_block_index, "sound environment*", &structure_bsp_sound_environment_palette_block },
	{ _field_short_block_index, "weather*", &structure_bsp_weather_palette_block },
	{ _field_short_integer, "transition structure bsp" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_short_integer, "first lens flare marker index*" },
	{ _field_short_integer, "lens flare marker count*" },
	{ _field_block, "subclusters*", &structure_subcluster_block },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	{ _field_block, "portals*", &structure_bsp_cluster_portal_index_block },
	{ _field_long_integer, "checksum from structure*" },
	FIELD_TERMINATOR
};

static tag_field_set structure_bsp_cluster_field_sets[] =
{
	TAG_FIELD_SET(structure_bsp_cluster_tags_v1, 0, load_old_structure_bsp_cluster, sizeof(old_structure_cluster)),
	TAG_FIELD_SET(structure_bsp_cluster_tags_v2, 0, NULL, sizeof(structure_cluster))
};

static TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_cluster_block, "structure_bsp_cluster_block", MAXIMUM_CLUSTERS_PER_STRUCTURE, structure_bsp_cluster_field_sets, structure_bsp_postprocess_cluster_group, NULL, NULL, NULL);

TAG_BLOCK(structure_bsp_cluster_portal_block, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE, sizeof(cluster_portal), NULL, NULL, NULL)
{
	{ _field_short_integer, "back cluster*", &structure_bsp_cluster_block },
	{ _field_short_integer, "front cluster*", &structure_bsp_cluster_block },
	{ _field_long_integer, "plane index*" },
	{ _field_real_point3d, "centroid*" },
	{ _field_real, "bounding radius*" },
	{ _field_long_flags, "flags*", &structure_bsp_cluster_portal_flags },
	FIELD_USELESS_PAD(24),
	{ _field_block, "vertices*", &structure_bsp_cluster_portal_vertex_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_pathfinding_surfaces_block, MAXIMUM_SURFACES_PER_STRUCTURE, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "data*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_pathfinding_edges_block, MAXIMUM_EDGES_PER_COLLISION_BSP, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "midpoint*" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(structure_bsp_sound_environment_reference, 'snde');

GLOBAL_TAG_BLOCK(structure_bsp_breakable_surface_block, MAXIMUM_BREAKABLE_SURFACES_PER_MAP, sizeof(structure_breakable_surface), NULL, NULL, NULL)
{
	{ _field_real_point3d, "centroid*" },
	{ _field_real, "radius*" },
	{ _field_long_integer, "collision surface index*" },
	FIELD_USELESS_PAD(28),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_lens_flare_block, MAXIMUM_LENS_FLARES_PER_STRUCTURE, sizeof(structure_lens_flare), NULL, NULL, NULL)
{
	{ _field_tag_reference, "lens flare", &global_lens_flare_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_lens_flare_marker_block, MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE, sizeof(structure_lens_flare_marker), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_char_integer, "direction i-component*" },
	{ _field_char_integer, "direction j-component*" },
	{ _field_char_integer, "direction k-component*" },
	{ _field_char_integer, "lens flare index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_collision_materials_block, MAXIMUM_COLLISION_MATERIALS_PER_STRUCTURE, sizeof(structure_collision_material), NULL, NULL, NULL)
{
	{ _field_tag_reference, "old shader*", &global_shader_reference_old },
	FIELD_PAD(4),
	{ _field_tag_reference, "new shader*", &global_shader_reference },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(structure_bsp_cluster_encoded_sound_data, 0, 0, (MAXIMUM_CLUSTERS_PER_STRUCTURE*MAXIMUM_CLUSTERS_PER_STRUCTURE/2)*sizeof(byte), NULL, NULL);

TAG_BLOCK(structure_bsp_marker_block, MAXIMUM_MARKERS_PER_STRUCTURE, sizeof(structure_marker), NULL, NULL, NULL)
{
	{ _field_string, "name*" },
	{ _field_real_quaternion, "rotation" },
	{ _field_real_point3d, "position*" },
	FIELD_TERMINATOR
};

static tag_reference_definition structure_bsp_environment_object_palette_definition_reference = { FLAG(_tag_reference_non_resolving_bit), SCENERY_DEFINITION_TAG };

static tag_reference_definition structure_bsp_environment_object_palette_model_reference = { FLAG(_tag_reference_non_resolving_bit), RENDER_MODEL_DEFINITION_TAG };

TAG_BLOCK(structure_bsp_environment_object_palette_block, MAXIMUM_ENVIRONMENT_OBJECT_PALETTE_ENTRIES_PER_STRUCTURE, sizeof(structure_environment_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "definition", &structure_bsp_environment_object_palette_definition_reference },
	{ _field_tag_reference, "model", &structure_bsp_environment_object_palette_model_reference },
	FIELD_USELESS_PAD(32),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_environment_object_block, MAXIMUM_ENVIRONMENT_OBJECTS_PER_STRUCTURE, sizeof(structure_environment_object), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_quaternion, "rotation" },
	{ _field_real_point3d, "translation" },
	{ _field_short_block_index, "palette_index", &structure_bsp_environment_object_palette_block },
	FIELD_PAD(2),
	{ _field_long_integer, "unique id*" },
	FIELD_USELESS_PAD(32),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_detail_object_data_block, 1, sizeof(structure_detail_object_data), NULL, NULL, NULL)
{
	{ _field_block, "cells", &global_detail_object_cells_block },
	{ _field_block, "instances", &global_detail_object_block },
	{ _field_block, "counts", &global_detail_object_counts_block },
	{ _field_block, "z reference vectors", &global_z_reference_vector_block },
	FIELD_PAD(1),
	FIELD_PAD(3),
	FIELD_USELESS_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_bsp_runtime_decal_block, MAXIMUM_DECALS_PER_STRUCTURE, sizeof(structure_runtime_decal), NULL, NULL, NULL)
{
	FIELD_SKIP(16),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(structure_bsp_lightmap_data_bitmap_group_reference, BITMAP_GROUP_TAG);

TAG_BLOCK(structure_bsp_lightmap_data_block, MAXIMUM_LIGHTMAP_GROUPS_PER_STRUCTURE, sizeof(structure_lightmap_data), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bitmap group", &structure_bsp_lightmap_data_bitmap_group_reference },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_plane_designator_block, MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane designator*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(UNUSED_structure_bsp_node_block, MAXIMUM_NODES_PER_BSP3D, sizeof(old_structure_bsp_node), NULL, NULL, NULL)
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
	TAG_FIELD_SET(structure_bsp_leaf_tags_v1, 0, load_old_structure_bsp_leaf, sizeof(old_structure_leaf)),
	TAG_FIELD_SET(structure_bsp_leaf_tags_v2, 0, NULL, sizeof(structure_leaf))
};

static TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_leaf_block, "structure_bsp_leaf_block", MAXIMUM_LEAVES_PER_BSP3D, structure_bsp_leaf_field_sets, NULL, NULL, NULL, NULL);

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
	TAG_FIELD_SET(structure_bsp_surface_reference_tags_v1, 0, load_old_structure_bsp_surface_reference, sizeof(old_structure_surface_reference)),
	TAG_FIELD_SET(structure_bsp_surface_reference_tags_v2, 0, NULL, sizeof(structure_surface_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_surface_reference_block, "structure_bsp_surface_reference_block", MAXIMUM_SURFACE_REFERENCES_PER_STRUCTURE, structure_bsp_surface_reference_field_sets, NULL, NULL, NULL, NULL);

TAG_ENUM(structure_bsp_precomputed_lighting_light_type_enum, NUMBER_OF_PRECOMPUTED_LIGHT_TYPES)
{
	"free standing",
	"attached to object"
};

static TAG_DATA_DEFINITION(projection_tag_data_definition, 0, 0, sizeof(struct visibility_projection)*MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION, NULL, NULL);

static TAG_DATA_DEFINITION(visibility_clusters_tag_data_definition, 0, 0, sizeof(struct visibility_cluster)*MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION, NULL, NULL);

static TAG_DATA_DEFINITION(cluster_remap_table_tag_data_definition, 0, 0, sizeof(long)*MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION, NULL, NULL);

static TAG_DATA_DEFINITION(visibility_volumes_table_tag_data_definition, 0, 0, sizeof(struct visibility_volume)*MAXIMUM_VOLUMES_PER_VISIBILITY_REGION, NULL, NULL);

TAG_STRUCT(visibility_struct, 'svis', "", sizeof(structure_precomputed_lighting_visiblity))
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

TAG_BLOCK(structure_bsp_precomputed_lighting_block, MAXIMUM_LIGHTS_PER_MAP, sizeof(structure_precomputed_light), NULL, NULL, NULL)
{
	{ _field_long_integer, "index*" },
	{ _field_enum, "light type*", &structure_bsp_precomputed_lighting_light_type_enum },
	{ _field_char_integer, "attachment index*" },
	{ _field_char_integer, "object type*" },
	{ _field_struct, "visibility*", &visibility_struct },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_structure_bsp, STRUCTURE_BSP_TAG, 5, sizeof(structure_bsp), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, structure_bsp_postprocess)
{
	FIELD_USELESS_PAD(128),
	{ _field_block, "import info*", &global_tag_import_info_block },
	FIELD_PAD(4),
	FIELD_USELESS_PAD(124),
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
	FIELD_USELESS_PAD(52),
	{ _field_data, "cluster data*", &structure_bsp_cluster_data_definition },
	{ _field_block, "cluster portals*", &structure_bsp_cluster_portal_block },
	{ _field_block, "fog planes*", &structure_bsp_fog_plane_block },
	{ _field_block, "fog regions*", &structure_bsp_fog_region_block },
	{ _field_block, "fog palette*", &structure_bsp_fog_palette_block },
	{ _field_block, "weather palette*", &structure_bsp_weather_palette_block },
	{ _field_block, "weather polyhedra*", &structure_bsp_weather_polyhedron_block },
	{ _field_block, "detail objects*", &structure_bsp_detail_object_data_block },
	FIELD_USELESS_PAD(128),
	{ _field_block, "clusters*", &structure_bsp_cluster_block },
	{ _field_block, "materials*", &global_geometry_material_block },
	FIELD_USELESS_PAD(128),
	{ _field_block, "lens flares*", &structure_bsp_lens_flare_block },
	{ _field_block, "lens flare markers*", &structure_bsp_lens_flare_marker_block },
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
	FIELD_USELESS_PAD(32720),
	FIELD_PAD(4),
	{ _field_block, "leaf map leaves*", &global_map_leaf_block },
	{ _field_block, "leaf map connections*", &global_leaf_connection_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	{ _field_block, "precomputed lighting*", &structure_bsp_precomputed_lighting_block },
	FIELD_TERMINATOR
};

/* ---------- code */

inline real_point3d *rectangle3d_center(real_rectangle3d const *bounds, real_point3d *center)
{
	center->x = (bounds->x0 + bounds->x1) * 0.5f;
	center->y = (bounds->y0 + bounds->y1) * 0.5f;
	center->z = (bounds->z0 + bounds->z1) * 0.5f;

	return center;
}

static bool structure_bsp_postprocess_cluster_group(long tag_index, structure_cluster *cluster, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		structure_cluster_data *cluster_data = (structure_cluster_data *)structure_bsp_cluster_get_cached_data(cluster);
		long cluster_index = global_postprocessed_cluster_count_HACK++;
		structure_lightmap_section *lightmap_section = NULL;
		structure_lightmap_section_data *lightmap_section_data = NULL;

		if (global_lightmap_tag_index_HACK != NONE)
		{
			structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, global_lightmap_tag_index_HACK);

			if (lightmap->groups.count > 0)
			{
				structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

				if (VALID_INDEX(cluster_index, lightmap_group->sections.count))
				{
					lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);
					lightmap_section_data = lightmap_section->section_data.count > 0 ? TAG_BLOCK_GET_ELEMENT(&lightmap_section->section_data, 0, structure_lightmap_section_data) : NULL;

					bool valid = false;

					if (lightmap_group->structure_checksum != cluster->checksum_from_structure)
					{
						if (cluster_index == 0)
						{
							error(_error_silent, "### WARNING: lightmap checksum does not match the structure bsp");
						}
					}
					else if (lightmap_section_data)
					{
						match_assert(THIS_FILE, 176, lightmap_section->section_index==cluster_index);
						valid = true;
					}

					if (!valid)
					{
						lightmap_section->bitmap_index = NONE;
						lightmap_section = NULL;
						lightmap_section_data = NULL;
					}
				}
			}
		}

		if (cluster_data->isq_info.geometry.rigid_plane_groups.count > 0)
		{
			geometry_rigid_plane_group *rigid_plane_group = TAG_BLOCK_GET_ELEMENT(&cluster_data->isq_info.geometry.rigid_plane_groups, 0, geometry_rigid_plane_group);

			match_assert(THIS_FILE, 193, cluster_data->isq_info.geometry.rigid_plane_groups.count==1);
			rigid_plane_group->rigid_node_index = 0;
		}

		cluster->section_info.geometry_classification_OLD = _geometry_classification_world;
		cluster->section_info.shadow_casting_rigid_triangle_count_OLD = (word)cluster_data->isq_info.geometry.raw_planes.count;

		if (geometry_postprocess(tag_index, &cluster_data->geometry, NULL, &cluster_data->isq_info.geometry, &cluster->section_info, lightmap_section))
		{
			if (get_runtime_platform_type() != _runtime_platform_xbox && cluster_data->geometry.strip_indices.count > 0)
			{
				triangle_buffer triangle_buffer;
				long triangle_count = cluster_data->geometry.strip_indices.count - 2;

				match_assert(THIS_FILE, 220, triangle_count>0);

				if (rasterizer_triangle_buffer_new(&triangle_buffer, _triangle_buffer_type_precompiled_strip, triangle_count, cluster_data->geometry.strip_indices.address))
				{
					cluster_data->runtime_dx8_index_buffer = triangle_buffer.hardware_format;
				}
				else
				{
					success = false;
				}
			}
		}
		else
		{
			success = false;
		}

		if (lightmap_section_data)
		{
			tag_block_resize(&lightmap_section_data->raw_vertex_map, 0);
			tag_block_resize(&lightmap_section_data->raw_incident_radiosity, 0);
			tag_block_resize(&lightmap_section_data->raw_texcoords, 0);
			tag_block_resize(&lightmap_section_data->raw_fake_direct_illumination, 0);
		}

		success = success && geometry_section_build_block_info(tag_index, &cluster->cluster_data, &cluster->block_info);
	}

	return success;
}

static void adjust_decal_position(scenario_decal const *decal, real_point3d *position)
{
	real_euler_angles2d angles;
	real_vector3d direction;

	angles.yaw = decal->yaw * DECAL_YAW_SCALE;
	angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
	vector3d_from_euler_angles2d(&direction, &angles);
	position->x = decal->position.x - direction.i * DECAL_CLUSTER_TEST_DISTANCE;
	position->y = decal->position.y - direction.j * DECAL_CLUSTER_TEST_DISTANCE;
	position->z = decal->position.z - direction.k * DECAL_CLUSTER_TEST_DISTANCE;
}

static __forceinline long decal_get_cluster_index(structure_bsp *structure_bsp, scenario_decal const *decal)
{
	real_point3d position;

	adjust_decal_position(decal, &position);

	return structure_bsp_cluster_index_from_leaf_index(structure_bsp, structure_bsp_leaf_index_from_point(structure_bsp, &position));
}

static void offset_decal_position(char yaw, char pitch, real_point3d *position)
{
	real_euler_angles2d angles;
	real_vector3d direction;

	angles.yaw = yaw * DECAL_YAW_SCALE;
	angles.pitch = pitch * DECAL_PITCH_SCALE;
	vector3d_from_euler_angles2d(&direction, &angles);
	position->x -= direction.i * DECAL_CLUSTER_TEST_DISTANCE;
	position->y -= direction.j * DECAL_CLUSTER_TEST_DISTANCE;
	position->z -= direction.k * DECAL_CLUSTER_TEST_DISTANCE;
}

static int __cdecl compare_decals(void const *lhs, void const *rhs)
{
	real_point3d lhs_pos;
	real_point3d rhs_pos;
	long cluster_index_a;
	long cluster_index_b;

	match_assert(THIS_FILE, 288, sort_structure_bsp);
	match_assert(THIS_FILE, 289, lhs);
	match_assert(THIS_FILE, 290, rhs);

	adjust_decal_position((scenario_decal const *)lhs, &lhs_pos);
	adjust_decal_position((scenario_decal const *)rhs, &rhs_pos);
	cluster_index_a = structure_bsp_cluster_index_from_leaf_index(sort_structure_bsp, structure_bsp_leaf_index_from_point(sort_structure_bsp, &lhs_pos));
	cluster_index_b = structure_bsp_cluster_index_from_leaf_index(sort_structure_bsp, structure_bsp_leaf_index_from_point(sort_structure_bsp, &rhs_pos));

	return cluster_index_a - cluster_index_b;
}

static bool structure_bsp_postprocess(long tag_index, bool for_editing)
{
	structure_bsp *structure = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	bool success = true;

	global_postprocessed_cluster_count_HACK = 0;

	if (!for_editing)
	{
		long cluster_index;

		tag_block_resize(&structure->nodes, 0);
		geometry_postprocess_materials(tag_index, &structure->materials);

		for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (cluster->cluster_data.count > 0)
			{
				structure_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);

				geometry_postprocess_check_material_transparency(tag_index, &cluster_data->geometry, &structure->materials);
			}
			else
			{
				success = false;
			}
		}

		if (success)
		{
			{
				long material_index;

				for (material_index = 0; material_index < structure->collision_materials.count; material_index++)
				{
					structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, material_index, structure_collision_material);

					material->runtime_global_material_type.index = NONE;

					if (material->shader.index != NONE)
					{
						material->runtime_global_material_type = global_material_name_resolve(((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index))->material_name);
					}
					else if (material->old_shader.index != NONE)
					{
						material->runtime_global_material_type = global_old_material_get_material_index(((shader *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index))->base.physics.material_type);
					}

					if (!global_get_material(material->runtime_global_material_type))
					{
						material->runtime_global_material_type = global_old_material_get_material_index(0);
					}
				}
			}

			{
				scenario *scenario = global_scenario_try_and_get();

				if (scenario)
				{
					short reference_index = scenario_get_structure_reference_index_from_tag_index(scenario, tag_index);

					match_assert(THIS_FILE, 383, reference_index!=NONE);
					ai_scenario_attach_structure_bsp(scenario, reference_index, structure, false);
				}
			}

			{
				structure_detail_object_data *detail_object_data = structure->detail_object_data.count ? TAG_BLOCK_GET_ELEMENT(&structure->detail_object_data, 0, structure_detail_object_data) : NULL;
				scenario *scenario = global_scenario_try_and_get();
				bool valid;

				if (!detail_object_data)
				{
					tag_block_add_element(&structure->detail_object_data);
					detail_object_data = structure->detail_object_data.count ? TAG_BLOCK_GET_ELEMENT(&structure->detail_object_data, 0, structure_detail_object_data) : NULL;
				}

				valid = scenario && scenario->detail_object_collection_palette.count && detail_object_data->cells.count && detail_object_data->detail_objects.count && detail_object_data->detail_objects_counts.count;
				SET_FLAG(detail_object_data->flags, _structure_detail_object_data_valid_bit, valid);
				SET_FLAG(detail_object_data->flags, _structure_detail_object_data_dirty_bit, false);

				if (!valid)
				{
					if (detail_object_data->cells.count || detail_object_data->detail_objects.count || detail_object_data->detail_objects_counts.count)
					{
						tag_block_resize(&detail_object_data->cells, 0);
						tag_block_resize(&detail_object_data->detail_objects, 0);
						tag_block_resize(&detail_object_data->detail_objects_counts, 0);
						error(_error_silent, "invalid detail object data in structure %s", tag_get_name(tag_index));
					}
				}
				else
				{
					postprocess_detail_objects(scenario, detail_object_data);
				}
			}

			{
				long fog_plane_index;

				for (fog_plane_index = 0; fog_plane_index < structure->fog_planes.count; fog_plane_index++)
				{
					structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, fog_plane_index, structure_fog_plane);
					structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&structure->fog_regions, fog_plane->region_index, structure_fog_region);

					fog_plane->runtime_material_type = NONE;

					if (fog_region->fog_palette_index != NONE)
					{
						structure_fog_palette_entry *fog_palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->fog_palette, fog_region->fog_palette_index, structure_fog_palette_entry);

						if (fog_palette_entry->fog.index != NONE && TEST_FLAG(fog_definition_get(fog_palette_entry->fog.index)->flags, _fog_is_water_bit))
						{
							fog_plane->runtime_material_type = _material_type_water;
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
						scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&scenario->cluster_data, index, scenario_cluster_data);

						if (tag_loaded_exact(cluster_data->structure_bsp.group_tag, cluster_data->structure_bsp.name) == tag_index)
						{
							cluster_data_index = index;
							break;
						}
					}

					if (cluster_data_index != NONE && cluster_data_index < scenario->cluster_data.count)
					{
						scenario_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&scenario->cluster_data, cluster_data_index, scenario_cluster_data);
						bool structure_changed = cluster_data->structure_bsp_checksum != structure->import_info_checksum || cluster_data->cluster_centroids.count != structure->clusters.count;

						tag_block_delete_all_elements(&structure->background_sound_palette);
						tag_block_delete_all_elements(&structure->sound_environment_palette);

						for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
						{
							structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
							long source_index = NONE;

							if (!structure_changed)
							{
								source_index = cluster_index;
							}
							else
							{
								real closest_distance_squared = REAL_MAX;
								real_point3d cluster_centroid;
								long point_index;

								rectangle3d_center(&cluster->bounds, &cluster_centroid);

								for (point_index = 0; point_index < cluster_data->cluster_centroids.count; point_index++)
								{
									real distance_squared = distance_squared3d(&cluster_centroid, &TAG_BLOCK_GET_ELEMENT(&cluster_data->cluster_centroids, point_index, scenario_cluster_point)->centroid);

									if (distance_squared < closest_distance_squared)
									{
										closest_distance_squared = distance_squared;
										source_index = point_index;
									}
								}
							}

							if (source_index != NONE)
							{
								scenario_cluster_background_sound *background_sound = TAG_BLOCK_GET_ELEMENT(&cluster_data->background_sounds, source_index, scenario_cluster_background_sound);
								scenario_cluster_sound_environment *sound_environment = TAG_BLOCK_GET_ELEMENT(&cluster_data->sound_environments, source_index, scenario_cluster_sound_environment);

								cluster->background_sound_palette_index = background_sound->palette_index;
								cluster->sound_environment_palette_index = sound_environment->palette_index;
							}
							else
							{
								cluster->background_sound_palette_index = NONE;
								cluster->sound_environment_palette_index = NONE;
							}
						}

						if (structure_changed)
						{
							long cluster_count = structure->clusters.count;

							cluster_data->structure_bsp_checksum = structure->import_info_checksum;
							tag_block_resize(&cluster_data->cluster_centroids, cluster_count);
							tag_block_resize(&cluster_data->background_sounds, cluster_count);
							tag_block_resize(&cluster_data->sound_environments, cluster_count);

							for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
							{
								structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
								scenario_cluster_background_sound *background_sound = TAG_BLOCK_GET_ELEMENT(&cluster_data->background_sounds, cluster_index, scenario_cluster_background_sound);
								scenario_cluster_sound_environment *sound_environment = TAG_BLOCK_GET_ELEMENT(&cluster_data->sound_environments, cluster_index, scenario_cluster_sound_environment);
								scenario_cluster_point *point = TAG_BLOCK_GET_ELEMENT(&cluster_data->cluster_centroids, cluster_index, scenario_cluster_point);

								background_sound->palette_index = cluster->background_sound_palette_index;
								sound_environment->palette_index = cluster->sound_environment_palette_index;
								rectangle3d_center(&cluster->bounds, &point->centroid);
							}
						}

						duplicate_recursive_tag_block_elements(&scenario->background_sound_palette, &structure->background_sound_palette);
						duplicate_recursive_tag_block_elements(&scenario->sound_environment_palette, &structure->sound_environment_palette);
					}
				}
			}

			if (!game_in_editor())
			{
				scenario *scenario = global_scenario_try_and_get();

				for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

					cluster->first_runtime_decal_index = NONE;
					cluster->runtime_decal_count = 0;
				}

				tag_block_resize(&structure->runtime_decals, 0);

				if (scenario && scenario->decals.count)
				{
					unsigned long touched_clusters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)] = { 0 };
					long last_cluster_index = NONE;
					long next_index = 0;
					long decal_index;

					sort_structure_bsp = structure;
					qsort(TAG_BLOCK_GET_ELEMENT(&scenario->decals, 0, scenario_decal), scenario->decals.count, sizeof(scenario_decal), compare_decals);

					for (decal_index = 0; decal_index < scenario->decals.count; decal_index++)
					{
						scenario_decal *decal = TAG_BLOCK_GET_ELEMENT(&scenario->decals, decal_index, scenario_decal);

						if (decal->palette_index != NONE)
						{
							scenario_decal_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decal_palette, decal->palette_index, scenario_decal_palette_entry);

							if (palette_entry && palette_entry->reference.index != NONE)
							{
								long current_cluster_index = decal_get_cluster_index(structure, decal);

								match_assert(THIS_FILE, 600, current_cluster_index==last_cluster_index || (current_cluster_index!=NONE && !BIT_VECTOR_TEST_FLAG(touched_clusters, current_cluster_index)));

								if (current_cluster_index != NONE)
								{
									structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, current_cluster_index, structure_cluster);
									long new_index = tag_block_add_element(&structure->runtime_decals);
									structure_runtime_decal *runtime_decal;

									match_assert(THIS_FILE, 607, new_index==next_index);

									if (cluster->first_runtime_decal_index == NONE)
									{
										cluster->first_runtime_decal_index = (short)next_index;
									}

									cluster->runtime_decal_count++;

									runtime_decal = TAG_BLOCK_GET_ELEMENT(&structure->runtime_decals, next_index, structure_runtime_decal);
									runtime_decal->position = decal->position;
									runtime_decal->palette_index = (byte)decal->palette_index;
									runtime_decal->yaw = decal->yaw;
									runtime_decal->pitch = decal->pitch;

									offset_decal_position(decal->yaw, decal->pitch, &runtime_decal->position);

									next_index++;
									BIT_VECTOR_SET_FLAG(touched_clusters, current_cluster_index, true);
								}

								last_cluster_index = current_cluster_index;
							}
						}
					}
				}
			}

			{
				short silent_cluster_count = 0;
				short index;

				for (index = 0; index < structure->clusters.count; index++)
				{
					if (TAG_BLOCK_GET_ELEMENT(&structure->clusters, index, structure_cluster)->background_sound_palette_index == NONE)
					{
						silent_cluster_count++;
					}
				}

				if (silent_cluster_count && silent_cluster_count < structure->clusters.count)
				{
					error(_error_silent, "WARNING: %d of %d clusters in structure_bsp %s have no background sound or sound environment.", silent_cluster_count, structure->clusters.count, tag_get_name(tag_index));
				}
			}

			structure->import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&structure->import_info, 0, tag_import_info));
			tag_block_resize(&structure->import_info, 0);
		}
	}

	return success;
}

static void structure_cluster_data_delete(tag_block *block, long element_index)
{
	structure_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_cluster_data);

	geometry_delete(&cluster_data->geometry);
	rasterizer_index_buffer_delete(cluster_data->runtime_dx8_index_buffer);
}

static bool load_old_structure_bsp_leaf(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	switch (version)
	{
		case 0:
		{
			old_structure_leaf *old_leaves = (old_structure_leaf *)old_elements;
			structure_leaf *new_leaves = (structure_leaf *)new_elements;
			long count = MIN(old_count, new_count);
			long index;

			csmemset(new_leaves, 0, new_count * sizeof(structure_leaf));

			for (index = 0; index < count; index++)
			{
				old_structure_leaf *old_leaf = &old_leaves[index];
				structure_leaf *new_leaf = &new_leaves[index];

				new_leaf->cluster_index = old_leaf->cluster_index;
				new_leaf->first_surface_reference_index = old_leaf->first_surface_reference_index;
				new_leaf->surface_reference_count = old_leaf->surface_reference_count;
			}

			break;
		}

		default:
			match_display_assert(THIS_FILE, 1331, false, "unknown structure_bsp leaf version", false);
			return false;
	}

	return success;
}

static bool load_old_structure_bsp_surface_reference(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	switch (version)
	{
		case 0:
		{
			old_structure_surface_reference *old_refs = (old_structure_surface_reference *)old_elements;
			structure_surface_reference *new_refs = (structure_surface_reference *)new_elements;
			long count = MIN(old_count, new_count);
			long index;

			csmemset(new_refs, 0, new_count * sizeof(structure_surface_reference));

			for (index = 0; index < count; index++)
			{
				old_structure_surface_reference *old_ref = &old_refs[index];
				structure_surface_reference *new_ref = &new_refs[index];

				match_assert(THIS_FILE, 1422, old_ref->lightmap_triangle_index>=0 && old_ref->lightmap_triangle_index<UNSIGNED_SHORT_MAX);
				new_ref->lightmap_triangle_index = (word)old_ref->lightmap_triangle_index;

				match_assert(THIS_FILE, 1425, old_ref->strip_index>=0 && old_ref->strip_index<UNSIGNED_SHORT_MAX);
				new_ref->strip_index = (word)old_ref->strip_index;

				new_ref->bsp3d_node_index = old_ref->bsp3d_node_index;
			}

			break;
		}

		default:
			match_display_assert(THIS_FILE, 1406, false, "unknown structure_bsp surface reference version", false);
			return false;
	}

	return success;
}

static bool load_old_structure_bsp_cluster(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	switch (version)
	{
		case 0:
		{
			old_structure_cluster *old_clusters = (old_structure_cluster *)old_elements;
			structure_cluster *new_clusters = (structure_cluster *)new_elements;
			long count = MIN(old_count, new_count);
			long index;

			csmemset(new_clusters, 0, new_count * sizeof(structure_cluster));

			for (index = 0; index < count; index++)
			{
				old_structure_cluster *old_cluster = &old_clusters[index];
				structure_cluster *new_cluster = &new_clusters[index];
				structure_cluster_data *cluster_data;

				tag_block_initialize(&new_cluster->block_info.resources, &global_geometry_block_resource_block);
				tag_block_initialize(&new_cluster->cluster_data, &structure_bsp_cluster_data_block);
				tag_block_initialize(&new_cluster->predicted_resources, &predicted_resource_block);
				tag_block_initialize(&new_cluster->portal_indices, &structure_bsp_cluster_portal_index_block);

				if (!tag_block_resize(&new_cluster->cluster_data, 1))
				{
					success = false;
					break;
				}

				cluster_data = TAG_BLOCK_GET_ELEMENT(&new_cluster->cluster_data, 0, structure_cluster_data);
				csmemcpy(&cluster_data->geometry, &old_cluster->section, sizeof(cluster_data->geometry));
				cluster_data->strip_section_end_indices = old_cluster->strip_section_end_indices;
				cluster_data->strip_section_references = old_cluster->strip_section_references;
				csmemcpy(&cluster_data->isq_info, &old_cluster->isq_info, sizeof(cluster_data->isq_info));

				csmemcpy(&new_cluster->section_info, &old_cluster->section_info, sizeof(new_cluster->section_info));
				new_cluster->bounds = old_cluster->bounds;
				new_cluster->sky_index = old_cluster->sky_index;
				new_cluster->visible_sky_index = old_cluster->visible_sky_index;
				new_cluster->fog_designator = old_cluster->fog_designator;
				new_cluster->background_sound_palette_index = old_cluster->background_sound_palette_index;
				new_cluster->sound_environment_palette_index = old_cluster->sound_environment_palette_index;
				new_cluster->weather_palette_index = old_cluster->weather_palette_index;
				new_cluster->transitions_to_structure_bsp_index = old_cluster->transitions_to_structure_bsp_index;
				new_cluster->first_runtime_decal_index = old_cluster->first_runtime_decal_index;
				new_cluster->runtime_decal_count = old_cluster->runtime_decal_count;
				new_cluster->first_lens_flare_marker_index = old_cluster->first_lens_flare_marker_index;
				new_cluster->lens_flare_marker_count = old_cluster->lens_flare_marker_count;
				csmemcpy(&new_cluster->subclusters, &old_cluster->subclusters, sizeof(new_cluster->subclusters));
				csmemcpy(&new_cluster->predicted_resources, &old_cluster->predicted_resources, sizeof(new_cluster->predicted_resources));
				csmemcpy(&new_cluster->portal_indices, &old_cluster->portal_indices, sizeof(new_cluster->portal_indices));
				new_cluster->checksum_from_structure = old_cluster->checksum_from_structure;
			}

			break;
		}

		default:
			match_display_assert(THIS_FILE, 1717, false, "unknown structure_bsp cluster version", false);
			return false;
	}

	return success;
}

#endif

/* ---------- public code */

unsigned char *structure_bsp_get_cluster_encoded_sound_data(structure_bsp *structure_bsp, short row_index, short column_index)
{
	short offset = structure_bsp->clusters.count * row_index - row_index * (row_index + 1) / 2 + column_index - row_index - 1;

	match_assert(THIS_FILE, 2135, row_index<column_index);
	match_assert(THIS_FILE, 2136, offset>=0 && offset<structure_bsp->sound_cluster_data.size);

	return (byte *)structure_bsp->sound_cluster_data.address + offset;
}

unsigned char structure_bsp_get_cluster_encoded_sound_distance(structure_bsp *structure_bsp, short from_cluster_index, short to_cluster_index)
{
	byte result;

	match_assert(THIS_FILE, 2148, from_cluster_index>=0 && from_cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 2149, to_cluster_index>=0 && to_cluster_index<structure_bsp->clusters.count);

	if (from_cluster_index != to_cluster_index)
	{
		if (from_cluster_index > to_cluster_index)
		{
			short temp = from_cluster_index;

			from_cluster_index = to_cluster_index;
			to_cluster_index = temp;
		}

		result = *structure_bsp_get_cluster_encoded_sound_data(structure_bsp, from_cluster_index, to_cluster_index);
	}
	else
	{
		result = 0;
	}

	return result;
}

unsigned long *structure_bsp_get_cluster_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 2174, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 2175, (cluster_index+1)*BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count)<=structure_bsp->cluster_data.size);

	return (unsigned long *)structure_bsp->cluster_data.address + cluster_index * BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
}

void structure_bsp_find_material_for_strip_index(structure_bsp *structure_bsp, long cluster_index, long section_strip_index, long *lightmap_group_index, long *part_index, long *part_strip_index)
{
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *section_data = structure_bsp_cluster_get_cached_data(cluster);
	long index;

	*lightmap_group_index = 0;

	for (index = 0; index < section_data->geometry.parts.count; index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, index, geometry_part);

		if (part->strip_start_index <= section_strip_index && part->indices_length + part->strip_start_index > section_strip_index)
		{
			*part_strip_index = section_strip_index - part->strip_start_index;
			break;
		}
	}

	if (index == section_data->geometry.parts.count)
	{
		*part_index = NONE;
	}
	else
	{
		*part_index = index;
	}
}

bool structure_bsp_cluster_data_available(structure_cluster const *cluster)
{
	match_assert(THIS_FILE, 2225, cluster);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&cluster->block_info);
}

structure_cluster_data const *structure_bsp_cluster_get_cached_data(structure_cluster const *cluster)
{
	structure_cluster_data const *cluster_data = NULL;

	if (structure_bsp_cluster_data_available(cluster))
	{
		cluster_data = TAG_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);
	}

	match_vassert(THIS_FILE, 2240, cluster_data, "structure_bsp_cluster_data is unavailable (you must load it using geometry_cache_block_load!)");

	return cluster_data;
}
