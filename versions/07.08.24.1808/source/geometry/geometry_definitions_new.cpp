/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"

#ifdef TAG_BUILD
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_block.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "shaders/shaders.h"
#include "shell/shell.h"
#include "tag_files/tag_groups.h"
#endif

#include "cseries/system_headers.h"

#include "architect/h2alang/h2alang.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "..\\geometry\\geometry_definitions_new.cpp"

#ifdef TAG_BUILD

enum
{
	_geometry_vertex_buffer_position = 0,
	_geometry_vertex_buffer_texcoord,
	_geometry_vertex_buffer_tangent_space,
	NUMBER_OF_GEOMETRY_VERTEX_BUFFERS
};

enum
{
	k_maximum_structure_bsp_cluster_visibility_mopp_size = 393216,
	MAXIMUM_RESOURCES_PER_GEOMETRY_BLOCK = 1024
};

/* constants, not enumerators: the compiler fills the table that uses them at run time */
static long const k_vertices_per_edge_count = 2;
static long const k_triangles_per_edge_count = 2;

/* ---------- macros */

/* 2007 has the number of a string resource as the name of a field. In tables that are filled at run time the number stands in the code; the other tables here still have the text of 2004. */
#define FIELD_NAME_RESOURCE(number, text) ((char const *)(number))

/* from the bounds to [-1,1] */
#define compress_real_to_bounds(value, lower_bound, upper_bound) \
	PIN(2.0f * ((value) - (lower_bound)) / ((upper_bound) - (lower_bound)) + -1.0f, -1.0f, 1.0f)

/* NULL when nothing has set it */
#define geometry_is_prebuilt() \
	(global_vertex_buffer_interface->geometry_is_prebuilt && global_vertex_buffer_interface->geometry_is_prebuilt())

/* ---------- structures */

struct geometry_part_centroid
{
	real_point3d position;
	byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX - 1];
};

struct geometry_part_old
{
	word type;
	word flags;
	short material_index;
	word geometry_subclassification;
	word strip_start_index;
	word strip_length;
	word first_strip_segment_index;
	word strip_segment_count;
	word first_vertex_index;
	word vertex_count;
	word first_triangle_index;
	word triangle_count;
	char maximum_nodes_per_vertex;
	char contributing_compound_node_count;
	word vertex_usage_flags;
	byte pad1C[0x10];
	geometry_part_centroid centroid;
	real lod_mipmap_magic_number;
	real_rectangle3d bounds;
};

struct geometry_section_old
{
	/* geometry_vertex */
	tag_block raw_vertices;

	rasterizer_vertex_buffer opaque_vertex_buffers[NUMBER_OF_GEOMETRY_VERTEX_BUFFERS];
	rasterizer_vertex_buffer transparent_position_vertex_buffer;

	/* rasterizer_vertex_buffer */
	tag_block vertex_buffers;

	/* word */
	tag_block strip_indices;

	/* geometry_part_old */
	tag_block parts;

	byte padB0[0x60];
};

/* ---------- prototypes */

void geometry_postprocess_pin_texcoord(real_point2d *texcoord);
static void copy_real_or_zero(real *destination, real const *source);
static void convert_geometry_parts(tag_block *new_parts, tag_block const *old_parts);
void convert_geometry_subparts(tag_block *subparts, tag_block const *parts);
static bool convert_geometry_section(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void geometry_postprocess_compute_lod_mipmap_magic_numbers(geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_write_lightmap_vertex_buffer(long lighting_flag, long tag_index, geometry_section *geometry, geometry_section_info const *section_info, long vertex_buffer_index);
static bool geometry_postprocess_precompress_raw_vertices(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_write_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
static bool geometry_postprocess_create_vertex_buffer(long tag_index, rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long vertex_count, long actual_vertex_offset, long default_vertex_offset);
static bool geometry_postprocess_write_vertex_buffer(long tag_index, geometry_section const *geometry, long first_vertex_index, long vertex_count, rasterizer_vertex_buffer *vertex_buffer);
static void geometry_postprocess_get_point_skinning(long tag_index, geometry_point const *point, long unused, byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX], real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX]);

/* ---------- globals */

static geometry_vertex_buffer_interface default_vertex_buffer_interface =
{
	NULL,
	rasterizer_vertex_buffer_new,
	rasterizer_vertex_buffer_delete,
	rasterizer_vertex_buffer_lock,
	rasterizer_vertex_buffer_unlock
};

static geometry_vertex_buffer_interface const *global_vertex_buffer_interface = &default_vertex_buffer_interface;

extern tag_reference_definition global_shader_reference;

/* ---------- inline functions */

inline void rectangle3d_get_center(real_rectangle3d const *bounds, real_point3d *center)
{
	center->x = (bounds->x1 - bounds->x0) / 2.0f + bounds->x0;
	center->y = (bounds->y1 - bounds->y0) / 2.0f + bounds->y0;
	center->z = (bounds->z1 - bounds->z0) / 2.0f + bounds->z0;
}

inline void rectangle2d_get_center(real_rectangle2d const *bounds, real_point2d *center)
{
	center->x = (bounds->x1 - bounds->x0) / 2.0f + bounds->x0;
	center->y = (bounds->y1 - bounds->y0) / 2.0f + bounds->y0;
}

#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

GLOBAL_TAG_ENUM(global_geometry_classification_enum_definition, 5)
{
	"worldspace",
	"rigid",
	"rigid boned",
	"skinned",
	"unsupported (reimport)"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_section_raw_vertex_block, "vertex", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(struct geometry_vertex), NULL, NULL, NULL)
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
	{ _field_real_point2d, "texcoord*" },
	{ _field_real_vector3d, "normal*" },
	{ _field_real_vector3d, "binormal*" },
	{ _field_real_vector3d, "tangent*" },
	{ _field_real_vector3d, "anisotropic binormal*" },
	{ _field_real_point2d, "secondary texcoord*" },
	{ _field_real_rgb_color, "primary lightmap color" },
	{ _field_real_point2d, "primary lightmap texcoord" },
	{ _field_real_vector3d, "primary lightmap incident direction" },
	FIELD_PAD(12),
	FIELD_PAD(8),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_section_vertex_buffer_block, "vertex buffer", MAXIMUM_VERTEX_BUFFERS_PER_GEOMETRY_SECTION, sizeof(struct rasterizer_vertex_buffer), NULL, NULL, NULL)
{
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_section_strip_index_block, "index", MAXIMUM_STRIP_INDICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_ENUM(geometry_material_property_type_enum_definition, NUMBER_OF_GEOMETRY_MATERIAL_PROPERTIES)
{
	"lightmap resolution",
	"lightmap power",
	"lightmap half life",
	"lightmap diffuse scale"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_material_property_block, "material property", MAXIMUM_PROPERTIES_PER_MATERIAL, sizeof(struct geometry_material_property), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &geometry_material_property_type_enum_definition },
	{ _field_short_integer, "int-value*" },
	{ _field_real, "real-value*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_material_block, "material", MAXIMUM_MATERIALS_PER_GEOMETRY, sizeof(struct geometry_material), NULL, NULL, NULL)
{
	{ _field_tag_reference, "old shader*", &global_shader_reference },
	{ _field_tag_reference, "shader^*", &global_shader_reference },
	{ _field_block, "properties*", &global_geometry_material_property_block },
	FIELD_PAD(4),
	{ _field_char_integer, "breakable surface index*" },
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

TAG_ENUM(geometry_part_type_enum_definition, NUMBER_OF_GEOMETRY_PART_TYPES)
{
	"not drawn",
	"opaque shadow-only",
	"opaque shadow-casting",
	"opaque non-shadowing",
	"transparent",
	"lightmap only"
};

TAG_FLAGS(geometry_part_flags_definition, NUMBER_OF_GEOMETRY_PART_FLAGS)
{
	"decalable",
	"new part types",
	"dislikes photons",
	"override triangle list",
	NULL
};

TAG_ENUM(geometry_subclassification_enum_definition, 5)
{
	"default (opaque)",
	"faceted (opaque)",
	"simple (transparent)",
	"normal (transparent)",
	"tangent-space (transparent)"
};

TAG_FLAGS(geometry_part_vertex_usage_flags_definition, 6)
{
	"position software transformed",
	"texcoord",
	"normal",
	"binormal/tangent",
	"anisotropic binormal",
	"secondary texcoord"
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_part_block, "part", MAXIMUM_PARTS_PER_GEOMETRY_SECTION, sizeof(struct geometry_part_old), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &geometry_part_type_enum_definition },
	{ _field_word_flags, "flags*", &geometry_part_flags_definition },
	{ _field_short_block_index, "material*", &global_geometry_material_block },
	{ _field_enum, "geometry subclassification*", &geometry_subclassification_enum_definition },
	{ _field_short_integer, "strip start index*" },
	{ _field_short_integer, "strip length*" },
	{ _field_short_integer, "first strip segment index*" },
	{ _field_short_integer, "strip segment count*" },
	{ _field_short_integer, "first vertex index*" },
	{ _field_short_integer, "vertex count*" },
	{ _field_short_integer, "first triangle index*" },
	{ _field_short_integer, "triangle count*" },
	{ _field_char_integer, "max nodes/vertex*" },
	{ _field_char_integer, "contributing compound node count*" },
	{ _field_word_flags, "vertex usage flags*", &geometry_part_vertex_usage_flags_definition },
	FIELD_PAD(12),
	FIELD_PAD(1),
	FIELD_PAD(3),
	FIELD_EXPLANATION("CENTROID", ""),
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)4 },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)3 },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	{ _field_real, "lod mipmap magic number*" },
	FIELD_SKIP(24),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_part_block_new, "part", MAXIMUM_PARTS_PER_GEOMETRY_SECTION, sizeof(struct geometry_part), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &geometry_part_type_enum_definition },
	{ _field_word_flags, "flags*", &geometry_part_flags_definition },
	{ _field_short_block_index, "material*", &global_geometry_material_block },
	{ _field_short_integer, "strip start index*" },
	{ _field_short_integer, "strip length*" },
	{ _field_short_integer, "first subpart index*" },
	{ _field_short_integer, "subpart count*" },
	{ _field_char_integer, "max nodes/vertex*" },
	{ _field_char_integer, "contributing compound node count*" },
	FIELD_EXPLANATION("CENTROID", ""),
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)4 },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)3 },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	{ _field_real, "lod mipmap magic number*" },
	FIELD_SKIP(24),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_subparts_block, "subparts", MAXIMUM_SUBPARTS_PER_SECTION, sizeof(geometry_subpart), NULL, NULL, NULL)
{
	{ _field_short_integer, "indices_start_index*" },
	{ _field_short_integer, "indices_length*" },
	{ _field_short_integer, "visibility_bounds_index*" },
	{ _field_short_integer, "part index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_visibility_bounds_block, "visibility bounds", MAXIMUM_SUBPARTS_PER_SECTION, sizeof(geometry_visibility), NULL, NULL, NULL)
{
	{ _field_real, "position x*" },
	{ _field_real, "position y*" },
	{ _field_real, "position z*" },
	{ _field_real, "radius*" },
	{ _field_char_integer, "node 0*" },
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

TAG_DATA_DEFINITION(global_section_mopp_code_data, 0, 4, k_maximum_structure_bsp_cluster_visibility_mopp_size, NULL, NULL); /* the original swaps the bytes with mopp_code_data_byte_swap */

static tag_field geometry_section_fieldset_old[] =
{
	{ _field_block, "raw vertices*", &global_geometry_section_raw_vertex_block },
	{ _field_array_start, "old vertex buffers*", (void *)3 },
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_ARRAY_END,
	{ _field_vertex_buffer, "transparent position*" },
	{ _field_block, "vertex buffers*", &global_geometry_section_vertex_buffer_block },
	{ _field_block, "strip indices*", &global_geometry_section_strip_index_block },
	{ _field_block, "parts*", &global_geometry_part_block },
	FIELD_PAD(96),
	FIELD_TERMINATOR
};

static tag_field geometry_section_fieldset_new[] =
{
	{ _field_block, "parts*", &global_geometry_part_block_new },
	{ _field_block, "subparts*", &global_subparts_block },
	{ _field_block, "visibility bounds*", &global_visibility_bounds_block },
	{ _field_block, "raw vertices*", &global_geometry_section_raw_vertex_block },
	{ _field_block, "strip indices*", &global_geometry_section_strip_index_block },
	{ _field_data, "visibility mopp code*", &global_section_mopp_code_data },
	{ _field_block, "mopp reorder table*", &global_geometry_section_strip_index_block },
	{ _field_block, "vertex buffers*", &global_geometry_section_vertex_buffer_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field_set global_geometry_section_struct_field_sets[] =
{
	TAG_FIELD_SET_FULL(geometry_section_fieldset_old, 0, convert_geometry_section, 0xF4, sizeof(struct geometry_section_old), 0, NONE),
	TAG_FIELD_SET(geometry_section_fieldset_new, 0, NULL, sizeof(struct geometry_section))
};

TAG_BLOCK_WITH_FIELD_SETS(global_geometry_section_struct_block, "global_geometry_section_struct", 1, global_geometry_section_struct_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition global_geometry_section_struct =
{
	"global_geometry_section_struct",
	'SECT',
	"",
	&global_geometry_section_struct_block
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_compression_info_block, "compression info", 1, sizeof(struct geometry_compression_info), NULL, NULL, NULL)
{
	{ _field_real_bounds, "position bounds x*" },
	{ _field_real_bounds, "position bounds y*" },
	{ _field_real_bounds, "position bounds z*" },
	{ _field_real_bounds, "texcoord bounds x*" },
	{ _field_real_bounds, "texcoord bounds y*" },
	{ _field_real_bounds, "secondary texcoord bounds x*" },
	{ _field_real_bounds, "secondary texcoord bounds y*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(geometry_compression_flags_definition, NUMBER_OF_GEOMETRY_COMPRESSION_FLAGS)
{
	"compressed position",
	"compressed texcoord",
	"compressed secondary texcoord"
};

TAG_FLAGS(geometry_section_lighting_flags_definition, NUMBER_OF_GEOMETRY_SECTION_LIGHTING_FLAGS)
{
	"has lm texcoords",
	"has lm inc. rad.",
	"has lm colors",
	"has lm prt"
};

GLOBAL_TAG_STRUCT(global_geometry_section_info_struct, 'SINF', "", sizeof(struct geometry_section_info))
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
	{ _field_word_flags, "geometry compression flags*", &geometry_compression_flags_definition },
	{ _field_block, "", &global_geometry_compression_info_block },
	{ _field_char_integer, "hardware node count*" },
	{ _field_char_integer, "node map size*" },
	{ _field_short_integer, "software plane count*" },
	{ _field_short_integer, "total subpart_cont*" },
	{ _field_word_flags, "section lighting flags*", &geometry_section_lighting_flags_definition },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_raw_point_block, "point", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(struct geometry_point), NULL, NULL, NULL)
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
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_rigid_point_group_block, "rigid point group", MAXIMUM_RIGID_POINT_GROUPS_PER_GEOMETRY_SECTION, sizeof(struct geometry_rigid_point_group), NULL, NULL, NULL)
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

TAG_DATA_DEFINITION(global_geometry_runtime_point_data_definition, 0, 0, MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_POINT_DATA, NULL, NULL);

GLOBAL_TAG_STRUCT(global_geometry_point_data_struct, 'PDAT', "", sizeof(struct geometry_point_data))
{
	{ _field_block, "raw points*", &global_geometry_raw_point_block },
	{ _field_data, "runtime point data*", &global_geometry_runtime_point_data_definition },
	{ _field_block, "rigid point groups*", &global_geometry_rigid_point_group_block },
	{ _field_block, "vertex-point indices*", &global_geometry_point_data_index_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_plane_block, "plane", MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION, sizeof(real_plane3d), NULL, NULL, NULL)
{
	{ _field_real_plane3d, "plane*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_rigid_plane_group_block, "rigid plane group", MAXIMUM_RIGID_PLANE_GROUPS_PER_GEOMETRY_SECTION, sizeof(struct geometry_rigid_plane_group), NULL, NULL, NULL)
{
	{ _field_char_integer, "rigid node index*" },
	{ _field_char_integer, "part index*" },
	{ _field_short_integer, "triangle count*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_geometry_explicit_edge_block, "explicit edge", MAXIMUM_EXPLICIT_EDGES_PER_GEOMETRY_SECTION, sizeof(struct geometry_explicit_edge), NULL, NULL, NULL)
{
	{ _field_array_start, FIELD_NAME_RESOURCE(1174, "vertex indices*"), (void *)k_vertices_per_edge_count },
	{ _field_short_integer, FIELD_NAME_RESOURCE(1175, "vertex index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1176, "triangle indices*"), (void *)k_triangles_per_edge_count },
	{ _field_short_integer, FIELD_NAME_RESOURCE(1177, "triangle index*") },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_DATA_DEFINITION(global_geometry_runtime_plane_data_definition, 0, 4, MAXIMUM_BYTES_PER_GEOMETRY_RUNTIME_ISQ_PLANE_DATA, NULL, NULL);

TAG_FLAGS(geometry_isq_info_flags_definition, 2)
{
	"compressed planes",
	"swizzled planes"
};

GLOBAL_TAG_STRUCT(global_geometry_isq_info_struct, 'ISQI', "", sizeof(struct geometry_isq_info))
{
	{ _field_word_flags, "flags*", &geometry_isq_info_flags_definition },
	FIELD_PAD(2),
	{ _field_block, "raw planes*", &global_geometry_plane_block },
	{ _field_data, "runtime plane data*", &global_geometry_runtime_plane_data_definition },
	{ _field_block, "rigid plane groups*", &global_geometry_rigid_plane_group_block },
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

GLOBAL_TAG_BLOCK_NAMED(global_geometry_block_resource_block, "block resources", MAXIMUM_RESOURCES_PER_GEOMETRY_BLOCK, sizeof(struct geometry_block_resource), NULL, NULL, NULL)
{
	{ _field_char_enum, "type*", &geometry_block_resource_type_enum_definition },
	FIELD_PAD(3),
	{ _field_short_integer, "primary locator*" },
	{ _field_short_integer, "secondary locator*" },
	{ _field_long_integer, "resource data size*" },
	{ _field_long_integer, "resource data offset*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(global_geometry_block_info_struct, 'BLOK', "", sizeof(struct geometry_block_info))
{
	FIELD_EXPLANATION("BLOCK INFO", ""),
	{ _field_long_integer, "block offset*" },
	{ _field_long_integer, "block size*" },
	{ _field_long_integer, "section data size*" },
	{ _field_long_integer, "resource data size*" },
	{ _field_block, "resources*", &global_geometry_block_resource_block },
	FIELD_PAD(4),
	{ _field_short_integer, "owner tag section offset*" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

#ifdef TAG_BUILD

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

/* An invalid number becomes 0. The name is ours. */
static void copy_real_or_zero(real *destination, real const *source)
{
	__try
	{
		*destination = *source;
	}
	__except (GetExceptionCode() == STATUS_FLOAT_INVALID_OPERATION)
	{
		_clearfp();
		*destination = 0.0f;
	}
}

static void convert_geometry_parts(tag_block *new_parts, tag_block const *old_parts)
{
	if (old_parts->count > 0)
	{
		tag_block_resize(new_parts, old_parts->count);

		for (long part_index = 0; part_index < old_parts->count; part_index++)
		{
			geometry_part *new_part = TAG_BLOCK_GET_ELEMENT(new_parts, part_index, geometry_part);
			geometry_part_old const *old_part = TAG_BLOCK_GET_ELEMENT(old_parts, part_index, geometry_part_old);

			new_part->type = old_part->type;
			new_part->flags = old_part->flags;
			new_part->material_index = old_part->material_index;
			new_part->indices_start_index = old_part->strip_start_index;
			new_part->indices_length = old_part->strip_length;
			new_part->first_subpart_index = 0;
			new_part->subpart_count = 1;
			new_part->maximum_nodes_per_vertex = old_part->maximum_nodes_per_vertex;
			new_part->contributing_compound_node_count = old_part->contributing_compound_node_count;
			*(geometry_part_centroid *)&new_part->position = old_part->centroid;
			copy_real_or_zero(&new_part->lod_mipmap_magic_number, &old_part->lod_mipmap_magic_number);
			new_part->bounds = old_part->bounds;
		}
	}
}

void convert_geometry_subparts(tag_block *subparts, tag_block const *parts)
{
	if (parts->count > 0)
	{
		tag_block_resize(subparts, parts->count);

		for (long part_index = 0; part_index < parts->count; part_index++)
		{
			geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(subparts, part_index, geometry_subpart);
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(parts, part_index, geometry_part);

			subpart->indices_start_index = part->indices_start_index;
			subpart->indices_length = part->indices_length;
			subpart->part_index = (word)part_index;
			part->first_subpart_index = (short)part_index;
		}
	}
}

static bool convert_geometry_section(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;
	geometry_section_old *old_section = (geometry_section_old *)old_elements;
	geometry_section *new_section = (geometry_section *)new_elements;

	tag_block_move(&new_section->indices, &old_section->strip_indices);
	convert_geometry_parts(&new_section->parts, &old_section->parts);
	convert_geometry_subparts(&new_section->subparts, &new_section->parts);
	tag_block_move(&new_section->raw_vertices, &old_section->raw_vertices);
	tag_block_resize(&old_section->parts, 0);

	return success;
}

void geometry_postprocess_materials(long tag_index, tag_block *materials)
{
	for (long material_index = 0; material_index < materials->count; material_index++)
	{
		geometry_material *material = TAG_BLOCK_GET_ELEMENT(materials, material_index, geometry_material);

		if (material->shader.index == NONE)
		{
			tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, "shaders\\invalid");
			resolve_tag_reference(&material->shader);
		}
		else
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);

			match_assert(THIS_FILE, 1453, shader);

			if (shader->shader_template.index != NONE)
			{
				s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);

				if (TEST_BIT(shader_template->flags, _shader_template_force_active_camo_bit))
				{
					for (long level_of_detail_index = 0; level_of_detail_index < shader_template->levels_of_detail.count; level_of_detail_index++)
					{
						s_shader_template_level_of_detail const *level_of_detail = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);

						for (long pass_index = 0; pass_index < level_of_detail->passes.count; pass_index++)
						{
							s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&level_of_detail->passes, pass_index, s_shader_template_pass_reference);

							if (pass_reference->layer == _shader_postprocess_layer_transparent && pass_reference->shader_pass.index != NONE)
							{
								s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

								for (long implementation_index = 0; implementation_index < shader_pass->implementations.count; implementation_index++)
								{
									s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&shader_pass->implementations, implementation_index, s_shader_pass_implementation);

									for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
									{
										s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);

										if (texture->source_extern == _shader_texture_extern_active_camo)
										{
											SET_FLAG(material->runtime_flags, _geometry_material_runtime_uses_active_camo_bit, true);
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
}

bool geometry_postprocess_check_material_transparency(long tag_index, geometry_section const *geometry, tag_block *materials)
{
	bool success = true;

	match_assert(THIS_FILE, 1512, geometry);
	match_assert(THIS_FILE, 1513, materials);

	for (long part_index = 0; part_index < geometry->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);

		if (geometry_part_type_is_renderable(part->type))
		{
			geometry_material *material = TAG_BLOCK_GET_ELEMENT(materials, part->material_index, geometry_material);
			bool part_transparent = geometry_part_type_is_transparent(part->type);
			bool shader_transparent = shader_transparency_from_path(material->shader.name);

			if (part_transparent != shader_transparent)
			{
				error(_error_category_objects, _error_silent, c_string_resource(2543).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(material->shader.name).get_wide(),
					shader_transparent ? c_string_resource(2544) : c_string_resource(2545),
					part_transparent ? c_string_resource(2544) : c_string_resource(2545));
				success = false;
			}
		}
	}

	return success;
}

real geometry_postprocess_analyze_uv_space_per_world_unit(real *uv_space_per_world_unit_list, long list_size)
{
	long index;
	long count;
	real average = 0.0f;
	real variance = 0.0f;
	real maximum = -REAL_MAX;
	real minimum = REAL_MAX;
	real best_difference = REAL_MAX;
	real result = 0.0f;
	real standard_deviation;
	real ideal_deviation = 2.1f;

	count = list_size / sizeof(real);

	if (count > 0)
	{
		for (index = 0; index < count; index++)
		{
			average += uv_space_per_world_unit_list[index];
			maximum = MAX(maximum, uv_space_per_world_unit_list[index]);
			minimum = CEILING(minimum, uv_space_per_world_unit_list[index]);
		}
		average /= count;

		for (index = 0; index < count; index++)
		{
			variance += SQR(uv_space_per_world_unit_list[index] - average);
		}
		variance /= count;
		standard_deviation = sqrt(variance);

		if (standard_deviation > 0.0001f)
		{
			for (index = 0; index < count; index++)
			{
				real deviation = (uv_space_per_world_unit_list[index] - average) / standard_deviation;

				if (deviation > 0.0f && fabs(deviation - ideal_deviation) < best_difference)
				{
					best_difference = fabs(deviation - ideal_deviation);
					result = uv_space_per_world_unit_list[index];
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

/* No program calls it, so its name is a guess. */
void geometry_postprocess_pin_texcoord(real_point2d *texcoord)
{
	real limit = 100000.0f;

	match_assert(THIS_FILE, 1625, texcoord);

	texcoord->x = PIN(texcoord->x, -limit, limit);
	texcoord->y = PIN(texcoord->y, -limit, limit);
}

bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	bool success = true;

	if (geometry->raw_vertices.count > 0)
	{
		if (get_runtime_platform_type() == _runtime_platform_not_xbox)
		{
			for (long vertex_index = 0; vertex_index < geometry->raw_vertices.count; vertex_index++)
			{
				geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);

				vertex->point.adjusted_compound_node_index = NONE;
			}
		}

		geometry_postprocess_compute_lod_mipmap_magic_numbers(geometry, section_info);

		bool write_vertex_buffers = true;
		long vertex_buffer_count = NUMBER_OF_GEOMETRY_VERTEX_BUFFERS;
		if (TEST_FLAG(section_info->section_lighting_flags, _geometry_section_has_lightmap_texcoords_bit))
		{
			vertex_buffer_count++;
		}
		if (TEST_FLAG(section_info->section_lighting_flags, _geometry_section_has_lightmap_incident_radiosity_bit))
		{
			vertex_buffer_count++;
		}
		if (TEST_FLAG(section_info->section_lighting_flags, _geometry_section_has_lightmap_colors_bit))
		{
			vertex_buffer_count++;
		}

		if (write_vertex_buffers)
		{
			tag_block_resize(&geometry->vertex_buffers, vertex_buffer_count);
			success = success && geometry_postprocess_write_vertex_buffers(tag_index, geometry, section_info);

			long vertex_buffer_index = NUMBER_OF_GEOMETRY_VERTEX_BUFFERS;
			if (TEST_FLAG(section_info->section_lighting_flags, _geometry_section_has_lightmap_texcoords_bit))
			{
				success = success && geometry_postprocess_write_lightmap_vertex_buffer(_geometry_section_has_lightmap_texcoords_bit, tag_index, geometry, section_info, vertex_buffer_index);
				vertex_buffer_index++;
			}
			if (TEST_FLAG(section_info->section_lighting_flags, _geometry_section_has_lightmap_incident_radiosity_bit))
			{
				success = success && geometry_postprocess_write_lightmap_vertex_buffer(_geometry_section_has_lightmap_incident_radiosity_bit, tag_index, geometry, section_info, vertex_buffer_index);
				vertex_buffer_index++;
			}
			if (TEST_FLAG(section_info->section_lighting_flags, _geometry_section_has_lightmap_colors_bit))
			{
				success = success && geometry_postprocess_write_lightmap_vertex_buffer(_geometry_section_has_lightmap_colors_bit, tag_index, geometry, section_info, vertex_buffer_index);
			}
		}
	}

	if (!geometry_is_prebuilt())
	{
		tag_block_resize(&geometry->raw_vertices, 0);
	}

	if (!is_dedicated_server() && shell_application_type() != _shell_application_tool && get_runtime_platform_type() != _runtime_platform_xbox && geometry->indices.count)
	{
		geometry_section_index_buffer_new(geometry);
		rasterizer_index_buffer_new(geometry->indices.count, tag_block_get_address(&geometry->indices), &geometry->index_buffer->hardware_index_buffer);
	}

	return success;
}

/* How much of the texture a part shows in relation to its size in the section. */
static void geometry_postprocess_compute_lod_mipmap_magic_numbers(geometry_section *geometry, geometry_section_info const *section_info)
{
	if (geometry->raw_vertices.count > 0)
	{
		if (section_info->compression_info.count > 0)
		{
			real section_radius;
			real part_radius;
			real relative_radius;
			geometry_vertex const *vertex;
			geometry_compression_info const *compression_info = TAG_BLOCK_GET_ELEMENT(&section_info->compression_info, 0, geometry_compression_info);
			real_rectangle2d tex_bounds = *global_null_rectangle2d;
			real_rectangle3d pos_bounds = *global_null_rectangle3d;
			real_point3d centroid3d;
			real_point3d far3d;
			real_point2d centroid2d;
			real_point2d far2d;

			rectangle3d_get_center(&compression_info->position_bounds, &centroid3d);
			set_real_point3d(&far3d, compression_info->position_bounds.x1, compression_info->position_bounds.y1, compression_info->position_bounds.z1);
			section_radius = PIN(distance3d(&centroid3d, &far3d), 0.0001f, 100.0f);

			for (long part_index = 0; part_index < geometry->parts.count; part_index++)
			{
				geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);

				if (part->indices_length > 0)
				{
					word const *part_indices = (word const *)tag_block_get_address(&geometry->indices);

					tex_bounds = *global_null_rectangle2d;
					pos_bounds = *global_null_rectangle3d;

					for (long vertex_index = 0; vertex_index < part->indices_length; vertex_index++)
					{
						match_assert(THIS_FILE, 1847, vertex_index+part->indices_start_index>=0 && vertex_index+part->indices_start_index<geometry->indices.count);
						vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, part_indices[vertex_index + part->indices_start_index], geometry_vertex);
						real_rectangle2d_enclose_point(&tex_bounds, &vertex->texcoord);
						real_rectangle3d_enclose_point(&pos_bounds, &vertex->point.position);
					}

					tex_bounds.x0 = PIN(tex_bounds.x0, -10000.0f, 10000.0f);
					tex_bounds.x1 = PIN(tex_bounds.x1, -10000.0f, 10000.0f);
					tex_bounds.y0 = PIN(tex_bounds.y0, -10000.0f, 10000.0f);
					tex_bounds.y1 = PIN(tex_bounds.y1, -10000.0f, 10000.0f);

					rectangle3d_get_center(&pos_bounds, &centroid3d);
					set_real_point3d(&far3d, pos_bounds.x1, pos_bounds.y1, pos_bounds.z1);
					part_radius = PIN(distance3d(&centroid3d, &far3d), 0.0001f, 100.0f);
					relative_radius = PIN(part_radius / section_radius, 0.2, 1.0f);
					rectangle2d_get_center(&tex_bounds, &centroid2d);
					set_real_point2d(&far2d, tex_bounds.x1, tex_bounds.y1);
					real texcoord_diameter = PIN(2.0f * distance2d(&centroid2d, &far2d), 0.0001f, 1.0f);
					part->lod_mipmap_magic_number = relative_radius / texcoord_diameter;
				}
				else
				{
					part->lod_mipmap_magic_number = 0.0f;
				}
			}
		}
		else
		{
			real section_radius;
			real part_radius;
			real relative_radius;
			geometry_vertex const *vertex;
			real_rectangle2d tex_bounds = *global_null_rectangle2d;
			real_rectangle3d pos_bounds = *global_null_rectangle3d;
			real_point3d centroid3d;
			real_point3d far3d;
			real_point2d centroid2d;
			real_point2d far2d;

			for (long vertex_index = 0; vertex_index < geometry->raw_vertices.count; vertex_index++)
			{
				vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);
				real_rectangle3d_enclose_point(&pos_bounds, &vertex->point.position);
			}

			rectangle3d_get_center(&pos_bounds, &centroid3d);
			set_real_point3d(&far3d, pos_bounds.x1, pos_bounds.y1, pos_bounds.z1);
			section_radius = PIN(distance3d(&centroid3d, &far3d), 0.0001f, 100.0f);

			for (long part_index = 0; part_index < geometry->parts.count; part_index++)
			{
				geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);

				if (part->indices_length > 0)
				{
					word const *part_indices = (word const *)tag_block_get_address(&geometry->indices);

					match_assert(THIS_FILE, 1904, part->indices_length <= 0 || part_indices);

					tex_bounds = *global_null_rectangle2d;
					pos_bounds = *global_null_rectangle3d;

					for (long vertex_index = 0; vertex_index < part->indices_length; vertex_index++)
					{
						match_assert(THIS_FILE, 1912, vertex_index+part->indices_start_index>=0 && vertex_index+part->indices_start_index<geometry->indices.count);
						vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, part_indices[vertex_index + part->indices_start_index], geometry_vertex);
						real_rectangle2d_enclose_point(&tex_bounds, &vertex->texcoord);
						real_rectangle3d_enclose_point(&pos_bounds, &vertex->point.position);
					}

					tex_bounds.x0 = PIN(tex_bounds.x0, -10000.0f, 10000.0f);
					tex_bounds.x1 = PIN(tex_bounds.x1, -10000.0f, 10000.0f);
					tex_bounds.y0 = PIN(tex_bounds.y0, -10000.0f, 10000.0f);
					tex_bounds.y1 = PIN(tex_bounds.y1, -10000.0f, 10000.0f);

					rectangle2d_get_center(&tex_bounds, &centroid2d);
					set_real_point2d(&far2d, tex_bounds.x1, tex_bounds.y1);
					real texcoord_diameter = PIN(2.0f * distance2d(&centroid2d, &far2d), 0.0001f, 1.0f);
					rectangle3d_get_center(&pos_bounds, &centroid3d);
					set_real_point3d(&far3d, pos_bounds.x1, pos_bounds.y1, pos_bounds.z1);
					part_radius = PIN(distance3d(&centroid3d, &far3d), 0.0001f, 100.0f);
					relative_radius = PIN(part_radius / section_radius, 0.2f, 1.0f);
					part->lod_mipmap_magic_number = relative_radius / texcoord_diameter;
				}
			}
		}
	}
}

static bool geometry_postprocess_write_lightmap_vertex_buffer(long lighting_flag, long tag_index, geometry_section *geometry, geometry_section_info const *section_info, long vertex_buffer_index)
{
	bool success = true;

	if (!geometry_is_prebuilt())
	{
		rasterizer_vertex_declaration const *declaration = NULL;

		switch (lighting_flag)
		{
			case _geometry_section_has_lightmap_texcoords_bit:
			{
				declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_texcoord);
				long stride = rasterizer_vertex_get_stride_from_declaration(declaration);
				match_assert(THIS_FILE, 2064, stride== sizeof(real_vector2d));
				break;
			}
			case _geometry_section_has_lightmap_incident_radiosity_bit:
			{
				declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed);
				long stride = rasterizer_vertex_get_stride_from_declaration(declaration);
				match_assert(THIS_FILE, 2078, stride== sizeof(real_vector3d));
				break;
			}
			case _geometry_section_has_lightmap_colors_bit:
			{
				declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_color_compressed);
				long stride = rasterizer_vertex_get_stride_from_declaration(declaration);
				match_assert(THIS_FILE, 2091, stride== 4);
				break;
			}
		}

		long vertex_count = geometry->raw_vertices.count;
		rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);

		if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, vertex_count, 0, 0))
		{
			void *data = NULL;
			long expected_buffer_size = 0;

			if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &expected_buffer_size))
			{
				long vertex_index;
				long bytes_written = 0;

				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);

					switch (lighting_flag)
					{
						case _geometry_section_has_lightmap_texcoords_bit:
						{
							real_point2d *texcoord = (real_point2d *)data + vertex_index;

							*texcoord = vertex->primary_lightmap_texcoord;
							bytes_written += sizeof(*texcoord);
							break;
						}
						case _geometry_section_has_lightmap_incident_radiosity_bit:
						{
							real_vector3d *incident_direction = (real_vector3d *)data + vertex_index;

							*incident_direction = vertex->primary_lightmap_incident_direction;
							bytes_written += sizeof(*incident_direction);
							break;
						}
						case _geometry_section_has_lightmap_colors_bit:
						{
							byte *color = (byte *)data + 4 * vertex_index;

							*color++ = (byte)(vertex->primary_lightmap_color[0] * 255.0f);
							*color++ = (byte)(vertex->primary_lightmap_color[1] * 255.0f);
							*color++ = (byte)(vertex->primary_lightmap_color[2] * 255.0f);
							bytes_written += 4;
							break;
						}
					}
				}

				match_assert(THIS_FILE, 2177, bytes_written== expected_buffer_size);
				global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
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

	return success;
}

static bool geometry_postprocess_precompress_raw_vertices(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	bool success = true;

	match_assert(THIS_FILE, 2203, geometry);
	match_assert(THIS_FILE, 2204, section_info);

	if (section_info->compression_info.count > 0)
	{
		geometry_compression_info const *compression_info = TAG_BLOCK_GET_ELEMENT(&section_info->compression_info, 0, geometry_compression_info);

		for (long vertex_index = 0; vertex_index < geometry->raw_vertices.count; vertex_index++)
		{
			geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);

			if (TEST_FLAG(section_info->geometry_compression_flags, _geometry_compression_position_bit))
			{
				match_assert(THIS_FILE, 2217, compression_info->position_bounds.x0<compression_info->position_bounds.x1);
				match_assert(THIS_FILE, 2218, compression_info->position_bounds.y0<compression_info->position_bounds.y1);
				match_assert(THIS_FILE, 2219, compression_info->position_bounds.z0<compression_info->position_bounds.z1);

				vertex->point.position.x = compress_real_to_bounds(vertex->point.position.x, compression_info->position_bounds.x0, compression_info->position_bounds.x1);
				vertex->point.position.y = compress_real_to_bounds(vertex->point.position.y, compression_info->position_bounds.y0, compression_info->position_bounds.y1);
				vertex->point.position.z = compress_real_to_bounds(vertex->point.position.z, compression_info->position_bounds.z0, compression_info->position_bounds.z1);
			}

			if (TEST_FLAG(section_info->geometry_compression_flags, _geometry_compression_texcoord_bit))
			{
				match_assert(THIS_FILE, 2228, compression_info->texcoord_bounds.x0<compression_info->texcoord_bounds.x1);
				match_assert(THIS_FILE, 2229, compression_info->texcoord_bounds.y0<compression_info->texcoord_bounds.y1);

				vertex->texcoord.x = compress_real_to_bounds(vertex->texcoord.x, compression_info->texcoord_bounds.x0, compression_info->texcoord_bounds.x1);
				vertex->texcoord.y = compress_real_to_bounds(vertex->texcoord.y, compression_info->texcoord_bounds.y0, compression_info->texcoord_bounds.y1);
			}
		}
	}

	return success;
}

static bool geometry_postprocess_write_vertex_buffers(long tag_index, geometry_section *geometry, geometry_section_info const *section_info)
{
	bool success = true;

	geometry_postprocess_precompress_raw_vertices(tag_index, geometry, section_info);

	for (long vertex_buffer_index = 0; vertex_buffer_index < NUMBER_OF_GEOMETRY_VERTEX_BUFFERS; vertex_buffer_index++)
	{
		rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);
		long declaration_index = rasterizer_vertex_get_declaration_from_buffer_index(vertex_buffer_index, section_info->geometry_classification_OLD, section_info->geometry_compression_flags, MAX(section_info->opaque_maximum_nodes_per_vertex, section_info->transparent_maximum_nodes_per_vertex), false);
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(declaration_index);

		if (!geometry_is_prebuilt())
		{
			if (geometry_postprocess_create_vertex_buffer(tag_index, vertex_buffer, declaration, geometry->raw_vertices.count, 0, 0))
			{
				geometry_postprocess_write_vertex_buffer(tag_index, geometry, 0, geometry->raw_vertices.count, vertex_buffer);
			}
			else
			{
				success = false;
			}
		}
	}

	return success;
}

static bool geometry_postprocess_create_vertex_buffer(long tag_index, rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long vertex_count, long actual_vertex_offset, long default_vertex_offset)
{
	bool success = true;
	long stride = rasterizer_vertex_get_stride_from_declaration(declaration);

	match_assert(THIS_FILE, 2269, vertex_buffer);
	match_assert(THIS_FILE, 2270, declaration);
	match_assert(THIS_FILE, 2271, vertex_count>=0);

	if (global_vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, vertex_count, actual_vertex_offset * stride, default_vertex_offset * stride, true, NULL, 0, tag_index))
	{
	}
	else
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

	match_assert(THIS_FILE, 2306, geometry);
	match_assert(THIS_FILE, 2307, vertex_count>=0);
	match_assert(THIS_FILE, 2308, vertex_buffer);
	match_assert(THIS_FILE, 2309, vertex_buffer->count>0);
	match_assert(THIS_FILE, 2310, vertex_buffer->hardware_format);

	if (first_vertex_index >= 0 && first_vertex_index + vertex_count <= geometry->raw_vertices.count)
	{
		match_assert(THIS_FILE, 2314, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

		if (global_vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &expected_buffer_size))
		{
			match_assert(THIS_FILE, 2325, data);
			match_assert(THIS_FILE, 2326, expected_buffer_size==vertex_count*vertex_buffer->stride);
			csmemset(data, 0, expected_buffer_size);

			for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
			{
				geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, first_vertex_index + vertex_index, geometry_vertex);
				void const *data_saved = data;
				byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX] = { 0, 0, 0, 255 };
				real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX] = { 0.0f, 0.0f, 0.0f, 255.0f };

				geometry_postprocess_get_point_skinning(tag_index, &vertex->point, 0, node_indices, node_weights);

				switch (rasterizer_vertex_get_type_from_declaration_index(vertex_buffer->type))
				{
				case _rasterizer_vertex_type_rigid:
					*(real_point3d *)data = vertex->point.position;
					data = (real_point3d *)data + 1;
					break;

				case _rasterizer_vertex_type_skinned_1_node:
				case _rasterizer_vertex_type_skinned_1_node_compressed:
					*(real_point3d *)data = vertex->point.position;
					data = (real_point3d *)data + 1;
					*(byte *)data = node_indices[0];
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_skinned_2_nodes:
				case _rasterizer_vertex_type_skinned_2_nodes_compressed:
					*(real_point3d *)data = vertex->point.position;
					data = (real_point3d *)data + 1;
					*(byte *)data = node_indices[0];
					data = (byte *)data + 1;
					*(byte *)data = node_indices[1];
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_skinned_3_nodes:
				case _rasterizer_vertex_type_skinned_3_nodes_compressed:
					*(real_point3d *)data = vertex->point.position;
					data = (real_point3d *)data + 1;
					*(byte *)data = node_indices[0];
					data = (byte *)data + 1;
					*(byte *)data = node_indices[1];
					data = (byte *)data + 1;
					*(byte *)data = node_indices[2];
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[2]);
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_skinned_4_nodes:
				case _rasterizer_vertex_type_skinned_4_nodes_compressed:
					*(real_point3d *)data = vertex->point.position;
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
					*(byte *)data = compress_real_to_int8_clamp(node_weights[3]);
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_skinning_1_node:
					*(byte *)data = node_indices[0];
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_skinning_2_nodes:
					*(byte *)data = node_indices[0];
					data = (byte *)data + 1;
					*(byte *)data = node_indices[1];
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_skinning_3_nodes:
					*(byte *)data = node_indices[0];
					data = (byte *)data + 1;
					*(byte *)data = node_indices[1];
					data = (byte *)data + 1;
					*(byte *)data = node_indices[2];
					data = (byte *)data + 1;
					*(byte *)data = 0;
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[0]);
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[1]);
					data = (byte *)data + 1;
					*(byte *)data = compress_real_to_int8_clamp(node_weights[2]);
					data = (byte *)data + 1;
					*(byte *)data = 0;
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
					*(byte *)data = compress_real_to_int8_clamp(node_weights[3]);
					data = (byte *)data + 1;
					break;

				case _rasterizer_vertex_type_secondary_isq_select:
				case _rasterizer_vertex_type_rigid_dsq_plane:
				case _rasterizer_vertex_type_rigid_dsq_plane_compressed:
				case _rasterizer_vertex_type_skinned_1_node_dsq_plane:
				case _rasterizer_vertex_type_skinned_1_node_dsq_plane_compressed:
					match_vassert(THIS_FILE, 2448, false, "unuspported vertex type for this operation");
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
				case _rasterizer_vertex_type_tangent_space_compressed:
					*(real_vector3d *)data = vertex->normal;
					data = (real_vector3d *)data + 1;
					*(real_vector3d *)data = vertex->binormal;
					data = (real_vector3d *)data + 1;
					*(real_vector3d *)data = vertex->tangent;
					data = (real_vector3d *)data + 1;
					break;

				case _rasterizer_vertex_type_anisotropic_binormal:
				case _rasterizer_vertex_type_anisotropic_binormal_compressed:
					*(real_vector3d *)data = vertex->anisotropic_binormal;
					data = (real_vector3d *)data + 1;
					break;

				case _rasterizer_vertex_type_texcoord_normal:
				case _rasterizer_vertex_type_texcoord_normal_compressed:
					*(real_point2d *)data = vertex->texcoord;
					data = (real_point2d *)data + 1;
					*(real_vector3d *)data = vertex->normal;
					data = (real_vector3d *)data + 1;
					break;

				case _rasterizer_vertex_type_texcoord_tangent_space:
				case _rasterizer_vertex_type_texcoord_tangent_space_compressed:
					*(real_point2d *)data = vertex->texcoord;
					data = (real_point2d *)data + 1;
					*(real_vector3d *)data = vertex->normal;
					data = (real_vector3d *)data + 1;
					*(real_vector3d *)data = vertex->binormal;
					data = (real_vector3d *)data + 1;
					*(real_vector3d *)data = vertex->tangent;
					data = (real_vector3d *)data + 1;
					break;

				default:
					match_unreachable(THIS_FILE, 2484);
					break;
				}

				match_assert(THIS_FILE, 2488, (byte *)data - (byte *)data_saved==vertex_buffer->stride);
			}

			global_vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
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

	return success;
}

static void geometry_postprocess_get_point_skinning(long tag_index, geometry_point const *point, long unused, byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX], real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX])
{
	if (point->adjusted_compound_node_index != NONE)
	{
		csmemset(node_indices, 0, MAXIMUM_NODES_PER_GEOMETRY_VERTEX * sizeof(node_indices[0]));
		csmemset(node_weights, 0, MAXIMUM_NODES_PER_GEOMETRY_VERTEX * sizeof(node_weights[0]));
		node_indices[0] = (byte)point->adjusted_compound_node_index;
		node_weights[0] = 1.0f;
	}
	else
	{
		match_vassert(THIS_FILE, 2540, NUMBEROF(point->node_indices_OLD)==MAXIMUM_NODES_PER_GEOMETRY_VERTEX, "NUMBEROF(point->node_indices_OLD)==MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT");
		match_vassert(THIS_FILE, 2541, NUMBEROF(point->node_indices_NEW)==MAXIMUM_NODES_PER_GEOMETRY_VERTEX, "NUMBEROF(point->node_indices_NEW)==MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT");

		for (long node_num = 0; node_num < MAXIMUM_NODES_PER_GEOMETRY_VERTEX; node_num++)
		{
			long node_index = point->node_indices_NEW[node_num];

			if (node_index == NONE)
			{
				node_index = 0;
				match_assert(THIS_FILE, 2550, point->node_weights[node_num]==0.0f);
			}

			node_indices[node_num] = (byte)node_index;
			node_weights[node_num] = point->node_weights[node_num];
		}
	}

	if (!point->use_new_node_indices)
	{
		match_vassert(THIS_FILE, 2563, NUMBEROF(point->node_indices_OLD)==MAXIMUM_NODES_PER_GEOMETRY_VERTEX, "NUMBEROF(point->node_indices_OLD)==MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT");
		match_vassert(THIS_FILE, 2564, NUMBEROF(point->node_indices_NEW)==MAXIMUM_NODES_PER_GEOMETRY_VERTEX, "NUMBEROF(point->node_indices_NEW)==MAXIMUM_NODE_INDICES_PER_GEOMETRY_POINT");

		for (long node_num = 0; node_num < MAXIMUM_NODES_PER_GEOMETRY_VERTEX; node_num++)
		{
			long node_index = point->node_indices_OLD[node_num];

			if (node_index == NONE)
			{
				node_index = 0;
				match_assert(THIS_FILE, 2573, point->node_weights[node_num]==0.0f);
			}

			node_indices[node_num] = (byte)node_index;
			node_weights[node_num] = point->node_weights[node_num];
		}
	}
}

void geometry_section_move(geometry_section *destination, geometry_section *source)
{
	tag_block_move(&destination->parts, &source->parts);
	tag_block_move(&destination->subparts, &source->subparts);
	tag_block_move(&destination->indices, &source->indices);
	tag_block_move(&destination->visibility_bounds, &source->visibility_bounds);
	tag_block_move(&destination->raw_vertices, &source->raw_vertices);
	reassign_tag_data_and_memory(&destination->visibility_mopp_code, &source->visibility_mopp_code);
	tag_block_move(&destination->mopp_reorder_table, &source->mopp_reorder_table);
	tag_block_move(&destination->vertex_buffers, &source->vertex_buffers);

	destination->index_buffer = NULL;
	if (source->index_buffer)
	{
		destination->index_buffer = new geometry_section_index_buffer;
		destination->index_buffer->part_ranges = new geometry_index_range[source->parts.count];
		destination->index_buffer->subpart_ranges = new geometry_index_range[source->subparts.count];
		csmemcpy(destination->index_buffer->part_ranges, source->index_buffer->part_ranges, source->parts.count * sizeof(geometry_index_range));
		csmemcpy(destination->index_buffer->subpart_ranges, source->index_buffer->subpart_ranges, source->subparts.count * sizeof(geometry_index_range));
		destination->index_buffer->hardware_index_buffer = source->index_buffer->hardware_index_buffer;
	}
}

void geometry_delete(geometry_section *geometry)
{
	for (long vertex_buffer_index = 0; vertex_buffer_index < geometry->vertex_buffers.count; vertex_buffer_index++)
	{
		rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);

		global_vertex_buffer_interface->vertex_buffer_delete(vertex_buffer);
	}

	if (geometry->index_buffer)
	{
		rasterizer_index_buffer_delete(geometry->index_buffer->hardware_index_buffer);
		geometry_section_index_buffer_delete(&geometry->index_buffer);
	}
}

#endif

void geometry_section_index_buffer_new(geometry_section *geometry)
{
	word const *indices;
	long index;

	geometry->index_buffer = new geometry_section_index_buffer;
	geometry->index_buffer->part_ranges = NULL;
	geometry->index_buffer->subpart_ranges = NULL;

	if (geometry->parts.count > 0)
	{
		geometry->index_buffer->part_ranges = new geometry_index_range[geometry->parts.count];
	}
	if (geometry->subparts.count > 0)
	{
		geometry->index_buffer->subpart_ranges = new geometry_index_range[geometry->subparts.count];
	}

	indices = (word const *)tag_block_get_address(&geometry->indices);

	for (index = 0; index < geometry->parts.count; index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, index, geometry_part);
		geometry_index_range *range = &geometry->index_buffer->part_ranges[index];
		long end_index;
		long strip_index;

		range->first_vertex_index = indices[part->indices_start_index];
		range->last_vertex_index = range->first_vertex_index;
		end_index = part->indices_start_index + part->indices_length;
		for (strip_index = part->indices_start_index + 1; strip_index < end_index; strip_index++)
		{
			if (range->last_vertex_index < indices[strip_index])
			{
				range->last_vertex_index = indices[strip_index];
			}
			if (range->first_vertex_index > indices[strip_index])
			{
				range->first_vertex_index = indices[strip_index];
			}
		}
	}

	for (index = 0; index < geometry->subparts.count; index++)
	{
		geometry_subpart const *subpart = TAG_BLOCK_GET_ELEMENT(&geometry->subparts, index, geometry_subpart);
		geometry_index_range *range = &geometry->index_buffer->subpart_ranges[index];
		long end_index;
		long strip_index;

		range->first_vertex_index = indices[subpart->indices_start_index];
		range->last_vertex_index = range->first_vertex_index;
		end_index = subpart->indices_start_index + subpart->indices_length;
		for (strip_index = subpart->indices_start_index + 1; strip_index < end_index; strip_index++)
		{
			if (range->last_vertex_index < indices[strip_index])
			{
				range->last_vertex_index = indices[strip_index];
			}
			if (range->first_vertex_index > indices[strip_index])
			{
				range->first_vertex_index = indices[strip_index];
			}
		}
	}
}

void geometry_section_index_buffer_delete(geometry_section_index_buffer **index_buffer)
{
	if (!*index_buffer)
	{
		return;
	}

	delete[] (*index_buffer)->part_ranges;
	delete[] (*index_buffer)->subpart_ranges;
	delete *index_buffer;
	*index_buffer = NULL;
}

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
		match_unreachable(THIS_FILE, 2934);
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
		match_unreachable(THIS_FILE, 2956);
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
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		result = true;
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
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 3010);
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
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 3033);
		break;
	}

	return result;
}

bool geometry_part_type_is_renderable(long part_type)
{
	return part_type != _geometry_part_type_not_drawn && part_type != _geometry_part_type_lightmap_only;
}

bool geometry_part_type_is_transparent(long part_type)
{
	return !geometry_part_type_is_opaque(part_type);
}

long geometry_material_get_diffuse_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3061, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 3062, shader_postprocess->get_bitmap_property(_shader_bitmap_property_diffuse_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 3066, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

long geometry_material_get_lightmap_alphatest_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3083, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 3084, shader_postprocess->get_bitmap_property(_shader_bitmap_property_lightmap_alphatest_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 3088, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

long geometry_material_get_lightmap_translucent_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3105, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 3106, shader_postprocess->get_bitmap_property(_shader_bitmap_property_lightmap_translucent_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 3110, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

void geometry_material_get_lightmap_translucent_color(geometry_material const *material, real_rgb_color *color)
{
	color->red = color->green = color->blue = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3128, shader_postprocess);

		*color = match_assert_return(THIS_FILE, 3129, shader_postprocess->get_color_property(_shader_color_property_lightmap_translucent_color))->color;
	}
}

real geometry_material_get_lightmap_translucent_alpha(geometry_material const *material)
{
	real translucent_alpha = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3145, shader_postprocess);

		translucent_alpha = match_assert_return(THIS_FILE, 3146, shader_postprocess->get_value_property(_shader_value_property_lightmap_translucent_alpha))->value;
	}

	return translucent_alpha;
}

long geometry_material_get_lightmap_emissive_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3162, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 3163, shader_postprocess->get_bitmap_property(_shader_bitmap_property_lightmap_emissive_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 3167, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

void geometry_material_get_lightmap_emissive_color(geometry_material const *material, real_rgb_color *color)
{
	match_assert(THIS_FILE, 3178, color);

	*color = global_real_argb_white->rgb;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3187, shader_postprocess);

		*color = match_assert_return(THIS_FILE, 3188, shader_postprocess->get_color_property(_shader_color_property_lightmap_emissive_color))->color;
	}
}

real geometry_material_get_lightmap_emissive_power(geometry_material const *material)
{
	real emissive_power = 0.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3204, shader_postprocess);

		emissive_power = match_assert_return(THIS_FILE, 3205, shader_postprocess->get_value_property(_shader_value_property_lightmap_emissive_power))->value;
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_power);

		if (property)
		{
			emissive_power *= property->real_value;
		}
	}

	return emissive_power;
}

real geometry_material_get_lightmap_resolution_scale(geometry_material const *material)
{
	real resolution_scale = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3232, shader_postprocess);

		real shader_resolution_scale = shader_postprocess->get_value_property(_shader_value_property_lightmap_resolution_scale)->value;

		if (shader_resolution_scale != 0.0f)
		{
			resolution_scale *= shader_resolution_scale;
		}
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_resolution);

		if (property)
		{
			resolution_scale *= property->real_value;
		}
	}

	return resolution_scale;
}

real geometry_material_get_lightmap_half_life(geometry_material const *material)
{
	real shader_half_life = 0.0f;
	real material_half_life = 0.0f;
	real half_life;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3268, shader_postprocess);

		shader_half_life = shader_postprocess->get_value_property(_shader_value_property_lightmap_half_life)->value;
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_half_life);

		if (property)
		{
			material_half_life = property->real_value;
		}
	}

	if (shader_half_life == 0.0f && material_half_life == 0.0f)
	{
		half_life = 0.0f;
	}
	else if (shader_half_life == 0.0f)
	{
		half_life = material_half_life;
	}
	else if (material_half_life == 0.0f)
	{
		half_life = shader_half_life;
	}
	else
	{
		half_life = MIN(shader_half_life, material_half_life);
	}

	return half_life;
}

real geometry_material_get_lightmap_diffuse_scale(geometry_material const *material)
{
	real diffuse_scale = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3313, shader_postprocess);

		diffuse_scale = shader_postprocess->get_value_property(_shader_value_property_lightmap_diffuse_scale)->value;

		if (diffuse_scale == 0.0f)
		{
			diffuse_scale = 1.0f;
		}
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_diffuse_scale);

		if (property)
		{
			diffuse_scale *= property->real_value;
		}
	}

	return diffuse_scale;
}

real geometry_material_get_lightmap_foliage_scale(geometry_material const *material)
{
	real foliage_scale = 0.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 3346, shader_postprocess);

		foliage_scale = shader_postprocess->get_value_property(_shader_value_property_lightmap_foliage_scale)->value;
	}

	return foliage_scale;
}

geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type)
{
	geometry_material_property const *result = NULL;

	if (material)
	{
		for (long property_index = 0; property_index < material->properties.count; property_index++)
		{
			geometry_material_property const *property = TAG_BLOCK_GET_ELEMENT(&material->properties, property_index, geometry_material_property);

			if (property->type == property_type)
			{
				result = property;
				break;
			}
		}
	}

	return result;
}

bool geometry_section_has_subpart_mopp(geometry_section *geometry_section)
{
	match_assert(THIS_FILE, 3386, geometry_section);

	return geometry_section->mopp_reorder_table.count > 0;
}

bool geometry_section_has_part_mopp(geometry_section *geometry_section)
{
	match_assert(THIS_FILE, 3393, geometry_section);

	return geometry_section->mopp_reorder_table.count > 2 * geometry_section->subparts.count;
}

word *geometry_section_get_mopp_subpart_order_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 3401, reorder_element_index>=0 && reorder_element_index<geometry_section->subparts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index, word);
}

word *geometry_section_get_mopp_subpart_reorder_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 3409, reorder_element_index>=0 && reorder_element_index<geometry_section->subparts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + geometry_section->subparts.count, word);
}

word *geometry_section_get_mopp_part_order_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 3417, reorder_element_index>=0 && reorder_element_index<geometry_section->parts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + 2 * geometry_section->subparts.count, word);
}

word *geometry_section_get_mopp_part_reorder_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 3426, reorder_element_index>=0 && reorder_element_index<geometry_section->parts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + 2 * geometry_section->subparts.count + geometry_section->parts.count, word);
}
