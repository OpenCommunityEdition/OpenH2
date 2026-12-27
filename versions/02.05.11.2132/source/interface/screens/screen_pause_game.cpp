/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "interface/screens/screen_pause_game.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "saved_games/game_state.h"
#include "sound/sound_manager.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_pause_game.cpp"

/* ---------- public code */

c_screen_widget *c_screen_pause_game::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_pause_game *screen = UI_NEW c_screen_pause_game(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 45, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_pause_game::c_screen_pause_game(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_continue_button(0),
	m_revert_button(1),
	m_restart_button(2),
	m_quit_button(3),
	m_continue_slot(this, &c_screen_pause_game::continue_game),
	m_revert_slot(this, &c_screen_pause_game::revert_to_last_save),
	m_restart_slot(this, &c_screen_pause_game::restart_level),
	m_quit_slot(this, &c_screen_pause_game::save_and_quit)
{
	m_id = _screen_single_player_pause_game;
}

void c_screen_pause_game::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		c_button_widget *buttons[] = { &m_continue_button, &m_revert_button, &m_restart_button, &m_quit_button };
		s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		real_rgb_color color = { 1.0f, 1.0f, 1.0f };

		m_continue_button.get_text()->initialize(L"Continue", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_revert_button.get_text()->initialize(L"Revert to Last Save", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_restart_button.get_text()->initialize(L"Restart Level", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_quit_button.get_text()->initialize(L"Save and Quit", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);

		rectangle2d bounds = { 60, -100, 40, 100 };

		m_continue_button.set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_revert_button.set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_restart_button.set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_quit_button.set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);

		add_child_widget(&m_continue_button);
		add_child_widget(&m_revert_button);
		add_child_widget(&m_restart_button);
		add_child_widget(&m_quit_button);
	}

	connect(&m_continue_button.m_pressed_signal, &m_continue_slot);
	connect(&m_revert_button.m_pressed_signal, &m_revert_slot);
	connect(&m_restart_button.m_pressed_signal, &m_restart_slot);
	connect(&m_quit_button.m_pressed_signal, &m_quit_slot);
	transfer_focus_to_child(&m_continue_button);
	c_user_interface_widget::initialize();

	if (!game_time_get_paused())
	{
		game_time_set_paused(true);
	}

	sound_pause(true);
}

void c_screen_pause_game::dispose()
{
	if (game_time_get_paused())
	{
		game_time_set_paused(false);
	}

	sound_pause(false);
}

void c_screen_pause_game::continue_game(s_event_record *const &event, short const &button_index)
{
	player_control_inhibit_buttons(event->controller, 0xfff, true);
	user_interface_dispose_screen(this);
}

void c_screen_pause_game::revert_to_last_save(s_event_record *const &event, short const &button_index)
{
	user_interface_dispose_screen(this);
	main_revert_map();
}

void c_screen_pause_game::restart_level(s_event_record *const &event, short const &button_index)
{
	user_interface_dispose_screen(this);
	main_reset_map();
}

void c_screen_pause_game::save_and_quit(s_event_record *const &event, short const &button_index)
{
	user_interface_dispose_screen(this);
	game_state_save_to_persistent_storage();
	main_menu_launch();
}
