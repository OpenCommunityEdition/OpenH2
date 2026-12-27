#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_widget_text_entry.h"
#include "math/integer_math.h"
#include "networking/logic/network_session_interface.h"
#include "networking/session/network_text_chat_queue.h"
#include "networking/session/network_voting_manager.h"
#include "tag_files/string_ids.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_text_chat_receiver.cpp"

enum
{
	/* a line of the game itself, behind the kinds of messages that come from the network */
	_text_chat_metadata_notification = k_text_chat_metadata_count
};

/* ---------- public code */

c_user_interface_text_chat_receiver::c_user_interface_text_chat_receiver() :
	m_message_count(0),
	m_line_count(k_text_chat_default_line_count),
	m_last_visible_message(0),
	m_last_message_time(0),
	m_visible_text(m_text),
	m_changed(true)
{
	m_text[0] = L'\0';
	for (long message_index = 0; message_index < k_text_chat_maximum_message_count; message_index++)
	{
		m_messages[message_index] = NULL;
	}
	m_notification = _string_id_invalid;
}

void c_user_interface_text_chat_receiver::set_changed(void)
{
	m_changed = true;
}

/* Puts the last messages into one text and cuts off in front what the lines of the widget cannot show. */

void c_user_interface_text_chat_receiver::scroll_to_message(long message_index)
{
	if (message_index >= m_line_count)
	{
		long next_slot = m_message_count % k_text_chat_maximum_message_count;

		if (message_index % k_text_chat_maximum_message_count > next_slot &&
			(message_index - m_line_count) % k_text_chat_maximum_message_count < next_slot)
		{
			m_last_visible_message = message_index + (next_slot - (message_index - m_line_count) % k_text_chat_maximum_message_count);
		}
		else
		{
			m_last_visible_message = message_index;
		}

		m_changed = true;
	}
}

void c_user_interface_text_chat_receiver::set_line_count(long line_count)
{
	if (m_line_count != line_count)
	{
		m_changed = true;
	}

	m_line_count = line_count;
}

void c_user_interface_text_chat_receiver::clear(void)
{
	for (long message_index = 0; message_index < k_text_chat_maximum_message_count; message_index++)
	{
		if (m_messages[message_index] != NULL)
		{
			debug_free(m_messages[message_index], THIS_FILE, 245);
		}

		m_messages[message_index] = NULL;
	}

	m_message_count = 0;
	m_last_visible_message = 0;
	m_changed = true;
}

/* Empty in 2007: what the three arguments were is not known. */

string_id c_user_interface_text_chat_receiver::get_and_clear_notification(void)
{
	string_id notification = m_notification;

	m_notification = _string_id_invalid;

	return notification;
}

wchar_t const *c_user_interface_text_chat_receiver::update_text_widget(c_text_widget *text_widget)
{
	if (m_changed)
	{
		m_visible_text = build_visible_text(text_widget);
		m_changed = false;
	}

	text_widget->get_text()->set_string(m_visible_text);

	return m_visible_text;
}

void c_user_interface_text_chat_receiver::add_notification(wchar_t const *text)
{
	s_network_text_chat_message message;

	message.metadata = _text_chat_metadata_notification;
	wcscpy_s(message.text, NUMBEROF(message.text), text);
	add_message(&message);
}

/* whether the text entry belongs to a dead player of a multiplayer game */

void c_user_interface_text_chat_receiver::set_last_visible_message(long message_index)
{
	m_last_visible_message = message_index;
	m_changed = true;
}

void c_user_interface_text_chat_receiver::scroll_to_end(void)
{
	m_last_visible_message = m_message_count;
	m_changed = true;
}
