#ifndef __USER_INTERFACE_TEXT_CHAT_SENDER_H__
#define __USER_INTERFACE_TEXT_CHAT_SENDER_H__
#pragma once

/* New in 2007. The name of the file comes from an assertion of its .cpp, all others are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_text_chat_queue.h"

/* ---------- constants */

enum
{
	k_text_chat_all_players_mask = 0xFFFF
};

/* ---------- classes */

/* Knows whom the next message of the text chat is for. */
class c_user_interface_text_chat_sender
{
public:
	c_user_interface_text_chat_sender();

	void set_destinations(e_text_chat_metadata metadata, long destinations);
	bool can_send(long unused);
	long get_destinations(void);
	void send(wchar_t const *text);

	static long get_dead_player_mask(void);

private:
	e_text_chat_metadata m_metadata;
	long m_destinations;
};

/* ---------- prototypes */

c_user_interface_text_chat_sender *user_interface_get_text_chat_sender(void);

#endif // __USER_INTERFACE_TEXT_CHAT_SENDER_H__
