/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_custom_game_menu.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "saved_games/game_variant.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_custom_game_menu.cpp"

enum
{
	k_saved_game_file_index_create_new = 0
};

/* ---------- types */

struct s_custom_game_profile_item : s_datum_header
{
	long saved_game_file_index;
};

/* ---------- public code */

c_custom_game_profile_list::c_custom_game_profile_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_custom_game_profile_list::custom_game_profile_selected)
{
	m_list_data = data_new_with_allocator("custom game profile list", NUMBEROF(displayed_profile_names) + 1, sizeof(s_custom_game_profile_item), user_interface_malloc);
	match_assert(THIS_FILE, 36, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_list_item_widget();
		match_assert(THIS_FILE, 43, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}

	populate_custom_game_profile_list_contents();
}

void c_custom_game_profile_list::initialize()
{
	connect(&m_item_selected_signal, &m_item_selected_slot);
	c_list_widget::initialize();
}

void c_custom_game_profile_list::dispose()
{
	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_custom_game_profile_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 82, item!=NULL);
	match_vassert(THIS_FILE, 83, skin == _list_item_skin_default, "custom game list skin expected to be the default skin");

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 88, text!=NULL);
	match_assert(THIS_FILE, 89, 0<=absolute_index && absolute_index<NUMBEROF(displayed_profile_names)+1);

	if (absolute_index == 0)
	{
		text->get_text()->set_string(L"create new custom game");
	}
	else
	{
		text->get_text()->set_string(displayed_profile_names[absolute_index - 1]);
	}
}

void c_custom_game_profile_list::populate_custom_game_profile_list_contents()
{
	long profile_indices[k_maximum_displayed_custom_game_profiles];
	word profiles_count = k_maximum_displayed_custom_game_profiles;
	long index;
	long display_index;
	s_custom_game_profile_item *list_item_datum;

	game_variants_enumerate_available_to_controller(k_no_controller, &profiles_count, profile_indices);

	index = datum_new(m_list_data);
	list_item_datum = (s_custom_game_profile_item *)datum_get(m_list_data, index);
	list_item_datum->saved_game_file_index = k_saved_game_file_index_create_new;

	for (display_index = 1; display_index <= profiles_count; display_index++)
	{
		game_variant variant;

		index = datum_new(m_list_data);
		list_item_datum = (s_custom_game_profile_item *)datum_get(m_list_data, index);
		list_item_datum->saved_game_file_index = profile_indices[display_index - 1];

		if (game_variant_get(list_item_datum->saved_game_file_index, &variant))
		{
			match_assert(THIS_FILE, 132, sizeof(variant.human_readable_game_description)<=sizeof(displayed_profile_names[0]));
			ustrnzcpy(displayed_profile_names[display_index - 1], variant.human_readable_game_description, NUMBEROF(variant.human_readable_game_description));
		}
		else
		{
			displayed_profile_names[display_index - 1][0] = 0;
		}
	}

	set_focused_item_index(data_next_index(m_list_data, NONE));
}

void c_custom_game_profile_list::custom_game_profile_selected(s_event_record *const &event, long const &datum_index)
{
	s_custom_game_profile_item *list_item_datum = (s_custom_game_profile_item *)datum_try_and_get(m_list_data, datum_index);

	if (list_item_datum != NULL)
	{
		if (list_item_datum->saved_game_file_index == k_saved_game_file_index_create_new)
		{
			console_printf("custom game creation not supported");
		}
		else if (list_item_datum->saved_game_file_index != NONE)
		{
			game_variant variant;

			if (game_variant_get(list_item_datum->saved_game_file_index, &variant))
			{
				network_game_server *server = global_network_game_server_get();

				if (server != NULL)
				{
					network_game_server_change_game_variant(server, &variant);
					advance_to_pregame_lobby_screen();
				}
				else
				{
					error(_error_silent, "no network game server?!");
				}
			}
			else
			{
				error(_error_silent, "couldn't find the selected custom game profile!");
			}
		}
		else
		{
			error(_error_silent, "unknown problem selecting custom game");
		}
	}
}

void c_custom_game_profile_list::advance_to_pregame_lobby_screen()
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

c_screen_widget *c_screen_custom_game_profile_select::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW c_screen_custom_game_profile_select(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 218, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_custom_game_profile_select::c_screen_custom_game_profile_select(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_list(NULL)
{
	m_id = _screen_custom_game_profile_select;
}

void c_screen_custom_game_profile_select::allocate_interactive_child_widget_objects()
{
	m_list = UI_NEW c_custom_game_profile_list(NONE);
	match_assert(THIS_FILE, 240, m_list!=NULL);
	m_list->set_allocated(true);
}

void c_screen_custom_game_profile_select::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, m_list, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		add_child_widget(m_list);

		rectangle2d bounds = { 100, -100, 80, 100 };
		m_list->set_bounds(&bounds);
	}

	c_user_interface_widget::initialize();
}
