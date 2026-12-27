/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "cseries/cseries_errors.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/processes/controller_signin_process.h"
#include "interface/processes/controller_signout_process.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_settings.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget_button.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "networking/transport/transport.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_main_menu.cpp"

/* ---------- classes */

class c_main_menu_button : public c_button_widget
{
public:
	c_main_menu_button(short button_index) :
		c_button_widget(button_index)
	{
	}

	virtual bool handle_event(s_event_record *event);
};

/* ---------- public code */

c_screen_widget *c_screen_main_menu::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_main_menu *screen = UI_NEW c_screen_main_menu(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 29, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

bool c_main_menu_button::handle_event(s_event_record *event)
{
	bool handled;

	if (user_interface_controller_is_player_profile_valid(event->controller))
	{
		c_button_widget::handle_event(event);
		handled = true;
	}
	else
	{
		handled = false;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

c_screen_main_menu::c_screen_main_menu(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_campaign_button(NULL),
	m_multiplayer_button(NULL),
	m_bungienet_button(NULL),
	m_saved_films_button(NULL),
	m_options_button(NULL),
	m_xdemos_button(NULL),
	m_campaign_slot(this, &c_screen_main_menu::campaign),
	m_multiplayer_slot(this, &c_screen_main_menu::multiplayer),
	m_bungienet_slot(this, &c_screen_main_menu::bungienet),
	m_saved_films_slot(this, &c_screen_main_menu::saved_films),
	m_options_slot(this, &c_screen_main_menu::options),
	m_xdemos_slot(this, &c_screen_main_menu::xdemos)
{
	m_id = _screen_main_menu;
}

void c_screen_main_menu::allocate_interactive_child_widget_objects()
{
	m_campaign_button = UI_NEW c_main_menu_button(0);
	match_assert(THIS_FILE, 94, m_campaign_button!=NULL);
	m_campaign_button->set_allocated(true);

	m_multiplayer_button = UI_NEW c_main_menu_button(1);
	match_assert(THIS_FILE, 98, m_multiplayer_button!=NULL);
	m_multiplayer_button->set_allocated(true);

	m_bungienet_button = UI_NEW c_main_menu_button(2);
	match_assert(THIS_FILE, 102, m_bungienet_button!=NULL);
	m_bungienet_button->set_allocated(true);

	m_saved_films_button = UI_NEW c_main_menu_button(3);
	match_assert(THIS_FILE, 106, m_saved_films_button!=NULL);
	m_saved_films_button->set_allocated(true);

	m_options_button = UI_NEW c_main_menu_button(4);
	match_assert(THIS_FILE, 110, m_options_button!=NULL);
	m_options_button->set_allocated(true);

	m_xdemos_button = UI_NEW c_main_menu_button(5);
	match_assert(THIS_FILE, 114, m_xdemos_button!=NULL);
	m_xdemos_button->set_allocated(true);
}

void c_screen_main_menu::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		c_button_widget *buttons[] =
		{
			m_campaign_button,
			m_multiplayer_button,
			m_bungienet_button,
			m_saved_films_button,
			m_options_button,
			m_xdemos_button
		};
		s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		real_rgb_color color = { 1.0f, 1.0f, 1.0f };

		m_campaign_button->get_text()->initialize(L"Campaign", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_multiplayer_button->get_text()->initialize(L"Multiplayer", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_bungienet_button->get_text()->initialize(L"Bungie.net", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_saved_films_button->get_text()->initialize(L"Saved Films", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_options_button->get_text()->initialize(L"Options", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);
		m_xdemos_button->get_text()->initialize(L"XDemos", 0, _body_text_font, &color, 0, NONE, 2, k_no_controller);

		rectangle2d bounds = { 60, -100, 40, 100 };

		m_campaign_button->set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_multiplayer_button->set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_bungienet_button->set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_saved_films_button->set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_options_button->set_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, -20);
		m_xdemos_button->set_bounds(&bounds);

		add_child_widget(m_campaign_button);
		add_child_widget(m_multiplayer_button);
		add_child_widget(m_bungienet_button);
		add_child_widget(m_saved_films_button);
		add_child_widget(m_options_button);
		add_child_widget(m_xdemos_button);
	}

	connect(&m_campaign_button->m_pressed_signal, &m_campaign_slot);
	connect(&m_multiplayer_button->m_pressed_signal, &m_multiplayer_slot);
	connect(&m_bungienet_button->m_pressed_signal, &m_bungienet_slot);
	connect(&m_saved_films_button->m_pressed_signal, &m_saved_films_slot);
	connect(&m_options_button->m_pressed_signal, &m_options_slot);
	connect(&m_xdemos_button->m_pressed_signal, &m_xdemos_slot);

	if (user_interface_controller_is_player_profile_valid(_controller0) ||
		user_interface_controller_is_player_profile_valid(_controller1) ||
		user_interface_controller_is_player_profile_valid(_controller2) ||
		user_interface_controller_is_player_profile_valid(_controller3))
	{
		transfer_focus_to_child(m_campaign_button);
	}
	else
	{
		set_focus(true);
	}

	c_user_interface_widget::initialize();

	if (!TEST_BIT(parameters->flags, _screen_widget_setup_going_backward_bit))
	{
		user_interface_online_logon();
	}
}

void c_screen_main_menu::post_initialize()
{
	set_driving_controllers_recursive(NONE);
}

void c_screen_main_menu::update()
{
	c_user_interface_process *process = user_interface_get_active_process(get_render_window());

	if (process != NULL)
	{
		switch (process->get_process_id())
		{
		case _process_controller_sign_in:
			{
				c_controller_sign_in_process *sign_in_process = (c_controller_sign_in_process *)user_interface_get_active_process(get_render_window());

				if (!sign_in_process->get_active())
				{
					dispose_current_process();
				}
			}
			break;
		case _process_controller_sign_out:
			{
				c_controller_sign_out_process *sign_out_process = (c_controller_sign_out_process *)process;

				if (!sign_out_process->get_active())
				{
					dispose_current_process();
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 258);
			break;
		}
	}

	c_screen_widget::update();
}

bool c_screen_main_menu::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 272, event!=NULL);

	if (user_interface_controller_is_player_profile_valid(event->controller))
	{
		if (event->type == _event_type_button_press)
		{
			switch (event->component)
			{
			case _controller_component_button_b:
			case _controller_component_button_back:
				if (user_interface_get_active_process(get_render_window()) == NULL)
				{
					c_controller_sign_out_process *process = initiate_controller_signout_process(get_id(), event->controller);

					match_assert(THIS_FILE, 288, process!=NULL);
					set_current_process(process);
				}
				else
				{
					console_printf("ui process already active, hold your horses");
				}

				handled = true;
				break;
			}
		}
	}
	else
	{
		handled = true;

		if (event->type == _event_type_button_press)
		{
			switch (event->component)
			{
			case _controller_component_button_a:
			case _controller_component_button_start:
				if (user_interface_get_active_process(get_render_window()) == NULL)
				{
					c_controller_sign_in_process *profile_select_process = UI_NEW c_controller_sign_in_process(get_id());

					match_assert(THIS_FILE, 315, profile_select_process!=NULL);
					set_current_process(profile_select_process);
					user_interface_sign_in_controller(event->controller);
				}
				break;
			}
		}
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_main_menu::campaign(s_event_record *const &event, short const &button_index)
{
	s_screen_widget_setup_parameters parameters;

	parameters.flags = 0;
	parameters.controller_mask = (short)FLAG(event->controller);
	parameters.channel = _gameshell_screen_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_single_player_level_select::load;
	parameters.load_function(&parameters);
}

void c_screen_main_menu::multiplayer(s_event_record *const &event, short const &button_index)
{
	s_screen_widget_setup_parameters parameters;

	if (transport_network_available())
	{
		parameters.flags = 0;
		parameters.controller_mask = (short)FLAG(event->controller);
		parameters.channel = _gameshell_screen_channel;
		parameters.window_index = _console_window;
		csmemset(&parameters.state, NONE, sizeof(parameters.state));
		parameters.load_function = c_screen_network_squad_browser::load;
		parameters.load_function(&parameters);
	}
	else if (split_screen_game_initialize())
	{
		parameters.flags = 0;
		parameters.controller_mask = (short)FLAG(event->controller);
		parameters.channel = _gameshell_screen_channel;
		parameters.window_index = _console_window;
		csmemset(&parameters.state, NONE, sizeof(parameters.state));
		parameters.load_function = c_screen_custom_game_map_select::load;
		parameters.load_function(&parameters);
	}
	else
	{
		error(_error_silent, "failed to initialize splitscreen multiplayer");
	}
}

void c_screen_main_menu::bungienet(s_event_record *const &event, short const &button_index)
{
}

void c_screen_main_menu::saved_films(s_event_record *const &event, short const &button_index)
{
}

void c_screen_main_menu::options(s_event_record *const &event, short const &button_index)
{
	s_screen_widget_setup_parameters parameters;

	parameters.flags = 0;
	parameters.controller_mask = (short)FLAG(event->controller);
	parameters.channel = _gameshell_screen_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_settings::load;
	parameters.load_function(&parameters);
}

void c_screen_main_menu::xdemos(s_event_record *const &event, short const &button_index)
{
	xbox_demos_launch();
}

bool c_screen_main_menu::split_screen_game_initialize()
{
	bool success = true;

	network_game_accept_remote_connections(false);

	if (success && global_network_game_server_get() == NULL)
	{
		success = create_global_network_game_server();
	}

	if (success && global_network_game_client_get() == NULL)
	{
		success = create_global_network_game_client();
	}

	if (!success)
	{
		dispose_global_network_game_server();
		dispose_global_network_game_client();
	}

	return success;
}
