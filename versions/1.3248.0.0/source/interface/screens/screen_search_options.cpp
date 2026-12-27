#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_filter_select.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_search_options.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_search_options.cpp"

/* ---------- public code */

c_search_options_list::c_search_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_search_options_list::item_selected),
	m_profile(NULL)
{
	m_list_data = user_interface_data_new_tracked("search options list", k_number_of_search_options_list_items, sizeof(s_list_item_datum), THIS_FILE, 42);
	match_assert(THIS_FILE, 43, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	if (user_interface_get_edit_player_profile_index() != NONE)
	{
		user_interface_end_player_profile_editing_nonblocking();
	}

	s_player_profile profile;
	long profile_index;
	user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
	user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);
	m_profile = user_interface_get_edit_player_profile();

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_search_options_list::~c_search_options_list()
{
	user_interface_save_edit_player_profile_nonblocking();
}

bool c_search_options_list::handle_event(s_event_record *event)
{
	if (event->type == _event_type_button_press && event->component == _controller_component_button_x)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_filter_select::load);
		parameters.load();

		return true;
	}

	return c_list_widget::handle_event(event);
}

void c_search_options_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);
	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters parameters;

		switch (index)
		{
		case 0:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_online_menu, _console_window, c_screen_network_squad_browser::load_for_xbox_live);
			if (user_interface_get_edit_player_profile_index() != NONE)
			{
				user_interface_end_player_profile_editing_nonblocking();
			}
			parameters.m_unknownC++;
			parameters.load();
			break;
		default:
			match_unreachable(THIS_FILE, 178);
		}
	}
}

c_screen_widget *(*c_screen_search_options::get_load_function())(c_screen_widget_setup_parameters *)
{
	return c_screen_search_options::load;
}

c_screen_search_options::c_screen_search_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget((e_screen_id)287, channel, window_index, controller_mask),
	m_list(controller_mask)
{
}

void c_screen_search_options::update()
{
	update_options();
	c_user_interface_widget::update();
}

bool c_screen_search_options::handle_event(s_event_record *event)
{
	return c_screen_widget::handle_event(event);
}
