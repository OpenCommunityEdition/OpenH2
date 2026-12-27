/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "geometry/geometry_definitions_new.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_debug.cpp"

enum
{
#ifdef _XBOX
	RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES = 8192,
#else
	RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES = 131072,
#endif
	MAXIMUM_DEBUG_PRIMITIVES_PER_DRAW = 100,

	NUMBER_OF_VERTICES_PER_LINE = 2,
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3
};

/* ---------- types */

struct debug_vertex
{
	real_point3d point;
	pixel32 color;
};

struct debug_primitive
{
	debug_vertex vertices[NUMBER_OF_VERTICES_PER_TRIANGLE];
	short vertex_count;
	real sort_distance;
	bool opaque;
};

struct debug_primitive_list
{
	long count;
	debug_primitive const *primitives;
};

struct s_debug_data
{
	bool initialized;
	debug_primitive *opaque_triangles;
	long opaque_triangle_count;
	debug_primitive *opaque_lines;
	long opaque_line_count;
	debug_primitive *non_opaque_primitives;
	long non_opaque_primitive_count;
	long primitive_count;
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

/* ---------- prototypes */

static int __cdecl compare_debug_primitives(void const *p1, void const *p2);

/* ---------- globals */

static s_debug_data debug_data;
static bool overflow_warning_given = false;

/* ---------- public code */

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

long rasterizer_debug_new_primitive(long *count)
{
	long index = NONE;

	if (debug_data.initialized)
	{
	}

	if (*count < RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES && debug_data.primitive_count < RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES)
	{
		index = (*count)++;
		debug_data.primitive_count++;
	}
	else if (!overflow_warning_given)
	{
		error(_error_silent, "### WARNING debug geometry buffer overflow");
		overflow_warning_given = true;
	}

	return index;
}

bool rasterizer_debug_initialize(void)
{
	bool success = true;

	debug_data.opaque_triangles = (debug_primitive *)match_malloc(THIS_FILE, 128, RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES * sizeof(*debug_data.opaque_triangles));
	debug_data.opaque_lines = (debug_primitive *)match_malloc(THIS_FILE, 129, RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES * sizeof(*debug_data.opaque_lines));
	debug_data.non_opaque_primitives = (debug_primitive *)match_malloc(THIS_FILE, 130, RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES * sizeof(*debug_data.non_opaque_primitives));

	if (debug_data.opaque_triangles && debug_data.opaque_lines && debug_data.non_opaque_primitives)
	{
		debug_data.initialized = true;
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate debug buffers");
		success = false;
		debug_data.initialized = success;
	}

	return success;
}

void rasterizer_debug_begin(void)
{
	debug_data.opaque_triangle_count = 0;
	debug_data.opaque_line_count = 0;
	debug_data.non_opaque_primitive_count = 0;
	debug_data.primitive_count = 0;
}

void rasterizer_debug_end(void)
{
}

void rasterizer_debug_dispose(void)
{
	if (debug_data.initialized)
	{
		match_assert(THIS_FILE, 169, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 170, debug_data.opaque_lines);
		match_assert(THIS_FILE, 171, debug_data.non_opaque_primitives);

		match_free(THIS_FILE, 173, debug_data.opaque_triangles);
		match_free(THIS_FILE, 174, debug_data.opaque_lines);
		match_free(THIS_FILE, 175, debug_data.non_opaque_primitives);
		debug_data.initialized = false;
	}

	rasterizer_debug_immediate_dispose();
}

void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color)
{
	rasterizer_debug_line_shaded(p0, p1, color, color);
}

void rasterizer_debug_line_shaded(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	if (debug_data.initialized && rasterizer_debug_options.debug_geometry)
	{
		match_assert(THIS_FILE, 206, p0 && p1 && color0 && color1);
		match_assert(THIS_FILE, 207, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 208, debug_data.opaque_lines);
		match_assert(THIS_FILE, 209, debug_data.non_opaque_primitives);

		if (color0->alpha > 0.0f || color1->alpha > 0.0f)
		{
			bool opaque = color0->alpha == 1.0f && color1->alpha == 1.0f;
			long primitive_index = rasterizer_debug_new_primitive(opaque ? &debug_data.opaque_line_count : &debug_data.non_opaque_primitive_count);

			if (primitive_index != NONE)
			{
				debug_primitive *primitive = opaque ? &debug_data.opaque_lines[primitive_index] : &debug_data.non_opaque_primitives[primitive_index];
				real_vector3d v0;
				real_vector3d v1;

				vector_from_points3d(p0, &global_window_parameters.camera.position, &v0);
				vector_from_points3d(p1, &global_window_parameters.camera.position, &v1);
				primitive->vertex_count = NUMBER_OF_VERTICES_PER_LINE;
				primitive->vertices[0].point = *p0;
				primitive->vertices[1].point = *p1;
				primitive->vertices[0].color = real_argb_color_to_pixel32(color0);
				primitive->vertices[1].color = real_argb_color_to_pixel32(color1);
				primitive->sort_distance = MIN(dot_product3d(&v0, &global_window_parameters.camera.forward), dot_product3d(&v1, &global_window_parameters.camera.forward));
				primitive->opaque = opaque;
			}
		}
	}
}

void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color)
{
	rasterizer_debug_triangle_shaded(p0, p1, p2, color, color, color);
}

void rasterizer_debug_triangle_shaded(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2)
{
	if (debug_data.initialized && rasterizer_debug_options.debug_geometry)
	{
		match_assert(THIS_FILE, 264, p0 && p1 && p2 && color0 && color1 && color2);
		match_assert(THIS_FILE, 265, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 266, debug_data.opaque_lines);
		match_assert(THIS_FILE, 267, debug_data.non_opaque_primitives);

		if (color0->alpha > 0.0f || color1->alpha > 0.0f || color2->alpha > 0.0f)
		{
			bool opaque = color0->alpha == 1.0f && color1->alpha == 1.0f && color2->alpha == 1.0f;
			long primitive_index = rasterizer_debug_new_primitive(opaque ? &debug_data.opaque_triangle_count : &debug_data.non_opaque_primitive_count);

			if (primitive_index != NONE)
			{
				debug_primitive *primitive = opaque ? &debug_data.opaque_triangles[primitive_index] : &debug_data.non_opaque_primitives[primitive_index];
				real_vector3d v0;
				real_vector3d v1;
				real_vector3d v2;

				vector_from_points3d(p0, &global_window_parameters.camera.position, &v0);
				vector_from_points3d(p1, &global_window_parameters.camera.position, &v1);
				vector_from_points3d(p2, &global_window_parameters.camera.position, &v2);
				primitive->vertex_count = NUMBER_OF_VERTICES_PER_TRIANGLE;
				primitive->vertices[0].point = *p0;
				primitive->vertices[1].point = *p1;
				primitive->vertices[2].point = *p2;
				primitive->vertices[0].color = real_argb_color_to_pixel32(color0);
				primitive->vertices[1].color = real_argb_color_to_pixel32(color1);
				primitive->vertices[2].color = real_argb_color_to_pixel32(color2);
				primitive->sort_distance = MIN(dot_product3d(&v0, &global_window_parameters.camera.forward), MIN(dot_product3d(&v1, &global_window_parameters.camera.forward), dot_product3d(&v2, &global_window_parameters.camera.forward)));
				primitive->opaque = opaque;
			}
		}
	}
}

void rasterizer_debug_immediate_point(real_point3d const *point, real size, real_rgb_color const *color)
{
	real_point3d point0;
	real_point3d point1;

	size *= 0.5f;

	set_real_point3d(&point0, point->x - size, point->y, point->z);
	set_real_point3d(&point1, point->x + size, point->y, point->z);
	rasterizer_debug_immediate_line(&point0, &point1, color, color);

	set_real_point3d(&point0, point->x, point->y - size, point->z);
	set_real_point3d(&point1, point->x, point->y + size, point->z);
	rasterizer_debug_immediate_line(&point0, &point1, color, color);

	set_real_point3d(&point0, point->x, point->y, point->z - size);
	set_real_point3d(&point1, point->x, point->y, point->z + size);
	rasterizer_debug_immediate_line(&point0, &point1, color, color);
}

void rasterizer_debug_immediate_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_rgb_color const *color)
{
	real_point3d end_point;

	point_from_line3d(point, vector, scale, &end_point);
	rasterizer_debug_immediate_line(point, &end_point, color, color);
}

static int __cdecl compare_debug_primitives(void const *p1, void const *p2)
{
	debug_primitive const *primitive1 = (debug_primitive const *)p1;
	debug_primitive const *primitive2 = (debug_primitive const *)p2;
	long result = 0;

	if (!primitive1->opaque && !primitive2->opaque)
	{
		if (primitive1->sort_distance > primitive2->sort_distance)
		{
			result = 1;
		}

		if (primitive1->sort_distance < primitive2->sort_distance)
		{
			result = -1;
		}
	}
	else
	{
		if (primitive1->opaque)
		{
			result -= primitive1->vertex_count;
		}

		if (primitive2->opaque)
		{
			result += primitive2->vertex_count;
		}
	}

	return result;
}

bool rasterizer_debug_copy_vertices(void *data, unsigned long size, void *context)
{
	debug_primitive_list const *geometry_data = (debug_primitive_list const *)context;
	debug_vertex *vertices = (debug_vertex *)data;
	long primitive_index;

	for (primitive_index = 0; primitive_index < geometry_data->count; primitive_index++)
	{
		debug_primitive const *primitive = &geometry_data->primitives[primitive_index];

		csmemcpy(vertices, primitive->vertices, primitive->vertex_count * sizeof(debug_vertex));
		vertices += primitive->vertex_count;
	}

	return true;
}

void rasterizer_debug_draw(void)
{
	bool success = true;

	if (debug_data.initialized && debug_data.primitive_count > 0 && rasterizer_debug_options.debug_geometry)
	{
		long primitive_index;

		match_assert(THIS_FILE, 417, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 418, debug_data.opaque_lines);
		match_assert(THIS_FILE, 419, debug_data.non_opaque_primitives);
		match_assert(THIS_FILE, 420, debug_data.opaque_triangle_count <=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);
		match_assert(THIS_FILE, 421, debug_data.opaque_line_count <=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);
		match_assert(THIS_FILE, 422, debug_data.non_opaque_primitive_count<=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);
		match_assert(THIS_FILE, 423, debug_data.primitive_count <=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);

		qsort(debug_data.non_opaque_primitives, debug_data.non_opaque_primitive_count, sizeof(*debug_data.non_opaque_primitives), compare_debug_primitives);

		rasterizer_profile_lock_begin(_rasterizer_lock_debug);

		if (success && debug_data.opaque_triangle_count > 0)
		{
			long first_primitive_index = 0;
			long primitives_remaining = debug_data.opaque_triangle_count;

			rasterizer_debug_drawing_begin(true, 0);
			while (primitives_remaining > 0)
			{
				long primitive_count = MIN(primitives_remaining, MAXIMUM_DEBUG_PRIMITIVES_PER_DRAW);
				debug_primitive_list list;

				list.count = primitive_count;
				list.primitives = &debug_data.opaque_triangles[first_primitive_index];
				rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_immediate, _rasterizer_dynamic_geometry_usage_raw_primitives, _rasterizer_dynamic_geometry_primitive_type_triangle_list, _rasterizer_vertex_declaration_debug, sizeof(debug_vertex), NUMBER_OF_VERTICES_PER_TRIANGLE * primitive_count, rasterizer_debug_copy_vertices, 0, NULL, &list);
				first_primitive_index += primitive_count;
				primitives_remaining -= primitive_count;
			}
			rasterizer_debug_drawing_end();
		}

		if (success && debug_data.opaque_line_count > 0)
		{
			long first_primitive_index = 0;
			long primitives_remaining = debug_data.opaque_line_count;
			s_system_memory_information memory_usage;

			system_memory_information_get(&memory_usage);
			rasterizer_debug_drawing_begin(true, 0);
			while (primitives_remaining > 0)
			{
				long primitive_count = MIN(primitives_remaining, MAXIMUM_DEBUG_PRIMITIVES_PER_DRAW);
				debug_primitive_list list;

				list.count = primitive_count;
				list.primitives = &debug_data.opaque_lines[first_primitive_index];
				rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_immediate, _rasterizer_dynamic_geometry_usage_raw_primitives, _rasterizer_dynamic_geometry_primitive_type_line_list, _rasterizer_vertex_declaration_debug, sizeof(debug_vertex), NUMBER_OF_VERTICES_PER_LINE * primitive_count, rasterizer_debug_copy_vertices, 0, NULL, &list);
				first_primitive_index += primitive_count;
				primitives_remaining -= primitive_count;
			}
			rasterizer_debug_drawing_end();
		}

		if (debug_data.non_opaque_primitive_count > 0)
		{
			rasterizer_debug_drawing_begin(false, 0);
			for (primitive_index = 0; success && primitive_index < debug_data.non_opaque_primitive_count; primitive_index++)
			{
				debug_primitive *primitive = &debug_data.non_opaque_primitives[primitive_index];
				debug_primitive_list list;

				list.count = 1;
				list.primitives = primitive;
				rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_immediate, _rasterizer_dynamic_geometry_usage_raw_primitives, primitive->vertex_count == NUMBER_OF_VERTICES_PER_TRIANGLE ? _rasterizer_dynamic_geometry_primitive_type_triangle_list : _rasterizer_dynamic_geometry_primitive_type_line_list, _rasterizer_vertex_declaration_debug, sizeof(debug_vertex), primitive->vertex_count, rasterizer_debug_copy_vertices, 0, NULL, &list);
			}
			rasterizer_debug_drawing_end();
		}

		rasterizer_profile_lock_end();
	}
}

bool rasterizer_debug_get_cluster_vertex_position(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_point3d *position)
{
	bool success = false;
	real_point3d const *vertices;

	match_assert(THIS_FILE, 541, position);
	match_assert(THIS_FILE, 542, cluster);
	match_assert(THIS_FILE, 543, cluster_data);

	vertices = (real_point3d const *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].base_address;
	if (vertices && vertex_index >= 0 && vertex_index < cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].count)
	{
		*position = vertices[vertex_index];
		success = true;
	}

	return success;
}

bool rasterizer_debug_get_cluster_vertex_normal(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_vector3d *normal)
{
	bool success = false;
	rasterizer_vertex_buffer const *vb;

	match_assert(THIS_FILE, 566, normal);
	match_assert(THIS_FILE, 567, cluster);
	match_assert(THIS_FILE, 568, cluster_data);

	vb = &cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space];
	if (vb->declaration_index == _rasterizer_vertex_declaration_tangent_space)
	{
		vertex_tangent_space_uncompressed const *vertices = (vertex_tangent_space_uncompressed const *)vb->base_address;

		if (vertices && vertex_index >= 0 && vertex_index < vb->count)
		{
			*normal = vertices[vertex_index].normal;
			success = true;
		}
	}
	else if (vb->declaration_index == _rasterizer_vertex_declaration_tangent_space_compressed)
	{
		vertex_tangent_space_compressed const *vertices = (vertex_tangent_space_compressed const *)vb->base_address;

		if (vertices && vertex_index >= 0 && vertex_index < vb->count)
		{
			uncompress_int32_to_real_vector3d(vertices[vertex_index].normal, normal);
			success = true;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 595, false, "### FATAL ERROR rasterizer_debug_get_cluster_vertex_normal: tangent space vertex buffer has unknown vertex type");
	}

	return success;
}

bool rasterizer_debug_get_cluster_texture_coordinate(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord)
{
	bool success = false;
	rasterizer_vertex_buffer const *vb;

	match_assert(THIS_FILE, 610, texcoord);
	match_assert(THIS_FILE, 611, cluster);
	match_assert(THIS_FILE, 612, cluster_data);

	vb = &cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord];
	if (vb->declaration_index == _rasterizer_vertex_declaration_texcoord)
	{
		real_point2d const *texcoords = (real_point2d const *)vb->base_address;

		if (texcoords && vertex_index >= 0 && vertex_index < vb->count)
		{
			*texcoord = texcoords[vertex_index];
			success = true;
		}
	}
	else if (vb->declaration_index == _rasterizer_vertex_declaration_texcoord_compressed)
	{
		vertex_texcoord_compressed const *texcoords = (vertex_texcoord_compressed const *)vb->base_address;

		if (texcoords && vertex_index >= 0 && vertex_index < vb->count)
		{
			texcoord->x = uncompress_int16_to_real(texcoords[vertex_index].x);
			texcoord->y = uncompress_int16_to_real(texcoords[vertex_index].y);
			success = true;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 640, false, "### FATAL ERROR rasterizer_debug_get_cluster_texture_coordinate: texcoord vertex buffer has unknown vertex type");
	}

	return success;
}

bool rasterizer_debug_get_cluster_lightmap_texture_coordinate(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord)
{
	bool success = false;
	real_point2d const *texcoords;

	match_assert(THIS_FILE, 655, texcoord);
	match_assert(THIS_FILE, 656, cluster);
	match_assert(THIS_FILE, 657, cluster_data);

	texcoords = (real_point2d const *)cluster_data->geometry.lightmap_texcoord_vertex_buffer.base_address;
	if (texcoords && vertex_index >= 0 && vertex_index < cluster_data->geometry.lightmap_texcoord_vertex_buffer.count)
	{
		*texcoord = texcoords[vertex_index];
		success = true;
	}

	return success;
}

bool rasterizer_debug_get_cluster_incident_radiosity(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, long *incident_radiosity)
{
	bool success = false;
	long const *incident_radiosities;

	match_assert(THIS_FILE, 680, incident_radiosity);
	match_assert(THIS_FILE, 681, cluster);
	match_assert(THIS_FILE, 682, cluster_data);

	incident_radiosities = (long const *)cluster_data->geometry.incident_radiosity_vertex_buffer.base_address;
	if (incident_radiosities && vertex_index >= 0 && vertex_index < cluster_data->geometry.incident_radiosity_vertex_buffer.count)
	{
		*incident_radiosity = incident_radiosities[vertex_index];
		success = true;
	}

	return success;
}

bool rasterizer_debug_get_cluster_fake_direct_illumination(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, unsigned long *fake_direct_color)
{
	bool success = false;
	unsigned long const *illuminations;

	match_assert(THIS_FILE, 705, fake_direct_color);
	match_assert(THIS_FILE, 706, cluster);
	match_assert(THIS_FILE, 707, cluster_data);

	illuminations = (unsigned long const *)cluster_data->geometry.fake_direct_illumination_vertex_buffer.base_address;
	if (illuminations && vertex_index >= 0 && vertex_index < cluster_data->geometry.fake_direct_illumination_vertex_buffer.count)
	{
		*fake_direct_color = illuminations[vertex_index];
		success = true;
	}

	return success;
}
