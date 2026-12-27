/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "effects/player_effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_render.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/collision_usage.h"
#include "render/render.h"
#include "render/render_cameras.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\main_render.cpp"

enum
{
	MAXIMUM_RENDERED_WINDOWS = 9
};

/* ---------- types */

struct s_blank_frame_definition
{
	real_rgb_color background;
	real_rgb_color text;
	real_rgb_color shadow;
};

/* ---------- prototypes */

static void main_render_window_update(render_window *window, long window_type, long player_window_index, long player_window_count, long user_index, char controller_index, observer_result const *observer, real_matrix4x3 const *camera_effect_matrix);

/* ---------- globals */

bool debug_render_freeze = false;
bool debug_force_all_player_views_to_default_player = false;

static s_blank_frame_definition const main_blank_frame_colors[NUMBER_OF_MAIN_BLANK_FRAME_TYPES] =
{
	{ { 0.15f, 0.1f, 0.38f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.0f, 0.0f, 1.0f }, { 0.8f, 0.8f, 0.8f }, { 0.0f, 0.0f, 0.0f } }
};

static render_window player_windows[MAXIMUM_PLAYER_WINDOWS + 1];
static render_window pregame_window;

/* ---------- code */

void main_render(real game_seconds_elapsed)
{
	bool render_this_frame = true;

	if (debug_no_drawing)
	{
		render_this_frame = false;
	}

	if (game_in_progress())
	{
		if (main_time_is_throttled() &&
			!main_time_halted() &&
			!game_time_get_paused() &&
			(game_is_campaign() || game_is_multiplayer()) &&
			game_time_get_speed() >= 1.0f &&
			!user_interface_is_active())
		{
			render_this_frame &= game_time_get_elapsed() > 0;
		}

		render_this_frame &= !(game_is_multiplayer() && game_time_get() < 3);
	}

	if (render_this_frame)
	{
		profile_render_start();
		profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_render);
		profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_render);
		collision_log_begin_period(_collision_period_render_frame);

		if (game_in_progress())
		{
			main_render_game(game_seconds_elapsed);
		}
		else
		{
			main_render_pregame();
		}

		collision_log_end_period();
		profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_render);
		profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_render);
		profile_render_end();
	}

	main_time_throttle();

	if (render_this_frame)
	{
		render_frame_present(NULL);
	}
}

void main_render_blank_frame(long blank_frame_type, char const *text, long first_line, long line_count)
{
	match_assert(THIS_FILE, 193, (blank_frame_type >= 0) && (blank_frame_type < NUMBER_OF_MAIN_BLANK_FRAME_TYPES));

	render_blank_frame(
		text,
		&main_blank_frame_colors[blank_frame_type].background,
		&main_blank_frame_colors[blank_frame_type].text,
		&main_blank_frame_colors[blank_frame_type].shadow,
		first_line,
		line_count);
}

void main_render_pregame(void)
{
	main_render_window_update(&pregame_window, _render_window_type_console, NONE, NONE, NONE, CHAR_MAX, NULL, NULL);
	render_frame_pregame(&pregame_window);
}

static void main_render_window_update(render_window *window, long window_type, long player_window_index, long player_window_count, long user_index, char controller_index, observer_result const *observer, real_matrix4x3 const *camera_effect_matrix)
{
	window->window_type = window_type;
	window->player_window_index = player_window_index;
	window->user_index = user_index;
	window->window_index = controller_index;

	if (window_type == _render_window_type_player)
	{
		point2d view_array_size;
		point2d player_view_location;
		point2d player_view_size;

		render_view_compute_arrangement(player_window_count, &view_array_size);
		render_view_compute_placement(player_window_index, player_window_count, &view_array_size, &player_view_location, &player_view_size);
		render_view_compute_bounds(&view_array_size, &player_view_location, &player_view_size, &window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
	}
	else
	{
		render_view_compute_fullscreen_bounds(&window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
	}

	render_camera_build(&window->rasterizer_camera, observer, camera_effect_matrix);

	if (debug_render_freeze && window->window_type == _render_window_type_player)
	{
	}
	else
	{
		window->render_camera = window->rasterizer_camera;
	}
}

void main_render_game(real game_seconds_elapsed)
{
	long user_index = NONE;
	bool render_this_frame = true;
	long player_window_count;
	long window_count;
	long current_player_window_index;

	if (game_engine_in_postgame() || cinematic_in_progress())
	{
		player_window_count = 1;
	}
	else
	{
		player_window_count = PIN(players_user_active_count(), 1, MAXIMUM_PLAYER_WINDOWS);
	}

	window_count = player_window_count + 1;
	match_assert(THIS_FILE, 235, player_window_count <= MAXIMUM_PLAYER_WINDOWS);
	match_assert(THIS_FILE, 236, window_count <= MAXIMUM_RENDERED_WINDOWS);

	for (current_player_window_index = 0; current_player_window_index < player_window_count; current_player_window_index++)
	{
		render_window *window = &player_windows[current_player_window_index];
		observer_result const *observer = NULL;
		real_matrix4x3 const *camera_effect_matrix = NULL;
		long player_index = NONE;
		char controller_index = CHAR_MAX;
		long window_type;

		if (game_engine_in_postgame())
		{
			window_type = _render_window_type_game_engine;
		}
		else
		{
			real_matrix4x3 matrix;

			window_type = _render_window_type_player;

			if (debug_force_all_player_views_to_default_player)
			{
				user_index = players_first_active_user();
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
			}

			if (user_index != NONE && !console_is_active() && !game_time_get_paused())
			{
				switch (director_get_perspective(user_index))
				{
				case _director_perspective_first_person:
				case _director_perspective_scripted:
					player_effect_get_camera_effect_matrix(user_index, &matrix);
					camera_effect_matrix = &matrix;
					break;
				}
			}

			observer = observer_get_camera(user_index);

			if (user_index != NONE)
			{
				player_datum *player;

				player_index = player_index_from_user_index(user_index);
				player = player_get(player_index);
				controller_index = player->controller_index;
			}
		}

		main_render_window_update(window, window_type, current_player_window_index, player_window_count, user_index, controller_index, observer, camera_effect_matrix);
	}

	main_render_window_update(&player_windows[window_count - 1], _render_window_type_console, NONE, 0, NONE, CHAR_MAX, NULL, NULL);

	render_this_frame = screenshot_render(player_windows);
	if (render_this_frame)
	{
		render_frame(_render_frame_normal, window_count, player_window_count, player_windows, game_seconds_elapsed);
	}
}

render_camera const *main_render_get_camera(void)
{
	return &player_windows[0].render_camera;
}
