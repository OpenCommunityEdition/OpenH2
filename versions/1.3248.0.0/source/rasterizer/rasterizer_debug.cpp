#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_debug.cpp"

#define SCALE_AND_OFFSET(value, scale, offset) ((value) * (scale) + (offset))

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

void rasterizer_f6(real f0, real f1, real f2, real f3, real f4, real f5)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
	rasterizer_debug_options.f2 = f2;
	rasterizer_debug_options.f3 = f3;
	rasterizer_debug_options.f4 = f4;
	rasterizer_debug_options.f5 = f5;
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

void rasterizer_debug_point(real_point3d const *point, real size, real_argb_color const *color)
{
	real_point3d p0;
	real_point3d p1;

	size *= 0.5f;

	set_real_point3d(&p0, point->x - size, point->y, point->z);
	set_real_point3d(&p1, point->x + size, point->y, point->z);
	rasterizer_debug_line(&p0, &p1, color, color);

	set_real_point3d(&p0, point->x, point->y - size, point->z);
	set_real_point3d(&p1, point->x, point->y + size, point->z);
	rasterizer_debug_line(&p0, &p1, color, color);

	set_real_point3d(&p0, point->x, point->y, point->z - size);
	set_real_point3d(&p1, point->x, point->y, point->z + size);
	rasterizer_debug_line(&p0, &p1, color, color);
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

/* four commands of the console */

/* does nothing in 2007 */
void rasterizer_hud_ten_foot(short ten_foot)
{
	rasterizer_globals_unused(ten_foot, NONE);
}

void rasterizer_blur(short blur)
{
	rasterizer_set_bloom_quality(blur);
}

void rasterizer_test_screen_supablur_set(real parameter0, real parameter1, real parameter2, real parameter3, real parameter4)
{
	rasterizer_debug_options.test_screen_supablur_parameter0 = parameter0;
	rasterizer_debug_options.test_screen_supablur_parameter1 = parameter1;
	rasterizer_debug_options.test_screen_supablur_parameter2 = parameter2;
	rasterizer_debug_options.test_screen_supablur_parameter3 = parameter3;
	rasterizer_debug_options.test_screen_supablur_parameter4 = parameter4;
}

void rasterizer_f5(real f0, real f1, real f2, real f3, real f4)
{
	rasterizer_debug_options.f0 = f0;
	rasterizer_debug_options.f1 = f1;
	rasterizer_debug_options.f2 = f2;
	rasterizer_debug_options.f3 = f3;
	rasterizer_debug_options.f4 = f4;
}

void rasterizer_solid_model_color(real red, real green, real blue, real alpha)
{
	rasterizer_debug_options.solid_model_color.red = PIN(red, 0.0f, 1.0f);
	rasterizer_debug_options.solid_model_color.green = PIN(green, 0.0f, 1.0f);
	rasterizer_debug_options.solid_model_color.blue = PIN(blue, 0.0f, 1.0f);
	rasterizer_debug_options.solid_model_color.alpha = PIN(alpha, 0.0f, 1.0f);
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

void rasterizer_debug_string_get(char *buffer, long buffer_size)
{
	csstrnzcpy(buffer, rasterizer_debug_string_globals.string, buffer_size);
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
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 290, bitmap_group)->bitmaps, 0, bitmap_data);

		if (strstr(tag_name, name))
		{
			console_printf("%s", tag_name);
			rasterizer_debug_options.debug_bitmap = bitmap;
			break;
		}
	}
}

void rasterizer_debug_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_argb_color const *color)
{
	real_point3d q;

	point_from_line3d(point, vector, scale, &q);
	rasterizer_debug_line(point, &q, color, color);
}
