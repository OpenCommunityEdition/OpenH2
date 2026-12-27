#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/online/voice_availability.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_xbox.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\voice_availability.cpp"

/* ---------- public code */

c_voice_availability::c_voice_availability()
{
	m_initialized = false;
}

void c_voice_availability::initialize()
{
	match_assert(THIS_FILE, 29, !m_initialized);

	m_outgoing_player_mask = 0;
	m_initialized = true;
}

unsigned long c_voice_availability::get_outgoing_player_mask()
{
	unsigned long outgoing_player_mask = 0;

	if (m_initialized)
	{
		if (voice_get_local_player_index() != NONE)
		{
			outgoing_player_mask = m_outgoing_player_mask;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:availability: tried to get outgoing player mask when there's no local player"));
		}
	}

	return outgoing_player_mask;
}
