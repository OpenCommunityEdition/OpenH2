/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_voice_message_record.h"
#include "interface/screens/screen_xbox_live_message_send.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/voice.h"
#include "networking/online/voice_xbox.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_xbox_live_message_send.cpp"

enum
{
	_message_send_message_text = 2,
	_message_send_voice_text = 4,
	_message_send_voice_progress_bitmap = 6
};

/* ---------- types */

struct s_xbox_live_message_send_item_datum : s_datum_header
{
	short item;
};

/* ---------- globals */

byte g_voice_buffer[k_maximum_voice_attachment_size];
dword g_voice_buffer_size;
dword g_voice_buffer_duration_milliseconds;

/* ---------- public code */

c_xbox_live_message_send_list::c_xbox_live_message_send_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_message_type(_message_type_chatter),
	m_message(NULL),
	m_spam_recipient_xuids(NULL),
	m_spam_recipient_count(0),
	m_message_task_index(NONE),
	m_use_gamertag(false),
	m_item_selected_slot(this, &c_xbox_live_message_send_list::item_selected)
{
	m_message_text[0] = L'\0';
	g_voice_buffer_size = 0;
	g_voice_buffer_duration_milliseconds = 0;
	csmemset(g_voice_buffer, 0, sizeof(g_voice_buffer));

	m_list_data = user_interface_data_new_tracked("xbox live message send list", k_number_of_xbox_live_message_send_items, sizeof(s_xbox_live_message_send_item_datum), THIS_FILE, 53);
	match_assert(THIS_FILE, 54, m_list_data!=NULL);
	data_make_valid(m_list_data);

	bool can_add_text = user_interface_controller_voice_allowed(get_first_responding_controller());
	bool can_add_voice = can_add_text;
	bool allow_send = true;

	if (allow_send)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_xbox_live_message_send_item_datum)->item = _xbox_live_message_send_item_send;
	}
	if (can_add_text)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_xbox_live_message_send_item_datum)->item = _xbox_live_message_send_item_text_attachment;
	}
	if (can_add_voice)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_xbox_live_message_send_item_datum)->item = _xbox_live_message_send_item_voice_attachment;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_xbox_live_message_send_list::~c_xbox_live_message_send_list()
{
	if (m_message != NULL)
	{
		ui_track_delete(m_message);
		m_message = NULL;
	}
}

void c_xbox_live_message_send_list::initialize()
{
	match_assert(THIS_FILE, 88, m_message==NULL);

	m_message = UI_NEW(THIS_FILE, 91) c_online_message_send();
	if (m_message == NULL)
	{
		error(_error_silent, "failed to create message handle!");
	}

	c_list_widget::initialize();
}

void c_xbox_live_message_send_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const table[k_number_of_xbox_live_message_send_items] =
	{
		{ _xbox_live_message_send_item_send, _string_id_send_message },
		{ _xbox_live_message_send_item_text_attachment, _string_id_add_text_attachment },
		{ _xbox_live_message_send_item_voice_attachment, _string_id_add_voice_attachment },
	};

	format_text_item(item, skin, 0, table, k_number_of_xbox_live_message_send_items);
}

void c_xbox_live_message_send_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	c_screen_xbox_live_message_send *parent_screen = static_cast<c_screen_xbox_live_message_send *>(get_parent_screen());

	if (!parent_screen->going_away())
	{
		if (online_connection_established())
		{
			if (datum_index != NONE)
			{
				switch (DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index))
				{
				case _xbox_live_message_send_item_send:
					send_message(event);
					break;
				case _xbox_live_message_send_item_text_attachment:
					add_text_attachment(event);
					break;
				case _xbox_live_message_send_item_voice_attachment:
					add_voice_attachment(event);
					break;
				}
			}
		}
		else
		{
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
		console_printf("waiting for XHV to swallow our voice load...");
	}
}

void c_xbox_live_message_send_list::add_text_attachment(s_event_record *const &event)
{
	if (ustrnlen(m_message_text, k_maximum_text_attachment_length) == 0)
	{
		set_default_text();
	}

	virtual_keyboard_invoke(event->controller, _context_text_message, m_message_text, k_maximum_text_attachment_length);
}

void c_xbox_live_message_send_list::add_voice_attachment(s_event_record *const &event)
{
	if (voice_device_is_connected(event->controller))
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(FLAG(event->controller), _user_interface_channel_game_error, _console_window, c_screen_voice_message_record::load);

		c_screen_voice_message_record *screen = static_cast<c_screen_voice_message_record *>(parameters.load());
		g_voice_buffer_size = 0;
		g_voice_buffer_duration_milliseconds = 0;

		if (screen != NULL)
		{
			screen->set_message_buffer(g_voice_buffer, sizeof(g_voice_buffer), &g_voice_buffer_size, &g_voice_buffer_duration_milliseconds);
		}
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

dword c_xbox_live_message_send_list::get_voice_buffer_duration_milliseconds()
{
	return g_voice_buffer_duration_milliseconds;
}

void c_xbox_live_message_send_list::send_message(s_event_record *const &event)
{
	s_transport_secure_identifier const *gateway = NULL;
	bool use_spam_list = (m_spam_recipient_xuids != NULL && m_spam_recipient_count > 0);
	s_xuid const *recipient_list;
	long recipient_count;
	s_target_online_player player;

	if (use_spam_list)
	{
		match_assert(THIS_FILE, 215, m_spam_recipient_count<=k_maximum_number_of_message_recipients);
		recipient_list = m_spam_recipient_xuids;
		recipient_count = m_spam_recipient_count;
	}
	else if (!m_use_gamertag)
	{
		user_interface_get_target_player(&player);
		recipient_list = user_interface_get_target_player_xuid(&player);
		recipient_count = (recipient_list != NULL && recipient_list->userid != 0) ? 1 : 0;
	}

	if (m_message_type == _message_type_game_invite)
	{
		gateway = user_interface_game_settings_get_session_gateway();
	}

	bool sent = true;
	bool has_voice_attachment = false;
	if (g_voice_buffer_size > 0 &&
		g_voice_buffer_duration_milliseconds > 0 &&
		voice_message_header_valid(g_voice_buffer, g_voice_buffer_size))
	{
		has_voice_attachment = true;
	}

	if (m_message != NULL)
	{
		if (m_message_type != _message_type_chatter || m_message_text[0] != L'\0' || has_voice_attachment)
		{
			m_message->attach_text(m_message_text);
			if (has_voice_attachment)
			{
				m_message->attach_voice(g_voice_buffer, g_voice_buffer_size, g_voice_buffer_duration_milliseconds);
			}
			m_message->set_type(m_message_type);

			if (!m_use_gamertag)
			{
				m_message_task_index = m_message->send_message(event->controller, recipient_list, recipient_count);
			}
			else
			{
				s_target_online_player target;
				user_interface_get_target_player(&target);
				m_message_task_index = m_message->send_message_by_gamertag(event->controller, user_interface_get_target_player_gamertag(&target));
			}

			m_message = NULL;
		}
		else
		{
			user_interface_play_sound(_user_interface_sound_effect_error);
			sent = false;
		}
	}
	else
	{
		error(_error_silent, "message send is failing because it was not allocated");
	}

	if (sent)
	{
		c_screen_xbox_live_message_send *parent_screen = static_cast<c_screen_xbox_live_message_send *>(get_parent_screen());
		parent_screen->go_away();
	}
}

void c_xbox_live_message_send_list::set_default_text()
{
	c_static_wchar_string<k_maximum_text_attachment_length> default_text;

	switch (m_message_type)
	{
	case _message_type_friend_request:
		get_parent_screen()->get_string_by_string_id(_string_id_default_friend_text, &default_text);
		break;
	case _message_type_clan_request:
		get_parent_screen()->get_string_by_string_id(_string_id_default_clan_text, &default_text);
		break;
	case _message_type_game_invite:
		get_parent_screen()->get_string_by_string_id(_string_id_default_party_text, &default_text);
		break;
	default:
		get_parent_screen()->get_string_by_string_id(_string_id_default_message_text, &default_text);
		break;
	}

	ustrnzcpy(m_message_text, default_text, k_maximum_text_attachment_length);
	user_interface_parse_string(m_message_text, k_maximum_text_attachment_length);
}

c_screen_xbox_live_message_send *c_screen_xbox_live_message_send::allocate(c_screen_widget_setup_parameters *parameters, e_online_message_type message_type, bool use_gamertag)
{
	c_screen_xbox_live_message_send *screen = UI_NEW(THIS_FILE, 327) c_screen_xbox_live_message_send(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	if (screen != NULL)
	{
		screen->set_allocated(true);
		screen->set_message_type(message_type);
		screen->set_use_gamertag(use_gamertag);
		user_interface_advance_to_screen(screen, parameters);
	}
	else
	{
		error(_error_silent, "c_screen_xbox_live_message_send::allocate failed to allocate memory for a new message");
	}

	return screen;
}

c_screen_widget *c_screen_xbox_live_message_send::load_for_friend_request(c_screen_widget_setup_parameters *parameters)
{
	return allocate(parameters, _message_type_friend_request, false);
}

c_screen_widget *c_screen_xbox_live_message_send::load_for_clan_request(c_screen_widget_setup_parameters *parameters)
{
	return allocate(parameters, _message_type_clan_request, false);
}

c_screen_widget *c_screen_xbox_live_message_send::load_for_friend_request_by_gamertag(c_screen_widget_setup_parameters *parameters)
{
	return allocate(parameters, _message_type_friend_request, true);
}

c_screen_widget *c_screen_xbox_live_message_send::load_for_clan_request_by_gamertag(c_screen_widget_setup_parameters *parameters)
{
	return allocate(parameters, _message_type_clan_request, true);
}

c_screen_widget *c_screen_xbox_live_message_send::load_for_game_invite(c_screen_widget_setup_parameters *parameters)
{
	return allocate(parameters, _message_type_game_invite, false);
}

c_screen_widget *c_screen_xbox_live_message_send::load_for_chatter(c_screen_widget_setup_parameters *parameters)
{
	return allocate(parameters, _message_type_chatter, false);
}

c_screen_widget *(*c_screen_xbox_live_message_send::get_load_function())(c_screen_widget_setup_parameters *)
{
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *);

	switch (m_list.get_message_type())
	{
	case _message_type_friend_request:
		load_function = m_list.get_use_gamertag() ? load_for_friend_request_by_gamertag : load_for_friend_request;
		break;
	case _message_type_clan_request:
		load_function = m_list.get_use_gamertag() ? load_for_clan_request_by_gamertag : load_for_clan_request;
		break;
	case _message_type_game_invite:
		load_function = load_for_game_invite;
		break;
	case _message_type_chatter:
		load_function = load_for_chatter;
		break;
	default:
		load_function = NULL;
		break;
	}

	return load_function;
}

c_screen_xbox_live_message_send::c_screen_xbox_live_message_send(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_xbox_live_message_send, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask),
	m_going_away(false),
	m_spam_type(_message_spam_type_none)
{
}

bool c_screen_xbox_live_message_send::handle_event(s_event_record *event)
{
	bool handled = going_away();
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_xbox_live_message_send::update()
{
	c_text_widget *message_text = try_and_get_nth_text_widget(_message_send_message_text);
	c_bitmap_widget *voice_progress_bar = try_and_get_nth_bitmap_widget(_message_send_voice_progress_bitmap);
	c_text_widget *voice_label = try_and_get_nth_text_widget(_message_send_voice_text);

	switch (m_list.get_message_type())
	{
	case _message_type_friend_request:
		m_header_text.set_string_from_string_id(_string_id_friend_request_message_header);
		break;
	case _message_type_clan_request:
		m_header_text.set_string_from_string_id(_string_id_clan_request_message_header);
		break;
	case _message_type_game_invite:
		if (m_spam_type == _message_spam_type_friends)
		{
			m_header_text.set_string_from_string_id(_string_id_party_invite_message_to_friends_header);
		}
		else if (m_spam_type == _message_spam_type_clan)
		{
			m_header_text.set_string_from_string_id(_string_id_party_invite_message_to_clanmates_header);
		}
		else
		{
			m_header_text.set_string_from_string_id(_string_id_party_invite_message_header);
		}
		break;
	default:
		if (m_spam_type == _message_spam_type_friends)
		{
			m_header_text.set_string_from_string_id(_string_id_title_message_to_friends_header);
		}
		else if (m_spam_type == _message_spam_type_clan)
		{
			m_header_text.set_string_from_string_id(_string_id_title_message_to_clanmates_header);
		}
		else
		{
			m_header_text.set_string_from_string_id(_string_id_title_message_header);
		}
		break;
	}

	if (message_text != NULL)
	{
		message_text->set_string(m_list.get_message_text());
	}

	if (voice_progress_bar != NULL)
	{
		dword duration = g_voice_buffer_duration_milliseconds;
		real progress = static_cast<real>(duration) / k_maximum_voice_message_duration_milliseconds;
		voice_progress_bar->set_progress(progress);
	}

	if (voice_label != NULL)
	{
		if (g_voice_buffer_duration_milliseconds > 0)
		{
			voice_label->set_string_from_string_id(_string_id_voice_mail_present);
		}
		else
		{
			voice_label->set_string_from_string_id(_string_id_voice_mail_absent);
		}
	}

	c_user_interface_widget::update();

	if (going_away() && !get_current_animation_transitioning_out())
	{
		long task_index = m_list.get_message_task_index();
		bool complete = true;
		if (task_index != NONE)
		{
			switch (online_task_get_status(task_index))
			{
			case _online_task_in_progress:
				complete = false;
				break;
			case _online_task_partial_results_available:
				complete = false;
				break;
			}
		}

		if (complete)
		{
			transition_out();
		}
	}
}
