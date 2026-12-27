/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/online/voice_availability.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\voice_availability.cpp"

/* ---------- public code */

c_voice_availability::c_voice_availability()
{
	m_initialized = false;
}

void c_voice_availability::initialize()
{
	match_assert(THIS_FILE, 44, !m_initialized);

	csmemset(m_outgoing_player_mask, 0, sizeof(m_outgoing_player_mask));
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

unsigned long c_voice_availability::get_outgoing_player_mask(
	long local_player_index)
{
	unsigned long outgoing_player_mask = 0;

	match_assert(THIS_FILE, 80, voice_player_index_valid(local_player_index));

	if (m_initialized)
	{
		unsigned long local_player_mask = voice_get_local_player_mask();
		if (!TEST_FLAG(local_player_mask, local_player_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:voice_availability: attempting to get a non-local player's outgoing player mask (%i)", local_player_index));
		}
		else
		{
			outgoing_player_mask = m_outgoing_player_mask[local_player_index];
		}
	}

	return outgoing_player_mask;
}

void c_voice_availability::update_local_outgoing_player_masks()
{
	if (m_initialized)
	{
		unsigned long local_player_mask;
		unsigned long player_mask = voice_get_player_mask();
		local_player_mask = voice_get_local_player_mask();
		unsigned long remote_player_mask = player_mask & ~local_player_mask;
		unsigned long device_connected_mask = voice_get_player_voice_device_connected_mask();

		match_assert(THIS_FILE, 114, voice_lifecycle_valid());

		csmemset(m_outgoing_player_mask, 0, sizeof(m_outgoing_player_mask));

		for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
		{
			if (TEST_FLAG(local_player_mask, local_player_index) &&
				TEST_FLAG(device_connected_mask, local_player_index))
			{
				unsigned long outgoing_player_mask = remote_player_mask;
				unsigned long mute_mask = voice_get_player_mute_mask(local_player_index);
				mute_mask = ~mute_mask;
				outgoing_player_mask &= mute_mask;

				if (voice_lifecycle_in_game())
				{
					unsigned long in_game_mask = g_voice_observer.get_player_in_game_mask(local_player_index);
					outgoing_player_mask &= in_game_mask;
				}
				else if (voice_lifecycle_out_of_game())
				{
					unsigned long out_of_game_mask = g_voice_observer.get_player_out_of_game_mask(local_player_index);
					outgoing_player_mask &= out_of_game_mask;
				}

				for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
				{
					if (TEST_FLAG(outgoing_player_mask, remote_player_index))
					{
						if (voice_get_mute(remote_player_index, local_player_index) ||
							voice_player_has_voice_disabled(remote_player_index) ||
							voice_player_is_voice_not_allowed(remote_player_index))
						{
							SET_FLAG(outgoing_player_mask, remote_player_index, false);
						}
					}
				}

				m_outgoing_player_mask[local_player_index] = outgoing_player_mask;
			}
		}

		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			match_assert(THIS_FILE, 181, !(m_outgoing_player_mask[player_index] & local_player_mask));
		}
	}
}
