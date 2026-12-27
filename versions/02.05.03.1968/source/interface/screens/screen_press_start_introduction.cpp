/* ---------- headers */

#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/attract_mode.h"
#include "interface/processes/controller_signin_process.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget_button.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_press_start_introduction.cpp"

/* ---------- public code */

c_screen_widget *c_screen_press_start_introduction::load(s_screen_widget_setup_parameters *parameters)
{
	SET_FLAG(parameters->flags, _screen_widget_setup_clear_history_bit, true);

	c_screen_press_start_introduction *screen = UI_NEW c_screen_press_start_introduction(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 27, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_press_start_introduction::c_screen_press_start_introduction(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_press_start_button(NULL),
	m_start_button_pressed_slot(this, &c_screen_press_start_introduction::start_button_pressed)
{
	m_id = _screen_press_start_introduction;
}

void c_screen_press_start_introduction::allocate_interactive_child_widget_objects()
{
	m_press_start_button = UI_NEW c_button_widget(0);
	match_assert(THIS_FILE, 52, m_press_start_button!=NULL);
	m_press_start_button->set_allocated(true);
}

void c_screen_press_start_introduction::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		c_button_widget *buttons[] = { m_press_start_button };
		s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		rectangle2d bounds = { 60, -100, 40, 100 };
		real_rgb_color color = { 1.0f, 1.0f, 1.0f };

		m_press_start_button->get_text()->initialize(L"Press START Continue", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_press_start_button->set_bounds(&bounds);
		add_child_widget(m_press_start_button);
	}

	connect(&m_press_start_button->m_pressed_signal, &m_start_button_pressed_slot);
	c_user_interface_widget::initialize();
	transfer_focus_to_child(m_press_start_button);

	for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		user_interface_controller_reset(controller_index);
	}

	attract_mode_reset_timer();
	director_script_camera(true);
	scripted_camera_set(0, 0, NONE);
}

void c_screen_press_start_introduction::update()
{
	if (user_interface_get_active_process(get_render_window()) != NULL)
	{
		match_assert(THIS_FILE, 129, user_interface_get_active_process(get_render_window())->get_process_id()==_process_controller_sign_in);

		c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(get_render_window());

		if (!process->get_active())
		{
			dispose_current_process();

			for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
				controller_index != k_no_controller;
				controller_index = user_interface_controller_get_next_controller(controller_index))
			{
				if (user_interface_controller_is_player_profile_valid(controller_index))
				{
					s_screen_widget_setup_parameters parameters;

					parameters.flags = 0;
					parameters.controller_mask = (short)FLAG(controller_index);
					parameters.channel = _gameshell_screen_channel;
					parameters.window_index = _console_window;
					csmemset(&parameters.state, NONE, sizeof(parameters.state));
					parameters.load_function = c_screen_main_menu::load;
					parameters.load_function(&parameters);
					break;
				}
			}
		}
	}

	c_screen_widget::update();
}

void c_screen_press_start_introduction::start_button_pressed(s_event_record *const &event, short const &button_index)
{
	if (!user_interface_controller_is_player_profile_valid(_controller0) &&
		!user_interface_controller_is_player_profile_valid(_controller1) &&
		!user_interface_controller_is_player_profile_valid(_controller2) &&
		!user_interface_controller_is_player_profile_valid(_controller3) &&
		user_interface_get_active_process(get_render_window()) == NULL)
	{
		c_controller_sign_in_process *profile_select_process = UI_NEW c_controller_sign_in_process(get_id());

		match_assert(THIS_FILE, 183, profile_select_process!=NULL);
		set_current_process(profile_select_process);
		user_interface_sign_in_controller(event->controller);
	}
}
