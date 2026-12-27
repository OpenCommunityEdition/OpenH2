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

#define THIS_FILE "..\\interface\\user_interface_text_chat_receiver.cpp"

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
wchar_t const *c_user_interface_text_chat_receiver::build_visible_text(c_text_widget *text_widget)
{
	long message_index;

	m_text[0] = L'\0';

	wchar_t const *result = m_text;

	for (message_index = m_last_visible_message >= m_line_count ? (m_last_visible_message - m_line_count + 1) : 0;
		message_index <= m_last_visible_message;
		message_index++)
	{
		wchar_t const *message = m_messages[message_index % k_text_chat_maximum_message_count];

		if (message == NULL)
		{
			break;
		}

		wcscat_s(m_text, NUMBEROF(m_text), message);
		wcscat_s(m_text, NUMBEROF(m_text), L"\r");
	}

	if (text_widget != NULL)
	{
		short last_y = NONE;
		long line_count = 0;
		bool too_many_lines = false;
		bool finished = false;
		long cut_index = 0;
		rectangle2d bounds;
		rectangle2d caret_bounds;

		bounds.y0 = 0;
		bounds.x0 = 0;
		bounds.y1 = 32000;
		bounds.x1 = 32000;

		long index = (long)wcslen(m_text) - 1;
		long line_start = index;

		for (; index >= 0; index--)
		{
			if (line_start >= index)
			{
				line_start = 0;

				for (long start_index = index; start_index >= 0; start_index--)
				{
					if (start_index > 1 && m_text[start_index - 2] == L'|' && m_text[start_index - 1] == L'n')
					{
						line_start = start_index;
						break;
					}
				}

				text_widget->get_text()->set_string(&m_text[line_start]);
				text_widget->compute_caret_bounds(&bounds, (short)(index - line_start + 1), &caret_bounds, false);
				last_y = caret_bounds.y0;
			}

			text_widget->compute_caret_bounds(&bounds, (short)(index - line_start), &caret_bounds, false);

			if (caret_bounds.y0 != last_y)
			{
				line_count++;

				if (line_count > m_line_count)
				{
					if (!too_many_lines)
					{
						too_many_lines = true;
						cut_index = index;
					}
					else
					{
						finished = true;
					}
				}

				last_y = caret_bounds.y0;
			}

			if (too_many_lines)
			{
				bool space = m_text[index] == L' ';
				bool line_feed = index > 0 && m_text[index - 1] == L'|' && m_text[index] == L'n';

				if (space || line_feed)
				{
					cut_index = index;
					finished = true;
				}
			}

			if (finished)
			{
				result = &m_text[cut_index + 2];
				break;
			}
		}

		text_widget->get_text()->set_string(result);
	}

	return result;
}

void c_user_interface_text_chat_receiver::set_last_visible_message(long message_index)
{
	m_last_visible_message = message_index;
	m_changed = true;
}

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

void c_user_interface_text_chat_receiver::scroll_to_end(void)
{
	m_last_visible_message = m_message_count;
	m_changed = true;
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
void c_user_interface_text_chat_receiver::unused(long unused0, long unused1, long unused2)
{
}

string_id c_user_interface_text_chat_receiver::get_and_clear_notification(void)
{
	string_id notification = m_notification;

	m_notification = _string_id_invalid;

	return notification;
}

void c_user_interface_text_chat_receiver::add_message(s_network_text_chat_message const *message)
{
	if (wcslen(message->text) > 0)
	{
		s_player_configuration const *player_data = NULL;

		m_changed = true;
		m_last_visible_message = m_message_count;

		if (message->source != k_text_chat_source_dedicated_server)
		{
			if (!user_interface_squad_is_player_valid(message->source))
			{
				return;
			}

			player_data = user_interface_squad_get_player_data(message->source);
		}

		if (user_interface_squad_can_communicate_with_player(message->source))
		{
			long slot = m_message_count++ % k_text_chat_maximum_message_count;

			if (m_messages[slot] != NULL)
			{
				debug_free(m_messages[slot], THIS_FILE, 303);
			}

			size_t length = wcslen(message->text) + 256;

			m_messages[slot] = (wchar_t *)debug_malloc(length * sizeof(wchar_t), false, THIS_FILE, 309, NULL, NULL, NULL);
			csmemset(m_messages[slot], 0, length);

			switch (message->metadata)
			{
			case _text_chat_metadata_notification:
				wcscat_s(m_messages[slot], length, L" >> ");
				wcscat_s(m_messages[slot], length, message->text);
				wcscat_s(m_messages[slot], length, L" << ");
				break;
			case _text_chat_metadata_vote_error:
			{
				e_voting_error error = network_voting_get_error_from_string(message->text);

				if (error == _voting_error_none || error == _voting_error_unknown || error == _voting_error_failed)
				{
					return;
				}

				switch (error)
				{
				case _voting_error_vote_in_progress:
					m_notification = _string_id_vote_error_vote_in_progress;
					break;
				case _voting_error_proposer_blocked:
					m_notification = _string_id_vote_error_proposer_blocked;
					break;
				case _voting_error_invalid_proposal:
					m_notification = _string_id_vote_error_invalid_proposal;
					break;
				case _voting_error_no_ballot:
					m_notification = _string_id_vote_error_no_ballot;
					break;
				case _voting_error_player_already_voted:
					m_notification = _string_id_vote_error_player_already_voted;
					break;
				case _voting_error_player_ineligible:
					m_notification = _string_id_vote_error_player_cannot_vote;
					break;
				default:
					match_unreachable(THIS_FILE, 361);
					break;
				}
				break;
			}
			case _text_chat_metadata_vote_proposal:
			case _text_chat_metadata_vote:
				break;
			case _text_chat_metadata_unknown3:
				if (player_data == NULL)
				{
					wcscat_s(m_messages[slot], length, L"Server");
				}
				else
				{
					wcscat_s(m_messages[slot], length, player_data->name);
				}
				wcscat_s(m_messages[slot], length, L" * ");
				wcscat_s(m_messages[slot], length, message->text);
				wcscat_s(m_messages[slot], length, L" *");
				break;
			default:
				if (player_data == NULL)
				{
					wcscat_s(m_messages[slot], length, L"Server");
				}
				else
				{
					wcscat_s(m_messages[slot], length, player_data->name);
				}
				wcscat_s(m_messages[slot], length, L" : ");
				wcscat_s(m_messages[slot], length, message->text);
				break;
			}

			m_last_message_time = user_interface_milliseconds();
		}
	}
}

void c_user_interface_text_chat_receiver::update(void)
{
	s_network_text_chat_message message;
	bool received;

	do
	{
		received = network_squad_session_receive_text_chat(&message);

		if (received)
		{
			add_message(&message);
			m_changed = true;
		}
	}
	while (received);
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
bool text_entry_player_is_dead_in_multiplayer(void)
{
	return text_entry_scenario_is_multiplayer() && c_text_entry_widget_in_game::get_without_unit();
}
