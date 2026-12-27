#include "mcc/vista.h"

/* The name of this file is ours: no assertion shows it. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_networking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_event.h"
#include "networking/session/network_session.h"
#include "networking/session/network_text_chat_manager.h"

/* ---------- constants */

enum
{
	k_maximum_vote_argument_count = 6
};

/* names are ours */
enum e_text_chat_parse_state
{
	_text_chat_parse_state_white_space = 0,
	_text_chat_parse_state_argument,
	_text_chat_parse_state_quote_opened,
	_text_chat_parse_state_quote_closed,
	_text_chat_parse_state_quoted_argument,
	_text_chat_parse_state_finished
};

/* ---------- code */

/* the same as parse_command_line of shell/shell.cpp */

bool c_network_text_chat_manager::handle_incoming_message(
	s_network_text_chat_message const *message)
{
	if (m_inbox.full())
	{
		m_inbox.discard_message();
		NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::handle_incoming_message: discarded old message to make room for new"));
	}

	return m_inbox.put_message(message);
}

bool c_network_text_chat_manager::put_text_chat_in_outbox(
	s_network_text_chat_message *message)
{
	bool success = false;
	c_network_session *session = NULL;

	bool in_session = network_life_cycle_in_squad_session(&session);

	if (in_session && session != NULL)
	{
		s_transport_secure_identifier const *session_id = session->get_session_id();
		if (session_id != NULL)
		{
			message->session_id = *session_id;
			if (m_outbox.full())
			{
				m_outbox.discard_message();
				NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::put_text_chat_in_outbox: discarded old message to make room for new"));
			}
			m_outbox.put_message(message);
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::put_text_chat_in_outbox: failed because we don't have a session ID yet"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::put_text_chat_in_outbox: message ignored since we are not in session"));
	}

	return success;
}

void c_network_text_chat_manager::update(
	void)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		send_messages_from_outbox();
		if (session->is_host() && session->is_dedicated())
		{
			m_voting_manager.update();
		}
	}
}
