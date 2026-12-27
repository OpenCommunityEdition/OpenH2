/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/old_shaders.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\geometry\\geometry_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- macros */

/* from the bounds to [-1,1] */
#define compress_real_to_bounds(value, lower_bound, upper_bound) \
	PIN(2.0f * ((value) - (lower_bound)) / ((upper_bound) - (lower_bound)) - 1.0f, -1.0f, 1.0f)

/* ---------- prototypes */

static bool geometry_can_allocate_vertex_buffers(void);
static bool geometry_postprocess_precompress_raw_vertices(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_write_opaque_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info, structure_lightmap_section const *lightmap_section);
static bool geometry_postprocess_write_opaque_auxiliary_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_write_lightmap_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info, structure_lightmap_section const *lightmap_section);
static bool geometry_postprocess_write_transparent_position_vertex_buffer(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_write_transparent_auxiliary_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_create_vertex_buffer(long tag_index, rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long vertex_count, long actual_vertex_offset, long default_vertex_offset);
static bool geometry_postprocess_write_vertex_buffer(long tag_index, geometry_section const *geometry, long first_vertex_index, long vertex_count, rasterizer_vertex_buffer *vertex_buffer);
static void geometry_postprocess_get_point_skinning(long tag_index, geometry_point const *point, bool rigid, byte node_indices[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT], real node_weights[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT]);
static bool geometry_postprocess_write_point_data(long tag_index, geometry_point_data *point_data, geometry_section const *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_write_isq_info(long tag_index, geometry_isq_info *isq_info, geometry_section const *geometry, geometry_section_info const *section_info);

/* ---------- globals */

static geometry_vertex_buffer_interface default_vertex_buffer_interface =
{
	rasterizer_vertex_buffer_new,
	rasterizer_vertex_buffer_delete,
	rasterizer_vertex_buffer_lock,
	rasterizer_vertex_buffer_unlock
};

static geometry_vertex_buffer_interface const *global_vertex_buffer_interface = &default_vertex_buffer_interface;

/* ---------- public code */

geometry_vertex_buffer_interface const *geometry_vertex_buffer_interface_set(geometry_vertex_buffer_interface const *vertex_buffer_interface)
{
	geometry_vertex_buffer_interface const *old_interface = global_vertex_buffer_interface;

	global_vertex_buffer_interface = vertex_buffer_interface;

	return old_interface;
}

geometry_vertex_buffer_interface const *geometry_vertex_buffer_interface_get(void)
{
	return global_vertex_buffer_interface;
}

static bool geometry_can_allocate_vertex_buffers(void)
{
	return global_vertex_buffer_interface != &default_vertex_buffer_interface || rasterizer_is_initialized();
}

/* ---------- definitions */

GLOBAL_TAG_ENUM(global_geometry_classification_enum_definition, NUMBER_OF_GEOMETRY_CLASSIFICATIONS)
{
	"worldspace",
	"rigid",
	"rigid boned",
	"skinned",
	"unsupported (reimport)"
};

TAG_ENUM(geometry_subclassification_enum_definition, NUMBER_OF_GEOMETRY_SUBCLASSIFICATIONS)
{
	"default (opaque)",
	"faceted (opaque)",
	"simple (transparent)",
	"normal (transparent)",
	"tangent-space (transparent)"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_section_raw_vertex_block, "vertex", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(geometry_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices (OLD)*", (void *)4 },
	{ _field_long_integer, "node index (OLD)*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)4 },
	{ _field_real, "node_weight*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node indices (NEW)*", (void *)4 },
	{ _field_long_integer, "node index (NEW)*" },
	FIELD_ARRAY_END,
	{ _field_long_integer, "use new node indices*" },
	{ _field_long_integer, "adjusted compound node index*" },
	FIELD_USELESS_PAD(8),
	{ _field_real_point2d, "texcoord*" },
	{ _field_real_vector3d, "normal*" },
	{ _field_real_vector3d, "binormal*" },
	{ _field_real_vector3d, "tangent*" },
	{ _field_real_vector3d, "anisotropic binormal*" },
	{ _field_real_point2d, "secondary texcoord*" },
	FIELD_USELESS_PAD(32),
	FIELD_PAD(12),
	FIELD_PAD(8),
	FIELD_PAD(12),
	FIELD_USELESS_PAD(32),
	FIELD_PAD(12),
	FIELD_PAD(8),
	FIELD_PAD(12),
	FIELD_USELESS_PAD(32),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_section_vertex_buffer_block, "vertex buffer", MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_SECTION, sizeof(rasterizer_vertex_buffer), NULL, NULL, NULL)
{
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_section_strip_index_block, "index", MAXIMUM_STRIP_INDICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_ENUM(geometry_part_type_enum_definition, NUMBER_OF_GEOMETRY_PART_TYPES)
{
	"not drawn",
	"opaque shadow-only",
	"opaque shadow-casting",
	"opaque non-shadowing",
	"transparent"
};

TAG_FLAGS(geometry_part_flags_definition, NUMBER_OF_GEOMETRY_PART_FLAGS)
{
	"decalable",
	"new part types"
};

TAG_ENUM(geometry_material_property_type_enum_definition, NUMBER_OF_GEOMETRY_MATERIAL_PROPERTIES)
{
	"lightmap resolution"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_material_property_block, "material property", MAXIMUM_PROPERTIES_PER_MATERIAL, sizeof(geometry_material_property), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &geometry_material_property_type_enum_definition },
	{ _field_short_integer, "int-value*" },
	{ _field_real, "real-value*" },
	FIELD_USELESS_PAD(4),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_material_block, "material", MAXIMUM_MATERIALS_PER_GEOMETRY, sizeof(geometry_material), NULL, NULL, NULL)
{
	{ _field_tag_reference, "old shader*", &global_shader_reference_old },
	FIELD_USELESS_PAD(4),
	{ _field_tag_reference, "shader^*", &global_shader_reference },
	FIELD_USELESS_PAD(4),
	{ _field_block, "properties*", &global_geometry_material_property_block },
	{ _field_real, "lod mipmap magic number*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(geometry_part_vertex_usage_flags_definition, NUMBER_OF_GEOMETRY_PART_VERTEX_USAGE_FLAGS)
{
	"position software transformed",
	"texcoord",
	"normal",
	"binormal/tangent",
	"anisotropic binormal",
	"secondary texcoord"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_part_block, "part", MAXIMUM_PARTS_PER_GEOMETRY_SECTION, sizeof(geometry_part), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &geometry_part_type_enum_definition },
	{ _field_word_flags, "flags*", &geometry_part_flags_definition },
	{ _field_short_block_index, "material*", &global_geometry_material_block },
	{ _field_enum, "geometry subclassification*", &geometry_subclassification_enum_definition },
	FIELD_USELESS_PAD(168),
	{ _field_short_integer, "strip start index*" },
	{ _field_short_integer, "strip length*" },
	{ _field_short_integer, "first strip segment index*" },
	{ _field_short_integer, "strip segment count*" },
	{ _field_short_integer, "first vertex index*" },
	{ _field_short_integer, "vertex count*" },
	{ _field_short_integer, "first triangle index*" },
	{ _field_short_integer, "triangle count*" },
	{ _field_char_integer, "max nodes/vertex*" },
	FIELD_PAD(1),
	{ _field_word_flags, "vertex usage flags*", &geometry_part_vertex_usage_flags_definition },
	FIELD_PAD(12),
	FIELD_PAD(1),
	FIELD_PAD(3),
	FIELD_USELESS_PAD(108),
	FIELD_EXPLANATION("CENTROID", ""),
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)4 },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)3 },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(128),
	{ _field_real, "lod mipmap magic number*" },
	FIELD_TERMINATOR
};

extern tag_field global_geometry_section_struct_fields[];

static tag_field_set global_geometry_section_struct_field_sets[] =
{
	TAG_FIELD_SET_FULL(global_geometry_section_struct_fields, 0, NULL, 244, sizeof(geometry_section), 0, 0)
};

TAG_BLOCK_WITH_FIELD_SETS(global_geometry_section_struct_block, "global_geometry_section_struct", 1, global_geometry_section_struct_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition global_geometry_section_struct =
{
	"global_geometry_section_struct",
	'SECT',
	"",
	&global_geometry_section_struct_block
};

static tag_field global_geometry_section_struct_fields[] =
{
	{ _field_block, "raw vertices*", &global_geometry_section_raw_vertex_block },
	{ _field_array_start, "old vertex buffers*", (void *)3 },
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_ARRAY_END,
	{ _field_vertex_buffer, "transparent position*" },
	{ _field_block, "vertex buffers*", &global_geometry_section_vertex_buffer_block },
	FIELD_USELESS_PAD(4),
	{ _field_block, "strip indices*", &global_geometry_section_strip_index_block },
	{ _field_block, "parts*", &global_geometry_part_block },
	{ _field_vertex_buffer, "lightmap texcoords*" },
	{ _field_vertex_buffer, "incident radiosity*" },
	{ _field_vertex_buffer, "direct illumination*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_FLAGS(global_geometry_section_compression_flags_definition, NUMBER_OF_GEOMETRY_COMPRESSION_FLAGS)
{
	"compressed position",
	"compressed texcoord",
	"compressed secondary texcoord"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_compression_info_block, "compression info", 1, sizeof(geometry_compression_info), NULL, NULL, NULL)
{
	{ _field_real_bounds, "position bounds x*" },
	{ _field_real_bounds, "position bounds y*" },
	{ _field_real_bounds, "position bounds z*" },
	{ _field_real_bounds, "texcoord bounds x*" },
	{ _field_real_bounds, "texcoord bounds y*" },
	{ _field_real_bounds, "secondary texcoord bounds x*" },
	{ _field_real_bounds, "secondary texcoord bounds y*" },
	FIELD_USELESS_PAD(96),
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(global_geometry_section_info_struct, 'SINF', "", sizeof(geometry_section_info))
{
	FIELD_EXPLANATION("SECTION INFO", ""),
	{ _field_short_integer, "total vertex count*" },
	{ _field_short_integer, "total triangle count*" },
	{ _field_short_integer, "total part count*" },
	{ _field_short_integer, "shadow-casting triangle count*" },
	{ _field_short_integer, "shadow-casting part count*" },
	{ _field_short_integer, "opaque point count*" },
	{ _field_short_integer, "opaque vertex count*" },
	{ _field_short_integer, "opaque part count*" },
	{ _field_char_integer, "opaque max nodes/vertex*" },
	{ _field_char_integer, "transparent max nodes/vertex*" },
	{ _field_short_integer, "shadow-casting rigid triangle count*" },
	{ _field_enum, "geometry classification*", &global_geometry_classification_enum_definition },
	{ _field_word_flags, "geometry compression flags*", &global_geometry_section_compression_flags_definition },
	{ _field_block, "", &global_geometry_compression_info_block },
	{ _field_char_integer, "hardware node count*" },
	{ _field_char_integer, "node map size*" },
	{ _field_short_integer, "software plane count*" },
	FIELD_USELESS_PAD(8),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_raw_point_block, "point", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(geometry_point), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices (OLD)*", (void *)4 },
	{ _field_long_integer, "node index (OLD)*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)4 },
	{ _field_real, "node_weight*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node indices (NEW)*", (void *)4 },
	{ _field_long_integer, "node index (NEW)*" },
	FIELD_ARRAY_END,
	{ _field_long_integer, "use new node indices*" },
	{ _field_long_integer, "adjusted compound node index*" },
	FIELD_USELESS_PAD(8),
	FIELD_TERMINATOR
};

TAG_DATA_DEFINITION(global_geometry_runtime_point_data_definition, 0, 0, MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_POINT_DATA, NULL, NULL);

GLOBAL_TAG_BLOCK_NAMED(global_geometry_rigid_point_group_block, "rigid point group", MAXIMUM_RIGID_POINT_GROUPS_PER_GEOMETRY_SECTION, sizeof(geometry_rigid_point_group), NULL, NULL, NULL)
{
	{ _field_char_integer, "rigid node index*" },
	{ _field_char_integer, "nodes per point*" },
	{ _field_short_integer, "point count*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_point_data_index_block, "index", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(global_geometry_point_data_struct, 'PDAT', "", sizeof(geometry_point_data))
{
	{ _field_block, "raw points*", &global_geometry_raw_point_block },
	FIELD_USELESS_PAD(32),
	{ _field_data, "runtime point data*", &global_geometry_runtime_point_data_definition },
	{ _field_block, "rigid point groups*", &global_geometry_rigid_point_group_block },
	{ _field_block, "vertex-point indices*", &global_geometry_point_data_index_block },
	FIELD_USELESS_PAD(20),
	FIELD_TERMINATOR
};

GLOBAL_TAG_FLAGS(global_geometry_isq_info_flags_definition, NUMBER_OF_GEOMETRY_ISQ_INFO_FLAGS)
{
	"compressed planes",
	"swizzled planes"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_plane_block, "plane", MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION, sizeof(real_plane3d), NULL, NULL, NULL)
{
	{ _field_real_plane3d, "plane*" },
	FIELD_TERMINATOR
};

TAG_DATA_DEFINITION(global_geometry_runtime_plane_data_definition, 0, 4, MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_ISQ_PLANE_DATA, NULL, NULL);

GLOBAL_TAG_BLOCK_NAMED(global_geometry_rigid_plane_group_block, "rigid plane group", MAXIMUM_RIGID_PLANE_GROUPS_PER_GEOMETRY_SECTION, sizeof(geometry_rigid_plane_group), NULL, NULL, NULL)
{
	{ _field_char_integer, "rigid node index*" },
	{ _field_char_integer, "part index*" },
	{ _field_short_integer, "triangle count*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_explicit_edge_block, "explicit edge", MAXIMUM_EXPLICIT_EDGES_PER_GEOMETRY_SECTION, sizeof(geometry_explicit_edge), NULL, NULL, NULL)
{
	{ _field_array_start, "vertex indices*", (void *)2 },
	{ _field_short_integer, "vertex index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "triangle indices*", (void *)2 },
	{ _field_short_integer, "triangle index*" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(global_geometry_isq_info_struct, 'ISQI', "", sizeof(geometry_isq_info))
{
	{ _field_word_flags, "flags*", &global_geometry_isq_info_flags_definition },
	FIELD_PAD(2),
	{ _field_block, "raw planes*", &global_geometry_plane_block },
	FIELD_USELESS_PAD(32),
	{ _field_data, "runtime plane data*", &global_geometry_runtime_plane_data_definition },
	{ _field_block, "rigid plane groups*", &global_geometry_rigid_plane_group_block },
	FIELD_USELESS_PAD(32),
	FIELD_PAD(32),
	{ _field_block, "explicit edges*", &global_geometry_explicit_edge_block },
	FIELD_TERMINATOR
};

TAG_ENUM(geometry_block_resource_type_enum_definition, k_geometry_block_resource_count)
{
	"tag block",
	"tag data",
	"vertex buffer"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_block_resource_block, "block resources", MAXIMUM_RESOURCES_PER_GEOMETRY_BLOCK, sizeof(geometry_block_resource), NULL, NULL, NULL)
{
	{ _field_char_integer, "type*", &geometry_block_resource_type_enum_definition },
	FIELD_PAD(3),
	{ _field_short_integer, "primary locator*" },
	{ _field_short_integer, "secondary locator*" },
	{ _field_long_integer, "resource data size*" },
	{ _field_long_integer, "resource data offset*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(global_geometry_block_info_struct, 'BLOK', "", sizeof(geometry_block_info))
{
	FIELD_EXPLANATION("BLOCK INFO", ""),
	{ _field_long_integer, "block offset*" },
	{ _field_long_integer, "block size*" },
	{ _field_long_integer, "section data size*" },
	{ _field_long_integer, "resource data size*" },
	{ _field_block, "resources*", &global_geometry_block_resource_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

/* ---------- code */

void geometry_section_initialize(geometry_section *geometry)
{
	tag_block_initialize(&geometry->raw_vertices, &global_geometry_section_raw_vertex_block);
	tag_block_initialize(&geometry->vertex_buffers, &global_geometry_section_vertex_buffer_block);
	tag_block_initialize(&geometry->strip_indices, &global_geometry_section_strip_index_block);
	tag_block_initialize(&geometry->parts, &global_geometry_part_block);
}

bool geometry_postprocess_check_material_transparency(long tag_index, geometry_section const *geometry, tag_block *materials)
{
	bool success = true;

	match_assert(THIS_FILE, 759, geometry);
	match_assert(THIS_FILE, 760, materials);

	for (long part_index = 0; part_index < geometry->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);
		geometry_material *material = TAG_BLOCK_GET_ELEMENT(materials, part->material_index, geometry_material);
		bool part_transparent = geometry_part_type_is_transparent(part->type);
		bool shader_transparent;

		if (material->shader.name[0] || !material->old_shader.name[0])
		{
			shader_transparent = shader_transparency_from_path(material->shader.name);
		}
		else
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			shader_transparent = shader_type_is_transparent(old_shader->base.type);
		}

		if (part_transparent != shader_transparent)
		{
			error(_error_silent, "### ERROR '%s' material #%d is %s but was imported as %s", tag_get_name(tag_index), part->material_index, shader_transparent ? "transparent" : "opaque", part_transparent ? "transparent" : "opaque");
			success = false;

			tag_reference_set(&material->shader, NONE, "");
			tag_reference_set(&material->old_shader, NONE, "");
		}
	}

	return success;
}

void geometry_postprocess_materials(long tag_index, tag_block *materials)
{
	for (long material_index = 0; material_index < materials->count; material_index++)
	{
		geometry_material *material = TAG_BLOCK_GET_ELEMENT(materials, material_index, geometry_material);

		if (material->old_shader.index != NONE && material->shader.index == NONE)
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_stencilshadow)
			{
				_shader_stencilshadow const *stencilshadow = &((shader_stencilshadow const *)shader_get_and_verify_type(old_shader, _shader_type_stencilshadow))->stencilshadow;

				if (stencilshadow->new_shader.index != NONE)
				{
					tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, stencilshadow->new_shader.name);
					material->shader.index = stencilshadow->new_shader.index;
					tag_reference_set(&material->old_shader, NONE, "");
				}
				else
				{
					tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, "shaders\\invalid");
					resolve_tag_reference(&material->shader);
				}
			}
			else if (old_shader->base.type == _shader_type_environment)
			{
				_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment;

				if (environment->new_shader.index != NONE)
				{
					tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, environment->new_shader.name);
					material->shader.index = environment->new_shader.index;
					tag_reference_set(&material->old_shader, NONE, "");
				}
				else
				{
					tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, "shaders\\invalid");
					resolve_tag_reference(&material->shader);
				}
			}
			else if (old_shader->base.type == _shader_type_transparent_generic)
			{
				_shader_transparent_generic const *generic = &((shader_transparent_generic const *)shader_get_and_verify_type(old_shader, _shader_type_transparent_generic))->generic;

				if (generic->maps.count > 0)
				{
					shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&generic->maps, 0, shader_transparent_generic_map);

					if (map->new_shader.index != NONE)
					{
						tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, map->new_shader.name);
						material->shader.index = map->new_shader.index;
						tag_reference_set(&material->old_shader, NONE, "");
					}
					else
					{
						tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, "shaders\\invalid");
						resolve_tag_reference(&material->shader);
					}
				}
			}
		}
	}
}

real geometry_postprocess_analyze_uv_space_per_world_unit(real *uv_space_per_world_unit_list, long list_size)
{
	real average = 0.0f;
	real variance = 0.0f;
	real maximum = -REAL_MAX;
	real minimum = REAL_MAX;
	real best_difference = REAL_MAX;
	real result = 0.0f;
	long count = list_size / sizeof(real);

	if (count > 0)
	{
		real standard_deviation;
		long index;

		for (index = 0; index < count; index++)
		{
			average += uv_space_per_world_unit_list[index];
			maximum = MAX(maximum, uv_space_per_world_unit_list[index]);
			minimum = MIN(minimum, uv_space_per_world_unit_list[index]);
		}
		average *= 1.0f / count;

		for (index = 0; index < count; index++)
		{
			variance += SQR(uv_space_per_world_unit_list[index] - average);
		}
		standard_deviation = square_root(1.0f / count * variance);

		if (standard_deviation > 0.0f)
		{
			for (index = 0; index < count; index++)
			{
				real deviation = (uv_space_per_world_unit_list[index] - average) / standard_deviation;

				if (deviation > 0.0f)
				{
					double difference = fabs(deviation - 1.5f);

					if (difference < best_difference)
					{
						best_difference = (real)difference;
						result = uv_space_per_world_unit_list[index];
					}
				}
			}
		}
		else
		{
			result = average;
		}
	}

	return result;
}

bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_point_data *point_data, geometry_isq_info *isq_info, geometry_section_info const *section_info, structure_lightmap_section const *lightmap_section)
{
	bool success = true;

	{
		long part_type_remap_table[] =
		{
			_geometry_part_type_opaque_shadow_casting,
			_geometry_part_type_opaque_shadow_only,
			_geometry_part_type_opaque_non_shadowing,
			_geometry_part_type_transparent
		};

		for (long part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);

			if (!TEST_FLAG(part->flags, _geometry_part_new_part_types_bit))
			{
				match_assert(THIS_FILE, 880, part->type>=0 && part->type<NUMBEROF(part_type_remap_table));
				part->type = (word)part_type_remap_table[part->type];
				SET_FLAG(part->flags, _geometry_part_new_part_types_bit, true);
			}
		}
	}

	{
		for (long part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);
			real uv_space_per_world_unit_list[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
			long uv_space_per_world_unit_list_size = 0;

			for (long strip_index = 0; strip_index < part->indices_length - 1; strip_index++)
			{
				long index = part->strip_start_index + strip_index;
				real uv_space_per_world_unit = 0.0f;
				word vertex_index0 = *TAG_BLOCK_GET_ELEMENT(&geometry->strip_indices, index, word);
				word vertex_index1 = *TAG_BLOCK_GET_ELEMENT(&geometry->strip_indices, index + 1, word);

				if (vertex_index0 != vertex_index1)
				{
					geometry_vertex const *vertex0 = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index0, geometry_vertex);
					geometry_vertex const *vertex1 = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index1, geometry_vertex);
					real_vector2d uv_vector;
					real_vector3d world_vector;
					real world_distance;

					vector_from_points2d(&vertex0->texcoord, &vertex1->texcoord, &uv_vector);
					vector_from_points3d(&vertex0->position, &vertex1->position, &world_vector);

					world_distance = magnitude3d(&world_vector);
					if (world_distance != 0.0f)
					{
						uv_space_per_world_unit = magnitude2d(&uv_vector) / world_distance;
					}

					match_assert(THIS_FILE, 923, valid_real(uv_space_per_world_unit));
					match_assert(THIS_FILE, 924, uv_space_per_world_unit_list_size < MAXIMUM_VERTICES_PER_GEOMETRY_SECTION);
					uv_space_per_world_unit_list[uv_space_per_world_unit_list_size++] = uv_space_per_world_unit;
				}
			}

			part->uv_space_per_world_unit_magic_number = geometry_postprocess_analyze_uv_space_per_world_unit(uv_space_per_world_unit_list, uv_space_per_world_unit_list_size);
			match_assert(THIS_FILE, 930, valid_real(part->uv_space_per_world_unit_magic_number));
		}
	}

	if (geometry_can_allocate_vertex_buffers())
	{
		match_assert(THIS_FILE, 937, geometry->raw_vertices.count<=MAXIMUM_VERTICES_PER_GEOMETRY_SECTION);
		match_assert(THIS_FILE, 938, section_info);

		success = success && geometry_postprocess_precompress_raw_vertices(tag_index, geometry, section_info);
		success = success && geometry_postprocess_write_opaque_vertex_buffers(tag_index, geometry, section_info, lightmap_section);
		success = success && geometry_postprocess_write_opaque_auxiliary_vertex_buffers(tag_index, geometry, section_info);
		success = success && geometry_postprocess_write_lightmap_vertex_buffers(tag_index, geometry, section_info, lightmap_section);
		success = success && geometry_postprocess_write_transparent_position_vertex_buffer(tag_index, geometry, section_info);
		success = success && geometry_postprocess_write_transparent_auxiliary_vertex_buffers(tag_index, geometry, section_info);

		if (point_data)
		{
			success = success && geometry_postprocess_write_point_data(tag_index, point_data, geometry, section_info);
		}

		if (isq_info)
		{
			success = success && geometry_postprocess_write_isq_info(tag_index, isq_info, geometry, section_info);
		}

		tag_block_resize(&geometry->raw_vertices, 0);
	}

	return success;
}

static bool geometry_postprocess_precompress_raw_vertices(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	match_assert(THIS_FILE, 979, geometry);
	match_assert(THIS_FILE, 980, section_info);

	if (section_info->compression_info.count > 0)
	{
		geometry_compression_info const *compression_info = TAG_BLOCK_GET_ELEMENT(&section_info->compression_info, 0, geometry_compression_info);

		for (long vertex_index = 0; vertex_index < geometry->raw_vertices.count; vertex_index++)
		{
			geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);

			if (TEST_FLAG(section_info->geometry_compression_flags, _geometry_compression_position_bit))
			{
				match_assert(THIS_FILE, 993, compression_info->position_bounds.x0<compression_info->position_bounds.x1);
				match_assert(THIS_FILE, 994, compression_info->position_bounds.y0<compression_info->position_bounds.y1);
				match_assert(THIS_FILE, 995, compression_info->position_bounds.z0<compression_info->position_bounds.z1);

				vertex->position.x = compress_real_to_bounds(vertex->position.x, compression_info->position_bounds.x0, compression_info->position_bounds.x1);
				vertex->position.y = compress_real_to_bounds(vertex->position.y, compression_info->position_bounds.y0, compression_info->position_bounds.y1);
				vertex->position.z = compress_real_to_bounds(vertex->position.z, compression_info->position_bounds.z0, compression_info->position_bounds.z1);
			}

			if (TEST_FLAG(section_info->geometry_compression_flags, _geometry_compression_texcoord_bit))
			{
				match_assert(THIS_FILE, 1004, compression_info->texcoord_bounds.x0<compression_info->texcoord_bounds.x1);
				match_assert(THIS_FILE, 1005, compression_info->texcoord_bounds.y0<compression_info->texcoord_bounds.y1);

				vertex->texcoord.x = compress_real_to_bounds(vertex->texcoord.x, compression_info->texcoord_bounds.x0, compression_info->texcoord_bounds.x1);
				vertex->texcoord.y = compress_real_to_bounds(vertex->texcoord.y, compression_info->texcoord_bounds.y0, compression_info->texcoord_bounds.y1);
			}

			if (TEST_FLAG(section_info->geometry_compression_flags, _geometry_compression_secondary_texcoord_bit))
			{
				match_assert(THIS_FILE, 1013, compression_info->secondary_texcoord_bounds.x0<compression_info->secondary_texcoord_bounds.x1);
				match_assert(THIS_FILE, 1014, compression_info->secondary_texcoord_bounds.y0<compression_info->secondary_texcoord_bounds.y1);

				vertex->secondary_texcoord.x = compress_real_to_bounds(vertex->secondary_texcoord.x, compression_info->secondary_texcoord_bounds.x0, compression_info->secondary_texcoord_bounds.x1);
				vertex->secondary_texcoord.y = compress_real_to_bounds(vertex->secondary_texcoord.y, compression_info->secondary_texcoord_bounds.y0, compression_info->secondary_texcoord_bounds.y1);
			}
		}
	}

	return true;
}

static bool geometry_postprocess_write_opaque_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info, structure_lightmap_section const *lightmap_section)
{
	bool success = true;

	match_assert(THIS_FILE, 1033, geometry);
	match_assert(THIS_FILE, 1034, section_info);

	if (section_info->opaque_vertex_count_OLD > 0)
	{
		for (long vertex_buffer_index = 0; vertex_buffer_index < NUMBER_OF_GEOMETRY_VERTEX_BUFFERS; vertex_buffer_index++)
		{
			long declaration_index = rasterizer_vertex_get_declaration_from_buffer_index(vertex_buffer_index, section_info->geometry_classification_OLD, section_info->geometry_compression_flags, section_info->opaque_maximum_nodes_per_vertex, false);
			rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(declaration_index);
			long vertex_count = section_info->opaque_vertex_count_OLD;
			long default_vertex_offset = 0;

			/* the vertices that the lightmap needs more than once */
			if (lightmap_section && lightmap_section->section_data.count > 0 && vertex_buffer_index == _geometry_vertex_buffer_position && get_runtime_platform_type() == _runtime_platform_xbox)
			{
				structure_lightmap_section_data const *lightmap_section_data = TAG_BLOCK_GET_ELEMENT(&lightmap_section->section_data, 0, structure_lightmap_section_data);
				long first_duplicate_index = geometry->raw_vertices.count;
				tag_block const *duplicate_indices = &lightmap_section_data->raw_vertex_map;
				long duplicate_count = duplicate_indices->count;

				tag_block_resize(&geometry->raw_vertices, first_duplicate_index + duplicate_count);
				vertex_count += duplicate_count - section_info->opaque_vertex_count_OLD + first_duplicate_index;

				for (long duplicate_index = 0; duplicate_index < duplicate_count; duplicate_index++)
				{
					long vertex_index = *TAG_BLOCK_GET_ELEMENT(duplicate_indices, duplicate_index, long);
					geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);
					geometry_vertex *duplicate_vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, duplicate_index + first_duplicate_index, geometry_vertex);

					*duplicate_vertex = *vertex;
				}
			}

			if (get_runtime_platform_type() != _runtime_platform_xbox)
			{
				if (vertex_buffer_index == _geometry_vertex_buffer_position)
				{
					if (section_info->geometry_classification_OLD != _geometry_classification_world)
					{
						declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_skinned_2_nodes);
					}
					default_vertex_offset = 1;
				}
			}
			else if (vertex_buffer_index == _geometry_vertex_buffer_position)
			{
				default_vertex_offset = 1;
			}

			rasterizer_vertex_buffer *vertex_buffer = &geometry->vertex_buffers_OLD[vertex_buffer_index];

			if (!geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, vertex_count, 0, default_vertex_offset) ||
				!geometry_postprocess_write_vertex_buffer(tag_index, geometry, 0, vertex_count, vertex_buffer))
			{
				success = false;
				break;
			}
		}
	}

	return success;
}

bool lightmap_section_postprocess(long tag_index, structure_lightmap_section *section, structure_lightmap_section_data *section_data)
{
	match_assert(THIS_FILE, 1139, section);

	{
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_color);
		rasterizer_vertex_buffer *vertex_buffer = &section_data->texcoord_vertex_buffer;
		long vertex_count = section_data->raw_vertex_colors.count;

		if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, vertex_count, 0, 0))
		{
			void *data = NULL;
			long data_size = 0;

			if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &data_size))
			{
				csmemcpy(data, section_data->raw_vertex_colors.address, vertex_count * sizeof(pixel32));
				global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
			}
		}
		tag_block_resize(&section_data->raw_vertex_colors, 0);
	}

	{
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed);
		rasterizer_vertex_buffer *vertex_buffer = &section_data->incident_radiosity_vertex_buffer;
		long vertex_count = section_data->raw_incident_radiosity.count;

		if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, vertex_count, 0, 0))
		{
			void *data = NULL;
			long data_size = 0;

			if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &data_size))
			{
				csmemcpy(data, section_data->raw_incident_radiosity.address, vertex_count * sizeof(unsigned long));
				global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
			}
		}
		tag_block_resize(&section_data->raw_incident_radiosity, 0);
	}

	return true;
}

static bool geometry_postprocess_write_opaque_auxiliary_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	return true;
}

static bool geometry_postprocess_write_lightmap_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info, structure_lightmap_section const *lightmap_section)
{
	match_assert(THIS_FILE, 1237, geometry);
	match_assert(THIS_FILE, 1238, section_info);

	if (lightmap_section && lightmap_section->section_data.count > 0 && get_runtime_platform_type() == _runtime_platform_xbox)
	{
		structure_lightmap_section_data const *lightmap_section_data = TAG_BLOCK_GET_ELEMENT(&lightmap_section->section_data, 0, structure_lightmap_section_data);
		rasterizer_vertex_declaration const *texcoord_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_texcoord);
		rasterizer_vertex_declaration const *incident_radiosity_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed);
		rasterizer_vertex_declaration const *direct_illumination_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_color);
		long texcoord_count = lightmap_section_data->raw_texcoords.count;
		long incident_radiosity_count = lightmap_section_data->raw_incident_radiosity.count;
		long direct_illumination_count = lightmap_section_data->raw_fake_direct_illumination.count;

		if (texcoord_count > 0)
		{
			rasterizer_vertex_buffer *vertex_buffer = &geometry->lightmap_texcoord_vertex_buffer;

			if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, texcoord_declaration, texcoord_count, 0, 0))
			{
				void *data = NULL;
				long data_size = 0;

				if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, texcoord_count, &data, &data_size))
				{
					csmemcpy(data, lightmap_section_data->raw_texcoords.address, texcoord_count * sizeof(real_point2d));
					global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
				}
			}
		}

		if (incident_radiosity_count)
		{
			rasterizer_vertex_buffer *vertex_buffer = &geometry->incident_radiosity_vertex_buffer;

			if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, incident_radiosity_declaration, incident_radiosity_count, 0, 0))
			{
				void *data = NULL;
				long data_size = 0;

				if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, incident_radiosity_count, &data, &data_size))
				{
					csmemcpy(data, lightmap_section_data->raw_incident_radiosity.address, incident_radiosity_count * sizeof(unsigned long));
					global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
				}
			}
		}

		if (direct_illumination_count)
		{
			rasterizer_vertex_buffer *vertex_buffer = &geometry->fake_direct_illumination_vertex_buffer;

			if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, direct_illumination_declaration, direct_illumination_count, 0, 0))
			{
				void *data = NULL;
				long data_size = 0;

				if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, direct_illumination_count, &data, &data_size))
				{
					pixel32 *color = (pixel32 *)data;
					word const *raw_color = (word const *)lightmap_section_data->raw_fake_direct_illumination.address;

					for (long color_index = 0; color_index < direct_illumination_count; color_index++)
					{
						*color++ = PIXEL16_1555_TO_PIXEL32(*raw_color);
						raw_color++;
					}
					global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
				}
			}
		}
	}

	return true;
}

static bool geometry_postprocess_write_transparent_position_vertex_buffer(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	bool success = true;
	long vertex_count;

	match_assert(THIS_FILE, 1394, geometry);
	match_assert(THIS_FILE, 1395, section_info);

	vertex_count = section_info->total_vertex_count - section_info->opaque_vertex_count_OLD;
	if (vertex_count > 0)
	{
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(rasterizer_vertex_get_declaration_from_buffer_index(_geometry_vertex_buffer_position, section_info->geometry_classification_OLD, section_info->geometry_compression_flags, section_info->transparent_maximum_nodes_per_vertex, true));
		rasterizer_vertex_buffer *vertex_buffer = &geometry->transparent_position_vertex_buffer;

		if (!geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, vertex_count, section_info->opaque_vertex_count_OLD, 0) ||
			!geometry_postprocess_write_vertex_buffer(tag_index, geometry, section_info->opaque_vertex_count_OLD, vertex_count, vertex_buffer))
		{
			success = false;
		}
	}

	return success;
}

static bool geometry_postprocess_write_transparent_auxiliary_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	bool success = true;
	long vertex_buffer_count;
	long vertex_buffer_index;
	long part_index;

	match_assert(THIS_FILE, 1454, geometry);
	match_assert(THIS_FILE, 1455, section_info);

	vertex_buffer_count = 0;
	for (part_index = section_info->opaque_part_count; part_index < section_info->total_part_count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);

		match_assert(THIS_FILE, 1467, part->type==_geometry_part_type_transparent);
		if (part->vertex_count > 0)
		{
			vertex_buffer_count++;
		}
	}

	if (tag_block_resize(&geometry->vertex_buffers, vertex_buffer_count))
	{
		vertex_buffer_index = 0;
		for (part_index = section_info->opaque_part_count; part_index < section_info->total_part_count; part_index++)
		{
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);

			match_assert(THIS_FILE, 1492, part->type==_geometry_part_type_transparent);
			if (part->vertex_count > 0)
			{
				rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(rasterizer_vertex_get_declaration_from_auxiliary_buffer_index(_geometry_auxiliary_vertex_buffer_index_transparent_texcoord, section_info->geometry_classification_OLD, part->geometry_subclassification, section_info->geometry_compression_flags, true));
				rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);

				if (!geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, part->vertex_count, part->first_vertex_index, 0) ||
					!geometry_postprocess_write_vertex_buffer(tag_index, geometry, part->first_vertex_index, part->vertex_count, vertex_buffer))
				{
					success = false;
					break;
				}

				match_assert(THIS_FILE, 1524, part->vertex_buffer_count<MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_PART);
				part->vertex_buffer_indices[part->vertex_buffer_count++] = (word)vertex_buffer_index;
				vertex_buffer_index++;
			}
		}

		if (success)
		{
			match_assert(THIS_FILE, 1549, vertex_buffer_index==vertex_buffer_count);
		}
	}
	else
	{
		success = false;
	}

	return success;
}

static bool geometry_postprocess_create_vertex_buffer(long tag_index, rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long vertex_count, long actual_vertex_offset, long default_vertex_offset)
{
	bool success = true;
	long stride = rasterizer_vertex_get_stride_from_declaration(declaration);

	match_assert(THIS_FILE, 1572, vertex_buffer);
	match_assert(THIS_FILE, 1573, declaration);
	match_assert(THIS_FILE, 1574, vertex_count>=0);

	if (!global_vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, vertex_count, actual_vertex_offset * stride, default_vertex_offset * stride, true, NULL, 0, tag_index))
	{
		success = false;
	}

	return success;
}

static bool geometry_postprocess_write_vertex_buffer(long tag_index, geometry_section const *geometry, long first_vertex_index, long vertex_count, rasterizer_vertex_buffer *vertex_buffer)
{
	bool success = true;
	void *data = NULL;
	long expected_buffer_size = 0;

	match_assert(THIS_FILE, 1609, geometry);
	match_assert(THIS_FILE, 1610, vertex_count>=0);
	match_assert(THIS_FILE, 1611, vertex_buffer);
	match_assert(THIS_FILE, 1612, vertex_buffer->count>0);
	match_assert(THIS_FILE, 1613, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 1615, first_vertex_index>=0 && first_vertex_index+vertex_count<=geometry->raw_vertices.count);
	match_assert(THIS_FILE, 1616, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &expected_buffer_size))
	{
		long stride = rasterizer_vertex_buffer_get_stride(vertex_buffer);

		match_assert(THIS_FILE, 1628, data);
		match_assert(THIS_FILE, 1629, expected_buffer_size==vertex_count*stride);

		for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index + first_vertex_index, geometry_vertex);
			void const *data_saved = data;
			byte node_indices[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];
			real node_weights[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];

			geometry_postprocess_get_point_skinning(tag_index, vertex, true, node_indices, node_weights);

			switch (rasterizer_vertex_get_type_from_declaration_index(vertex_buffer->declaration_index))
			{
			case _rasterizer_vertex_type_rigid:
				*(real_point3d *)data = vertex->position;
				data = (real_point3d *)data + 1;
				break;

			case _rasterizer_vertex_type_rigid_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->position.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.y);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.z);
				data = (short *)data + 1;
				break;

			case _rasterizer_vertex_type_skinned_1_node:
				*(real_point3d *)data = vertex->position;
				data = (real_point3d *)data + 1;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 4;
				break;

			case _rasterizer_vertex_type_skinned_1_node_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->position.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.y);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.z);
				data = (short *)data + 1;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 2;
				break;

			case _rasterizer_vertex_type_skinned_2_nodes:
				*(real_point3d *)data = vertex->position;
				data = (real_point3d *)data + 1;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinned_2_nodes_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->position.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.y);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.z);
				data = (short *)data + 2;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinned_3_nodes:
				*(real_point3d *)data = vertex->position;
				data = (real_point3d *)data + 1;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[2];
				data = (byte *)data + 2;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 2;
				break;

			case _rasterizer_vertex_type_skinned_3_nodes_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->position.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.y);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.z);
				data = (short *)data + 1;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[2];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinned_4_nodes:
				*(real_point3d *)data = vertex->position;
				data = (real_point3d *)data + 1;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[2];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[3];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[2]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinned_4_nodes_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->position.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.y);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->position.z);
				data = (short *)data + 2;
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[2];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[3];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[2]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinning_1_node:
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinning_2_nodes:
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinning_3_nodes:
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[2];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_skinning_4_nodes:
				*(byte *)data = node_indices[0];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[1];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[2];
				data = (byte *)data + 1;
				*(byte *)data = node_indices[3];
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
				data = (byte *)data + 1;
				*(byte *)data = compress_real_to_int8_clamp(node_weights[2]);
				data = (byte *)data + 1;
				*(byte *)data = UNSIGNED_CHAR_MAX;
				data = (byte *)data + 1;
				break;

			case _rasterizer_vertex_type_secondary_isq_select:
			case _rasterizer_vertex_type_rigid_dsq_plane:
			case _rasterizer_vertex_type_rigid_dsq_plane_compressed:
			case _rasterizer_vertex_type_skinned_1_node_dsq_plane:
			case _rasterizer_vertex_type_skinned_1_node_dsq_plane_compressed:
				match_vassert(THIS_FILE, 1763, false, "unuspported vertex type for this operation");
				break;

			case _rasterizer_vertex_type_texcoord:
				*(real_point2d *)data = vertex->texcoord;
				data = (real_point2d *)data + 1;
				break;

			case _rasterizer_vertex_type_texcoord_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->texcoord.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->texcoord.y);
				data = (short *)data + 1;
				break;

			case _rasterizer_vertex_type_tangent_space:
				*(real_vector3d *)data = vertex->normal;
				data = (real_vector3d *)data + 1;
				*(real_vector3d *)data = vertex->binormal;
				data = (real_vector3d *)data + 1;
				*(real_vector3d *)data = vertex->tangent;
				data = (real_vector3d *)data + 1;
				break;

			case _rasterizer_vertex_type_tangent_space_compressed:
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->normal);
				data = (unsigned long *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->binormal);
				data = (unsigned long *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->tangent);
				data = (unsigned long *)data + 1;
				break;

			case _rasterizer_vertex_type_anisotropic_binormal:
				*(real_vector3d *)data = vertex->anisotropic_binormal;
				data = (real_vector3d *)data + 1;
				break;

			case _rasterizer_vertex_type_anisotropic_binormal_compressed:
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->anisotropic_binormal);
				data = (unsigned long *)data + 1;
				break;

			case _rasterizer_vertex_type_texcoord_normal:
				*(real_point2d *)data = vertex->texcoord;
				data = (real_point2d *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->normal);
				data = (unsigned long *)data + 1;
				break;

			case _rasterizer_vertex_type_texcoord_normal_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->texcoord.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->texcoord.y);
				data = (short *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->normal);
				data = (unsigned long *)data + 1;
				break;

			case _rasterizer_vertex_type_texcoord_tangent_space:
				*(real_point2d *)data = vertex->texcoord;
				data = (real_point2d *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->normal);
				data = (unsigned long *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->binormal);
				data = (unsigned long *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->tangent);
				data = (unsigned long *)data + 1;
				break;

			case _rasterizer_vertex_type_texcoord_tangent_space_compressed:
				*(short *)data = compress_real_to_int16_clamp(vertex->texcoord.x);
				data = (short *)data + 1;
				*(short *)data = compress_real_to_int16_clamp(vertex->texcoord.y);
				data = (short *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->normal);
				data = (unsigned long *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->binormal);
				data = (unsigned long *)data + 1;
				*(unsigned long *)data = compress_real_vector3d_to_int32_clamp(&vertex->tangent);
				data = (unsigned long *)data + 1;
				break;

			default:
				match_unreachable(THIS_FILE, 1811);
				break;
			}

			match_assert(THIS_FILE, 1815, (byte *)data - (byte *)data_saved==stride);
		}

		global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
	}
	else
	{
		success = false;
	}

	return success;
}

static void geometry_postprocess_get_point_skinning(long tag_index, geometry_point const *point, bool rigid, byte node_indices[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT], real node_weights[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT])
{
	if (point->adjusted_compound_node_index != NONE)
	{
		csmemset(node_indices, 0, sizeof(node_indices));
		csmemset(node_weights, 0, sizeof(node_weights));
		node_indices[0] = (byte)point->adjusted_compound_node_index;
		node_weights[0] = 1.0f;
	}
	else
	{
		for (long node_num = 0; node_num < MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT; node_num++)
		{
			long node_index = point->node_indices_NEW[node_num];

			if (node_index == NONE)
			{
				node_index = 0;
				match_assert(THIS_FILE, 1871, point->node_weights[node_num]==0.0f);
			}

			node_indices[node_num] = (byte)node_index;
			node_weights[node_num] = point->node_weights[node_num];
		}
	}

	if (!point->use_new_node_indices)
	{
		for (long node_num = 0; node_num < MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT; node_num++)
		{
			long node_index = point->node_indices_OLD[node_num];

			if (node_index == NONE)
			{
				node_index = 0;
				match_assert(THIS_FILE, 1894, point->node_weights[node_num]==0.0f);
			}

			node_indices[node_num] = (byte)node_index;
			node_weights[node_num] = point->node_weights[node_num];
		}
	}
}

static bool geometry_postprocess_write_point_data(long tag_index, geometry_point_data *point_data, geometry_section const *geometry, geometry_section_info const *section_info)
{
	bool success = true;

	match_assert(THIS_FILE, 1913, point_data);
	match_assert(THIS_FILE, 1914, geometry);
	match_assert(THIS_FILE, 1915, section_info);

	if (geometry_classification_is_software_skinned(section_info->geometry_classification_OLD) && point_data->raw_points.count > 0)
	{
		long point_data_size_in_bytes;
		long group_index;

		match_assert(THIS_FILE, 1923, point_data->raw_points.count==section_info->opaque_point_count_OLD);

		if (point_data->rigid_point_groups.count == 0)
		{
			success = success && tag_block_resize(&point_data->rigid_point_groups, 1);
			if (success)
			{
				geometry_rigid_point_group *rigid_point_group = TAG_BLOCK_GET_ELEMENT(&point_data->rigid_point_groups, 0, geometry_rigid_point_group);

				rigid_point_group->rigid_node_index = (byte)NONE;
				rigid_point_group->nodes_per_point = (byte)geometry_classification_get_max_nodes_per_vertex(section_info->geometry_classification_OLD);
				rigid_point_group->point_count = section_info->opaque_point_count_OLD;
			}
		}

		point_data_size_in_bytes = section_info->opaque_point_count_OLD * sizeof(real_point3d);
		for (group_index = 0; group_index < point_data->rigid_point_groups.count; group_index++)
		{
			geometry_rigid_point_group const *rigid_point_group = TAG_BLOCK_GET_ELEMENT(&point_data->rigid_point_groups, group_index, geometry_rigid_point_group);

			if (rigid_point_group->rigid_node_index != (byte)NONE)
			{
				break;
			}

			point_data_size_in_bytes += rigid_point_group->point_count * (MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT * sizeof(byte) + rigid_point_group->nodes_per_point * sizeof(real));
		}

		if (tag_data_resize(&point_data->runtime_point_data, point_data_size_in_bytes))
		{
			long data_offset = 0;
			long first_point_index = 0;

			for (group_index = 0; group_index < point_data->rigid_point_groups.count; group_index++)
			{
				geometry_rigid_point_group const *rigid_point_group = TAG_BLOCK_GET_ELEMENT(&point_data->rigid_point_groups, group_index, geometry_rigid_point_group);
				geometry_point const *points = TAG_BLOCK_GET_ELEMENT(&point_data->raw_points, first_point_index, geometry_point);

				for (long point_index = 0; point_index < rigid_point_group->point_count; point_index++)
				{
					geometry_point const *point = &points[point_index];

					csmemcpy((byte *)point_data->runtime_point_data.address + data_offset, &point->position, sizeof(point->position));
					data_offset += sizeof(point->position);

					if (rigid_point_group->rigid_node_index == (byte)NONE)
					{
						byte node_indices[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];
						real node_weights[MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT];
						long node_weights_size;

						match_assert(THIS_FILE, 1994, rigid_point_group->nodes_per_point>1 && rigid_point_group->nodes_per_point<=MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT);

						geometry_postprocess_get_point_skinning(tag_index, point, false, node_indices, node_weights);

						csmemcpy((byte *)point_data->runtime_point_data.address + data_offset, node_indices, sizeof(node_indices));
						data_offset += sizeof(node_indices);
						node_weights_size = rigid_point_group->nodes_per_point * sizeof(real);
						csmemcpy((byte *)point_data->runtime_point_data.address + data_offset, node_weights, node_weights_size);
						data_offset += node_weights_size;
					}
				}

				first_point_index += rigid_point_group->point_count;
			}

			match_assert(THIS_FILE, 2013, data_offset==point_data_size_in_bytes);
		}
		else
		{
			success = false;
		}
	}

	tag_block_resize(&point_data->raw_points, 0);

	return success;
}

static bool geometry_postprocess_write_isq_info(long tag_index, geometry_isq_info *isq_info, geometry_section const *geometry, geometry_section_info const *section_info)
{
	bool success = true;
	long group_index = 0;

	match_assert(THIS_FILE, 2036, isq_info);
	match_assert(THIS_FILE, 2037, geometry);
	match_assert(THIS_FILE, 2038, section_info);

	if (isq_info->raw_planes.count > 0)
	{
		real_plane3d *planes = (real_plane3d *)match_malloc(THIS_FILE, 2045, section_info->shadow_casting_rigid_triangle_count_OLD * sizeof(real_plane3d));

		if (planes)
		{
			csmemcpy(planes, isq_info->raw_planes.address, section_info->shadow_casting_rigid_triangle_count_OLD * sizeof(real_plane3d));

			if (TEST_FLAG(isq_info->flags, _geometry_isq_info_swizzled_planes_bit))
			{
				long plane_index = 0;
				long software_plane_count = 0;

				for (group_index = 0; group_index < isq_info->rigid_plane_groups.count; group_index++)
				{
					geometry_rigid_plane_group const *rigid_plane_group = TAG_BLOCK_GET_ELEMENT(&isq_info->rigid_plane_groups, group_index, geometry_rigid_plane_group);

					if (rigid_plane_group->rigid_node_index != (byte)NONE)
					{
						long end_plane_index = plane_index + rigid_plane_group->triangle_count;

						if ((plane_index + software_plane_count) & 3)
						{
							plane_index += 4 - ((plane_index + software_plane_count) & 3);
						}

						for (; plane_index < end_plane_index - 3; plane_index += 4)
						{
							real_plane3d const *plane = &planes[plane_index];
							real_vector4d swizzled_planes[4];

							swizzled_planes[0].i = plane[0].n.i;
							swizzled_planes[0].j = plane[1].n.i;
							swizzled_planes[0].k = plane[2].n.i;
							swizzled_planes[0].l = plane[3].n.i;
							swizzled_planes[1].i = plane[0].n.j;
							swizzled_planes[1].j = plane[1].n.j;
							swizzled_planes[1].k = plane[2].n.j;
							swizzled_planes[1].l = plane[3].n.j;
							swizzled_planes[2].i = plane[0].n.k;
							swizzled_planes[2].j = plane[1].n.k;
							swizzled_planes[2].k = plane[2].n.k;
							swizzled_planes[2].l = plane[3].n.k;
							swizzled_planes[3].i = plane[0].d;
							swizzled_planes[3].j = plane[1].d;
							swizzled_planes[3].k = plane[2].d;
							swizzled_planes[3].l = plane[3].d;
							csmemcpy(&planes[plane_index], swizzled_planes, sizeof(swizzled_planes));
						}

						plane_index = end_plane_index;
					}
					else
					{
						software_plane_count += rigid_plane_group->triangle_count;
					}
				}

				match_assert(THIS_FILE, 2101, plane_index==section_info->shadow_casting_rigid_triangle_count_OLD);
			}

			if (tag_data_resize(&isq_info->runtime_plane_data, section_info->shadow_casting_rigid_triangle_count_OLD * sizeof(real_plane3d)))
			{
				csmemcpy(isq_info->runtime_plane_data.address, planes, section_info->shadow_casting_rigid_triangle_count_OLD * sizeof(real_plane3d));
			}
			else
			{
				success = false;
			}

			match_free(THIS_FILE, 2118, planes);
		}
		else
		{
			success = false;
		}

		tag_block_resize(&isq_info->raw_planes, 0);
	}

	return success;
}

void geometry_delete(geometry_section *geometry)
{
	long vertex_buffer_index;

	match_assert(THIS_FILE, 2138, geometry);

	for (vertex_buffer_index = 0; vertex_buffer_index < NUMBER_OF_GEOMETRY_VERTEX_BUFFERS; vertex_buffer_index++)
	{
		global_vertex_buffer_interface->vertex_buffer_delete(&geometry->vertex_buffers_OLD[vertex_buffer_index]);
	}

	for (vertex_buffer_index = 0; vertex_buffer_index < geometry->vertex_buffers.count; vertex_buffer_index++)
	{
		rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);

		global_vertex_buffer_interface->vertex_buffer_delete(vertex_buffer);
	}

	global_vertex_buffer_interface->vertex_buffer_delete(&geometry->transparent_position_vertex_buffer);
}

#endif

/* ---------- public code */

long geometry_classification_get_max_nodes_per_vertex(long classification)
{
	long max_nodes_per_vertex = NONE;

	switch (classification)
	{
	case _geometry_classification_world:
		max_nodes_per_vertex = 0;
		break;

	case _geometry_classification_rigid:
	case _geometry_classification_rigid_boned:
		max_nodes_per_vertex = 1;
		break;

	case _geometry_classification_skinned:
		max_nodes_per_vertex = MAXIMUM_NODES_PER_GEOMETRY_VERTEX;
		break;

	default:
		match_unreachable(THIS_FILE, 2180);
		break;
	}

	return max_nodes_per_vertex;
}

bool geometry_classification_is_software_skinned(long classification)
{
	bool result = false;

	switch (classification)
	{
	case _geometry_classification_world:
	case _geometry_classification_rigid:
	case _geometry_classification_rigid_boned:
		result = false;
		break;

	case _geometry_classification_skinned:
		result = true;
		break;

	default:
		match_unreachable(THIS_FILE, 2202);
		break;
	}

	return result;
}

bool geometry_classification_is_hardware_skinned(long classification)
{
	return !geometry_classification_is_software_skinned(classification);
}

bool geometry_part_type_is_opaque(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
		result = true;
		break;

	case _geometry_part_type_transparent:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2230);
		break;
	}

	return result;
}

bool geometry_part_type_is_shadow_casting(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
		result = true;
		break;

	case _geometry_part_type_opaque_non_shadowing:
	case _geometry_part_type_transparent:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2252);
		break;
	}

	return result;
}

bool geometry_part_type_is_shadow_only(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
		result = true;
		break;

	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
	case _geometry_part_type_transparent:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2274);
		break;
	}

	return result;
}

bool geometry_part_type_is_transparent(long part_type)
{
	return !geometry_part_type_is_opaque(part_type);
}

long geometry_material_get_diffuse_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material)
	{
		if (material->shader.index != NONE)
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

			shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
		}
		else if (material->old_shader.index != NONE)
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_environment)
			{
				_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment;

				bitmap_group_index = environment->diffuse.base_map.index;
			}
			else if (old_shader->base.type == _shader_type_stencilshadow)
			{
				_shader_stencilshadow const *stencilshadow = &((shader_stencilshadow const *)shader_get_and_verify_type(old_shader, _shader_type_stencilshadow))->stencilshadow;

				bitmap_group_index = stencilshadow->base_map.index;
			}
		}
	}

	return bitmap_group_index;
}

long geometry_material_get_lightmap_emissive_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material)
	{
		if (material->shader.index != NONE)
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

			shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_lightmap_emissive_map, &bitmap_group_index);
		}
		else if (material->old_shader.index != NONE)
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_environment)
			{
				_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment;

				if (TEST_BIT(environment->self_illumination.flags, _shader_environment_self_illumination_lightmap_emissive_bit))
				{
					bitmap_group_index = environment->self_illumination.map.index;
				}
			}
			else if (old_shader->base.type == _shader_type_transparent_generic)
			{
				_shader_transparent_generic const *generic = &((shader_transparent_generic const *)shader_get_and_verify_type(old_shader, _shader_type_transparent_generic))->generic;

				if (TEST_BIT(generic->lightmap_flags, _shader_transparent_generic_lightmap_emissive_bit) && generic->maps.count > 0)
				{
					shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&generic->maps, 0, shader_transparent_generic_map);

					bitmap_group_index = map->map.index;
				}
			}
		}
	}

	return bitmap_group_index;
}

void geometry_material_get_lightmap_emissive_color(geometry_material const *material, real_rgb_color *color)
{
	match_assert(THIS_FILE, 2379, color);

	*color = global_real_argb_white->rgb;

	if (material)
	{
		if (material->shader.index != NONE)
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

			shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_color, _shader_property_type_lightmap_emissive_color, color);
		}
		else if (material->old_shader.index != NONE)
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_environment)
			{
				_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment;

				*color = environment->self_illumination.primary_on_color;
			}
		}
	}
}

real geometry_material_get_lightmap_emissive_power(geometry_material const *material)
{
	real emissive_power = 1.0f;

	if (material)
	{
		if (material->shader.index != NONE)
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

			shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_value, _shader_property_type_lightmap_emissive_power, &emissive_power);
		}
		else if (material->old_shader.index != NONE)
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_environment)
			{
				_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment;

				if (environment->self_illumination.lightmap_emissive_power > 0.0f)
				{
					emissive_power = environment->self_illumination.lightmap_emissive_power;
				}
			}
			else if (old_shader->base.type == _shader_type_transparent_generic)
			{
				_shader_transparent_generic const *generic = &((shader_transparent_generic const *)shader_get_and_verify_type(old_shader, _shader_type_transparent_generic))->generic;

				if (generic->lightmap_emissive_power > 0.0f)
				{
					emissive_power = generic->lightmap_emissive_power;
				}
			}
		}
	}

	return emissive_power;
}

real geometry_material_get_lightmap_resolution_scale(geometry_material const *material)
{
	real resolution_scale = 1.0f;

	if (material)
	{
		if (material->shader.index != NONE)
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

			shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_value, _shader_property_type_lightmap_resolution_scale, &resolution_scale);
		}
		else if (material->old_shader.index != NONE)
		{
			shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_environment)
			{
				_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type(old_shader, _shader_type_environment))->environment;

				if (environment->lightmap_resolution_scale > 0.0f)
				{
					resolution_scale = environment->lightmap_resolution_scale;
				}
			}
		}

		{
			geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_resolution);

			if (property)
			{
				resolution_scale *= property->real_value;
			}
		}
	}

	return resolution_scale;
}

geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type)
{
	geometry_material_property const *result = NULL;

	if (material)
	{
		for (long property_index = 0; property_index < material->properties.count; property_index++)
		{
			geometry_material_property const *property = TAG_BLOCK_GET_ELEMENT(&material->properties, 0, geometry_material_property);

			if (property->type == property_type)
			{
				result = property;
				break;
			}
		}
	}

	return result;
}
