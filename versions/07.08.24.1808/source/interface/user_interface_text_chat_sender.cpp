/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_text_chat_sender.h"
#include "interface/user_interface_widget_text_entry.h"
#include "networking/logic/network_session_interface.h"
#include "networking/online/voice_observer.h"
#include "networking/session/network_text_chat_queue.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_text_chat_sender.cpp"

/* ---------- public code */

c_user_interface_text_chat_sender::c_user_interface_text_chat_sender() :
	m_metadata(_text_chat_metadata_broadcast),
	m_destinations(0)
{
}

void c_user_interface_text_chat_sender::set_destinations(e_text_chat_metadata metadata, long destinations)
{
	m_metadata = metadata;
	m_destinations = destinations;
}

bool c_user_interface_text_chat_sender::can_send(long unused)
{
	return true;
}

long c_user_interface_text_chat_sender::get_destinations(void)
{
	long destinations = 0;

	switch (m_metadata)
	{
	case _text_chat_metadata_none:
	case _text_chat_metadata_broadcast:
		destinations = k_text_chat_all_players_mask;
		break;
	case _text_chat_metadata_unknown2:
	case _text_chat_metadata_unknown3:
	case _text_chat_metadata_vote_proposal:
	case _text_chat_metadata_vote:
	case _text_chat_metadata_vote_error:
		destinations = m_destinations;
		break;
	case k_text_chat_metadata_count:
		break;
	default:
		match_unreachable(THIS_FILE, 127);
		break;
	}

	return destinations;
}

long c_user_interface_text_chat_sender::get_dead_player_mask(void)
{
	return g_voice_observer.get_player_dead_mask();
}

void c_user_interface_text_chat_sender::send(wchar_t const *text)
{
	s_network_text_chat_message message = { 0 };

	message.source = user_interface_squad_get_player_at_local_controller(_controller0);

	/* the dead talk only to the dead */
	if (text_entry_player_is_dead_in_multiplayer())
	{
		message.destinations = g_voice_observer.get_player_dead_mask();
		message.metadata = _text_chat_metadata_unknown3;
	}
	else
	{
		message.destinations = get_destinations();
		message.metadata = m_metadata;
	}

	wcscpy_s(message.text, NUMBEROF(message.text), text);
	network_squad_session_send_text_chat(&message);
	user_interface_get_text_chat_receiver()->add_message(&message);
}
