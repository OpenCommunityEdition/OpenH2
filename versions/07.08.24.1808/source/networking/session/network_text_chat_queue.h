/* The name of this file is ours: no assertion shows it. */
#ifndef __NETWORK_TEXT_CHAT_QUEUE_H__
#define __NETWORK_TEXT_CHAT_QUEUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_text_chat_source_dedicated_server = NONE
};

/* _text_chat_metadata_broadcast is named by an assertion, the others are ours */
enum e_text_chat_metadata
{
	_text_chat_metadata_none = 0,
	_text_chat_metadata_broadcast,
	_text_chat_metadata_unknown2, /* 2 and 3 have a list of the players that they are for */
	_text_chat_metadata_unknown3,
	_text_chat_metadata_vote_proposal,
	_text_chat_metadata_vote,
	_text_chat_metadata_vote_error,
	k_text_chat_metadata_count
};

enum
{
	k_text_chat_message_length = 121,
	k_text_chat_queue_size = 16
};

/* ---------- types */

struct s_network_text_chat_message
{
	s_transport_secure_identifier session_id;
	long source;
	long destinations;
	long metadata;
	wchar_t text[k_text_chat_message_length];
};

class c_text_chat_queue
{
public:
	c_text_chat_queue(void)
	{
		m_write_index = 0;
		m_read_index = 0;
		m_message_count = 0;
	}

	~c_text_chat_queue(void)
	{
	}

	bool empty(void) const;
	bool full(void) const;
	bool put_message(s_network_text_chat_message const *message);
	bool get_message(s_network_text_chat_message *message);
	void discard_message(void);

private:
	long get_next_index(long index) const;

	s_network_text_chat_message m_messages[k_text_chat_queue_size];
	long m_write_index;
	long m_read_index;
	long m_message_count;
};

#endif // __NETWORK_TEXT_CHAT_QUEUE_H__
