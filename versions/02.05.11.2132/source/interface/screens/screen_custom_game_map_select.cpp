/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_custom_game_menu.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_custom_game_map_select.cpp"

enum
{
	k_number_of_multiplayer_levels = 8
};

/* ---------- types */

struct s_custom_game_map_datum
{
	short identifier;
};

/* ---------- globals */

wchar_t *g_level_names[k_number_of_multiplayer_levels] =
{
	L"Lockout",
	L"Burial Mounds",
	L"Ascension",
	L"Overboard",
	L"Cloud City",
	L"Waterworks",
	L"Midship",
	L"Cyclotron"
};

/* ---------- public code */

c_custom_game_map_list::c_custom_game_map_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_custom_game_map_list::custom_game_map_selected)
{
	m_list_data = data_new_with_allocator("custom game map list", NUMBEROF(g_level_names), sizeof(s_custom_game_map_datum), user_interface_malloc);
	match_assert(THIS_FILE, 45, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_list_item_widget();
		match_assert(THIS_FILE, 52, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}
}

void c_custom_game_map_list::initialize()
{
	for (long i = 0; i < (long)NUMBEROF(g_level_names); i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	c_list_widget::initialize();
}

void c_custom_game_map_list::dispose()
{
	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_custom_game_map_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 94, item!=NULL);
	match_vassert(THIS_FILE, 95, skin == _list_item_skin_default, "custom game map list skin expected to be the default skin");

	long datum_index = item->get_data_index();

	if (datum_index != NONE)
	{
		short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

		match_assert(THIS_FILE, 103, text!=NULL);
		match_assert(THIS_FILE, 104, 0<=absolute_index && absolute_index<NUMBEROF(g_level_names));

		text->get_text()->set_string(g_level_names[absolute_index]);
	}
}

void c_custom_game_map_list::custom_game_map_selected(s_event_record *const &event, long const &datum_index)
{
	short level_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	if (level_index >= 0 && level_index < (long)NUMBEROF(g_level_names))
	{
		char const *map_name = multiplayer_level_number_to_path(level_index);
		network_game_server *server = global_network_game_server_get();

		if (server != NULL)
		{
			network_game_server_change_map_name(server, map_name);

			s_screen_widget_setup_parameters parameters;

			parameters.flags = 0;
			parameters.controller_mask = NONE;
			parameters.channel = _gameshell_screen_channel;
			parameters.window_index = _console_window;
			csmemset(&parameters.state, NONE, sizeof(parameters.state));
			parameters.load_function = c_screen_custom_game_profile_select::load;
			parameters.load_function(&parameters);
		}
		else
		{
			error(_error_silent, "there is no network server - cannot set the map");
		}
	}
	else
	{
		error(_error_silent, "!!! INVALID MAP !!!");
	}
}

c_screen_widget *c_screen_custom_game_map_select::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_map_select *screen = UI_NEW c_screen_custom_game_map_select(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 161, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_custom_game_map_select::c_screen_custom_game_map_select(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_list(NULL)
{
	m_id = _screen_custom_game_map_select;
}

void c_screen_custom_game_map_select::allocate_interactive_child_widget_objects()
{
	m_list = UI_NEW c_custom_game_map_list(NONE);
	match_assert(THIS_FILE, 183, m_list!=NULL);
	m_list->set_allocated(true);
}

void c_screen_custom_game_map_select::initialize(s_screen_widget_setup_parameters *parameters)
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
