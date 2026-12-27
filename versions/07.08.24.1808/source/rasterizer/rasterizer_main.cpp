/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_weather.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_main.cpp"

/* ---------- prototypes */

void rasterizer_shader_submit_unused1(void);

/* ---------- globals */

real_point2d g_screen_distortion_center;
real g_screen_distortion_scale;
real g_screen_distortion_distance;

static real_argb_color frame_index_color = { 1.0f, 1.0f, 0.3f, 1.0f };

/* ---------- public code */

void rasterizer_initialize_for_new_map(
	void)
{
	s_game_globals *game_globals= scenario_get_game_globals();

	match_assert(THIS_FILE, 49, game_globals);
	global_rasterizer_data= GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, rasterizer_data, 0, s_game_globals_rasterizer_data const);
	match_assert(THIS_FILE, 51, global_rasterizer_data);

	rasterizer_text_cache_flush();
	rasterizer_cinematics_initialize_for_new_map();
	rasterizer_lens_flares_initialize_for_new_map();
	rasterizer_profile_initialize_for_new_map();
	rasterizer_global_bloom_initialize_for_new_map();
	rasterizer_occlusion_initialize_for_new_map();
	rasterizer_set_near_clip_distance(0.0f);
	global_rasterizer_state.extern_info= NULL;
	rasterizer_globals.texture_preload_queue.first_index= 0;
	rasterizer_globals.texture_preload_queue.count= 0;
}

void rasterizer_initialize_for_new_structure_bsp(
	void)
{
	rasterizer_flush_palettes_for_new_bsp();
	rasterizer_transparent_geometry_initialize_for_new_structure_bsp();
	c_weather_renderer::initialize();
}

void rasterizer_dispose_from_old_structure_bsp(
	void)
{
	rasterizer_transparent_geometry_dispose_from_old_structure_bsp();
}

void rasterizer_dispose_from_old_map(
	void)
{
	rasterizer_globals.texture_preload_queue.first_index= 0;
	rasterizer_globals.texture_preload_queue.count= 0;
	rasterizer_lens_flares_dispose_from_old_map();
	rasterizer_cinematics_dispose_from_old_map();
	rasterizer_occlusion_dispose_from_old_map();
	rasterizer_shader_submit_unused1();
	c_vertex_shader_definition::dispose_handles();
	rasterizer_text_cache_flush();
	global_rasterizer_data= NULL;
}

void rasterizer_frame_update(
	real dt)
{
	rasterizer_globals.frame_dt= dt;
	rasterizer_plasma_lights_update(dt);
}

bool rasterizer_lightmaps_available(
	void)
{
	bool lightmaps_available= false;

	if (stencilshadow_control.lightmaps &&
		global_structure_lightmap_get() &&
		global_structure_lightmap_get()->groups.count > 0 &&
		global_structure_bsp_get())
	{
		structure_lightmap_group const *lightmap_group= TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);

		if (lightmap_group->bitmap_group.index != NONE &&
			lightmap_group->structure_checksum == global_structure_bsp_get()->import_info_checksum)
		{
			lightmaps_available= true;
		}
	}
	lightmaps_available= lightmaps_available && !render_default_lighting;
	lightmaps_available= lightmaps_available && render_layer_enabled(_render_layer_lightmap_indirect);

	return lightmaps_available;
}

bool rasterizer_is_fullscreen(
	void)
{
	bool result= false;

	if (global_window_parameters.camera.viewport_bounds.x0 == 0 &&
		global_window_parameters.camera.viewport_bounds.y0 == 0 &&
		global_window_parameters.camera.viewport_bounds.x1 == rasterizer_get_target_width() &&
		global_window_parameters.camera.viewport_bounds.y1 == rasterizer_get_target_height() &&
		render_globals.player_window_count <= 1)
	{
		result= true;
	}

	return result;
}

/* the names of these two are made up: nothing is left in the first one, and nobody calls the second */
void rasterizer_interface_draw(
	void)
{
}

void rasterizer_draw_frame_index(
	void)
{
	rectangle2d bounds;
	real_argb_color shadow_color;
	char foo[20];

	shadow_color.rgb= *global_real_rgb_black;
	shadow_color.alpha= frame_index_color.alpha;

	bounds.x0= 32;
	bounds.x1= 128;
	bounds.y0= 32;
	bounds.y1= 128;

	draw_string_set_draw_mode((e_font_id)6, _text_style_plain, _text_justification_center, 0, &frame_index_color, &shadow_color);
	sprintf_s(foo, sizeof(foo), "%u", rasterizer_globals.frame_index);
	rasterizer_draw_string(&bounds, NULL, NULL, 0, foo);
}
