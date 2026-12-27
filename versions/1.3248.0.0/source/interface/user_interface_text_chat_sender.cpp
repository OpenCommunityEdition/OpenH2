#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_text_chat_sender.cpp"

/* ---------- public code */

c_user_interface_text_chat_sender::c_user_interface_text_chat_sender() :
	m_metadata(_text_chat_metadata_broadcast),
	m_destinations(0)
{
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
