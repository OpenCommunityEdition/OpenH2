/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_server_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_network_squad_browser.cpp"

/* ---------- public code */

bool c_network_squad_list_item::contains_valid_data()
{
	bool valid;

	if (m_data_index != NONE)
	{
		match_assert(THIS_FILE, 39, get_parent()!=NULL);
		match_assert(THIS_FILE, 40, get_parent()->get_type()==_widget_type_list);

		c_network_squad_list *list = (c_network_squad_list *)get_parent();
		s_network_squad_list_item *item = (s_network_squad_list_item *)list->get_list_item_datum(m_data_index);

		valid = network_game_client_advertised_game_is_available(&item->game);
	}
	else
	{
		valid = false;
	}

	return valid;
}

c_network_squad_list::c_network_squad_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_network_squad_list::try_to_join_network_squad)
{
	m_list_data = data_new_with_allocator("network squad list", MAXIMUM_NETWORK_ADVERTISED_GAMES, sizeof(s_network_squad_list_item), user_interface_malloc);
	match_assert(THIS_FILE, 69, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < MAXIMUM_NETWORK_ADVERTISED_GAMES; i++)
	{
		long datum_index = datum_new(m_list_data);
		s_network_squad_list_item *list_item = (s_network_squad_list_item *)datum_get(m_list_data, datum_index);

		csmemset(&list_item->game, 0, sizeof(list_item->game));
	}

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_network_squad_list_item();
		match_assert(THIS_FILE, 88, m_list_items[i]!=NULL);
		insert_item(m_list_items[i]);
	}
}

void c_network_squad_list::initialize()
{
	connect(&m_item_selected_signal, &m_item_selected_slot);
	c_list_widget::initialize();
}

void c_network_squad_list::dispose()
{
	remove_all_items();

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		ui_track_delete(m_list_items[i]);
	}

	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_network_squad_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 132, item!=NULL);
	match_vassert(THIS_FILE, 133, skin == _list_item_skin_default, "squad browser list skin expected to be the default skin");

	long datum_index = item->get_data_index();
	s_network_squad_list_item *list_item = (s_network_squad_list_item *)datum_get(m_list_data, datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 138, text!=NULL);
	text->get_text()->set_string(list_item->game.name);
}

void c_network_squad_list::update()
{
	s_data_iterator iterator;
	s_network_squad_list_item *datum;
	short game_count;
	network_game_client *client = global_network_game_client_get();
	advertised_game_data *games = client != NULL ? network_game_client_get_available_games(client, &game_count) : NULL;

	if (games != NULL)
	{
		data_iterator_begin(&iterator, m_list_data);

		for (short i = 0; i < game_count; i++)
		{
			if (network_game_client_advertised_game_is_available(&games[i]))
			{
				datum = (s_network_squad_list_item *)data_iterator_next(&iterator);
				match_assert(THIS_FILE, 176, datum!=NULL);
				csmemcpy(&datum->game, &games[i], sizeof(datum->game));
			}
		}

		if (datum != NULL)
		{
			for (;;)
			{
				datum = (s_network_squad_list_item *)data_iterator_next(&iterator);

				if (datum != NULL)
				{
					csmemset(&datum->game, 0, sizeof(datum->game));
				}
				else
				{
					break;
				}
			}
		}
	}

	c_user_interface_widget::update();
}

void c_network_squad_list::try_to_join_network_squad(s_event_record *const &event, long const &datum_index)
{
	c_screen_network_squad_browser *screen = (c_screen_network_squad_browser *)get_parent_screen();

	match_assert(THIS_FILE, 211, screen!=NULL);
	match_assert(THIS_FILE, 212, screen->get_id()==_screen_network_squad_browser);
	screen->initiate_join((s_network_squad_list_item *)datum_get(m_list_data, datum_index));
}

c_screen_widget *c_screen_network_squad_browser::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_network_squad_browser *screen = UI_NEW c_screen_network_squad_browser(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 227, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_network_squad_browser::c_screen_network_squad_browser(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_network_squad_list(NULL),
	m_status_text(NULL),
	m_join_state(_network_squad_join_state_none)
{
	m_id = _screen_network_squad_browser;
}

void c_screen_network_squad_browser::allocate_interactive_child_widget_objects()
{
	m_network_squad_list = UI_NEW c_network_squad_list(NONE);
	match_assert(THIS_FILE, 251, m_network_squad_list!=NULL);
	m_network_squad_list->set_allocated(true);
}

void c_screen_network_squad_browser::pre_initialize()
{
	change_join_state(_network_squad_join_state_searching);
	console_printf("Press the X button to create a system link squad");
	console_printf("Press the Y button to create a single-box game");
	c_screen_widget::pre_initialize();
}

void c_screen_network_squad_browser::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(_screen_network_squad_browser);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, m_network_squad_list, NULL } } };

		setup_from_tag(tag_index, &layout_map);

		short const text_widget_index = 2;

		m_status_text = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, text_widget_index, true);
	}
	else
	{
		rectangle2d bounds = { 10, -80, -10, 80 };

		m_network_squad_list->set_bounds(&bounds);
		add_child_widget(m_network_squad_list);
	}

	transfer_focus_to_child(m_network_squad_list);
	c_user_interface_widget::initialize();
}

void c_screen_network_squad_browser::dispose()
{
	change_join_state(_network_squad_join_state_none);
}

void c_screen_network_squad_browser::update()
{
	if (m_status_text != NULL)
	{
		bool server_list_is_not_empty = m_network_squad_list->server_list_is_not_empty();

		if (m_join_state == _network_squad_join_state_joining)
		{
			m_status_text->set_string_list_index(2);
		}
		else
		{
			m_status_text->set_string_list_index(server_list_is_not_empty ? 1 : 0);
		}
	}

	if (m_join_state == _network_squad_join_state_joining)
	{
		network_game_client *client = global_network_game_client_get();
		long state = NONE;

		if (client != NULL)
		{
			word progress;

			state = network_game_client_get_state(client, &progress);
		}

		switch (state)
		{
		case _network_game_client_state_searching:
			change_join_state(_network_squad_join_state_searching);
			break;
		case _network_game_client_state_joining:
			break;
		case _network_game_client_state_pregame:
			change_join_state(_network_squad_join_state_joined);
			advance_to_pregame_lobby_screen();
			break;
		default:
			match_assert(THIS_FILE, 398, !"how did this happen? (network game client in a state the UI didn't expect)");
			change_join_state(_network_squad_join_state_searching);
			break;
		}
	}

	c_screen_widget::update();
}

bool c_screen_network_squad_browser::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		bool create_new_session = false;
		bool single_box;

		switch (event->component)
		{
		case _controller_component_button_x:
			single_box = false;
			create_new_session = true;
			handled = true;
			break;
		case _controller_component_button_y:
			single_box = true;
			create_new_session = true;
			handled = true;
			break;
		}

		if (create_new_session)
		{
			if (create_new_squad_session(single_box))
			{
				advance_to_custom_game_profile_select_screen();
			}
			else
			{
				error(_error_silent, "failed to create new %s session", single_box ? "single-box" : "networked");
			}
		}
	}

	if (!handled)
	{
		c_screen_widget::handle_event(event);
	}

	return handled;
}

bool c_screen_network_squad_browser::initiate_join(s_network_squad_list_item *item)
{
	bool success = false;

	if (get_join_state() == _network_squad_join_state_searching)
	{
		if (item->game.open)
		{
			transport_address address;

			if (transport_secure_key_register(0, item->game.platform, false, &item->game.key_id, &item->game.key) &&
				transport_secure_address_decode(0, item->game.platform, &item->game.host_address, NETWORK_SERVER_PORT, &address))
			{
				network_game_client *game_client = global_network_game_client_get();
				network_game_join_parameters join_parameters;

				join_parameters.password[0] = 0;
				network_game_generate_join_game_token(join_parameters.join_token);

				if (game_client != NULL && network_game_client_initiate_join_game(game_client, &item->game, &join_parameters, &address))
				{
					change_join_state(_network_squad_join_state_joining);
					success = true;
				}
				else
				{
					network_game_abort();
					console_printf("failed to initiate join game procedures");
				}
			}
			else
			{
				console_printf("attempted to join a network game with a bogus key or platform or address");
			}
		}
		else
		{
			console_printf("attempted to join a closed game");
		}

		if (!success)
		{
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}
	else
	{
		console_printf("already joining a game...");
	}

	return success;
}

bool c_screen_network_squad_browser::create_new_squad_session(bool single_box)
{
	bool success = true;

	dispose_global_network_game_client();
	network_game_accept_remote_connections(!single_box);

	if (success && global_network_game_server_get() == NULL)
	{
		success = create_global_network_game_server();
	}

	if (success && global_network_game_client_get() == NULL)
	{
		success = create_global_network_game_client();
	}

	if (success)
	{
		network_game_server_pause_countdown(global_network_game_server_get(), true);
	}
	else
	{
		dispose_global_network_game_server();
		dispose_global_network_game_client();
		network_game_accept_remote_connections(false);
	}

	return success;
}

void c_screen_network_squad_browser::change_join_state(e_network_squad_join_state join_state)
{
	if (join_state == _network_squad_join_state_searching)
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();

		if (!create_global_network_game_client())
		{
			error(_error_silent, "failed to create network client to initiate game search");
		}
	}

	m_join_state = join_state;
}

void c_screen_network_squad_browser::advance_to_pregame_lobby_screen()
{
	s_screen_widget_setup_parameters parameters;

	parameters.flags = 0;
	parameters.controller_mask = NONE;
	parameters.channel = _gameshell_screen_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_multiplayer_pregame_lobby::load;
	parameters.load_function(&parameters);
}

void c_screen_network_squad_browser::advance_to_custom_game_profile_select_screen()
{
	s_screen_widget_setup_parameters parameters;

	parameters.flags = 0;
	parameters.controller_mask = NONE;
	parameters.channel = _gameshell_screen_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_custom_game_map_select::load;
	parameters.load_function(&parameters);
}
