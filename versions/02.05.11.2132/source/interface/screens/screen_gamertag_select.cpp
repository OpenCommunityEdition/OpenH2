/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/processes/controller_signin_process.h"
#include "interface/screens/screen_gamertag_passcode_entry.h"
#include "interface/screens/screen_gamertag_select.h"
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
#include "networking/online/online.h"
#ifdef _XBOX
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"
#endif
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_gamertag_select.cpp"

enum
{
	_gamertag_list_item_no_account = 0,
	_gamertag_list_item_new_account
};

enum
{
	k_maximum_online_accounts = 16
};

/* ---------- types */

struct s_gamertag_datum : s_datum_header
{
	s_online_user account;
};

/* ---------- public code */

c_gamertag_list::c_gamertag_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_gamertag_selected_slot(this, &c_gamertag_list::gamertag_selected)
{
	m_list_data = data_new_with_allocator("gamertag list", k_maximum_gamertag_list_items, sizeof(s_gamertag_datum), user_interface_malloc);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_list_item_widget();
		match_assert(THIS_FILE, 37, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}
}

void c_gamertag_list::initialize()
{
#ifdef _XBOX
	_XONLINE_USER all_accounts[k_maximum_online_accounts];
	_XONLINE_USER signed_in_live_accounts[k_number_of_controllers];
	word live_account_count;
#endif
	s_gamertag_datum *list_item_datum;
	long index;
	long absolute_index;

	connect(&m_item_selected_signal, &m_gamertag_selected_slot);
	remove_all_items();
	absolute_index = 0;

	usnzprintf(displayed_gamertag_names[absolute_index], k_displayed_gamertag_name_length, L"don't logon to xbox live");
	index = datum_new(m_list_data);
	list_item_datum = (s_gamertag_datum *)datum_get(m_list_data, index);
	csmemset(&list_item_datum->account, 0, sizeof(list_item_datum->account));
	insert_item(m_list_items[absolute_index]);
	absolute_index++;

	usnzprintf(displayed_gamertag_names[absolute_index], k_displayed_gamertag_name_length, L"create new live account");
	index = datum_new(m_list_data);
	list_item_datum = (s_gamertag_datum *)datum_get(m_list_data, index);
	csmemset(&list_item_datum->account, 0, sizeof(list_item_datum->account));
	insert_item(m_list_items[absolute_index]);

#ifdef _XBOX
	live_account_count = online_enumerate_accounts(0, all_accounts);

	char controller_index;

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_selected(controller_index))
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
		bool already_signed_in = false;

		absolute_index++;
		match_assert(THIS_FILE, 101, absolute_index<k_maximum_gamertag_list_items);
		usnzprintf(displayed_gamertag_names[absolute_index], k_displayed_gamertag_name_length, L"%hs", all_accounts[i].szGamertag);
		index = datum_new(m_list_data);
		list_item_datum = (s_gamertag_datum *)datum_get(m_list_data, index);
		csmemcpy(&list_item_datum->account, &all_accounts[i], sizeof(list_item_datum->account));

		if (absolute_index < NUMBEROF(m_list_items))
		{
			insert_item(m_list_items[absolute_index]);
		}

		for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			if (signed_in_live_accounts[controller_index].xuid.userid == all_accounts[i].xuid.userid)
			{
				already_signed_in = true;
				break;
			}
		}

		if (already_signed_in)
		{
			absolute_index++;
			match_assert(THIS_FILE, 130, absolute_index<k_maximum_gamertag_list_items);
			usnzprintf(displayed_gamertag_names[absolute_index], k_displayed_gamertag_name_length, L"Guest of %hs", all_accounts[i].szGamertag);
			index = datum_new(m_list_data);
			list_item_datum = (s_gamertag_datum *)datum_get(m_list_data, index);
			csmemcpy(&list_item_datum->account, &all_accounts[i], sizeof(list_item_datum->account));
			list_item_datum->account.xuid.user_flags |= XONLINE_USER_GUEST_MASK;

			if (absolute_index < NUMBEROF(m_list_items))
			{
				insert_item(m_list_items[absolute_index]);
			}
		}
	}
#endif

	c_list_widget::initialize();
}

void c_gamertag_list::dispose()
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

void c_gamertag_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 180, item!=NULL);
	match_vassert(THIS_FILE, 181, skin == _list_item_skin_default, "gamertag list skin expected to be the default skin");

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 186, text!=NULL);
	match_assert(THIS_FILE, 187, 0<=absolute_index && absolute_index<NUMBEROF(displayed_gamertag_names));

	text->get_text()->set_string(displayed_gamertag_names[absolute_index]);
}

void c_gamertag_list::gamertag_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	if (absolute_index == _gamertag_list_item_no_account)
	{
		c_screen_widget *parent = get_parent_screen();

		match_assert(THIS_FILE, 206, parent!=NULL);
		match_assert(THIS_FILE, 207, user_interface_get_active_process(parent->get_render_window())!=NULL);
		match_assert(THIS_FILE, 208, user_interface_get_active_process(parent->get_render_window())->get_process_id()==_process_controller_sign_in);

		c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(parent->get_render_window());

		process->set_cancelled_gamertag_selection();
		user_interface_dispose_screen(parent);
	}
	else if (absolute_index == _gamertag_list_item_new_account)
	{
		xbox_dashboard_launch(_dashboard_launch_new_account);
	}
	else
	{
#ifdef _XBOX
		s_gamertag_datum *gamertag = (s_gamertag_datum *)datum_get(m_list_data, datum_index);

		user_interface_controller_set_xbox_live_account(event->controller, &gamertag->account);

		if (online_account_requires_passcode(&gamertag->account))
		{
			s_screen_widget_setup_parameters parameters;

			parameters.flags = 0;
			parameters.controller_mask = (short)FLAG(event->controller);
			parameters.channel = _gameshell_dialog_channel;
			parameters.window_index = _console_window;
			csmemset(&parameters.state, NONE, sizeof(parameters.state));
			parameters.load_function = c_screen_gamertag_passcode_entry::load;
			parameters.load_function(&parameters);
		}
		else
		{
			byte null_passcode[XONLINE_PASSCODE_LENGTH] = { 0 };

			match_assert(THIS_FILE, 249, get_parent_screen()!=NULL);
			match_assert(THIS_FILE, 250, user_interface_get_active_process(get_parent_screen()->get_render_window())!=NULL);
			match_assert(THIS_FILE, 251, user_interface_get_active_process(get_parent_screen()->get_render_window())->get_process_id()==_process_controller_sign_in);

			c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(get_parent_screen()->get_render_window());

			process->set_selected_gamertag();
			user_interface_controller_verify_xbox_live_account_passcode(event->controller, null_passcode);
			user_interface_dispose_screen(get_parent_screen());
		}
#else
		console_printf("there is no gamertag sign in on this platform");
#endif
	}
}

c_screen_widget *c_screen_gamertag_select::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_gamertag_select *screen = UI_NEW c_screen_gamertag_select(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 277, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_gamertag_select::c_screen_gamertag_select(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_list(NULL)
{
	m_id = _screen_gamertag_select;
}

void c_screen_gamertag_select::allocate_interactive_child_widget_objects()
{
	m_list = UI_NEW c_gamertag_list(NONE);
	match_assert(THIS_FILE, 299, m_list!=NULL);
	m_list->set_allocated(true);
}

void c_screen_gamertag_select::initialize(s_screen_widget_setup_parameters *parameters)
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

bool c_screen_gamertag_select::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 350, event!=NULL);

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (user_interface_get_active_process(get_render_window()) != NULL)
			{
				match_assert(THIS_FILE, 364, user_interface_get_active_process(get_render_window())->get_process_id()==_process_controller_sign_in);

				c_controller_sign_in_process *process = (c_controller_sign_in_process *)user_interface_get_active_process(get_render_window());

				process->set_cancelled_gamertag_selection();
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
