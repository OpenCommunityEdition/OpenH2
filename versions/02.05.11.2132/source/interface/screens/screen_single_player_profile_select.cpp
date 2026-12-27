/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/processes/controller_signin_process.h"
#include "interface/screens/screen_gamertag_select.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list_item.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/transport/transport.h"
#include "saved_games/player_profile.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_single_player_profile_select.cpp"

enum
{
	k_maximum_displayed_profiles = 100,
	k_displayed_profile_name_length = 128,
	k_profile_index_create_new = 0
};

/* ---------- types */

struct s_player_profile_datum : s_datum_header
{
	long profile_index;
};

/* ---------- globals */

static wchar_t g_displayed_profile_names[k_maximum_displayed_profiles][k_displayed_profile_name_length];

/* ---------- public code */

c_player_profile_list::c_player_profile_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_player_profile_selected_slot(this, &c_player_profile_list::player_profile_selected)
{
	m_list_data = data_new_with_allocator("player profile list", k_maximum_displayed_profiles + 1, sizeof(s_player_profile_datum), user_interface_malloc);
	match_assert(THIS_FILE, 34, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_list_item_widget();
		match_assert(THIS_FILE, 41, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}
}

void c_player_profile_list::initialize()
{
	connect(&m_item_selected_signal, &m_player_profile_selected_slot);
	populate_player_profile_list_contents();
	c_list_widget::initialize();
}

void c_player_profile_list::dispose()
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

void c_player_profile_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 88, item!=NULL);
	match_vassert(THIS_FILE, 89, skin == _list_item_skin_default, "player profile list skin expected to be the default skin");

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 94, text!=NULL);
	match_assert(THIS_FILE, 95, 0<=absolute_index && absolute_index<=NUMBEROF(g_displayed_profile_names));

	if (absolute_index == 0)
	{
		text->get_text()->set_string(L"create new profile");
	}
	else
	{
		text->get_text()->set_string(g_displayed_profile_names[absolute_index - 1]);
	}
}

void c_player_profile_list::populate_player_profile_list_contents()
{
	player_profile profile;
	long display_index;
	word profiles_count;
	long index;
	long profile_indices[k_maximum_displayed_profiles];

	data_delete_all(m_list_data);
	remove_all_items();

	profiles_count = k_maximum_displayed_profiles;
	bool const include_default_profile = true;
	player_profiles_enumerate_available_to_controller(k_no_controller, &profiles_count, profile_indices, include_default_profile);

	s_player_profile_datum *list_item_datum;

	index = datum_new(m_list_data);
	list_item_datum = (s_player_profile_datum *)datum_get(m_list_data, index);
	list_item_datum->profile_index = k_profile_index_create_new;
	insert_item(m_list_items[0]);

	for (display_index = 1; display_index <= profiles_count; display_index++)
	{
		index = datum_new(m_list_data);
		list_item_datum = (s_player_profile_datum *)datum_get(m_list_data, index);
		list_item_datum->profile_index = profile_indices[display_index - 1];

		if (player_profile_get(list_item_datum->profile_index, &profile))
		{
			match_assert(THIS_FILE, 142, sizeof(profile.player_name)<=sizeof(g_displayed_profile_names[0]));
			ustrnzcpy(g_displayed_profile_names[display_index - 1], profile.player_name, NUMBEROF(profile.player_name));
		}
		else
		{
			g_displayed_profile_names[display_index - 1][0] = 0;
		}

		if (display_index < NUMBEROF(m_list_items))
		{
			insert_item(m_list_items[display_index]);
		}
	}

	set_focused_item_index(data_next_index(m_list_data, NONE));
}

void c_player_profile_list::player_profile_selected(s_event_record *const &event, long const &datum_index)
{
	s_player_profile_datum *list_item_datum = (s_player_profile_datum *)datum_try_and_get(m_list_data, datum_index);

	if (list_item_datum != NULL)
	{
		if (list_item_datum->profile_index == k_profile_index_create_new)
		{
			console_printf("player profile creation not supported");
		}
		else if (list_item_datum->profile_index != NONE)
		{
			player_profile profile;

			if (player_profile_get(list_item_datum->profile_index, &profile))
			{
				match_assert(THIS_FILE, 183, get_parent_screen()!=NULL);
				match_assert(THIS_FILE, 184, user_interface_get_active_process(get_parent_screen()->get_render_window())!=NULL);

				c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(get_parent_screen()->get_render_window());

				process->set_selected_profile();
				user_interface_controller_set_player_profile(event->controller, &profile);

				if (transport_network_available())
				{
					s_screen_widget_setup_parameters parameters;

					parameters.flags = 0;
					parameters.controller_mask = (short)FLAG(event->controller);
					parameters.channel = _gameshell_dialog_channel;
					parameters.window_index = _console_window;
					csmemset(&parameters.state, NONE, sizeof(parameters.state));
					parameters.load_function = c_screen_gamertag_select::load;
					parameters.load_function(&parameters);
				}
				else
				{
					process->set_cancelled_gamertag_selection();
					user_interface_go_back(get_parent_screen()->get_channel(), get_parent_screen()->get_render_window());
				}
			}
			else
			{
				error(_error_silent, "couldn't find the selected player profile!");
			}
		}
		else
		{
			error(_error_silent, "unknown problem selecting player profile");
		}
	}
}

c_screen_widget *c_screen_single_player_profile_select::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_single_player_profile_select *screen = UI_NEW c_screen_single_player_profile_select(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 235, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_single_player_profile_select::c_screen_single_player_profile_select(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_list(NULL)
{
	m_id = _screen_single_player_profile_select;
}

void c_screen_single_player_profile_select::allocate_interactive_child_widget_objects()
{
	m_list = UI_NEW c_player_profile_list(NONE);
	match_assert(THIS_FILE, 257, m_list!=NULL);
	m_list->set_allocated(true);
}

void c_screen_single_player_profile_select::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, m_list, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		rectangle2d bounds = { 100, -100, 80, 100 };

		m_list->set_bounds(&bounds);
		add_child_widget(m_list);
	}

	c_user_interface_widget::initialize();
}

bool c_screen_single_player_profile_select::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 308, event!=NULL);

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (user_interface_get_active_process(get_render_window()) != NULL)
			{
				match_assert(THIS_FILE, 322, user_interface_get_active_process(get_render_window())->get_process_id()==_process_controller_sign_in);

				c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(get_render_window());

				process->set_cancelled_profile_selection();
			}
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}
