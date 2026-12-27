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

/* ---------- prototypes */

static void text_chat_split_arguments(wchar_t *text, wchar_t **arguments, long maximum_argument_count, long *argument_count);

/* ---------- code */

bool c_network_text_chat_manager::initialize(
	void)
{
	m_enabled = true;

	return true;
}

bool c_network_text_chat_manager::enabled(
	void) const
{
	return m_enabled;
}

/* the same as parse_command_line of shell/shell.cpp */
static void text_chat_split_arguments(
	wchar_t *text,
	wchar_t **arguments,
	long maximum_argument_count,
	long *argument_count)
{
	wchar_t *source = text;
	wchar_t *destination = NULL;
	long count = 0;
	long state = _text_chat_parse_state_white_space;

	while (state != _text_chat_parse_state_finished)
	{
		switch (state)
		{
		case _text_chat_parse_state_white_space:
			switch (*source)
			{
			case '\0':
				state = _text_chat_parse_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				break;
			case '"':
				source++;
				state = _text_chat_parse_state_quote_opened;
				break;
			default:
				state = _text_chat_parse_state_argument;
				break;
			}

			if (state == _text_chat_parse_state_quote_opened || state == _text_chat_parse_state_argument)
			{
				count++;

				if (count < maximum_argument_count)
				{
					arguments[count - 1] = source;
				}
				else
				{
					state = _text_chat_parse_state_finished;
				}
			}
			break;
		case _text_chat_parse_state_argument:
			switch (*source)
			{
			case '\0':
				state = _text_chat_parse_state_finished;
				break;
			case ' ':
			case '\t':
				*source = '\0';
				source++;
				state = _text_chat_parse_state_white_space;
				break;
			default:
				source++;
				break;
			}
			break;
		case _text_chat_parse_state_quote_opened:
			switch (*source)
			{
			case '\0':
				state = _text_chat_parse_state_finished;
				break;
			case '"':
				destination = source;
				source++;
				state = _text_chat_parse_state_quote_closed;
				break;
			default:
				source++;
				break;
			}
			break;
		case _text_chat_parse_state_quote_closed:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _text_chat_parse_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				*destination = '\0';
				state = _text_chat_parse_state_white_space;
				break;
			case '"':
				source++;
				destination++;
				state = _text_chat_parse_state_quoted_argument;
				break;
			default:
				destination++;
				state = _text_chat_parse_state_quoted_argument;
				break;
			}
			break;
		case _text_chat_parse_state_quoted_argument:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _text_chat_parse_state_finished;
				break;
			case '"':
				source++;
				state = _text_chat_parse_state_quote_closed;
				break;
			default:
				*destination = *source;
				destination++;
				source++;
				break;
			}
			break;
		}
	}

	*argument_count = count;
}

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

bool c_network_text_chat_manager::get_text_chat_from_inbox(
	s_network_text_chat_message *message)
{
	bool success = false;

	while (!m_inbox.empty() && !success)
	{
		c_network_session *session = NULL;

		if (network_life_cycle_in_squad_session(&session) && session != NULL)
		{
			if (m_inbox.get_message(message))
			{
				s_transport_secure_identifier const *session_id = session->get_session_id();

				if (csmemcmp(&message->session_id, session_id, sizeof(message->session_id)) == 0)
				{
					if (message->source == k_text_chat_source_dedicated_server)
					{
						success = true;
					}
					else if (message->source >= 0 && message->source < k_network_maximum_players_per_session)
					{
						if (session->get_peer_index_of_player(message->source) != NONE &&
							!session->player_is_muted(message->source))
						{
							success = true;
						}
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::get_text_chat_from_inbox: discarded message since it was from a different session"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("c_network_text_chat_manager::get_text_chat_from_inbox: failed to retrieve message from inbox"));
			}
		}
	}

	if (!success)
	{
		csmemset(message, 0, sizeof(*message));
	}

	return success;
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

void c_network_text_chat_manager::send_messages_from_outbox(
	void)
{
	c_network_session *session = NULL;

	bool in_session = network_life_cycle_in_squad_session(&session);

	if (in_session && session != NULL)
	{
		while (!m_outbox.empty())
		{
			s_network_text_chat_message message = { 0 };

			m_outbox.get_message(&message);
			s_transport_secure_identifier const *session_id = session->get_session_id();
			if (csmemcmp(&message.session_id, session_id, sizeof(message.session_id)) == 0)
			{
				if (message.metadata == _text_chat_metadata_vote_proposal || message.metadata == _text_chat_metadata_vote)
				{
					session->send_text_chat_to_server(&message);
				}
				else
				{
					s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);

					for (long peer_index = 0; peer_index < membership->peer_count; peer_index++)
					{
						if (peer_index != session->get_local_peer_index())
						{
							long player_index = session->get_only_player_of_peer(peer_index);
							if (player_index != NONE &&
								player_index != message.source &&
								user_interface_squad_can_communicate_with_player(player_index) &&
								(message.metadata == _text_chat_metadata_broadcast || TEST_BIT(message.destinations, player_index)))
							{
								session->send_text_chat_to_peer(peer_index, &message, false, false);
							}
						}
					}
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::send_messages_from_outbox: discarded message since it was from a different session"));
			}
		}
	}
}

s_ballot_match_names const *c_network_text_chat_manager::get_pending_custom_match(
	void) const
{
	return m_voting_manager.get_pending_custom_match();
}

bool c_network_text_chat_manager::get_passed_ballot(
	e_ballot_type *ballot_type,
	long *boot_player_index,
	s_ballot_custom_match const **custom_match) const
{
	return m_voting_manager.get_passed_ballot(ballot_type, boot_player_index, custom_match);
}

void c_network_text_chat_manager::finish_passed_ballot(
	void)
{
	m_voting_manager.finish_passed_ballot();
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

bool c_network_text_chat_manager::handle_incoming_server_message(
	s_network_text_chat_message const *message)
{
	bool success = false;

	if (message->metadata == _text_chat_metadata_vote_proposal || message->metadata == _text_chat_metadata_vote)
	{
		wchar_t text[k_text_chat_message_length];
		wchar_t *arguments[k_maximum_vote_argument_count];
		long argument_count;

		csmemset(text, 0, sizeof(text));
		csmemset(arguments, 0, sizeof(arguments));
		wcscpy_s(text, message->text);
		text_chat_split_arguments(text, arguments, k_maximum_vote_argument_count, &argument_count);

		e_voting_error error = m_voting_manager.handle_command(arguments, 4, message->metadata, message->source);
		if (error == _voting_error_none)
		{
			NETWORK_EVENT(_network_event_level_warning, ("c_network_text_chat_manager::handle_incoming_message: successfully handled vote"));
			success = true;
		}
		else
		{
			c_network_session *session = NULL;

			if (network_life_cycle_in_squad_session(&session))
			{
				long peer_index = session->get_peer_index_of_player(message->source);
				if (peer_index != NONE)
				{
					s_network_text_chat_message reply = { 0 };

					reply.metadata = _text_chat_metadata_vote_error;
					SET_BIT(reply.destinations, message->source, true);
					wcscpy_s(reply.text, L"error");
					session->send_text_chat_to_peer(peer_index, &reply, true, true);
					success = true;
				}
				NETWORK_EVENT(_network_event_level_message, ("c_network_text_chat_manager::handle_incoming_message: the voting system returned %d", error));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("c_network_text_chat_manager::handle_incoming_message: session disappear amidst vote"));
			}
		}
	}
	else
	{
		success = true;
	}

	return success;
}

void c_network_text_chat_manager::provide_custom_match(
	s_ballot_custom_match const *custom_match)
{
	long player_index = m_voting_manager.get_sponsor_player_index();

	m_voting_manager.provide_custom_match(custom_match);
	if (custom_match == NULL && player_index != NONE)
	{
		c_network_session *session = NULL;

		if (network_life_cycle_in_squad_session(&session))
		{
			long peer_index = session->get_peer_index_of_player(player_index);
			if (peer_index != NONE)
			{
				s_network_text_chat_message reply = { 0 };

				reply.metadata = _text_chat_metadata_vote_error;
				SET_BIT(reply.destinations, player_index, true);
				wcsncpy_s(reply.text, L"error", _TRUNCATE);
				session->send_text_chat_to_peer(peer_index, &reply, true, true);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("c_network_text_chat_manager::handle_incoming_message: proposer disappeared during proposal"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("c_network_text_chat_manager::handle_incoming_message: session disappear amidst vote"));
		}
	}
}
