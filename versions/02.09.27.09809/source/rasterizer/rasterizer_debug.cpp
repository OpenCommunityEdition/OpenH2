/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "geometry/geometry_definitions_new.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_debug.cpp"

#define SCALE_AND_OFFSET(value, scale, offset) (offset) + (scale) * (value)

enum
{
	_cluster_vertex_buffer_position = 0,
	_cluster_vertex_buffer_texcoord,
	_cluster_vertex_buffer_tangent_space
};

enum
{
	k_rasterizer_debug_string_size = 512,
	k_vertex_type_error_interval_milliseconds = 5000
};

/* ---------- types */

struct vertex_position_compressed
{
	short x;
	short y;
	short z;
};

struct vertex_position_node_uncompressed
{
	real_point3d position;
	byte node_index;
};

struct vertex_position_node_compressed
{
	short x;
	short y;
	short z;
	byte node_index;
};

struct vertex_texcoord_compressed
{
	short x;
	short y;
};

struct vertex_tangent_space_uncompressed
{
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
};

struct vertex_tangent_space_compressed
{
	unsigned long normal;
	unsigned long binormal;
	unsigned long tangent;
};

struct s_rasterizer_debug_string_globals
{
	char string[k_rasterizer_debug_string_size];
};

/* ---------- prototypes */

void rasterizer_debug_point(real_point3d const *point, real size, real_argb_color const *color);
void rasterizer_debug_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_argb_color const *color);
bool rasterizer_debug_get_cluster_vertex_normal(structure_cluster_data const *cluster_data, long vertex_index, real_vector3d *normal);
bool rasterizer_debug_get_cluster_tangent_space(structure_cluster_data const *cluster_data, long vertex_index, real_vector3d *tangent, real_vector3d *binormal, real_vector3d *normal);
bool rasterizer_debug_get_cluster_texture_coordinate(structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord);
bool rasterizer_debug_get_cluster_lightmap_texture_coordinate(structure_lightmap_section const *lightmap_section, structure_lightmap_section_data const *lightmap_section_data, long vertex_index, real_point2d *texcoord);
bool rasterizer_debug_get_cluster_incident_radiosity(structure_lightmap_section const *lightmap_section, long vertex_index, long *incident_radiosity);

/* ---------- globals */

s_rasterizer_debug_string_globals rasterizer_debug_string_globals;

/* ---------- public code */

void rasterizer_test_screen_set(long screen, real parameter0, real parameter1)
{
	rasterizer_debug_options.test_screen = screen;
	rasterizer_debug_options.test_screen_parameter0 = parameter0;
	rasterizer_debug_options.test_screen_parameter1 = parameter1;
}

void rasterizer_test_screen_supablur_set(real parameter0, real parameter1, real parameter2, real parameter3, real parameter4)
{
	rasterizer_debug_options.test_screen_supablur_parameter0 = parameter0;
	rasterizer_debug_options.test_screen_supablur_parameter1 = parameter1;
	rasterizer_debug_options.test_screen_supablur_parameter2 = parameter2;
	rasterizer_debug_options.test_screen_supablur_parameter3 = parameter3;
	rasterizer_debug_options.test_screen_supablur_parameter4 = parameter4;
}

void rasterizer_test_screen_off(void)
{
	rasterizer_debug_options.test_screen = 0;
	rasterizer_debug_options.test_screen_parameter0 = 0.0f;
	rasterizer_debug_options.test_screen_parameter1 = 0.0f;
	rasterizer_debug_options.test_screen_supablur_parameter0 = 0.0f;
	rasterizer_debug_options.test_screen_supablur_parameter1 = 0.0f;
	rasterizer_debug_options.test_screen_supablur_parameter2 = 0.0f;
	rasterizer_debug_options.test_screen_supablur_parameter3 = 0.0f;
	rasterizer_debug_options.test_screen_supablur_parameter4 = 0.0f;
}

void rasterizer_f2(real f0, real f1)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
}

void rasterizer_f3(real f0, real f1, real f2)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
	rasterizer_debug_options.f2 = f2;
}

void rasterizer_f4(real f0, real f1, real f2, real f3)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
	rasterizer_debug_options.f2 = f2;
	rasterizer_debug_options.f3 = f3;
}

void rasterizer_f5(real f0, real f1, real f2, real f3, real f4)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
	rasterizer_debug_options.f2 = f2;
	rasterizer_debug_options.f3 = f3;
	rasterizer_debug_options.f4 = f4;
}

void rasterizer_f6(real f0, real f1, real f2, real f3, real f4, real f5)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
	rasterizer_debug_options.f2 = f2;
	rasterizer_debug_options.f3 = f3;
	rasterizer_debug_options.f4 = f4;
	rasterizer_debug_options.f5 = f5;
}

void rasterizer_solid_model_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_model_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_model_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_model_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_model_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_structure_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_structure_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_color.alpha = PIN(alpha, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_structure_instanced_geometry_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_structure_instanced_geometry_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_structure_instanced_geometry_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_sky_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_sky_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_sky_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_sky_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_sky_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_decorator_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_decorator_model_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_model_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_model_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_model_color.alpha = PIN(alpha, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.alpha = PIN(alpha, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_decorator_model_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_decorator_model_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_model_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_model_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_model_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_decorator_decal_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_decorator_decal_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_decal_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_solid_decorator_sprite_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_decorator_sprite_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_decorator_sprite_color.alpha = PIN(alpha, 0.0f, 1.0f);
}

void rasterizer_debug_display_bitmap(char const *name)
{
	tag_iterator iterator;
	long tag_index = NONE;

	rasterizer_debug_options.debug_bitmap = NULL;
	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		bitmap_group *bitmap_group = (::bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);
		char const *tag_name = tag_get_name(tag_index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);

		if (strstr(tag_name, name))
		{
			console_printf("%s", tag_name);
			rasterizer_debug_options.debug_bitmap = bitmap;
			break;
		}
	}
}

void rasterizer_debug_point(real_point3d const *point, real size, real_argb_color const *color)
{
	real_point3d point0;
	real_point3d point1;

	size *= 0.5f;

	set_real_point3d(&point0, point->x - size, point->y, point->z);
	set_real_point3d(&point1, point->x + size, point->y, point->z);
	rasterizer_debug_line(&point0, &point1, color, color);

	set_real_point3d(&point0, point->x, point->y - size, point->z);
	set_real_point3d(&point1, point->x, point->y + size, point->z);
	rasterizer_debug_line(&point0, &point1, color, color);

	set_real_point3d(&point0, point->x, point->y, point->z - size);
	set_real_point3d(&point1, point->x, point->y, point->z + size);
	rasterizer_debug_line(&point0, &point1, color, color);
}

void rasterizer_debug_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_argb_color const *color)
{
	real_point3d end_point;

	point_from_line3d(point, vector, scale, &end_point);
	rasterizer_debug_line(point, &end_point, color, color);
}

void rasterizer_get_geometry_section_vertex(geometry_section const *section, geometry_compression_info const *info, long vertex_buffer_position_index, real_point3d *point, long *node_index)
{
	rasterizer_vertex_buffer const *vb;

	match_assert(THIS_FILE, 351, section && point);

	vb = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 0, rasterizer_vertex_buffer const);
	match_assert(THIS_FILE, 355, vertex_buffer_position_index>=0 && vertex_buffer_position_index<vb->count);

	switch (vb->type)
	{
	case _rasterizer_vertex_declaration_rigid:
	{
		real_point3d const *positions = (real_point3d const *)((char *)vb->base_address + vb->default_vertex_offset_bytes);

		*point = positions[vertex_buffer_position_index];
		if (node_index)
		{
			*node_index = 0;
		}
		break;
	}
	case _rasterizer_vertex_declaration_rigid_compressed:
	{
		vertex_position_compressed const *positions = (vertex_position_compressed const *)((char *)vb->base_address + vb->default_vertex_offset_bytes);
		real_vector3d extent;
		real_point3d result;

		match_assert(THIS_FILE, 372, info);

		extent.i = info->position_bounds.x1 - info->position_bounds.x0;
		extent.j = info->position_bounds.y1 - info->position_bounds.y0;
		extent.k = info->position_bounds.z1 - info->position_bounds.z0;
		result.x = SCALE_AND_OFFSET(((uncompress_int16_to_real(positions[vertex_buffer_position_index].x) * 0.5f) + 0.5f), extent.i, info->position_bounds.x0);
		result.y = SCALE_AND_OFFSET(((uncompress_int16_to_real(positions[vertex_buffer_position_index].y) * 0.5f) + 0.5f), extent.j, info->position_bounds.y0);
		result.z = SCALE_AND_OFFSET(((uncompress_int16_to_real(positions[vertex_buffer_position_index].z) * 0.5f) + 0.5f), extent.k, info->position_bounds.z0);
		*point = result;
		if (node_index)
		{
			*node_index = 0;
		}
		break;
	}
	case _rasterizer_vertex_declaration_skinned_1_node:
	{
		vertex_position_node_uncompressed const *positions = (vertex_position_node_uncompressed const *)((char *)vb->base_address + vb->default_vertex_offset_bytes);

		*point = positions[vertex_buffer_position_index].position;
		if (node_index)
		{
			*node_index = positions[vertex_buffer_position_index].node_index;
		}
		break;
	}
	case _rasterizer_vertex_declaration_skinned_1_node_compressed:
	{
		vertex_position_node_compressed const *positions = (vertex_position_node_compressed const *)((char *)vb->base_address + vb->default_vertex_offset_bytes);
		real_vector3d offset;
		real_point3d compressed_triangle_point;

		match_assert(THIS_FILE, 401, info);

		offset.i = info->position_bounds.x1 - info->position_bounds.x0;
		offset.j = info->position_bounds.y1 - info->position_bounds.y0;
		offset.k = info->position_bounds.z1 - info->position_bounds.z0;
		compressed_triangle_point.x = SCALE_AND_OFFSET(((uncompress_int16_to_real(positions[vertex_buffer_position_index].x) * 0.5f) + 0.5f), offset.i, info->position_bounds.x0);
		compressed_triangle_point.y = SCALE_AND_OFFSET(((uncompress_int16_to_real(positions[vertex_buffer_position_index].y) * 0.5f) + 0.5f), offset.j, info->position_bounds.y0);
		compressed_triangle_point.z = SCALE_AND_OFFSET(((uncompress_int16_to_real(positions[vertex_buffer_position_index].z) * 0.5f) + 0.5f), offset.k, info->position_bounds.z0);
		*point = compressed_triangle_point;
		if (node_index)
		{
			*node_index = positions[vertex_buffer_position_index].node_index;
		}
		break;
	}
	default:
	{
#ifdef DEBUG
		static unsigned long last_error_time = 0;

		if (system_milliseconds() - last_error_time > k_vertex_type_error_interval_milliseconds)
		{
			last_error_time = system_milliseconds();
			error(_error_silent, "rasterizer_get_geometry_section_vertex() don't know how to handle vertices of type %d", vb->type);
		}
#endif
		*point = *global_origin3d;
		if (node_index)
		{
			*node_index = 0;
		}
		break;
	}
	}
}

bool rasterizer_debug_get_cluster_vertex_position(structure_cluster_data const *cluster_data, long vertex_index, real_point3d *position)
{
	/* an original bug: not initialized; without vertices, or with a bad index, the function returns garbage */
	bool success;
	rasterizer_vertex_buffer const *buffer = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.vertex_buffers, _cluster_vertex_buffer_position, rasterizer_vertex_buffer const);
	real_point3d const *vertices;

	if ((vertices = (real_point3d const *)((char *)buffer->base_address + buffer->default_vertex_offset_bytes)) != NULL && vertex_index >= 0 && vertex_index < buffer->count)
	{
		*position = vertices[vertex_index];
		match_assert_valid_real_point3d(THIS_FILE, 449, position);
		success = true;
	}

	return success;
}

bool rasterizer_debug_get_cluster_vertex_normal(structure_cluster_data const *cluster_data, long vertex_index, real_vector3d *normal)
{
	bool success = false;
	rasterizer_vertex_buffer const *vb;

	match_assert(THIS_FILE, 464, normal);
	match_assert(THIS_FILE, 465, cluster_data);

	vb = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.vertex_buffers, _cluster_vertex_buffer_tangent_space, rasterizer_vertex_buffer const);
	if (vb->type == _rasterizer_vertex_declaration_tangent_space)
	{
		vertex_tangent_space_uncompressed const *vertices = (vertex_tangent_space_uncompressed const *)vb->base_address;

		if (vertices && vertex_index >= 0 && vertex_index < vb->count)
		{
			*normal = vertices[vertex_index].normal;
			match_assert_valid_real_vector3d(THIS_FILE, 477, normal);
			success = true;
		}
	}
	else if (vb->type == _rasterizer_vertex_declaration_tangent_space_compressed)
	{
		vertex_tangent_space_compressed const *vertices = (vertex_tangent_space_compressed const *)vb->base_address;

		if (vertices && vertex_index >= 0 && vertex_index < vb->count)
		{
			uncompress_int32_to_real_vector3d(vertices[vertex_index].normal, normal);
			match_assert_valid_real_vector3d(THIS_FILE, 488, normal);
			success = true;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 494, false, "### FATAL ERROR rasterizer_debug_get_cluster_vertex_normal: tangent space vertex buffer has unknown vertex type");
	}

	return success;
}

bool rasterizer_debug_get_cluster_tangent_space(structure_cluster_data const *cluster_data, long vertex_index, real_vector3d *tangent, real_vector3d *binormal, real_vector3d *normal)
{
	bool success = false;
	rasterizer_vertex_buffer const *vb;

	match_assert(THIS_FILE, 510, tangent);
	match_assert(THIS_FILE, 511, binormal);
	match_assert(THIS_FILE, 512, normal);
	match_assert(THIS_FILE, 513, cluster_data);

	vb = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.vertex_buffers, _cluster_vertex_buffer_tangent_space, rasterizer_vertex_buffer const);
	if (vb->type == _rasterizer_vertex_declaration_tangent_space)
	{
		vertex_tangent_space_uncompressed const *vertices = (vertex_tangent_space_uncompressed const *)vb->base_address;

		if (vertices && vertex_index >= 0 && vertex_index < vb->count)
		{
			*tangent = vertices[vertex_index].tangent;
			*binormal = vertices[vertex_index].binormal;
			*normal = vertices[vertex_index].normal;
			match_assert_valid_real_vector3d(THIS_FILE, 527, tangent);
			match_assert_valid_real_vector3d(THIS_FILE, 528, binormal);
			match_assert_valid_real_vector3d(THIS_FILE, 529, normal);
			success = true;
		}
	}
	else if (vb->type == _rasterizer_vertex_declaration_tangent_space_compressed)
	{
		vertex_tangent_space_compressed const *vertices = (vertex_tangent_space_compressed const *)vb->base_address;

		if (vertices && vertex_index >= 0 && vertex_index < vb->count)
		{
			uncompress_int32_to_real_vector3d(vertices[vertex_index].tangent, tangent);
			uncompress_int32_to_real_vector3d(vertices[vertex_index].binormal, binormal);
			uncompress_int32_to_real_vector3d(vertices[vertex_index].normal, normal);
			match_assert_valid_real_vector3d(THIS_FILE, 542, tangent);
			match_assert_valid_real_vector3d(THIS_FILE, 543, binormal);
			match_assert_valid_real_vector3d(THIS_FILE, 544, normal);
			success = true;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 550, false, "### FATAL ERROR rasterizer_debug_get_cluster_texture_coordinate: texcoord vertex buffer has unknown vertex type");
	}

	return success;
}

bool rasterizer_debug_get_cluster_texture_coordinate(structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord)
{
	bool success = false;
	rasterizer_vertex_buffer const *vb;

	match_assert(THIS_FILE, 564, texcoord);
	match_assert(THIS_FILE, 565, cluster_data);

	vb = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.vertex_buffers, _cluster_vertex_buffer_texcoord, rasterizer_vertex_buffer const);
	if (vb->type == _rasterizer_vertex_declaration_texcoord)
	{
		real_point2d const *texcoords = (real_point2d const *)vb->base_address;

		if (texcoords && vertex_index >= 0 && vertex_index < vb->count)
		{
			*texcoord = texcoords[vertex_index];
			match_assert_valid_real_point2d(THIS_FILE, 577, texcoord);
			success = true;
		}
	}
	else if (vb->type == _rasterizer_vertex_declaration_texcoord_compressed)
	{
		vertex_texcoord_compressed const *texcoords = (vertex_texcoord_compressed const *)vb->base_address;

		if (texcoords && vertex_index >= 0 && vertex_index < vb->count)
		{
			texcoord->x = uncompress_int16_to_real(texcoords[vertex_index].x);
			texcoord->y = uncompress_int16_to_real(texcoords[vertex_index].y);
			match_assert_valid_real_point2d(THIS_FILE, 589, texcoord);
			success = true;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 595, false, "### FATAL ERROR rasterizer_debug_get_cluster_texture_coordinate: texcoord vertex buffer has unknown vertex type");
	}

	return success;
}

bool rasterizer_debug_get_cluster_lightmap_texture_coordinate(structure_lightmap_section const *lightmap_section, structure_lightmap_section_data const *lightmap_section_data, long vertex_index, real_point2d *texcoord)
{
	bool success = false;
	real_point2d const *texcoords;

	match_assert(THIS_FILE, 610, texcoord);
	match_assert(THIS_FILE, 611, lightmap_section);
	match_assert(THIS_FILE, 612, lightmap_section_data);

	texcoords = (real_point2d const *)lightmap_section_data->texcoord_vertex_buffer.base_address;
	if (texcoords && vertex_index >= 0 && vertex_index < lightmap_section_data->texcoord_vertex_buffer.count)
	{
		*texcoord = texcoords[vertex_index];
		match_assert_valid_real_point2d(THIS_FILE, 620, texcoord);
		success = true;
	}

	return success;
}

bool rasterizer_debug_get_cluster_incident_radiosity(structure_lightmap_section const *lightmap_section, long vertex_index, long *incident_radiosity)
{
	bool success = false;
	structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_section);
	long const *incident_radiosities;

	match_assert(THIS_FILE, 636, incident_radiosity);
	match_assert(THIS_FILE, 637, lightmap_section);
	match_assert(THIS_FILE, 638, lightmap_section_data);

	incident_radiosities = (long const *)lightmap_section_data->incident_radiosity_vertex_buffer.base_address;
	if (incident_radiosities && vertex_index >= 0 && vertex_index < lightmap_section_data->incident_radiosity_vertex_buffer.count)
	{
		*incident_radiosity = incident_radiosities[vertex_index];
		success = true;
	}

	return success;
}

void rasterizer_debug_string_reset(void)
{
	csmemset(&rasterizer_debug_string_globals, 0, sizeof(rasterizer_debug_string_globals));
}

void rasterizer_debug_string_append(char const *string)
{
	if (!strstr(rasterizer_debug_string_globals.string, string))
	{
		if (rasterizer_debug_string_globals.string[0])
		{
			csstrnzcat(rasterizer_debug_string_globals.string, "|n", sizeof(rasterizer_debug_string_globals.string));
		}
		csstrnzcat(rasterizer_debug_string_globals.string, string, sizeof(rasterizer_debug_string_globals.string));
	}
}

void rasterizer_debug_string_get(char *buffer, long buffer_size)
{
	csstrnzcpy(buffer, rasterizer_debug_string_globals.string, buffer_size);
}
