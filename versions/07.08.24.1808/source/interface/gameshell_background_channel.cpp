/*
GAMESHELL_BACKGROUND_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/editor_stubs.h"
#include "interface/gameshell_background_channel.h"
#include "interface/screens/screen_gameshell_background_pane.h"
#include "interface/user_interface.h"
#include "math/integer_math.h"
#include "scenario/scenario.h"
#include "shell/shell.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\gameshell_background_channel.cpp"

enum
{
	k_default_transition_period_milliseconds = 250
};

/* ---------- public code */

c_gameshell_background_channel::c_gameshell_background_channel() :
	c_user_interface_channel(),
	m_keyframes(),
	m_transition_period_milliseconds(k_default_transition_period_milliseconds),
	m_current_state(_gameshell_background_state_none)
{
}

void c_gameshell_background_channel::initialize()
{
	csmemset(m_keyframes, 0, sizeof(m_keyframes));
	m_current_state = _gameshell_background_state_none;
	c_user_interface_channel::initialize();
}

void c_gameshell_background_channel::initialize_for_new_map()
{
	load_appropriate_screen();
	m_current_state = _gameshell_background_state_none;
	c_user_interface_channel::initialize_for_new_map();
}

void c_gameshell_background_channel::dispose_from_old_map()
{
	c_user_interface_channel::dispose_from_old_map();
	csmemset(m_keyframes, 0, sizeof(m_keyframes));
	m_current_state = _gameshell_background_state_none;
}

void c_gameshell_background_channel::update()
{
	bool should_have_background = !game_in_editor() && user_interface_get_loaded_scenario_type() == _scenario_type_main_menu;

	if (should_have_background && m_active_screen == NULL)
	{
		load_appropriate_screen();
	}

	if (m_active_screen != NULL)
	{
		e_screen_id driving_screen = user_interface_get_current_driving_screen();
		e_gameshell_background_state target_state = _gameshell_background_state_none;

		switch (driving_screen)
		{
		case _screen_none:
		case _screen_press_start_introduction:
		case _screen_esrb_warning:
			target_state = _gameshell_background_state_press_start;
			break;

		case _screen_main_menu:
			target_state = _gameshell_background_state_main_menu;
			break;

		case _screen_single_player_level_select:
		case _screen_settings:
		case _screen_4way_signin:
		case _screen_xbox_live_main_menu:
			target_state = _gameshell_background_state_top_level_screen;
			break;

		default:
			target_state = _gameshell_background_state_other_screen;
			break;
		}

		if (m_current_state != target_state)
		{
			switch (target_state)
			{
			case _gameshell_background_state_press_start:
				m_keyframes[0].alpha = 0.0f;
				m_keyframes[1].alpha = 0.0f;
				break;

			case _gameshell_background_state_main_menu:
				if (target_state > m_current_state)
				{
					m_keyframes[0].alpha = 0.0f;
					m_keyframes[1].alpha = 0.0f;
				}
				else
				{
					m_keyframes[0].alpha = 1.0f;
					m_keyframes[1].alpha = 0.0f;
				}
				break;

			case _gameshell_background_state_top_level_screen:
				if (target_state > m_current_state)
				{
					m_keyframes[0].alpha = 0.0f;
					m_keyframes[1].alpha = 1.0f;
				}
				else
				{
					m_keyframes[0].alpha = 1.0f;
					m_keyframes[1].alpha = 1.0f;
				}
				break;

			case _gameshell_background_state_other_screen:
				m_keyframes[0].alpha = 1.0f;
				m_keyframes[1].alpha = 1.0f;
				break;

			default:
				m_keyframes[0].alpha = 0.0f;
				m_keyframes[1].alpha = 0.0f;
				break;
			}

			m_active_screen->set_current_animation_from_tag_recursive(_widget_animation_state_idle);
			m_current_state = target_state;
		}
	}

	c_user_interface_channel::update();
}

s_animation_keyframe_reference *c_gameshell_background_channel::get_gameshell_background_animation_keyframes(
	short animation_index,
	long *period_milliseconds,
	short *direction,
	short *number_of_keyframes)
{
	s_animation_keyframe_reference *result = NULL;

	match_assert(THIS_FILE, 164, period_milliseconds!=NULL);
	match_assert(THIS_FILE, 165, direction!=NULL);
	match_assert(THIS_FILE, 166, number_of_keyframes!=NULL);

	if (animation_index == NONE)
	{
		*period_milliseconds = 0;
		*direction = 0;
		*number_of_keyframes = 0;
	}
	else
	{
		*period_milliseconds = m_transition_period_milliseconds;
		*direction = 1;
		*number_of_keyframes = k_maximum_background_animation_keyframes;
		result = m_keyframes;
	}

	return result;
}

void c_gameshell_background_channel::prepare_for_tag_reload()
{
	dispose_from_old_map();
}

void c_gameshell_background_channel::recover_from_tag_load()
{
	initialize_for_new_map();
}

void c_gameshell_background_channel::load_appropriate_screen()
{
	if (!game_in_editor())
	{
		c_screen_widget_setup_parameters parameters;

		match_assert(THIS_FILE, 209, m_active_screen==NULL);

		parameters.initialize(
			0,
			_user_interface_channel_gameshell_background,
			_console_window,
			NULL);

		if (user_interface_get_loaded_scenario_type() == _scenario_type_main_menu &&
			shell_application_type() != _shell_application_tool)
		{
			parameters.m_load_function = c_screen_background_pane::load;
		}

		if (parameters.m_load_function != NULL)
		{
			m_active_screen = parameters.load();
			match_assert(THIS_FILE, 227, m_active_screen!=NULL);
			m_active_screen->initialize(&parameters);
		}
	}
}
