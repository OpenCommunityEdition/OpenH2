/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/geometry_cache.h"
#include "cseries/runtime_platform.h"
#include "errors/error_report.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_main.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\structure_lightmap_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- types */

/* version 0: with the triangles in the section itself */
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

/* ---------- prototypes */

static bool load_old_structure_lightmap_section(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool structure_lightmap_postprocess(long tag_index, bool for_editing);
static bool structure_lightmap_postprocess_section_group(long tag_index, structure_lightmap_section *section, bool for_editing);
static void structure_lightmap_section_data_delete(tag_block *block, long element_index);

/* ---------- globals */

TAG_ENUM(structure_lightmap_section_type_enum, NUMBER_OF_STRUCTURE_LIGHTMAP_SECTION_TYPES)
{
	"per pixel",
	"per vertex"
};

TAG_FLAGS(structure_lightmap_section_flags, 1)
{
	"unused"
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

TAG_BLOCK(structure_lightmap_section_incident_radiosity_vertex_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(unsigned long), NULL, NULL, NULL)
{
	{ _field_long_integer, "incident radiosity vector*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_vertex_color_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(pixel32), NULL, NULL, NULL)
{
	{ _field_long_integer, "per vertex color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_direct_illumination_vertex_block, k_maximum_texture_coordinates_per_lightmap_cluster, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "direct illumination color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(structure_lightmap_section_palette_color_block, 1, sizeof(structure_lightmap_section_palette), 6, NULL, NULL, NULL)
{
	{ _field_long_integer, "FIRST palette color*" },
	FIELD_PAD(1020),
	FIELD_TERMINATOR
};

TAG_BLOCK(structure_lightmap_section_data_block, 1, sizeof(structure_lightmap_section_data), NULL, NULL, structure_lightmap_section_data_delete)
{
	{ _field_block, "indices", &structure_lightmap_section_index_block },
	{ _field_block, "texture coordinates", &structure_lightmap_section_texture_coordinate_block },
	{ _field_block, "duplicate indices", &structure_lightmap_section_duplicate_index_block },
	{ _field_block, "incident radiosity vectors", &structure_lightmap_section_incident_radiosity_vertex_block },
	{ _field_block, "direct illumination colors", &structure_lightmap_section_direct_illumination_vertex_block },
	{ _field_block, "per-vertex colors", &structure_lightmap_section_vertex_color_block },
	{ _field_vertex_buffer, "lightmap colors*" },
	{ _field_vertex_buffer, "incident radiosity*" },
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
	{ _field_block, "section palette", &structure_lightmap_section_palette_color_block },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

tag_field structure_lightmap_section_tags_v2[] =
{
	{ _field_enum, "type*", &structure_lightmap_section_type_enum },
	{ _field_word_flags, "flags", &structure_lightmap_section_flags },
	{ _field_long_integer, "cluster index" },
	{ _field_long_integer, "bitmap index" },
	{ _field_block, "section palette", &structure_lightmap_section_palette_color_block },
	FIELD_PAD(4),
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "section data*", &structure_lightmap_section_data_block },
	FIELD_TERMINATOR
};

static tag_field_set structure_lightmap_section_field_sets[] =
{
	TAG_FIELD_SET(structure_lightmap_section_tags_v1, 0, load_old_structure_lightmap_section, sizeof(old_structure_lightmap_section)),
	TAG_FIELD_SET(structure_lightmap_section_tags_v2, 0, NULL, sizeof(structure_lightmap_section))
};

static TAG_BLOCK_WITH_FIELD_SETS(structure_lightmap_section_block, "structure_lightmap_section_block", k_maximum_lightmap_clusters_per_lightmap_group, structure_lightmap_section_field_sets, structure_lightmap_postprocess_section_group, NULL, NULL, NULL);

TAG_ENUM(structure_lightmap_object_type_enum, 1)
{
	"normal"
};

TAG_FLAGS(structure_lightmap_object_flags, 1)
{
	"unused"
};

TAG_BLOCK(structure_lightmap_object_block, k_maximum_lightmap_objects_per_lightmap_group, sizeof(structure_lightmap_scenery_object), NULL, NULL, NULL)
{
	{ _field_enum, "type", &structure_lightmap_object_type_enum },
	{ _field_word_flags, "flags", &structure_lightmap_object_flags },
	{ _field_long_integer, "scenery index" },
	{ _field_block, "sections", &structure_lightmap_section_block },
	{ _field_long_integer, "scenery checksum" },
	FIELD_PAD(124),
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

TAG_BLOCK(structure_lightmap_group_block, k_maximum_lightmap_groups_per_scenario, sizeof(structure_lightmap_group), NULL, NULL, NULL)
{
	{ _field_enum, "type", &structure_lightmap_group_type_enum },
	{ _field_word_flags, "flags", &structure_lightmap_group_flags },
	{ _field_long_integer, "structure checksum" },
	FIELD_PAD(124),
	{ _field_tag_reference, "bitmap group", &structure_lightmap_group_bitmap_group_reference },
	{ _field_block, "objects", &structure_lightmap_object_block },
	{ _field_block, "clusters", &structure_lightmap_section_block },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

TAG_BLOCK(debug_sample_point_block, LONG_MAX, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "debugging" },
	FIELD_TERMINATOR
};

TAG_GROUP(scenario_structure_lightmap, STRUCTURE_LIGHTMAP_TAG, 1, sizeof(structure_lightmap), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, structure_lightmap_postprocess)
{
	FIELD_PAD(128),
	{ _field_block, "lightmap groups", &structure_lightmap_group_block },
	{ _field_block, "debugging", &debug_sample_point_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	FIELD_PAD(104),
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

#ifdef TAG_BUILD

static bool load_old_structure_lightmap_section(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	switch (version)
	{
		case 0:
		{
			old_structure_lightmap_section *old_sections = (old_structure_lightmap_section *)old_elements;
			structure_lightmap_section *new_sections = (structure_lightmap_section *)new_elements;
			long count = MIN(old_count, new_count);
			long index;

			csmemset(new_sections, 0, new_count * sizeof(structure_lightmap_section));

			for (index = 0; index < count; index++)
			{
				old_structure_lightmap_section *old_section = &old_sections[index];
				structure_lightmap_section *new_section = &new_sections[index];
				structure_lightmap_section_data *section_data;

				tag_block_initialize(&new_section->block_info.resources, &global_geometry_block_resource_block);
				tag_block_initialize(&new_section->section_data, &structure_lightmap_section_data_block);
				tag_block_initialize(&new_section->section_palette, &structure_lightmap_section_palette_color_block);

				if (!tag_block_resize(&new_section->section_data, 1))
				{
					success = false;
					break;
				}

				section_data = TAG_BLOCK_GET_ELEMENT(&new_section->section_data, 0, structure_lightmap_section_data);
				section_data->raw_indices = old_section->raw_indices;
				section_data->raw_texcoords = old_section->raw_texcoords;
				section_data->raw_vertex_map = old_section->raw_vertex_map;
				section_data->raw_incident_radiosity = old_section->raw_incident_radiosity;
				section_data->raw_fake_direct_illumination = old_section->raw_fake_direct_illumination;
				section_data->raw_vertex_colors = old_section->raw_vertex_colors;
				section_data->texcoord_vertex_buffer = old_section->texcoord_vertex_buffer;
				section_data->incident_radiosity_vertex_buffer = old_section->incident_radiosity_vertex_buffer;

				new_section->type = old_section->type;
				new_section->flags = old_section->flags;
				new_section->section_index = old_section->section_index;
				new_section->bitmap_index = old_section->bitmap_index;
				new_section->section_palette = old_section->section_palette;
				new_section->hack_palette_index = old_section->hack_palette_index;
			}

			break;
		}

		default:
			match_display_assert(THIS_FILE, 270, false, "unknown structure_lightmap section version", false);
			return false;
	}

	return success;
}

static bool structure_lightmap_postprocess(long tag_index, bool for_editing)
{
	global_lightmap_tag_index_HACK = tag_index;

	return true;
}

#endif

bool structure_lightmap_section_data_available(structure_lightmap_section const *section)
{
	match_assert(THIS_FILE, 482, section);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info);
}

structure_lightmap_section_data const *structure_lightmap_section_get_cached_data(structure_lightmap_section const *section)
{
	structure_lightmap_section_data const *section_data = NULL;

	if (structure_lightmap_section_data_available(section))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, structure_lightmap_section_data);
	}

	match_vassert(THIS_FILE, 497, section_data, "structure_lightmap_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

#ifdef TAG_BUILD

static bool structure_lightmap_postprocess_section_group(long tag_index, structure_lightmap_section *section, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (section->section_data.count > 0)
		{
			structure_lightmap_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, structure_lightmap_section_data);

			if (section->type == _structure_lightmap_section_vertex_buffers)
			{
				if (!lightmap_section_postprocess(tag_index, section, section_data))
				{
					success = false;
				}
			}
			else if (section->type == _structure_lightmap_section_raw)
			{
				if (section->section_palette.count == 1 && get_runtime_platform_type() == _runtime_platform_xbox)
				{
					section->hack_palette_index = rasterizer_build_hack_palette((unsigned long *)section->section_palette.address);
				}
			}

			success = success && geometry_section_build_block_info(tag_index, &section->section_data, &section->block_info);
		}
		else
		{
			section->bitmap_index = NONE;
		}
	}

	return success;
}

static void structure_lightmap_section_data_delete(tag_block *block, long element_index)
{
	structure_lightmap_section_data *section_data = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_lightmap_section_data);
	geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

	vertex_buffer_interface->vertex_buffer_delete(&section_data->incident_radiosity_vertex_buffer);
	vertex_buffer_interface->vertex_buffer_delete(&section_data->texcoord_vertex_buffer);
}

#endif
