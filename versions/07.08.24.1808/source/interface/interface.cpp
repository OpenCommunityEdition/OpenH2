/*
INTERFACE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#include "input/controllers.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/interface.h"
#include "interface/user_interface.h"
#include "interface/user_interface_objectives.h"
#include "main/console.h"
#include "main/main_screenshot.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shell/shell.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include "cseries/system_headers.h"
#include "ime/ime_interface.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\interface.cpp"

#define COLOR_TABLE_DEFINITION_TAG 'colo'

/* ---------- types */

struct color_table_color
{
	char name[32];
	real_argb_color real_color;
};

struct color_table
{
	tag_block colors; /* color_table_color */
};

/* ---------- prototypes */

static void interface_splitscreen_render(void);
real_argb_color *interface_get_real_argb_color(short interface_color_table_index, short color_index, real_argb_color *color);

/* ---------- globals */

/* the name is ours */
static c_ime_interface *ime_interface;

/* ---------- code */

void interface_initialize(void)
{
	hud_initialize();
	draw_string_initialize();
	first_person_weapons_initialize();
	user_interface_objectives_initialize();

	if (shell_application_type() == _shell_application_game && !is_dedicated_server())
	{
		ime_interface = new c_ime_interface();
	}
}

void interface_initialize_for_new_map(void)
{
	hud_initialize_for_new_map();
	draw_string_initialize_for_new_map();
	first_person_weapons_initialize_for_new_map();
	user_interface_objectives_initialize_for_new_map();
	draw_string_set_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, global_real_argb_white, global_real_argb_black);
	console_close();
}

void interface_dispose_from_old_map(void)
{
	draw_string_dispose_from_old_map();
	hud_dispose_from_old_map();
	first_person_weapons_dispose_from_old_map();
	user_interface_objectives_dispose_from_old_map();
}

void interface_dispose(void)
{
	if (ime_interface != NULL)
	{
		delete ime_interface;
		ime_interface = NULL;
	}

	draw_string_dispose();
	hud_dispose();
	first_person_weapons_dispose();
	user_interface_objectives_dispose();
}

long interface_get_tag_index(short interface_tag_index)
{
	match_assert(THIS_FILE, 126, interface_tag_index>=0 && interface_tag_index<NUMBER_OF_INTERFACE_TAGS);

	s_game_globals_interface_tag_references *interface_tag_references =
		GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), interface_tag_references, 0, s_game_globals_interface_tag_references);
	match_assert(THIS_FILE, 130, interface_tag_references);

	return interface_tag_references->interface_tag_references[interface_tag_index].index;
}

argb_color *interface_get_rgb_color(short interface_color_table_index, short color_index, argb_color *color)
{
	real_argb_color real_color;
	interface_get_real_argb_color(interface_color_table_index, color_index, &real_color);

	color->n[0] = (unsigned short)(65535.0f * real_color.n[0]);
	color->n[1] = (unsigned short)(65535.0f * real_color.n[1]);
	color->n[2] = (unsigned short)(65535.0f * real_color.n[2]);
	color->n[3] = (unsigned short)(65535.0f * real_color.n[3]);
	return color;
}

real_argb_color *interface_get_real_argb_color(short interface_color_table_index, short color_index, real_argb_color *color)
{
	long tag_index = interface_get_tag_index(interface_color_table_index);
	color->blue = 1.0f;
	color->green = 1.0f;
	color->red = 1.0f;
	color->alpha = 1.0f;
	if (tag_index != NONE)
	{
		struct color_table *color_table = (struct color_table *)tag_get(COLOR_TABLE_DEFINITION_TAG, tag_index);
		match_assert(THIS_FILE, 161, color_table);

		if (color_table->colors.count != 0)
		{
			color_index = (short)(color_index % color_table->colors.count);
			*color = TAG_BLOCK_GET_ELEMENT(&color_table->colors, color_index, color_table_color)->real_color;
		}
	}
	return color;
}

void interface_set_bitmap_text_draw_mode(short interface_font_index, e_text_style style, e_text_justification justification, unsigned long flags, short color_table_index, short color_index)
{
	real_argb_color color;
	interface_get_real_argb_color(color_table_index, color_index, &color);

	real_argb_color shadow_color;
	shadow_color.rgb = *global_real_rgb_black;
	shadow_color.alpha = color.alpha;

	draw_string_set_draw_mode((e_font_id)interface_font_index, style, justification, flags, &color, &shadow_color);
}

void interface_draw_screen(void)
{
	if (render.user_index != NONE && !screenshot_multiple_page_in_progress())
	{
		hud_draw_screen();
	}
}

void interface_draw_fullscreen_overlays(void)
{
	cinematic_render();
	interface_splitscreen_render();
	user_interface_render(k_no_controller, _console_window, &render.camera.viewport_bounds);
}

static void interface_splitscreen_render(void)
{
	match_assert(THIS_FILE, 221, render_globals.player_window_count>=1 && render_globals.player_window_count<=4);

	if (render_globals.player_window_count > 1)
	{
		if (render_globals.player_window_arrangement == _player_window_arrangement_vertical)
		{
			{
				rectangle2d bar = { 239, 0, 241, 640 };
				draw_quad(&bar, 0xFF000000);
			}
			if (render_globals.player_window_count > 2)
			{
				if (render_globals.player_window_count == 3)
				{
					rectangle2d bar2 = { 240, 319, 480, 321 };
					draw_quad(&bar2, 0xFF000000);
				}
				else
				{
					rectangle2d bar2 = { 0, 319, 480, 321 };
					draw_quad(&bar2, 0xFF000000);
				}
			}
		}
		else
		{
			{
				rectangle2d bar = { 0, 319, 480, 321 };
				draw_quad(&bar, 0xFF000000);
			}
			if (render_globals.player_window_count > 2)
			{
				if (render_globals.player_window_count == 3)
				{
					rectangle2d bar2 = { 239, 320, 241, 640 };
					draw_quad(&bar2, 0xFF000000);
				}
				else
				{
					rectangle2d bar2 = { 239, 0, 241, 640 };
					draw_quad(&bar2, 0xFF000000);
				}
			}
		}
	}
}

void interface_draw_bitmap(bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real scale, real theta, real fade)
{
	static long vertex_order[4] = { 1, 2, 0, 3 };
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	pixel32 color32;
	short vertex_index;
	real_rectangle2d default_clip = { 0.0f, 1.0f, 0.0f, 1.0f };
	real sine_theta = sine(theta);
	real cosine_theta = cosine(theta);

	if (clip == NULL)
	{
		clip = &default_clip;
	}

	color32 = ((pixel32)(long)(fade * 255.0f) << 24) | 0xFF0000 | 0xFF00 | 0xFF;

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) != 0 ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = ((real)bitmap->width * u - (real)bitmap->registration_point.x) * scale;
		real y = ((real)bitmap->height * v - (real)bitmap->registration_point.y) * scale;
		short index = (short)vertex_order[vertex_index];

		vertices[index].position.x = (real)point->x + x * cosine_theta - y * sine_theta;
		vertices[index].position.y = (real)point->y + x * sine_theta + y * cosine_theta;
		vertices[index].texcoord.x = u;
		vertices[index].texcoord.y = v;
		vertices[index].color = color32;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = false;
	parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_multiply_add;
	parameters.map[0] = bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}

void interface_draw_bitmap_modulated(bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real scale, real theta, real_argb_color const *modulated_color, short shader_type)
{
	static long vertex_order[4] = { 1, 2, 0, 3 };
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	pixel32 color32;
	short vertex_index;
	real_rectangle2d default_clip = { 0.0f, (real)bitmap->width, 0.0f, (real)bitmap->height };
	real sine_theta = sine(theta);
	real cosine_theta = cosine(theta);

	if (clip == NULL)
	{
		clip = &default_clip;
	}

	color32 = ((pixel32)(long)(modulated_color->alpha * 255.0f) << 24)
		| ((pixel32)(long)(modulated_color->red * 255.0f) << 16)
		| ((pixel32)(long)(modulated_color->green * 255.0f) << 8)
		| (pixel32)(long)(modulated_color->blue * 255.0f);

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) != 0 ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = (u - (real)bitmap->registration_point.x) * scale;
		real y = (v - (real)bitmap->registration_point.y) * scale;
		short index = (short)vertex_order[vertex_index];

		vertices[index].position.x = (real)point->x + x * cosine_theta - y * sine_theta;
		vertices[index].position.y = (real)point->y + x * sine_theta + y * cosine_theta;
		vertices[index].texcoord.x = u;
		vertices[index].texcoord.y = v;
		vertices[index].color = color32;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = false;
	parameters.framebuffer_blend_function = shader_type;
	parameters.map[0] = bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}

void interface_draw_bitmap_modulated_p32(bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real scale, real theta, pixel32 modulated_color, short shader_type)
{
	static long vertex_order[4] = { 1, 2, 0, 3 };
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	pixel32 color32;
	short vertex_index;
	real_rectangle2d default_clip = { 0.0f, (real)bitmap->width, 0.0f, (real)bitmap->height };
	real sine_theta = sine(theta);
	real cosine_theta = cosine(theta);

	if (clip == NULL)
	{
		clip = &default_clip;
	}

	color32 = modulated_color;

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) != 0 ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = (u - (real)bitmap->registration_point.x) * scale;
		real y = (v - (real)bitmap->registration_point.y) * scale;
		short index = (short)vertex_order[vertex_index];

		vertices[index].position.x = (real)point->x + x * cosine_theta - y * sine_theta;
		vertices[index].position.y = (real)point->y + x * sine_theta + y * cosine_theta;
		vertices[index].texcoord.x = u;
		vertices[index].texcoord.y = v;
		vertices[index].color = color32;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = false;
	parameters.framebuffer_blend_function = shader_type;
	parameters.map[0] = bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}
