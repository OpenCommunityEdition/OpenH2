/*
SCREEN_LOADING_PROGRESS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_loading_progress.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/loading.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_loading_progress.cpp"

enum
{
	_loading_progress_bar_bitmap = 1
};

/* ---------- types */

struct s_loading_progress_globals
{
	real initial_progress;
	real progress;
	dword last_time;
};

/* ---------- prototypes */

static void update_loading_progress_globals(char const *scenario_path);
static bool map_loading_failed_ok_button_callback(e_controller_index controller);

/* ---------- globals */

s_loading_progress_globals loading_progress_globals;

/* ---------- public code */

void c_screen_loading_progress::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::dispose();
	delete_all_children();
	loading_progress_globals.initial_progress = -1.0f;
	loading_progress_globals.progress = 0.0f;
	loading_progress_globals.last_time = system_milliseconds();
#ifndef TAG_BUILD
	rasterizer_ui_progress_start_track(&loading_progress_globals.progress);
#endif
	c_user_interface_widget::initialize();
}

void c_screen_loading_progress::dispose()
{
	if (m_loading_mode == _loading_mode_campaign)
	{
		char const *scenario_path = user_interface_get_selected_campaign_path();
		if (scenario_path != NULL)
		{
			e_map_load_status status = main_load_map_status(scenario_path);
			if (status == _map_load_status_loading)
			{
				main_load_map(scenario_path, _map_load_type_precache);
			}
		}
	}
	c_user_interface_widget::dispose();
#ifndef TAG_BUILD
	rasterizer_ui_progress_stop();
#endif
}

void c_screen_loading_progress::update()
{
	c_user_interface_widget::update();
	if (!get_current_animation_transitioning_out())
	{
		if (!user_interface_dialog_any_error_active_any_window(_user_interface_channel_hardware_error) &&
			!user_interface_dialog_any_error_active_any_window(_user_interface_channel_game_error) &&
			!user_interface_dialog_any_error_active_any_window(_user_interface_channel_gameshell_dialog))
		{
			if (m_loading_mode == _loading_mode_campaign)
			{
				s_campaign_runtime_level_definition const *level_data = levels_get_selected_campaign_map();
				char const *scenario_path = NULL;
				e_map_load_status map_load_status = _map_load_status_failed_to_load;
				if (level_data != NULL)
				{
					scenario_path = level_data->scenario_file;
				}
				if (scenario_path != NULL)
				{
					map_load_status = main_load_map_status(scenario_path);
				}

				switch (map_load_status)
				{
				case _map_load_status_failed_to_load:
					if (!m_error_dialog_displayed)
					{
						user_interface_go_back(get_channel(), get_render_window());
						display_error_dialog_ok(
							_user_interface_channel_game_error,
							_ui_error_dirty_disk,
							_console_window,
							user_interface_controller_get_signed_in_controllers_mask(),
							map_loading_failed_ok_button_callback,
							NULL);
						m_error_dialog_displayed = true;
					}
					break;
				case _map_load_status_loaded:
					if (user_interface_main_menu_music_done_fading_out() && realcmp(loading_progress_globals.progress, 1.0f))
					{
#ifdef DEBUG
						console_printf("music done fading out. launching campaign...");
#endif
						user_interface_setup_and_launch_campaign_game();
						transition_out();
					}
					break;
				default:
					match_assert(THIS_FILE, 251, scenario_path!=NULL);
					main_load_map(scenario_path, _map_load_type_pending);
					break;
				}

				if (scenario_path != NULL)
				{
					update_loading_progress_globals(scenario_path);
				}

#ifdef _XBOX
				short max_width = m_bounds.x1 - m_bounds.x0;
				c_bitmap_widget *progress_bitmap = try_and_get_nth_bitmap_widget(_loading_progress_bar_bitmap);
				if (progress_bitmap != NULL)
				{
					rectangle2d bitmap_bounds;
					progress_bitmap->get_unprojected_bounds(&bitmap_bounds);
					short bitmap_width = bitmap_bounds.x1 - bitmap_bounds.x0;
					bitmap_bounds.x0 = (short)(max_width * loading_progress_globals.progress) - max_width / 2;
					bitmap_bounds.x1 = bitmap_bounds.x0 + bitmap_width;
					progress_bitmap->set_bounds(&bitmap_bounds);
				}
#endif
			}
		}
		else if (!m_error_dialog_displayed)
		{
			user_interface_go_back(get_channel(), get_render_window());
			m_error_dialog_displayed = true;
		}
	}
}

void c_screen_loading_progress::render(rectangle2d const *bounds)
{
	c_user_interface_widget::render(bounds);
}

/* ---------- private code */

static void update_loading_progress_globals(char const *scenario_path)
{
	real map_progress = cache_file_map_progress(_scenario_type_solo, scenario_path);
	real max_progress_delta = 1.0f;
	real fade_duration = (real)user_interface_get_main_menu_music_fade_time_milliseconds();
	dword now = system_milliseconds();
	real elapsed_time = (real)(now - loading_progress_globals.last_time);
	loading_progress_globals.last_time = now;
	if (fade_duration > 0.0f)
	{
		elapsed_time = (real)MAX(elapsed_time, 0.0);
		max_progress_delta = elapsed_time / fade_duration;
	}
	if (loading_progress_globals.initial_progress < 0.0f)
	{
		loading_progress_globals.initial_progress = map_progress;
	}
	real remaining_progress = 1.0f - loading_progress_globals.initial_progress;
	if (remaining_progress <= k_valid_real_epsilon)
	{
		map_progress = 1.0f;
	}
	else
	{
		map_progress = PIN(map_progress, loading_progress_globals.initial_progress, 1.0f);
		map_progress -= loading_progress_globals.initial_progress;
		map_progress /= remaining_progress;
	}
	map_progress = PIN(map_progress, 0.0f, 1.0f);
	real map_scale = 0.7f;
	real music_scale = 1.0f - map_scale;
	map_progress = (map_progress * map_scale) + (user_interface_main_menu_music_fade_out_progress() * music_scale);
	if (map_progress >= loading_progress_globals.progress)
	{
		loading_progress_globals.progress = MIN(map_progress, loading_progress_globals.progress + max_progress_delta);
	}
}

static bool map_loading_failed_ok_button_callback(e_controller_index controller)
{
	bool result = true;
	user_interface_leave_squad(true);
	if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_single_player_level_select))
	{
		user_interface_controller_sign_out_all();
		main_menu_launch();
	}
	return result;
}
