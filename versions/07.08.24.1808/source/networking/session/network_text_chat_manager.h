/* The name of this file is ours: no assertion shows it. */
#ifndef __NETWORK_TEXT_CHAT_MANAGER_H__
#define __NETWORK_TEXT_CHAT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_text_chat_queue.h"
#include "networking/session/network_voting_manager.h"

/* ---------- types */

class c_network_text_chat_manager
{
public:
	bool initialize(void);
	bool enabled(void) const;
	void update(void);

	bool handle_incoming_message(s_network_text_chat_message const *message);
	bool handle_incoming_server_message(s_network_text_chat_message const *message);
	bool get_text_chat_from_inbox(s_network_text_chat_message *message);
	bool put_text_chat_in_outbox(s_network_text_chat_message *message);

	s_ballot_match_names const *get_pending_custom_match(void) const;
	void provide_custom_match(s_ballot_custom_match const *custom_match);
	bool get_passed_ballot(e_ballot_type *ballot_type, long *boot_player_index, s_ballot_custom_match const **custom_match) const;
	void finish_passed_ballot(void);

private:
	void send_messages_from_outbox(void);

	bool m_enabled;
	c_text_chat_queue m_inbox;
	c_text_chat_queue m_outbox;
	c_network_voting_manager m_voting_manager;
};

#endif // __NETWORK_TEXT_CHAT_MANAGER_H__
