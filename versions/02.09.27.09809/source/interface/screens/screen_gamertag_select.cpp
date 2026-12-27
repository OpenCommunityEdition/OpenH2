/*
SCREEN_GAMERTAG_SELECT.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_gamertag_passcode_entry.h"
#include "interface/screens/screen_gamertag_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_gamertag_select.cpp"

enum
{
	_gamertag_select_disclaimer_text = 2,

	k_maximum_enumerated_accounts = XONLINE_MAX_STORED_ONLINE_USERS
};

enum e_gamertag_item_type
{
	_gamertag_item_type_live = 0,
	_gamertag_item_type_non_live = 0x1023,
	_gamertag_item_type_create_new = 0x1971
};

/* ---------- types */

struct s_gamertag_item : s_datum_header
{
	short type;
	_XONLINE_USER user;
};

/* ---------- public code */

c_gamertag_list::c_gamertag_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_gamertag_selected_slot(this, &c_gamertag_list::gamertag_selected),
	m_last_memory_units_change_time(0)
{
	m_list_data = user_interface_data_new_tracked("gamertag list", k_maximum_gamertag_list_items, sizeof(s_gamertag_item), THIS_FILE, 34);
	match_assert(THIS_FILE, 35, m_list_data!=NULL);
	data_make_valid(m_list_data);
	connect(&m_item_selected_signal, &m_gamertag_selected_slot);
}

void c_gamertag_list::initialize()
{
	long index;
	c_screen_widget *parent_screen = get_parent_screen();
	c_static_wchar_string<256> no_xbox_live_string;
	c_static_wchar_string<256> create_account_string;
	parent_screen->get_string_by_string_id(_string_id_create_new_account, &create_account_string);
	parent_screen->get_string_by_string_id(_string_id_donot_sign_in, &no_xbox_live_string);

	remove_all_items();

	s_gamertag_item *new_entry;
	long absolute_index = 0;
	if (!user_interface_controller_is_anyone_signed_into_xbox_live())
	{
		ustrnzcpy(displayed_gamertag_names[absolute_index], no_xbox_live_string, NUMBEROF(displayed_gamertag_names[0]));
		index = datum_new(m_list_data);
		new_entry = DATUM_GET(m_list_data, index, s_gamertag_item);
		new_entry->type = _gamertag_item_type_non_live;
		csmemset(&new_entry->user, 0, sizeof(new_entry->user));
		insert_item(&m_list_items[absolute_index]);
		absolute_index++;
	}

	c_static_wchar_string<256> guest_name_format;
	user_interface_global_string_get(_string_id_guest_of_ascii_gamertag_unicode_format_string, &guest_name_format);

	_XONLINE_USER all_accounts[k_maximum_enumerated_accounts];
	word live_account_count = (word)online_enumerate_accounts(_controller0, all_accounts);

	_XONLINE_USER signed_in_live_accounts[k_number_of_controllers];
	e_controller_index controller_index;
	for (controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			user_interface_controller_get_xbox_live_account(controller_index, &signed_in_live_accounts[controller_index]);
		}
		else
		{
			csmemset(&signed_in_live_accounts[controller_index], 0, sizeof(signed_in_live_accounts[controller_index]));
		}
	}

	for (long i = 0; i < live_account_count; i++)
	{
		char const *gamertag = online_user_get_gamertag(&all_accounts[i]);
		word guest_number = get_first_available_guest_for_account(&all_accounts[i], signed_in_live_accounts);
		match_assert(THIS_FILE, 102, absolute_index<k_maximum_gamertag_list_items);

		if (guest_number != 0)
		{
			index = datum_new(m_list_data);
			new_entry = DATUM_GET(m_list_data, index, s_gamertag_item);
			csmemcpy(&new_entry->user, &all_accounts[i], sizeof(new_entry->user));
			online_user_set_guest(&new_entry->user, guest_number);
			usnzprintf(displayed_gamertag_names[absolute_index], NUMBEROF(displayed_gamertag_names[0]), guest_name_format, guest_number, gamertag);
		}
		else
		{
			index = datum_new(m_list_data);
			new_entry = DATUM_GET(m_list_data, index, s_gamertag_item);
			csmemcpy(&new_entry->user, &all_accounts[i], sizeof(new_entry->user));
			usnzprintf(displayed_gamertag_names[absolute_index], NUMBEROF(displayed_gamertag_names[0]), L"%hs", gamertag);
		}

		if (absolute_index < NUMBEROF(m_list_items))
		{
			insert_item(&m_list_items[absolute_index]);
		}
		absolute_index++;
	}

	ustrnzcpy(displayed_gamertag_names[absolute_index], create_account_string, NUMBEROF(displayed_gamertag_names[0]));
	index = datum_new(m_list_data);
	new_entry = DATUM_GET(m_list_data, index, s_gamertag_item);
	csmemset(&new_entry->user, 0, sizeof(new_entry->user));
	new_entry->type = _gamertag_item_type_create_new;
	if (absolute_index < NUMBEROF(m_list_items))
	{
		insert_item(&m_list_items[absolute_index]);
	}
	absolute_index++;

	m_last_memory_units_change_time = input_get_memory_units_last_change_time();

	c_list_widget::initialize();
	try_setting_list_to_last_used_profile();
}

void c_gamertag_list::refresh_gamertag_list_if_needed()
{
	if (input_get_memory_units_last_change_time() != m_last_memory_units_change_time)
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize_with_flags(
			FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
			get_controller_mask(),
			_user_interface_channel_gameshell_dialog,
			_console_window,
			&c_screen_gamertag_select::load);
		parameters.load();
	}
}

void c_gamertag_list::try_setting_list_to_last_used_profile()
{
	e_controller_index controller_index = get_first_responding_controller();
	c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(controller_index);
	long profile_index = sign_in_setup->get_player_profile();
	s_player_profile profile;
	if (player_profile_get(profile_index, &profile))
	{
		c_static_string<XONLINE_GAMERTAG_SIZE> profile_name(profile.last_used_gamertag);
		if (profile_name.length() > 0)
		{
			c_data_iterator<s_gamertag_item> iterator;
			iterator.begin(m_list_data);
			while (iterator.next())
			{
				s_gamertag_item *datum = iterator.get_datum();
				if (datum->type != _gamertag_item_type_non_live && datum->type != _gamertag_item_type_create_new)
				{
					char const *gamertag = online_user_get_gamertag(&datum->user);
					if (profile_name.is_equal(gamertag))
					{
						restore_focused_list_item_by_datum_index(iterator.get_index());
						break;
					}
				}
			}
		}
	}
}

void c_gamertag_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 229, item!=NULL);

	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text != NULL)
	{
		long data_index = item->get_data_index();
		short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
		match_assert(THIS_FILE, 238, 0<=absolute_index && absolute_index<NUMBEROF(displayed_gamertag_names));
		text->set_string(displayed_gamertag_names[absolute_index]);
	}
}

void c_gamertag_list::gamertag_selected(s_event_record * const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_gamertag_item *datum = DATUM_GET(m_list_data, datum_index, s_gamertag_item);
		if (datum->type == _gamertag_item_type_create_new)
		{
			display_error_dialog_ok_cancel(
				_user_interface_channel_gameshell_dialog,
				_ui_error_confirm_boot_to_dash,
				_console_window,
				FLAG(event->controller),
				&c_gamertag_list::gamertag_creation_confirmation,
				NULL,
				NULL);
		}
		else if (datum->type == _gamertag_item_type_non_live)
		{
			if (user_interface_beta_version())
			{
				user_interface_play_sound(_user_interface_sound_effect_error);
			}
			else
			{
				if (!user_interface_controller_is_player_profile_valid(event->controller))
				{
					c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
					sign_in_setup->sign_in(NULL);
				}
				get_parent_screen()->transition_out();
			}
		}
		else
		{
			c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
			sign_in_setup->set_live_account(&datum->user);
			if (online_account_requires_passcode(&datum->user))
			{
				c_screen_widget_setup_parameters parameters;
				parameters.initialize_with_flags(
					FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					_console_window,
					&c_screen_gamertag_passcode_entry::load);
				parameters.load();
			}
			else
			{
				sign_in_setup->sign_in(NULL);
				get_parent_screen()->transition_out();
			}
		}
	}
}

bool c_gamertag_list::gamertag_creation_confirmation(e_controller_index controller_index)
{
	bool result = true;
#ifndef TAG_BUILD
	xbox_dashboard_launch(_dashboard_launch_new_account);
#endif
	return result;
}

word c_gamertag_list::get_first_available_guest_for_account(_XONLINE_USER *account, _XONLINE_USER * const signed_in_accounts)
{
	word guest_number = 0;
	bool found_match = false;
	for (long candidate = 1; candidate <= k_maximum_online_user_guest_number && guest_number == 0; candidate++)
	{
		guest_number = (word)candidate;
		for (e_controller_index controller = first_controller(); controller != k_no_controller && guest_number != 0; controller = next_controller(controller))
		{
			bool const match_guests = false;
			if (online_users_are_identical(online_user_get_xuid(&signed_in_accounts[controller]), online_user_get_xuid(account), match_guests))
			{
				found_match = true;
				if (online_user_get_guest_number(&signed_in_accounts[controller]) == candidate)
				{
					guest_number = 0;
				}
			}
		}
	}
	return found_match ? guest_number : 0;
}

c_screen_widget *c_screen_gamertag_select::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_gamertag_select *screen = UI_NEW(THIS_FILE, 366)
		c_screen_gamertag_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 367, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_gamertag_select::c_screen_gamertag_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_gamertag_select, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask)
{
}

bool c_screen_gamertag_select::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 389, event!=NULL);

	if (event->type == _event_type_button_press &&
		(event->component == _controller_component_button_back || event->component == _controller_component_button_b))
	{
		transition_out();
		if (user_interface_get_edit_player_profile_index() != NONE)
		{
			user_interface_end_player_profile_editing_nonblocking();
		}
		handled = true;
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_gamertag_select::update()
{
	m_list.refresh_gamertag_list_if_needed();
	e_region region = get_current_region();
	c_text_widget *disclaimer_text = try_and_get_nth_text_widget(_gamertag_select_disclaimer_text);
	if (disclaimer_text != NULL)
	{
		disclaimer_text->set_visible(region == _region_north_america);
	}
	c_user_interface_widget::update();
}
