#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_windows.h"
#include "cseries/system_headers.h"
#include "interface/attract_mode.h"
#include "interface/user_interface.h"
#include "interface/user_interface_main_menu_music.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/loading.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_main_menu_music.cpp"

enum
{
	k_music_fade_delay_milliseconds = 6000,
};

/* ---------- public code */

c_user_interface_main_menu_music::c_user_interface_main_menu_music()
{
	reset();
}

long c_user_interface_main_menu_music::get_music_index()
{
	long music_index = NONE;

	s_user_interface_shared_globals const *ui_shared_globals = user_interface_shared_tag_globals_try_and_get();
	if (ui_shared_globals != NULL)
	{
		music_index = ui_shared_globals->main_menu_music.index;
	}

	return music_index;
}

void c_user_interface_main_menu_music::start()
{
	long music_index = get_music_index();
	if (music_index != NONE)
	{
		match_assert(THIS_FILE, 58, m_looping_sound_index == NONE);
		m_looping_sound_index = unattached_looping_sound_start(music_index, NONE, 1.0f);
#ifdef DEBUG
		console_printf("starting music...");
#endif
	}
}

void c_user_interface_main_menu_music::stop()
{
	if (m_looping_sound_index != NONE)
	{
		unattached_looping_sound_stop(m_looping_sound_index);
		m_looping_sound_index = NONE;
#ifdef DEBUG
		console_printf("stopping music...");
#endif
		m_msecs_when_stopped = system_milliseconds();
	}
}

void c_user_interface_main_menu_music::change_state(e_music_state new_state)
{
	m_next_music_state = new_state;
}

void c_user_interface_main_menu_music::change_state_update()
{
	if (m_music_state != m_next_music_state)
	{
		dword now = user_interface_milliseconds();
		if (m_last_music_state_set_time == 0 || (long)(now - m_last_music_state_set_time) > k_music_fade_delay_milliseconds)
		{
			if (m_next_music_state == _music_state_playing)
			{
				start();
			}
			else
			{
				stop();
			}
			m_music_state = m_next_music_state;
			m_last_music_state_set_time = now;
		}
	}
}

void c_user_interface_main_menu_music::update()
{
	e_music_state new_state = _music_state_stopped;

	update_game_shell_music_state();
	new_state = m_game_shell_music_state;

	if (!attract_mode_should_music_be_playing())
	{
		new_state = _music_state_stopped;
	}

	change_state(new_state);
	change_state_update();
}

void c_user_interface_main_menu_music::reset()
{
	m_music_state = _music_state_stopped;
	m_next_music_state = _music_state_stopped;
	m_last_music_state_set_time = 0;
	m_game_shell_music_state = _music_state_stopped;
	m_looping_sound_index = NONE;
}

void c_user_interface_main_menu_music::update_game_shell_music_state()
{
	scenario *scenario = global_scenario_try_and_get();
	if (scenario != NULL && scenario->type == _scenario_type_main_menu)
	{
		e_screen_id current_screen = user_interface_get_current_driving_screen();
		switch (current_screen)
		{
		case _screen_main_menu:
		case _screen_press_start_introduction:
			m_game_shell_music_state = _music_state_playing;
			break;

		case _screen_network_squad_browser:
		case _screen_multiplayer_pregame_lobby:
		case _screen_xbox_live_main_menu:
		case _screen_bungie_news:
			m_game_shell_music_state = _music_state_stopped;
			break;

		case _screen_loading_progress:
			handle_music_for_loading_screen();
			break;

		default:
			break;
		}
	}
	else
	{
		m_game_shell_music_state = _music_state_stopped;
	}
}

void c_user_interface_main_menu_music::handle_music_for_loading_screen()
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
		wchar_t scenario_path_wide[260];

		if (!MultiByteToWideChar(CP_UTF8, 0, scenario_path, -1, scenario_path_wide, NUMBEROF(scenario_path_wide)))
		{
			match_vassert(THIS_FILE, 205, false, "false");
		}
		map_load_status = main_load_map_status(scenario_path_wide);
	}

	switch (map_load_status)
	{
	case _map_load_status_loading:
		if (cache_file_map_progress_estimated_miliseconds_remaining(_scenario_type_solo, scenario_path) <= get_music_fade_time_milliseconds())
		{
			m_game_shell_music_state = _music_state_stopped;
		}
		break;

	case _map_load_status_loaded:
		m_game_shell_music_state = _music_state_stopped;
		break;

	case _map_load_status_none:
	case _map_load_status_failed_to_load:
		m_game_shell_music_state = _music_state_playing;
		break;

	default:
		break;
	}
}

long c_user_interface_main_menu_music::get_music_fade_time_milliseconds()
{
	long fade_time = 0;

	s_user_interface_shared_globals const *ui_shared_globals = user_interface_shared_tag_globals_try_and_get();
	if (ui_shared_globals != NULL)
	{
		fade_time = ui_shared_globals->main_menu_music_fade_time_milliseconds;
	}

	return fade_time;
}

bool c_user_interface_main_menu_music::music_done_fading_out()
{
	if (m_game_shell_music_state == _music_state_stopped && m_looping_sound_index == NONE)
	{
		return system_milliseconds() - m_msecs_when_stopped > (dword)get_music_fade_time_milliseconds();
	}

	return false;
}

real c_user_interface_main_menu_music::fade_out_progress()
{
	real progress = 0.0f;

	if (m_game_shell_music_state == _music_state_stopped && m_looping_sound_index == NONE)
	{
		real fade_time = (real)get_music_fade_time_milliseconds();
		real current_fade_time = (real)(system_milliseconds() - m_msecs_when_stopped);
		if (fade_time > 1.0f)
		{
			progress = current_fade_time / fade_time;
			progress = CLAMP(progress, 0.0f, 1.0f);
		}
	}

	return progress;
}
