/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "cseries/runtime_platform.h"
#include "errors/error_report.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "math/spherical_harmonics.h"
#include "tag_files/tag_group_tags.h"

#include <math.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\structures\\structure_lightmap_definitions.cpp"

/* ---------- globals */

bool lightmap_pointsample;

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_lighting_environment_sh_order = 3,
	k_lighting_environment_sh_coefficient_count = 9,
	k_sky_cube_map_resolution = 128,
	k_lightmap_palette_color_count = 256,
	k_number_of_structure_lightmap_geometry_bucket_flags = 2,
	k_number_of_procedural_overrides = 8
};

enum
{
	k_maximum_indices_per_lightmap_cluster = 65535,
	k_maximum_texture_coordinates_per_lightmap_cluster = 65535,
	k_maximum_duplicate_vertices_per_lightmap_cluster = 65535,
	k_maximum_palettes_per_lightmap_group = 128,
	k_maximum_parts_per_lightmap_cluster = 255,
	k_maximum_lightmap_clusters_per_lightmap_group = 512,
	k_maximum_lighting_environments_per_lightmap_group = 1024,
	k_maximum_instance_geometry_definitions_per_structure_bsp = 512,
	k_maximum_lightmap_geometry_render_infos_per_lightmap_group = 1024,
	k_maximum_vertex_buffer_buckets_per_lightmap_group = 1024,
	k_maximum_section_offsets_per_bucket_reference = 255,
	k_maximum_vertex_buffer_bucket_references_per_lightmap_group = 2000,
	k_maximum_lightmap_objects_per_lightmap_group = 2000,
	k_maximum_lightmap_geometry_sections_per_lightmap_group = 512,
	k_maximum_lightmap_groups_per_scenario = 256
};

/* the sky models of the CIE */
enum
{
	_sky_model_cloudy = 0,
	_sky_model_partly_cloudy,
	_sky_model_clear
};

/* ---------- structures */

/* An element of lightmap_vertex_buffer_bucket.raw_vertices. */
struct lightmap_bucket_vertex
{
	real_rgb_color color;
	real_vector3d incident_direction;
};

struct structure_lightmap_section_part
{
	short bitmap_index;
	short palette_index;
	short first_triangle_index;
	short triangle_count;
};

struct structure_lightmap_poop_definition
{
	long built_geometry_checksum;
};

struct structure_lightmap_poop_instance
{
	long built_transform_checksum;
	long built_definition_block_index;
};

/* before the geometry of a section was a cached block of its own */
struct old_structure_lightmap_section
{
	short type;
	word flags;
	long section_index;
	long bitmap_index;
	tag_block raw_indices;
	tag_block raw_texcoords;
	tag_block raw_vertex_map;
	tag_block raw_incident_radiosity;
	tag_block raw_fake_direct_illumination;
	tag_block raw_vertex_colors;
	rasterizer_vertex_buffer texcoord_vertex_buffer;
	rasterizer_vertex_buffer incident_radiosity_vertex_buffer;
	tag_block section_palette;
	long hack_palette_index;
	long unused[3];
};

struct lightmap_vertex_buffer_bucket_cache_data
{
	/* rasterizer_vertex_buffer: the directions, and the colors */
	tag_block vertex_buffers;
};

struct lightmap_geometry_section_cache_data
{
	geometry_section geometry;
};

/* ---------- prototypes */

class c_tag_file_cache_writer;

static bool structure_lightmap_prepare_for_cache(long tag_index, c_tag_file_cache_writer *cache_interface);
static bool structure_lightmap_postprocess(long tag_index, bool for_editing);
static bool structure_lightmap_build_geometry(long tag_index, c_tag_file_cache_writer *cache_interface);
static bool lightmap_geometry_section_postprocess(long tag_index, lightmap_geometry_section *section, bool for_editing);
static bool structure_lightmap_geometry_bucket_postprocess(long tag_index, lightmap_vertex_buffer_bucket *bucket, bool for_editing);
static void structure_lightmap_section_data_delete(tag_block *block, long element_index);
static void structure_lightmap_geometry_bucket_delete(tag_block *block, long element_index);
static void lightmap_geometry_section_cache_data_delete(tag_block *block, long element_index);

void geometry_block_info_initialize(geometry_block_info *block_info);
bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
bool geometry_section_prepare_for_cache(long tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *block_info, long cache_file_type, c_tag_file_cache_writer *cache_interface);
bool geometry_section_verify_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
long rasterizer_e3_hack_palette_new(void const *palette_data);
static void sky_model_evaluate(real_vector3d const *sun_direction, real_vector3d const *direction, real_vector3d const *color, real_vector3d *radiance, long sky_model, real intensity);

/* ---------- tag definitions */

TAG_ENUM(structure_lightmap_section_type_enum, 5)
{
	"invalid",
	"per vertex scenery",
	"per pixel cluster",
	"poop definition",
	"poop instance"
};

TAG_FLAGS(structure_lightmap_section_flags, 1)
{
	"leave me alone please"
};

TAG_BLOCK(structure_lightmap_section_index_block, k_maximum_indices_per_lightmap_cluster, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_texture_coordinate_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(real_point2d), NULL, NULL, NULL)
{
	{ _field_real_point2d, "texture coordinate*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_duplicate_index_block, k_maximum_duplicate_vertices_per_lightmap_cluster, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "duplicate vertex index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_incident_radiosity_vertex_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "incident radiosity vector*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_vertex_color_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "per vertex color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_direct_illumination_vertex_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "direct illumination color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(structure_lightmap_palette_color_block, k_maximum_palettes_per_lightmap_group, 256*sizeof(pixel32), 6, NULL, NULL, NULL)
{
	{ _field_long_integer, "FIRST palette color*" },
	FIELD_SKIP(1020),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_data_block, 1, sizeof(struct structure_lightmap_section_data), NULL, NULL, structure_lightmap_section_data_delete)
{
	{ _field_block, "indices", &structure_lightmap_section_index_block },
	{ _field_block, "texture coordinates", &structure_lightmap_section_texture_coordinate_block },
	{ _field_block, "duplicate indices", &structure_lightmap_section_duplicate_index_block },
	{ _field_block, "incident radiosity vectors", &structure_lightmap_section_incident_radiosity_vertex_block },
	{ _field_block, "direct illumination colors", &structure_lightmap_section_direct_illumination_vertex_block },
	{ _field_block, "per-vertex colors", &structure_lightmap_section_vertex_color_block },
	{ _field_vertex_buffer, "lightmap texcoords*" },
	{ _field_vertex_buffer, "lightmap incident radiosity*" },
	{ _field_vertex_buffer, "lightmap colors*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_part_block, k_maximum_parts_per_lightmap_cluster, sizeof(struct structure_lightmap_section_part), NULL, NULL, NULL)
{
	{ _field_short_integer, "bitmap index" },
	{ _field_short_integer, "palette index" },
	{ _field_short_integer, "first triangle index" },
	{ _field_short_integer, "triangle count" },
	FIELD_TERMINATOR
};

tag_field structure_lightmap_section_tags_v1[] =
{
	{ _field_enum, "type*", &structure_lightmap_section_type_enum },
	{ _field_word_flags, "flags", &structure_lightmap_section_flags },
	{ _field_long_integer, "cluster index" },
	{ _field_long_integer, "bitmap index" },
	{ _field_block, "indices", &structure_lightmap_section_index_block },
	{ _field_block, "texture coordinates", &structure_lightmap_section_texture_coordinate_block },
	{ _field_block, "duplicate indices", &structure_lightmap_section_duplicate_index_block },
	{ _field_block, "incident radiosity vectors", &structure_lightmap_section_incident_radiosity_vertex_block },
	{ _field_block, "direct illumination colors", &structure_lightmap_section_direct_illumination_vertex_block },
	{ _field_block, "per-vertex colors", &structure_lightmap_section_vertex_color_block },
	{ _field_vertex_buffer, "lightmap colors*" },
	{ _field_vertex_buffer, "incident radiosity*" },
	{ _field_block, "section palette", &structure_lightmap_palette_color_block },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

tag_field structure_lightmap_section_tags_v2[] =
{
	{ _field_enum, "type*", &structure_lightmap_section_type_enum },
	{ _field_word_flags, "flags", &structure_lightmap_section_flags },
	{ _field_long_integer, "cluster index" },
	{ _field_long_integer, "bitmap index" },
	{ _field_block, "section palette", &structure_lightmap_palette_color_block },
	FIELD_PAD(4),
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "section data*", &structure_lightmap_section_data_block },
	{ _field_real, "white reference*" },
	{ _field_real, "black reference*" },
	{ _field_real, "schlick parameter*" },
	{ _field_block, "parts", &structure_lightmap_section_part_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_part_info_block, MAXIMUM_PARTS_PER_GEOMETRY_SECTION, sizeof(struct structure_lightmap_cluster_part), NULL, NULL, NULL)
{
	{ _field_short_integer, "strip length*" },
	FIELD_PAD(2),
	{ _field_long_integer, "strip CRC*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_vertex_position_block, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_cluster_info_block, k_maximum_lightmap_clusters_per_lightmap_group, sizeof(struct structure_lightmap_cluster_info), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_char_integer, "part count*" },
	FIELD_PAD(1),
	{ _field_short_integer, "vertex count*" },
	{ _field_real_bounds, "x bounds*" },
	{ _field_real_bounds, "y bounds*" },
	{ _field_real_bounds, "z bounds*" },
	{ _field_block, "part info*", &structure_lightmap_part_info_block },
	{ _field_block, "vertex positions*", &structure_lightmap_vertex_position_block },
	FIELD_TERMINATOR
};

TAG_ENUM(structure_lightmap_object_type_enum, 1)
{
	"normal"
};

TAG_FLAGS(structure_lightmap_object_flags, 1)
{
	"unused"
};

TAG_ENUM(procedural_override_enum, k_number_of_procedural_overrides)
{
	"no overide",
	"CIE clear sky",
	"CIE partly cloudy",
	"CIE cloudy",
	"directional light",
	"cone light",
	"sphere light",
	"hemisphere light"
};

TAG_FLAGS(structure_lightmap_lighting_environment_flags, 1)
{
	"leave me alone please"
};

TAG_BLOCK(structure_lightmap_lighting_environment_block, k_maximum_lighting_environments_per_lightmap_group, sizeof(struct structure_lightmap_lighting_environment), NULL, NULL, NULL)
{
	{ _field_real_point3d, "sample_point*" },
	{ _field_array_start, "red coefficients*", (void *)9 },
	{ _field_real, "red coefficient*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "green coefficients*", (void *)9 },
	{ _field_real, "green coefficient*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "blue coefficients*", (void *)9 },
	{ _field_real, "blue coefficient*" },
	FIELD_ARRAY_END,
	{ _field_real_vector3d, "mean incoming light direction" },
	{ _field_real_point3d, "incoming light intensity" },
	{ _field_long_integer, "specular bitmap index" },
	{ _field_real_vector3d, "rotation axis" },
	{ _field_real, "rotation speed" },
	{ _field_real_vector3d, "bump direction" },
	{ _field_real_rgb_color, "color tint" },
	{ _field_enum, "procedural overide", &procedural_override_enum },
	{ _field_word_flags, "flags", &structure_lightmap_lighting_environment_flags },
	{ _field_real_vector3d, "procedural param0" },
	{ _field_real_vector3d, "procedural param1.xyz" },
	{ _field_real, "procedural param1.w" },
	FIELD_TERMINATOR
};

TAG_ENUM(structure_lightmap_group_type_enum, 1)
{
	"normal"
};

TAG_FLAGS(structure_lightmap_group_flags, 1)
{
	"unused"
};

static TAG_REFERENCE_DEFINITION(structure_lightmap_group_bitmap_group_reference, BITMAP_GROUP_TAG);

TAG_BLOCK(structure_lightmap_poop_definition_block, k_maximum_instance_geometry_definitions_per_structure_bsp, sizeof(struct structure_lightmap_poop_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "built geometry checksum *" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_poop_instance_block, k_maximum_instance_geometry_instances_per_structure_bsp, sizeof(struct structure_lightmap_poop_instance), NULL, NULL, NULL)
{
	{ _field_long_integer, "built transform checksum *" },
	{ _field_long_integer, "built definition block index *" },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_geometry_render_info_block, k_maximum_lightmap_geometry_render_infos_per_lightmap_group, sizeof(struct lightmap_geometry_render_info), NULL, NULL, NULL)
{
	{ _field_short_integer, "bitmap index" },
	{ _field_char_integer, "palette index" },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

TAG_FLAGS(lightmap_vertex_buffer_bucket_flags, k_number_of_structure_lightmap_geometry_bucket_flags)
{
	"incident direction",
	"color"
};

TAG_BLOCK_NAMED(lightmap_bucket_raw_vertex_block, "vertex", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(struct lightmap_bucket_vertex), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "primary lightmap color" },
	{ _field_real_vector3d, "primary lightmap incident direction" },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_vertex_buffer_bucket_cache_data_block, 1, sizeof(struct lightmap_vertex_buffer_bucket_cache_data), NULL, NULL, NULL)
{
	{ _field_block, "vertex buffers*", &global_geometry_section_vertex_buffer_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_vertex_buffer_bucket_block, k_maximum_vertex_buffer_buckets_per_lightmap_group, sizeof(struct lightmap_vertex_buffer_bucket), structure_lightmap_geometry_bucket_postprocess, NULL, structure_lightmap_geometry_bucket_delete)
{
	{ _field_word_flags, "flags", &lightmap_vertex_buffer_bucket_flags },
	FIELD_PAD(2),
	{ _field_block, "raw vertices", &lightmap_bucket_raw_vertex_block },
	{ _field_struct, "geometry block info", &global_geometry_block_info_struct },
	{ _field_block, "cache data", &lightmap_vertex_buffer_bucket_cache_data_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_instance_bucket_section_offset_block, k_maximum_section_offsets_per_bucket_reference, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "section offset*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_instance_bucket_reference_block, k_maximum_vertex_buffer_bucket_references_per_lightmap_group, sizeof(struct lightmap_bucket_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "flags" },
	{ _field_short_integer, "bucket index" },
	{ _field_block, "section offsets", &lightmap_instance_bucket_section_offset_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_scenery_object_info_block, k_maximum_lightmap_objects_per_lightmap_group, sizeof(struct lightmap_scenery_object_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "unique ID" },
	{ _field_short_integer, "origin BSP index" },
	{ _field_char_integer, "type" },
	{ _field_char_integer, "source" },
	{ _field_long_integer, "render model checksum" },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_geometry_section_cache_data_block, 1, sizeof(lightmap_geometry_section_cache_data), NULL, NULL, lightmap_geometry_section_cache_data_delete)
{
	{ _field_struct, "geometry", &global_geometry_section_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(lightmap_geometry_section_block, k_maximum_lightmap_geometry_sections_per_lightmap_group, sizeof(struct lightmap_geometry_section), lightmap_geometry_section_postprocess, NULL, NULL)
{
	{ _field_struct, "geometry info", &global_geometry_section_info_struct },
	{ _field_struct, "geometry block info", &global_geometry_block_info_struct },
	{ _field_block, "cache data", &lightmap_geometry_section_cache_data_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_group_block, k_maximum_lightmap_groups_per_scenario, sizeof(struct structure_lightmap_group), NULL, NULL, NULL)
{
	{ _field_enum, "type", &structure_lightmap_group_type_enum },
	{ _field_word_flags, "flags", &structure_lightmap_group_flags },
	{ _field_long_integer, "structure checksum" },
	{ _field_block, "section palette", &structure_lightmap_palette_color_block },
	{ _field_block, "writable palettes", &structure_lightmap_palette_color_block },
	{ _field_tag_reference, "bitmap group", &structure_lightmap_group_bitmap_group_reference },
	{ _field_block, "clusters", &lightmap_geometry_section_block },
	{ _field_block, "cluster render info", &lightmap_geometry_render_info_block },
	{ _field_block, "poop definitions", &lightmap_geometry_section_block },
	{ _field_block, "lighting environments*", &structure_lightmap_lighting_environment_block },
	{ _field_block, "geometry buckets", &lightmap_vertex_buffer_bucket_block },
	{ _field_block, "instance render info", &lightmap_geometry_render_info_block },
	{ _field_block, "instance bucket refs", &lightmap_instance_bucket_reference_block },
	{ _field_block, "scenery object info", &lightmap_scenery_object_info_block },
	{ _field_block, "scenery object bucket refs", &lightmap_instance_bucket_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(scenario_structure_lightmap_block, "scenario_structure_lightmap", 1, sizeof(struct structure_lightmap), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("lightmap options",
		"The following fields control the behavior of the lightmapper\n"
		"\n"
		"RADIANCE ESTIMATE SEARCH DISTANCE UPPER BOUND: the largest distance the code will look for photons. bigger levels need a bigger search radius.  Measured, in world units, 0.0 defaults to 1.0\n"
		"\n"
		"RADIANCE ESTIMATE SEARCH DISTANCE LOWER BOUND: the smallest distance the code will look for photons. bigger levels need a bigger search radius.  Measured, in world units, 0.0 defaults to 1.0\n"
		"\n"
		"LUMINELS PER WORLD UNIT: how many lightmap pixels there should be per world unit.  0.0 defaults to 3.0\n"
		"\n"
		"OUTPUT WHITE REFERENCE: for experimentation - what wattage the lightmapper considers \"white\" to be for output.  0.0 defaults to 1.0\n"
		"\n"
		"OUTPUT BLACK REFERENCE: for experimentation - what wattage the lightmapper considers \"black\" to be for output.  0.0 defaults to 0.0\n"
		"\n"
		"OUTPUT SCHLICK PARAMETER: see the graph adrian emailed out.  controls the way midtones are mapped.  0.0 defaults to 4.5\n"
		"\n"
		"DIFFUSE MAP SCALE: see the email adrian emailed out.  controls how diffuse maps are scaled.  0.0 defaults to 1.5\n"
		"\n"
		"PRT SUN SCALE: 0.0 defaults to 100.0\n"
		"\n"
		"PRT SKY SCALE: 0.0 defaults to 1.0\n"
		"\n"
		"PRT INDIRECT SCALE: 0.0 defaults to 1.0\n"
		"\n"
		"PRT SCALE: you must set this value.\n"
		"\n"
		"PRT SURFACE LIGHT SCALE: 0.0 defaults to 1.0\n"
		"\n"
		"PRT SCENARIO LIGHT SCALE: 0.0 defaults to 1.0\n"
		"\n"
		"LIGHTPROBE INTERPOLATION OVERIDE(speed): overide the default sampling behavior"),
	{ _field_real, "search distance lower bound" },
	{ _field_real, "search distance upper bound" },
	{ _field_real, "luminels per world unit" },
	{ _field_real, "output white reference" },
	{ _field_real, "output black reference" },
	{ _field_real, "output schlick parameter" },
	{ _field_real, "diffuse map scale" },
	{ _field_real, "sun scale" },
	{ _field_real, "sky scale" },
	{ _field_real, "indirect scale" },
	{ _field_real, "prt scale" },
	{ _field_real, "surface light scale" },
	{ _field_real, "scenario light scale" },
	{ _field_real, "lightprobe interpolation overide" },
	FIELD_PAD(72),
	{ _field_block, "lightmap groups", &structure_lightmap_group_block },
	FIELD_PAD(12),
	{ _field_block, "errors*", &global_error_report_categories_block },
	FIELD_PAD(104),
	FIELD_TERMINATOR
};

TAG_GROUP_DEFINITION(scenario_structure_lightmap, STRUCTURE_LIGHTMAP_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, structure_lightmap_postprocess, NULL, structure_lightmap_build_geometry, FLAG(4), scenario_structure_lightmap_block);

/* ---------- tag code */

bool load_old_structure_lightmap_section(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	if (version != 0)
	{
		match_vwarn(THIS_FILE, 702, false, "unknown structure_lightmap section version");
		return false;
	}

	long count = MIN(old_count, new_count);
	old_structure_lightmap_section *old_sections = (old_structure_lightmap_section *)old_elements;
	structure_lightmap_section *new_sections = (structure_lightmap_section *)new_elements;
	long index;

	csmemset(new_sections, 0, new_count * sizeof(structure_lightmap_section));

	for (index = 0; index < count; index++)
	{
		old_structure_lightmap_section *old_section = &old_sections[index];
		structure_lightmap_section *new_section = &new_sections[index];
		structure_lightmap_section_data *section_data;

		tag_block_delete_all_elements(&old_section->raw_fake_direct_illumination);
		tag_block_delete_all_elements(&old_section->section_palette);
		tag_block_initialize(&new_section->block_info.resources, &global_geometry_block_resource_block);
		tag_block_initialize(&new_section->section_data, &structure_lightmap_section_data_block);

		if (tag_block_resize(&new_section->section_data, 1))
		{
			section_data = TAG_BLOCK_GET_ELEMENT(&new_section->section_data, 0, structure_lightmap_section_data);
		}
		else
		{
			success = false;
			break;
		}

		tag_block_initialize(&new_section->palette_colors, &structure_lightmap_palette_color_block);
		tag_block_initialize(&section_data->raw_fake_direct_illumination, &structure_lightmap_section_direct_illumination_vertex_block);
		section_data->raw_indices = old_section->raw_indices;
		section_data->raw_texcoords = old_section->raw_texcoords;
		section_data->raw_vertex_map = old_section->raw_vertex_map;
		section_data->raw_incident_radiosity = old_section->raw_incident_radiosity;
		section_data->raw_vertex_colors = old_section->raw_vertex_colors;

		new_section->type = old_section->type;
		new_section->flags = old_section->flags;
		new_section->section_index = old_section->section_index;
	}

	return success;
}

bool structure_lightmap_postprocess_section_group(long tag_index, structure_lightmap_section *section, bool for_editing)
{
	return true;
}

#ifdef TAG_BUILD
/* Nothing calls it and no map names it: name and parameters are unknown. The Vista build of August 2007 has it at the same place, there it returns a
	variable, and nothing calls it either. */
bool structure_lightmap_unknown0(void)
{
	bool success = true;

	return success;
}
#endif

static void lightmap_geometry_section_cache_data_delete(tag_block *block, long element_index)
{
	geometry_section *geometry = TAG_BLOCK_GET_ELEMENT(block, element_index, geometry_section);

	geometry_delete(geometry);
}

static void sky_model_evaluate(long sky_model, real_vector3d const *direction, real_vector3d const *sun_direction, real intensity, real_vector3d const *color, real_vector3d *radiance)
{
	real_vector3d sun_dir = *sun_direction;

	normalize3d(&sun_dir);

	switch (sky_model)
	{
	case _sky_model_cloudy:
	case _sky_model_partly_cloudy:
	default:
	{
		real cosine_theta = direction->k;
		real luminance = (1.0f + 2.0f * cosine_theta) * intensity / 3.0f;

		if (luminance < 0.0f)
		{
			luminance = 0.0f;
		}

		radiance->i = luminance * color->i;
		radiance->j = luminance * color->j;
		radiance->k = luminance * color->k;
		break;
	}
	case _sky_model_clear:
	{
		real a = 0.91f;
		real b = 10.0f;
		real c = 0.45f;
		real d = 0.32f;
		real cosine_theta = direction->k;
		real cosine_gamma = dot_product3d(&sun_dir, direction);
		real cosine_sun_theta = sun_dir.k;
		real gamma = acosf(cosine_gamma);
		real sun_theta = acosf(cosine_sun_theta);
		real gradation = 1.0f - exp(-d / cosine_theta);
		real indicatrix = exp(gamma * -3.0f) * b + a + c * cosine_gamma * cosine_gamma;
		real zenith = (exp(sun_theta * -3.0f) * b + a + c * cosine_sun_theta * cosine_sun_theta) * 0.274f;
		real luminance = gradation * indicatrix / zenith * intensity;

		if (luminance < 0.0f)
		{
			luminance = 0.0f;
		}

		radiance->i = luminance * color->i;
		radiance->j = luminance * color->j;
		radiance->k = luminance * color->k;
		break;
	}
	}
}

/* The sky is sampled at every texel of a cube map, which counts with its solid angle. */
static void sky_model_to_spherical_harmonics(long sky_model, real_vector3d const *sun_direction, real intensity, real_vector3d const *color, real *red, real *green, real *blue)
{
	real_vector3d sample_vector;
	real red_temp[k_lighting_environment_sh_coefficient_count];
	real green_temp[k_lighting_environment_sh_coefficient_count];
	real blue_temp[k_lighting_environment_sh_coefficient_count];
	real weight_sum;
	long face_index;

	csmemset(red_temp, 0, sizeof(red_temp));
	csmemset(green_temp, 0, sizeof(green_temp));
	csmemset(blue_temp, 0, sizeof(blue_temp));
	weight_sum = 0.0f;

	for (face_index = 0; face_index < 6; face_index++)
	{
		long y;

		for (y = 0; y < k_sky_cube_map_resolution; y++)
		{
			long x;

			for (x = 0; x < k_sky_cube_map_resolution; x++)
			{
				real v = 2.0f * ((real)y / (k_sky_cube_map_resolution - 1)) - 1.0f;
				real u = 2.0f * ((real)x / (k_sky_cube_map_resolution - 1)) - 1.0f;
				real_vector3d sample_color;
				real local_coefficients[k_lighting_environment_sh_coefficient_count];
				real weight;
				real texel_v;
				real texel_u;
				long coefficient_index;

				switch (face_index)
				{
				case 0:
					sample_vector.i = v;
					sample_vector.j = u;
					sample_vector.k = 1.0f;
					break;
				case 3:
					sample_vector.i = 1.0f;
					sample_vector.j = -v;
					sample_vector.k = -u;
					break;
				case 2:
					sample_vector.i = v;
					sample_vector.j = 1.0f;
					sample_vector.k = -u;
					break;
				case 5:
					sample_vector.i = v;
					sample_vector.j = -1.0f;
					sample_vector.k = u;
					break;
				case 4:
					sample_vector.i = v;
					sample_vector.j = -u;
					sample_vector.k = -1.0f;
					break;
				case 1:
					sample_vector.i = -1.0f;
					sample_vector.j = v;
					sample_vector.k = -u;
					break;
				}

				normalize3d(&sample_vector);
				sky_model_evaluate(sky_model, &sample_vector, sun_direction, intensity, color, &sample_color);
				sh_eval_direction(local_coefficients, k_lighting_environment_sh_order, &sample_vector);

				/* the position of the texel again, now for the solid angle it covers */
				texel_v = 2.0f * ((real)y / (k_sky_cube_map_resolution - 1)) - 1.0f;
				texel_u = 2.0f * ((real)x / (k_sky_cube_map_resolution - 1)) - 1.0f;
				weight = 4.0f / ((1.0f + texel_v * texel_v + texel_u * texel_u) * sqrtf(1.0f + texel_v * texel_v + texel_u * texel_u));
				weight_sum += weight;

				for (coefficient_index = 0; coefficient_index < k_lighting_environment_sh_coefficient_count; coefficient_index++)
				{
					red_temp[coefficient_index] += local_coefficients[coefficient_index] * weight * sample_color.i;
					green_temp[coefficient_index] += local_coefficients[coefficient_index] * weight * sample_color.j;
					blue_temp[coefficient_index] += local_coefficients[coefficient_index] * weight * sample_color.k;
				}
			}
		}
	}

	for (long coefficient_index = 0; coefficient_index < k_lighting_environment_sh_coefficient_count; coefficient_index++)
	{
		red[coefficient_index] = (red_temp[coefficient_index] / weight_sum) * 10.0f;
		green[coefficient_index] = (green_temp[coefficient_index] / weight_sum) * 10.0f;
		blue[coefficient_index] = (blue_temp[coefficient_index] / weight_sum) * 10.0f;
	}
}

static void lighting_environment_build_procedural(real *red, real *green, real *blue, real_vector3d *mean_incoming_light_direction, real_point3d *incoming_light_intensity, long procedural_override, real_vector3d const *parameter0, real_vector4d const *parameter1)
{
	switch (procedural_override)
	{
	case _procedural_override_cie_clear_sky:
		sky_model_to_spherical_harmonics(_sky_model_clear, (real_vector3d const *)parameter1, parameter1->l, parameter0, red, green, blue);
		*mean_incoming_light_direction = *(real_vector3d const *)parameter1;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		break;
	case _procedural_override_cie_partly_cloudy:
		sky_model_to_spherical_harmonics(_sky_model_partly_cloudy, (real_vector3d const *)parameter1, parameter1->l, parameter0, red, green, blue);
		*mean_incoming_light_direction = *(real_vector3d const *)parameter1;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		break;
	case _procedural_override_cie_cloudy:
		sky_model_to_spherical_harmonics(_sky_model_cloudy, (real_vector3d const *)parameter1, parameter1->l, parameter0, red, green, blue);
		*mean_incoming_light_direction = *(real_vector3d const *)parameter1;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		break;
	case _procedural_override_directional_light:
		sh_eval_directional_light(k_lighting_environment_sh_order, (real_vector3d const *)parameter1, parameter0->i, parameter0->j, parameter0->k, red, green, blue);
		*mean_incoming_light_direction = *(real_vector3d const *)parameter1;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		break;
	case _procedural_override_cone_light:
		sh_eval_cone_light(k_lighting_environment_sh_order, (real_vector3d const *)parameter1, parameter1->l, parameter0->i, parameter0->j, parameter0->k, red, green, blue);
		*mean_incoming_light_direction = *(real_vector3d const *)parameter1;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		break;
	case _procedural_override_sphere_light:
		sh_eval_spherical_light(k_lighting_environment_sh_order, (real_vector3d const *)parameter1, parameter1->l, parameter0->i, parameter0->j, parameter0->k, red, green, blue);
		*mean_incoming_light_direction = *global_up3d;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		break;
	case _procedural_override_hemisphere_light:
		*mean_incoming_light_direction = *global_up3d;
		*incoming_light_intensity = *(real_point3d const *)parameter0;
		sh_eval_hemisphere_light(k_lighting_environment_sh_order, global_up3d, *(real_rgb_color const *)parameter0, *(real_rgb_color const *)parameter1, red, green, blue);
		break;
	}
}

static bool structure_lightmap_prepare_for_cache(long tag_index, c_tag_file_cache_writer *cache_interface)
{
	bool success = true;
	structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

	match_assert(THIS_FILE, 149, lightmap);

	if (lightmap->groups.count > 0)
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		for (long index = 0; success && index < group->clusters.count; index++)
		{
			lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->clusters, index, lightmap_geometry_section);

			success &= geometry_section_prepare_for_cache(tag_index, section, sizeof(lightmap_geometry_section), &section->section_data, &section->block_info, 4, cache_interface);
		}

		for (long index = 0; success && index < group->poop_definitions.count; index++)
		{
			lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->poop_definitions, index, lightmap_geometry_section);

			success &= geometry_section_prepare_for_cache(tag_index, section, sizeof(lightmap_geometry_section), &section->section_data, &section->block_info, 4, cache_interface);
		}

		for (long index = 0; index < group->geometry_buckets.count; index++)
		{
			lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, index, lightmap_vertex_buffer_bucket);

			success &= geometry_section_prepare_for_cache(tag_index, bucket, sizeof(lightmap_vertex_buffer_bucket), &bucket->bucket_data, &bucket->block_info, 4, cache_interface);
		}
	}

	return success;
}

static bool structure_lightmap_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		structure_lightmap_prepare_for_cache(tag_index, NULL);

		if (lightmap->groups.count > 0)
		{
			structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
			long palette_count = group->section_palettes.count;

			if (palette_count > 0)
			{
				for (long palette_index = 0; palette_index < palette_count; palette_index++)
				{
					void *palette = tag_block_get_element(&group->section_palettes, palette_index);
					long palette_handle = rasterizer_e3_hack_palette_new(palette);

					match_assert(THIS_FILE, 432, palette_handle==NONE || palette_handle==palette_index);
				}
			}

			long environment_count = group->lighting_environments.count;

			for (long environment_index = 0; environment_index < environment_count; environment_index++)
			{
				structure_lightmap_lighting_environment *environment = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, environment_index, structure_lightmap_lighting_environment);

				if (environment->procedural_override != _procedural_override_none)
				{
					lighting_environment_build_procedural(environment->red_coefficients, environment->green_coefficients, environment->blue_coefficients, &environment->mean_incoming_light_direction, &environment->incoming_light_intensity,
						environment->procedural_override, &environment->procedural_parameter0, &environment->procedural_parameter1);
				}

				bool tint_is_unset = environment->color_tint.red == 0.0f && environment->color_tint.green == 0.0f && environment->color_tint.blue == 0.0f;
				real tint_red = tint_is_unset ? 1.0f : environment->color_tint.red;
				real tint_green = tint_is_unset ? 1.0f : environment->color_tint.green;
				real tint_blue = tint_is_unset ? 1.0f : environment->color_tint.blue;

				sh_scale(environment->red_coefficients, k_lighting_environment_sh_order, environment->red_coefficients, lightmap->prt_scale * tint_red);
				sh_scale(environment->green_coefficients, k_lighting_environment_sh_order, environment->green_coefficients, lightmap->prt_scale * tint_green);
				sh_scale(environment->blue_coefficients, k_lighting_environment_sh_order, environment->blue_coefficients, lightmap->prt_scale * tint_blue);

				if (environment->bump_direction.i == 0.0f && environment->bump_direction.j == 0.0f && environment->bump_direction.k == 0.0f)
				{
					environment->bump_direction = environment->mean_incoming_light_direction;
				}
			}
		}
	}

	return true;
}

static bool lightmap_geometry_section_postprocess(long tag_index, lightmap_geometry_section *section, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (!section->block_info.flags.test(_geometry_block_cached_bit))
		{
			if (section->section_data.count)
			{
				geometry_section *geometry = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, geometry_section);

				if (geometry->vertex_buffers.count)
				{
					geometry_block_info_initialize(&section->block_info);
					success = geometry_postprocess(tag_index, geometry, &section->section_info);
					success = success && geometry_section_build_block_info(tag_index, &section->section_data, &section->block_info);
				}
			}
		}
		else
		{
			success = success && geometry_section_verify_block_info(tag_index, &section->section_data, &section->block_info);
		}
	}

	return success;
}

static void structure_lightmap_section_data_delete(tag_block *block, long element_index)
{
	structure_lightmap_section_data *section_data = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_lightmap_section_data);
	geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

	vertex_buffer_interface->vertex_buffer_delete(&section_data->lightmap_color_vertex_buffer);
	vertex_buffer_interface->vertex_buffer_delete(&section_data->incident_radiosity_vertex_buffer);
	vertex_buffer_interface->vertex_buffer_delete(&section_data->texcoord_vertex_buffer);
}

static void structure_lightmap_geometry_bucket_delete(tag_block *block, long element_index)
{
	if (VALID_INDEX(element_index, block->count))
	{
		lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(block, element_index, lightmap_vertex_buffer_bucket);

		geometry_cache_block_delete(&bucket->block_info);

		if (bucket->bucket_data.count > 0)
		{
			lightmap_vertex_buffer_bucket_cache_data *bucket_data = TAG_BLOCK_GET_ELEMENT(&bucket->bucket_data, 0, lightmap_vertex_buffer_bucket_cache_data);

			if (TEST_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_incident_direction_bit))
			{
				rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&bucket_data->vertex_buffers, 0, rasterizer_vertex_buffer);

				geometry_vertex_buffer_interface_get()->vertex_buffer_delete(vertex_buffer);
			}

			if (TEST_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_color_bit))
			{
				rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&bucket_data->vertex_buffers, 1, rasterizer_vertex_buffer);

				geometry_vertex_buffer_interface_get()->vertex_buffer_delete(vertex_buffer);
			}
		}
	}
}

static bool structure_lightmap_geometry_bucket_postprocess(long tag_index, lightmap_vertex_buffer_bucket *bucket, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (!bucket->block_info.flags.test(_geometry_block_cached_bit))
		{
			if (!geometry_vertex_buffer_interface_get()->geometry_is_prebuilt)
			{
				lightmap_vertex_buffer_bucket_cache_data *bucket_data;

				tag_block_resize(&bucket->bucket_data, 1);
				bucket_data = TAG_BLOCK_GET_ELEMENT(&bucket->bucket_data, 0, lightmap_vertex_buffer_bucket_cache_data);
				tag_block_resize(&bucket_data->vertex_buffers, 2);
				geometry_block_info_initialize(&bucket->block_info);

				rasterizer_vertex_declaration const *declaration = NULL;
				long vertex_count = bucket->raw_vertices.count;

				if (TEST_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_incident_direction_bit))
				{
					declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed);
					rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&bucket_data->vertex_buffers, 0, rasterizer_vertex_buffer);
					geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

					if (vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, vertex_count, 0, 0, true, NULL, 0, tag_index))
					{
						real_vector3d *data = NULL;
						long expected_buffer_size = 0;

						if (vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, vertex_count, (void **)&data, &expected_buffer_size))
						{
							match_assert(THIS_FILE, 1486, data);

							for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
							{
								lightmap_bucket_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bucket->raw_vertices, vertex_index, lightmap_bucket_vertex);
								real_vector3d *direction = &data[vertex_index];

								vertex->incident_direction.i = PIN(vertex->incident_direction.i, -1.0f, 1.0f);
								vertex->incident_direction.j = PIN(vertex->incident_direction.j, -1.0f, 1.0f);
								vertex->incident_direction.k = PIN(vertex->incident_direction.k, -1.0f, 1.0f);
								*direction = vertex->incident_direction;
							}

							vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
						}
						else
						{
							success = false;
						}
					}
					else
					{
						success = false;
					}
				}

				if (TEST_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_color_bit))
				{
					declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_color_compressed);
					rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&bucket_data->vertex_buffers, 1, rasterizer_vertex_buffer);
					geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

					if (vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, vertex_count, 0, 0, true, NULL, 0, tag_index))
					{
						byte *data = NULL;
						long expected_buffer_size = 0;

						if (vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, vertex_count, (void **)&data, &expected_buffer_size))
						{
							for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
							{
								lightmap_bucket_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bucket->raw_vertices, vertex_index, lightmap_bucket_vertex);
								byte *color = &data[4 * vertex_index];

								color[0] = (byte)(vertex->color.red * 255.0f);
								color[1] = (byte)(vertex->color.green * 255.0f);
								color[2] = (byte)(vertex->color.blue * 255.0f);
								color[3] = 0;
							}

							vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
						}
						else
						{
							success = false;
						}
					}
					else
					{
						success = false;
					}
				}

				success = success && geometry_section_build_block_info(tag_index, &bucket->bucket_data, &bucket->block_info);
			}

			tag_block_resize(&bucket->raw_vertices, 0);
		}
		else
		{
			success = success && geometry_section_verify_block_info(tag_index, &bucket->bucket_data, &bucket->block_info);
		}
	}

	return success;
}

static bool structure_lightmap_build_geometry(long tag_index, c_tag_file_cache_writer *cache_interface)
{
	bool success = true;
	structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

	match_assert(THIS_FILE, 101, lightmap);

	if (lightmap->groups.count > 0)
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		for (long index = 0; success && index < group->clusters.count; index++)
		{
			lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->clusters, index, lightmap_geometry_section);

			success &= lightmap_geometry_section_postprocess(tag_index, section, false);
		}

		for (long index = 0; success && index < group->poop_definitions.count; index++)
		{
			lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->poop_definitions, index, lightmap_geometry_section);

			success &= lightmap_geometry_section_postprocess(tag_index, section, false);
		}

		for (long index = 0; index < group->geometry_buckets.count; index++)
		{
			lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, index, lightmap_vertex_buffer_bucket);

			success &= structure_lightmap_geometry_bucket_postprocess(tag_index, bucket, false);
		}
	}

	success &= structure_lightmap_prepare_for_cache(tag_index, cache_interface);

	return success;
}

#endif

/* ---------- public code */

bool structure_lightmap_section_data_available(structure_lightmap_section const *section)
{
	match_assert(THIS_FILE, 1187, section);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info);
}

structure_lightmap_section_data const *structure_lightmap_section_get_cached_data(structure_lightmap_section const *section)
{
	structure_lightmap_section_data const *section_data = NULL;

	if (structure_lightmap_section_data_available(section))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, structure_lightmap_section_data);
	}

	match_vassert(THIS_FILE, 1202, section_data, "structure_lightmap_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

void structure_lightmap_test_expose(real, real, real)
{
}

bool runtime_lightmap_cluster_is_valid(structure_lightmap_group const *group, long cluster_index)
{
	bool valid = false;

	return valid;
}

bool lightmap_cluster_validate(structure_cluster const *cluster, structure_lightmap_section const *section, structure_lightmap_cluster_info const *cluster_info)
{
	bool result = false;
	structure_cluster_data const *cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1230, cluster)->cluster_data, 0, structure_cluster_data);
	bool volume_matches = false;

	if (cluster_info)
	{
		real_rectangle3d intersection_test = *global_null_rectangle3d;

		if (real_rectangle3d_compute_intersection(&cluster->bounds, &cluster_info->bounds, &intersection_test))
		{
			real intersection_volume = real_rectangle3d_volume(&intersection_test);
			real cluster_volume = real_rectangle3d_volume(&cluster->bounds);
			real volume_threshold = 0.9f;

			if (MAX(cluster_volume, intersection_volume) > 0.0001f)
			{
				if (MIN(cluster_volume, intersection_volume) / MAX(cluster_volume, intersection_volume) > volume_threshold)
				{
					volume_matches = true;
				}
			}
			else
			{
				volume_matches = true;
			}
		}
	}

	if (cluster_info
		&& volume_matches
		&& match_assert_return(THIS_FILE, 1261, cluster_data)->section.parts.count == cluster_info->part_count
		&& cluster->section_info.total_vertex_count == cluster_info->total_vertex_count)
	{
		for (long part_index = 0; part_index < cluster_data->section.parts.count; part_index++)
		{
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, part_index, geometry_part);
			structure_lightmap_cluster_part const *lightmap_part_info = TAG_BLOCK_GET_ELEMENT(&cluster_info->parts, part_index, structure_lightmap_cluster_part);

			match_assert(THIS_FILE, 1271, lightmap_part_info);

			if (lightmap_part_info->strip_length == part->indices_length)
			{
				result = true;
			}
		}
	}

	return result;
}

void structure_lightmap_prepare_for_matching(long structure_bsp_index, long lightmap_index, structure_lightmap_group *group)
{
}

void structure_lightmap_finish_matching(long structure_bsp_index, long lightmap_index, structure_lightmap_group *group)
{
}

unsigned long generate_strip_crc(word *strip_indices, long strip_index_count)
{
	long strip_index;
	unsigned long crc = NONE;

	for (strip_index = 0; strip_index < strip_index_count; strip_index++)
	{
		unsigned long value = strip_indices[strip_index] * (strip_index + 1);

		crc ^= value;
	}

	return crc;
}
