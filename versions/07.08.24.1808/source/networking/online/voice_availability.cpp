/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/online/voice_availability.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_xbox.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\online\\voice_availability.cpp"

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

void c_voice_availability::dispose()
{
	if (m_initialized)
	{
		m_initialized = false;
	}
}

void c_voice_availability::update()
{
	if (m_initialized)
	{
		update_local_outgoing_player_masks();
	}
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

void c_voice_availability::update_local_outgoing_player_masks()
{
	if (m_initialized)
	{
		long local_player_index = voice_get_local_player_index();
		unsigned long remote_player_mask = voice_get_player_mask();
		if (local_player_index != NONE)
		{
			SET_FLAG(remote_player_mask, local_player_index, false);
		}

		match_assert(THIS_FILE, 97, voice_lifecycle_valid());

		m_outgoing_player_mask = 0;

		if (local_player_index != NONE && voice_player_has_voice_device(local_player_index))
		{
			unsigned long outgoing_player_mask = remote_player_mask;

			if (voice_lifecycle_in_game())
			{
				outgoing_player_mask &= g_voice_observer.get_player_in_game_mask();
			}
			else if (voice_lifecycle_out_of_game())
			{
				outgoing_player_mask &= g_voice_observer.get_player_out_of_game_mask();
			}

			for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
			{
				if (TEST_FLAG(outgoing_player_mask, remote_player_index))
				{
					if (voice_get_mute(remote_player_index, local_player_index))
					{
						SET_FLAG(outgoing_player_mask, remote_player_index, false);
					}
				}
			}

			m_outgoing_player_mask = outgoing_player_mask;
		}

		match_assert(THIS_FILE, 144, !TEST_BIT(m_outgoing_player_mask, local_player_index));
	}
}
