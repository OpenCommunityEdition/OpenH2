#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_main.cpp"

/* ---------- prototypes */

void rasterizer_shader_submit_unused1(void);

/* ---------- globals */

real_point2d g_screen_distortion_center;
real g_screen_distortion_scale;
real g_screen_distortion_distance;

static real_argb_color frame_index_color = { 1.0f, 1.0f, 0.3f, 1.0f };

/* ---------- public code */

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
