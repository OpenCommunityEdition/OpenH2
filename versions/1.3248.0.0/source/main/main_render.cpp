#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_render.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "simulation/simulation.h"
#include "text/draw_string.h"

#ifndef TAG_BUILD
#include "filesys/pc_file_system.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/user_interface.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_render.cpp"

enum
{
	MAXIMUM_RENDERED_WINDOWS = 9,
	k_maximum_screenshot_count = 10000
};

/* ---------- types */

struct pregame_frame_definition
{
	real_rgb_color background;
	real_rgb_color text;
	real_rgb_color shadow;
};

struct s_loading_context
{
	real progress;
};

/* ---------- prototypes */

void main_render_window_update(render_window *window, long window_type, long player_window_index, long player_window_count, long player_window_arrangement, long user_index, s_observer_result const *observer_result);
void main_render_blocking_load_render_proc(s_loading_context *context);

#ifdef TAG_BUILD
/* the same as rasterizer_back_buffer_copy_enabled, but a function of this file; the names of both are made up */
#endif

/* ---------- globals */

bool debug_render_freeze = false;
bool debug_render_horizontal_splitscreen = false;
bool debug_force_all_player_views_to_default_player = false;

static pregame_frame_definition const pregame_frame_colors[k_main_pregame_frame_count] =
{
	{ { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } },
	{ { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } },
	{ { 0.0f, 0.2f, 0.0f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.55f, 0.1f, 0.1f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.15f, 0.1f, 0.38f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.29f, 0.06f, 0.36f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } }
};

static render_window pregame_window;
static render_window player_windows[MAXIMUM_PLAYER_WINDOWS + 1];

c_stop_watch g_main_render_block_watch(true);

/* ---------- code */

void main_render_window_update(
	render_window *window,
	long window_type,
	long player_window_index,
	long player_window_count,
	long player_window_arrangement,
	long user_index,
	s_observer_result const *observer_result)
{
	window->window_type = window_type;
	window->player_window_index = player_window_index;
	window->user_index = user_index;

	if (window_type == _render_window_type_player)
	{
		s_observer_result const *camera_observer = observer_result;
		s_observer_result fake_observer;
		point2d player_view_size;
		point2d view_array_size;
		point2d player_view_location;

#ifdef TAG_BUILD
		if (game_in_progress() && game_is_ui_shell())
#else
		if (game_in_progress() && game_is_ui_shell() && user_interface_should_render_at_origin())
#endif
		{
			fake_observer = *observer_result;
			fake_observer.position = *global_origin3d;
			fake_observer.forward = *global_down3d;
			fake_observer.up = *global_forward3d;
			camera_observer = &fake_observer;
		}

		render_view_compute_arrangement(player_window_count, player_window_arrangement, &view_array_size);
		render_view_compute_placement(player_window_index, player_window_count, player_window_arrangement, &view_array_size, &player_view_location, &player_view_size);
		render_view_compute_bounds(&view_array_size, &player_view_location, &player_view_size, &window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
		render_camera_build(&window->rasterizer_camera, camera_observer, &player_view_size, &view_array_size);

		if (game_state_is_blocking_due_to_shitty_hard_drive())
		{
			render_visibility_predict_resources_for_pvs(observer_result->location.cluster_index);
		}
	}
	else
	{
		render_view_compute_fullscreen_bounds(&window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
		render_camera_build(&window->rasterizer_camera, observer_result, NULL, NULL);
	}

	if (debug_render_freeze && window->window_type == _render_window_type_player)
	{
	}
	else
	{
		window->render_camera = window->rasterizer_camera;
	}
}

void main_render_blocking_load(real progress)
{
	real_rgb_color background_color;
	s_loading_context context;

	background_color.red = 12.0f / 255.0f;
	background_color.green = 17.0f / 255.0f;
	background_color.blue = 32.0f / 255.0f;
	context.progress = progress;
	render_blank_frame((void (*)(void *))main_render_blocking_load_render_proc, &context, &background_color);
}

#ifdef TAG_BUILD

/* the name is a guess */

#else

/* F11 saves a screenshot under the first free number; the name is a guess */

#endif
