/* The name of this file is ours: no assertion shows it. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/session/network_text_chat_queue.h"

/* ---------- code */

bool c_text_chat_queue::empty(
	void) const
{
	return m_message_count == 0;
}

bool c_text_chat_queue::full(
	void) const
{
	return m_message_count == k_text_chat_queue_size;
}

bool c_text_chat_queue::put_message(
	s_network_text_chat_message const *message)
{
	bool success = false;

	if (m_message_count < k_text_chat_queue_size)
	{
		memcpy_s(&m_messages[m_write_index], sizeof(m_messages[m_write_index]), message, sizeof(*message));
		m_write_index = get_next_index(m_write_index);
		m_message_count++;
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("c_text_chat_queue::put_message: attempted to write to full queue"));
	}

	return success;
}

bool c_text_chat_queue::get_message(
	s_network_text_chat_message *message)
{
	bool success = false;

	if (m_message_count > 0)
	{
		memcpy_s(message, sizeof(*message), &m_messages[m_read_index], sizeof(m_messages[m_read_index]));
		m_read_index = get_next_index(m_read_index);
		m_message_count--;
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("c_text_chat_queue::get_message: attempted to read from empty queue"));
	}

	return success;
}

void c_text_chat_queue::discard_message(
	void)
{
	if (m_message_count != 0)
	{
		m_read_index = get_next_index(m_read_index);
		m_message_count--;
	}
}

long c_text_chat_queue::get_next_index(
	long index) const
{
	index++;
	if (index == k_text_chat_queue_size)
	{
		index = 0;
	}

	return index;
}
