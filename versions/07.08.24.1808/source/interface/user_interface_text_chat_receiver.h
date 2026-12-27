#ifndef __USER_INTERFACE_TEXT_CHAT_RECEIVER_H__
#define __USER_INTERFACE_TEXT_CHAT_RECEIVER_H__
#pragma once

/* New in 2007. The name of the file comes from its assertions, all others are ours. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_text_chat_maximum_message_count = 30,
	k_text_chat_buffer_length = 3770,
	k_text_chat_default_line_count = 5
};

/* ---------- forward declarations */

enum string_id;
class c_text_widget;
struct s_network_text_chat_message;

/* ---------- classes */

/* The messages of the text chat that the lobby and the hud show. */
class c_user_interface_text_chat_receiver
{
public:
	c_user_interface_text_chat_receiver();

	void set_changed(void);
	wchar_t const *build_visible_text(c_text_widget *text_widget);
	void set_last_visible_message(long message_index);
	void scroll_to_message(long message_index);
	void set_line_count(long line_count);
	void scroll_to_end(void);
	void clear(void);
	void unused(long unused0, long unused1, long unused2);
	string_id get_and_clear_notification(void);
	void add_message(s_network_text_chat_message const *message);
	void update(void);
	wchar_t const *update_text_widget(c_text_widget *text_widget);
	void add_notification(wchar_t const *text);

	long get_message_count()
	{
		return m_message_count;
	}

	long get_line_count()
	{
		return m_line_count;
	}

	long get_last_visible_message()
	{
		return m_last_visible_message;
	}

	unsigned long get_last_message_time()
	{
		return m_last_message_time;
	}

	void set_last_message_time(unsigned long last_message_time)
	{
		m_last_message_time = last_message_time;
	}

private:
	long m_message_count;
	long m_line_count;
	long m_last_visible_message;
	unsigned long m_last_message_time;
	wchar_t *m_messages[k_text_chat_maximum_message_count]; /* a ring, the count modulo its size is the next one */
	wchar_t m_text[k_text_chat_buffer_length];
	string_id m_notification;
	wchar_t const *m_visible_text;
	bool m_changed;
};

/* ---------- prototypes */

c_user_interface_text_chat_receiver *user_interface_get_text_chat_receiver(void);

#endif // __USER_INTERFACE_TEXT_CHAT_RECEIVER_H__
