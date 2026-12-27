#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "interface/user_interface_controller.h"
#include "memory/crc.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/online/voice_engine.h"
#include "networking/online/voice_queue.h"
#include "networking/online/voice_xbox.h"
#include "networking/online/xhv2.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "shell/shell_xbox.h"
#include "simulation/simulation.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\voice_engine.cpp"

enum
{
	k_maximum_local_voice_packets = 10,
	k_maximum_remote_talkers = 30
};

/* the bits of s_network_session_player::player_voice_flags */
enum
{
	_voice_player_has_voice_device_bit = 0
};

/* ---------- globals */

static e_xhv_processing_mode const k_voice_processing_modes[] =
{
	_xhv_processing_mode_loopback,
	_xhv_processing_mode_voice_chat
};

/* ---------- public code */

c_voice_engine::c_voice_engine()
{
}

/* ---------- public code */

bool c_voice_engine::get_session(c_network_session **session) const
{
	bool session_exists = false;

	if (m_initialized)
	{
		if (session)
		{
			*session = m_session;
		}

		session_exists = m_session != NULL;
	}

	return session_exists;
}

bool c_voice_engine::get_mute(long source_player_index, long destination_player_index) const
{
	bool muted = false;

	if (m_initialized)
	{
		if (voice_player_index_valid(source_player_index) &&
			get_player_registered(source_player_index) &&
			voice_player_index_valid(destination_player_index) &&
			get_player_registered(destination_player_index))
		{
			muted = TEST_BIT(m_player_mute_masks[source_player_index], destination_player_index) ||
				TEST_BIT(m_player_mute_masks[destination_player_index], source_player_index);
		}
	}

	return muted;
}

bool c_voice_engine::local_player_has_voice_device() const
{
	return m_initialized && player_index_is_local(m_local_player_index) && get_player_has_voice_device(m_local_player_index);
}

bool c_voice_engine::local_player_is_talking() const
{
	return m_initialized && player_index_is_local(m_local_player_index) && get_player_registered(m_local_player_index) && get_player_talking(m_local_player_index);
}

bool c_voice_engine::remote_player_has_voice(long player_index) const
{
	return m_initialized && player_index_is_remote(player_index) && get_player_registered(player_index);
}

bool c_voice_engine::remote_player_is_talking(long player_index) const
{
	return m_initialized && player_index_is_remote(player_index) && get_player_registered(player_index) && get_player_talking(player_index);
}

/* ---------- private code */

bool c_voice_engine::register_local_talker(long player_index, t_xuid xuid)
{
	bool registered = false;

	if (m_initialized)
	{
		match_assert(THIS_FILE, 498, m_local_player_index==NONE);

		if (!get_player_registered(player_index))
		{
			if (xuid)
			{
				long result = m_voice_engine->RegisterLocalTalker(0);
				if (SUCCEEDED(result))
				{
					set_player_has_voice_device(player_index, false);
					set_player_registered(player_index, true);
					set_player_talking(player_index, false);
					m_local_player_index = player_index;
					m_talker_xuids[player_index] = xuid;
					m_player_mute_masks[player_index] = 0;

					result = m_voice_engine->StartLocalProcessingModes(0, &k_voice_processing_modes[1], 1);
					if (SUCCEEDED(result))
					{
						registered = true;
						NETWORK_EVENT(_network_event_level_verbose, ("online:voice: StartLocalProcessingModes() succeeded"));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("online:voice: StartLocalProcessingModes() failed w/ 0x%08lX", result));
						unregister_local_talker();
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:voice: RegisterLocalTalker failed w/ 0x%08lX", result));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to register local talker because XUID for index %d is invalid", player_index));
			}
		}
	}

	return registered;
}

bool c_voice_engine::register_remote_talker(long player_index, t_xuid xuid)
{
	bool registered = false;

	if (m_initialized && player_index_is_remote(player_index) && !get_player_registered(player_index))
	{
		if (xuid)
		{
			long result = m_voice_engine->RegisterRemoteTalker(xuid, NULL, NULL, NULL);
			if (SUCCEEDED(result))
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV RegisterRemoteTalker succeeded, remote player %I64X", xuid));
				set_player_registered(player_index, true);
				set_player_has_voice_device(player_index, true);
				set_player_talking(player_index, false);
				m_talker_xuids[player_index] = xuid;
				m_player_mute_masks[player_index] = 0;

				result = m_voice_engine->StartRemoteProcessingModes(xuid, &k_voice_processing_modes[1], 1);
				if (SUCCEEDED(result))
				{
					NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV StartRemoteProcessingModes succeeded, remote player %I64X", xuid));
					registered = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV StartRemoteProcessingModes failed [0x%08lX], remote player %I64X", result, xuid));
					unregister_remote_talker(player_index);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV RegisterRemoteTalker failed [0x%08lX], remote player %I64X", result, xuid));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to register new remote talker index %d because xuid invalid", player_index));
		}
	}

	return registered;
}

void c_voice_engine::unregister_remote_talker(long player_index)
{
	if (m_initialized && player_index_is_remote(player_index) && get_player_registered(player_index))
	{
		t_xuid xuid = m_talker_xuids[player_index];
		if (xuid)
		{
			long result = m_voice_engine->StopRemoteProcessingModes(xuid, &k_voice_processing_modes[1], 1);
			if (FAILED(result))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: StopRemoteProcessingModes() failed for XUID %I64X w/ 0x%08lX", xuid, result));
			}

			result = m_voice_engine->UnregisterRemoteTalker(xuid);
			if (FAILED(result))
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: UnregisterRemoteTalker() failed for XUID %I64X w/ 0x%08lX", xuid, result));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:voice: UnregisterRemoteTalker() succeeded for XUID %I64X", xuid));
			}

			set_player_has_voice_device(player_index, false);
			set_player_registered(player_index, false);
			set_player_talking(player_index, false);
			m_talker_xuids[player_index] = 0;
			m_player_mute_masks[player_index] = 0;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to unregister remote talker index %d because xuid invalid", player_index));
		}
	}
}

void c_voice_engine::update_lifecycle()
{
	e_life_cycle_state life_cycle_state = network_life_cycle_get_state();

	match_assert(THIS_FILE, 748, m_initialized);

	switch (life_cycle_state)
	{
	case _life_cycle_state_pre_game:
	case _life_cycle_state_start_game:
	case _life_cycle_state_post_game:
	case _life_cycle_state_joining:
		m_lifecycle = _voice_lifecycle_out_of_game;
		break;
	case _life_cycle_state_in_game:
		if (game_in_progress() && simulation_in_progress())
		{
			m_lifecycle = _voice_lifecycle_in_game;
		}
		else
		{
			m_lifecycle = _voice_lifecycle_out_of_game;
		}
		break;
	default:
		m_lifecycle = _voice_lifecycle_none;
		unregister_all_talkers();
		break;
	}
}
