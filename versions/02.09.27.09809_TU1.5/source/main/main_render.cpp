/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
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
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "simulation/simulation.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\main\\main_render.cpp"

enum
{
	MAXIMUM_RENDERED_WINDOWS = 9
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

static void main_render_window_update(render_window *window, long window_type, long player_window_index, long player_window_count, long player_window_arrangement, long user_index, s_observer_result const *observer_result);
static void main_render_blocking_load_render_proc(s_loading_context *context);
static wchar_t const *get_loading_text(void);
static void main_render_game(void);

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

void main_render(void)
{
	bool render_this_frame = true;

	if (debug_no_drawing)
	{
		render_this_frame = false;
	}

	if (render_this_frame)
	{
		bool render_game = true;

		profile_render_start();
		profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_render);
		profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_render);
		collision_log_begin_period(_collision_period_render_frame);

		if (!game_in_progress() || game_get_active_structure_bsp_index() == NONE)
		{
			render_game = false;
		}
		else if (simulation_starting_up())
		{
			render_game = false;
		}

		if (render_game)
		{
			main_render_game();
		}
		else
		{
			main_render_pregame(_main_pregame_frame_normal, NULL);
		}

		collision_log_end_period();
		profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_render);
		profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_render);
		profile_render_end();

		bool frame_is_complete = true;

		if (texture_cache_is_blocking() || geometry_cache_is_blocking())
		{
			frame_is_complete = false;
		}

		if (frame_is_complete)
		{
			__int64 blocking_time = g_main_render_block_watch.stop();

			if (blocking_time != 0)
			{
				status_printf("blocking time: %.2f ms", c_stop_watch::cycles_to_seconds(blocking_time) * 1000.0f);
			}
		}

		render_this_frame = frame_is_complete;
	}

	main_time_throttle();

	if (render_this_frame)
	{
		render_frame_present(NULL);
	}
}

void main_render_start_blocking_frame(void)
{
	g_main_render_block_watch.start();
}

void main_render_pregame(e_main_pregame_frame pregame_frame_type, char const *text)
{
	char const *pregame_frame_text = text;

	if (pregame_frame_type > _main_pregame_frame_normal && pregame_frame_type < k_main_pregame_frame_count)
	{
		s_render_fullscreen_text_context context;

		context.text = pregame_frame_text;
		context.text_color = &pregame_frame_colors[pregame_frame_type].text;
		context.shadow_color = &pregame_frame_colors[pregame_frame_type].shadow;
		render_blank_frame((void (*)(void *))render_fullscreen_text_proc, &context, &pregame_frame_colors[pregame_frame_type].background);
	}
	else
	{
		main_render_window_update(&pregame_window, _render_window_type_console, NONE, NONE, NONE, NONE, NULL);
		render_frame_pregame(&pregame_window);
	}
}

static void main_render_window_update(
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
		point2d view_array_size;
		point2d player_view_location;
		point2d player_view_size;

		if (game_in_progress() && game_is_ui_shell() && user_interface_should_render_at_origin())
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
		render_compute_split_screen_lod_parameters(player_window_count, &player_view_size);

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

static void main_render_blocking_load_render_proc(s_loading_context *context)
{
	c_static_wchar_string<63> text;
	long percent_complete = (long)(context->progress * 100.0f);
	real_argb_color color = *global_real_argb_white;
	real_argb_color shadow_color = *global_real_argb_black;
	rectangle2d bounds;

	color.red = 1.0f;
	color.green = 1.0f;
	color.blue = 1.0f;
	shadow_color.red = 4.0f / 255.0f;
	shadow_color.green = 6.0f / 255.0f;
	shadow_color.blue = 10.0f / 255.0f;

	draw_string_set_draw_mode(_super_large_font, _text_style_plain, _text_justification_center, 0, &color, &shadow_color);
	draw_string_set_tab_stops(NULL, 0);

	text.set(get_loading_text());
	text.append_print(L" %d%%", percent_complete);

	rasterizer_get_frame_bounds(&bounds);
	bounds.y0 += 200;
	rasterizer_draw_wchar_string_lite(&bounds, text);
}

static wchar_t const *get_loading_text(void)
{
	wchar_t const *loading_string = L"";

	switch (get_current_language())
	{
	case _language_english:
	default:
		loading_string = L"LOADING";
		break;
	case _language_japanese:
		loading_string = L"\x8AAD\x307F\x8FBC\x3093\x3067\x3044\x307E\x3059";
		break;
	case _language_german:
		loading_string = L"LADEN";
		break;
	case _language_french:
		loading_string = L"CHARGEMENT EN COURS";
		break;
	case _language_spanish:
		loading_string = L"CARGANDO";
		break;
	case _language_italian:
		loading_string = L"CARICAMENTO";
		break;
	case _language_korean:
		loading_string = L"\xBD88\xB7EC\xC624\xB294 \xC911";
		break;
	case _language_traditional_chinese:
		loading_string = L"\x8F09\x5165\x4E2D";
		break;
	}

	return loading_string;
}

static void main_render_game(void)
{
	long user_index = NONE;
	bool render_this_frame = true;
	long player_window_count;
	long window_count;
	long player_window_arrangement;
	long current_player_window_index;

	texture_cache_update_for_render();
	geometry_cache_update_for_render();

	if (cinematic_in_progress())
	{
		player_window_count = 1;
	}
	else
	{
		player_window_count = PIN(players_user_active_count(), 1, MAXIMUM_PLAYER_WINDOWS);
	}

	window_count = player_window_count + 1;
	match_assert(THIS_FILE, 432, player_window_count <= MAXIMUM_PLAYER_WINDOWS);
	match_assert(THIS_FILE, 433, window_count <= MAXIMUM_RENDERED_WINDOWS);

	if (player_window_count > 1)
	{
		bool horizontal_splitscreen = rasterizer_get_is_widescreen();

		if (debug_render_horizontal_splitscreen)
		{
			horizontal_splitscreen = true;
		}

		if (horizontal_splitscreen)
		{
			player_window_arrangement = _player_window_arrangement_horizontal;
		}
		else
		{
			player_window_arrangement = _player_window_arrangement_vertical;
		}
	}
	else
	{
		player_window_arrangement = _player_window_arrangement_single;
	}

	for (current_player_window_index = 0; current_player_window_index < player_window_count; current_player_window_index++)
	{
		render_window *window = &player_windows[current_player_window_index];
		s_observer_result const *observer_result = NULL;

		if (debug_force_all_player_views_to_default_player)
		{
			user_index = players_first_active_user();
		}
		else if (debug_camera_director)
		{
			observer_result = director_get_debug_camera_observer();
			user_index = NONE;
		}
		else
		{
			for (user_index = user_index + 1; user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; user_index++)
			{
				if (players_user_is_active(user_index))
				{
					break;
				}
			}

			if (user_index >= MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
			{
				user_index = NONE;
			}
		}

		if (user_index != NONE)
		{
			observer_result = observer_get_camera(user_index);
			match_assert(THIS_FILE, 500, observer_result!=NULL);
		}

		main_render_window_update(window, _render_window_type_player, current_player_window_index, player_window_count, player_window_arrangement, user_index, observer_result);
	}

	main_render_window_update(&player_windows[window_count - 1], _render_window_type_console, NONE, 0, NONE, NONE, NULL);

	render_this_frame = screenshot_render(player_windows);
	if (render_this_frame)
	{
		render_frame(_render_frame_normal, window_count, player_window_count, player_window_arrangement, player_windows);
	}
}
