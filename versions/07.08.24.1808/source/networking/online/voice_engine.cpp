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

#define THIS_FILE "..\\networking\\online\\voice_engine.cpp"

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

void c_voice_engine::initialize(bool online)
{
	s_xhv_init_parameters parameters;
	long result;

	match_assert(THIS_FILE, 53, !m_initialized);

	m_voice_engine = NULL;
	m_local_player_index = NONE;
	m_voice_device_player_mask = 0;
	m_registered_player_mask = 0;
	m_talking_player_mask = 0;
	m_lifecycle = _voice_lifecycle_none;
	m_session = NULL;
	csmemset(m_talker_xuids, 0, sizeof(m_talker_xuids));

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.maximum_remote_talker_count = k_maximum_voice_players - 1;
	parameters.maximum_local_talker_count = 1;
	parameters.local_talker_enabled_modes = k_voice_processing_modes;
	parameters.local_talker_enabled_mode_count = NUMBEROF(k_voice_processing_modes);
	parameters.remote_talker_enabled_modes = k_voice_processing_modes;
	parameters.remote_talker_enabled_mode_count = NUMBEROF(k_voice_processing_modes);
	parameters.custom_voice_activity_detection_provided = false;
	parameters.relax_privileges = !online;
	parameters.microphone_raw_data_ready = NULL;
	parameters.focus_window = window_globals.hWnd;

	result = XHVCreateEngine(&parameters, NULL, &m_voice_engine);
	if (SUCCEEDED(result))
	{
		m_initialized = true;
		m_local_voice_enabled = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:voice: XHVEngineCreate failed w/ 0x%08lX", result));
	}
}

void c_voice_engine::dispose()
{
	if (m_initialized)
	{
		match_assert(THIS_FILE, 97, m_voice_engine!=NULL);

		unregister_all_talkers();
		m_voice_engine->Release();
		m_voice_engine = NULL;
	}

	m_initialized = false;
}

void c_voice_engine::update()
{
	if (m_initialized)
	{
		update_lifecycle();
		m_voice_engine->Lock(_xhv_lock);

		m_session = NULL;
		if (network_life_cycle_in_squad_session(&m_session))
		{
			long local_peer_index = NONE;
			s_network_session_membership const *membership = m_session->get_session_membership_unsafe(&local_peer_index, NULL);

			if (membership)
			{
				unsigned long session_player_mask = membership->player_valid_flags;

				for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
				{
					if (get_player_registered(player_index) &&
						m_session->get_player_from_identifier((s_player_identifier const *)&m_talker_xuids[player_index]) != player_index)
					{
						if (player_index == m_local_player_index)
						{
							unregister_local_talker();
						}
						else
						{
							unregister_remote_talker(player_index);
						}
					}
				}

				for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
				{
					if (TEST_BIT(session_player_mask, player_index))
					{
						s_network_session_player const *player = m_session->get_player(player_index);
						if (player)
						{
							t_xuid const *player_xuid = (t_xuid const *)&player->player_identifier;

							if (!get_player_registered(player_index))
							{
								if (player->peer_index == local_peer_index)
								{
									register_local_talker(player_index, *player_xuid);
								}
								else if (TEST_BIT(membership->players[player_index].player_voice_flags, _voice_player_has_voice_device_bit))
								{
									register_remote_talker(player_index, *player_xuid);
								}
							}
							else
							{
								match_assert(THIS_FILE, 195, *player_xuid==m_talker_xuids[player_index]);
							}

							if (get_player_registered(player_index))
							{
								if (player_index == m_local_player_index)
								{
									set_player_has_voice_device(player_index, m_local_voice_enabled && m_voice_engine->IsHeadsetPresent(0));
									set_player_talking(player_index, m_local_voice_enabled && m_voice_engine->IsLocalTalking(0));
								}
								else
								{
									m_player_mute_masks[player_index] = membership->players[player_index].player_mute_mask;
									set_player_has_voice_device(player_index, TEST_BIT(membership->players[player_index].player_voice_flags, _voice_player_has_voice_device_bit));
									set_player_talking(player_index, m_voice_engine->IsRemoteTalking(m_talker_xuids[player_index]) != 0);

									if (m_local_player_index != NONE)
									{
										if (network_get_active_session_class() == _network_session_class_xbox_live)
										{
											int muted = false;
											unsigned long error = XUserMuteListQuery(0, m_talker_xuids[player_index], &muted);
											if (error == ERROR_SUCCESS)
											{
												SET_BIT(m_player_mute_masks[m_local_player_index], player_index, muted);
											}
											else
											{
												NETWORK_EVENT(_network_event_level_error, ("online:voice: XUserMuteListQuery failed. error: 0x%08X, extended: 0x%08X", error, XGetOverlappedExtendedError(NULL)));
											}
										}
										else
										{
											m_player_mute_masks[m_local_player_index] = 0;
										}
									}
								}
							}
						}
					}
				}

				if (m_local_voice_enabled &&
					player_index_is_local(m_local_player_index) &&
					get_player_registered(m_local_player_index))
				{
					match_assert(THIS_FILE, 256, TEST_BIT(session_player_mask, m_local_player_index));
					transmit_local_voice();
				}
			}
			else
			{
				unregister_all_talkers();
			}
		}
		else
		{
			unregister_all_talkers();
		}

		m_voice_engine->Lock(_xhv_unlock);
		update_local_player_properties();
	}
}

/* ---------- private code */

void c_voice_engine::transmit_local_voice()
{
	byte voice_data[k_maximum_local_voice_packets * k_voice_packet_size];
	unsigned long data_size = sizeof(voice_data);
	unsigned long packet_count = 0;
	long result = m_voice_engine->GetLocalChatData(0, voice_data, &data_size, &packet_count);

	if (SUCCEEDED(result))
	{
		byte *packet = voice_data;

		match_assert(THIS_FILE, 297, data_size <= sizeof(voice_data));
		match_assert(THIS_FILE, 298, packet_count * k_voice_packet_size == data_size);

		for (unsigned long packet_index = 0; packet_index < packet_count; packet_index++)
		{
			network_queue_local_voice_packet_for_sending(packet, k_voice_packet_size);
			packet += k_voice_packet_size;
		}

		NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV GetLocalChatData provided %d packets totalling %d bytes (%d bytes available)", packet_count, data_size, sizeof(voice_data)));
	}
	else if (result != E_PENDING)
	{
		if (result == E_OUTOFMEMORY)
		{
			match_vassert(THIS_FILE, 315, false, "online:voice: XHV GetLocalChatData wants a bigger buffer");
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV GetLocalChatData failed with error 0x%x", result));
		}
	}
}

/* ---------- public code */

bool c_voice_engine::initialized() const
{
	return m_initialized;
}

e_voice_lifecycle c_voice_engine::get_lifecycle() const
{
	e_voice_lifecycle lifecycle = _voice_lifecycle_none;

	if (m_initialized)
	{
		lifecycle = m_lifecycle;
	}

	return lifecycle;
}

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

bool c_voice_engine::remote_player_has_voice_device(long player_index) const
{
	return m_initialized && player_index_is_remote(player_index) && get_player_has_voice_device(player_index);
}

bool c_voice_engine::remote_player_has_voice(long player_index) const
{
	return m_initialized && player_index_is_remote(player_index) && get_player_registered(player_index);
}

bool c_voice_engine::remote_player_is_talking(long player_index) const
{
	return m_initialized && player_index_is_remote(player_index) && get_player_registered(player_index) && get_player_talking(player_index);
}

void c_voice_engine::queue_received_packet(long sending_player_index, void const *audio_data, long size)
{
	match_assert(THIS_FILE, 431, audio_data!=NULL);
	match_assert(THIS_FILE, 432, size>0);
	match_assert(THIS_FILE, 433, voice_player_index_valid(sending_player_index));

	if (m_initialized && voice_player_index_valid(sending_player_index))
	{
		if (get_player_registered(sending_player_index))
		{
			match_assert(THIS_FILE, 439, sending_player_index!=m_local_player_index);

			if (!get_mute(sending_player_index, m_local_player_index))
			{
				t_xuid xuid = m_talker_xuids[sending_player_index];
				if (xuid)
				{
					long result = m_voice_engine->SubmitIncomingChatData(xuid, (byte const *)audio_data, (unsigned long *)&size);
					if (FAILED(result))
					{
						unsigned long crc = 0;
						crc_new(&crc);
						crc_checksum_buffer(&crc, audio_data, size);
						NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV SubmitIncomingChatData failed [0x%08lX %I64X %d crc:0x%08lX]", result, xuid, size, crc));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to submit incoming chat data because sender XUID is invalid"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:voice: failed to submit incoming chat data because players are muting each other"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to submit incoming chat data to unregistered talker %d", sending_player_index));
		}
	}
}

/* ---------- private code */

bool c_voice_engine::register_local_talker(long player_index, t_xuid xuid)
{
	bool registered = false;

	if (m_initialized)
	{
		match_assert(THIS_FILE, 496, m_local_player_index==NONE);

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

void c_voice_engine::unregister_local_talker()
{
	if (m_initialized && get_player_registered(m_local_player_index))
	{
		long result = m_voice_engine->StopLocalProcessingModes(0, &k_voice_processing_modes[1], 1);
		if (FAILED(result))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: StopLocalProcessingModes() failed w/ 0x%08lX", result));
		}

		result = m_voice_engine->UnregisterLocalTalker(0);
		if (FAILED(result))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: UnregisterLocalTalker() failed w/ 0x%08lX", result));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:voice: UnregisterLocalTalker() succeeded"));
		}

		set_player_has_voice_device(m_local_player_index, false);
		set_player_registered(m_local_player_index, false);
		set_player_talking(m_local_player_index, false);
		m_player_mute_masks[m_local_player_index] = 0;
		m_local_player_index = NONE;
	}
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

void c_voice_engine::unregister_all_talkers()
{
	if (m_initialized)
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			if (get_player_registered(player_index))
			{
				if (player_index == m_local_player_index)
				{
					unregister_local_talker();
				}
				else
				{
					unregister_remote_talker(player_index);
				}
			}
		}

		unsigned long count;
		t_xuid remote_talkers[k_maximum_remote_talkers];
		if (SUCCEEDED(m_voice_engine->GetRemoteTalkers(&count, remote_talkers)))
		{
			match_assert(THIS_FILE, 733, count==0);
		}
	}
}

void c_voice_engine::update_lifecycle()
{
	e_life_cycle_state life_cycle_state = network_life_cycle_get_state();

	match_assert(THIS_FILE, 744, m_initialized);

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

void c_voice_engine::update_local_player_properties()
{
	long user_index = user_interface_controller_get_user_index(_controller0);

	if (user_index != NONE && m_local_player_index != NONE)
	{
		s_player_identifier controller_user_identifier = { 0 };
		s_player_identifier network_user_identifier = { 0 };
		s_player_configuration user_properties = { 0 };
		dword user_voice_settings = 0;
		dword user_text_chat = 0;
		e_controller_index user_properties_controller_index = k_no_controller;

		if (network_session_interface_get_local_user_properties(user_index, &user_properties_controller_index, &user_properties, &user_voice_settings, &user_text_chat))
		{
			word mute_mask = m_player_mute_masks[m_local_player_index];
			word voice_flags = 0;
			dword player_voice_settings;

			SET_BIT(voice_flags, _voice_player_has_voice_device_bit, get_player_has_voice_device(m_local_player_index));
			player_voice_settings = MAKELONG(mute_mask, voice_flags);

			match_assert(THIS_FILE, 809, memcmp(&controller_user_identifier, &network_user_identifier, sizeof(s_player_identifier))==0);
			match_assert(THIS_FILE, 810, user_properties_controller_index == _controller0);

			network_session_interface_set_local_user_properties(user_index, _controller0, &user_properties, player_voice_settings, 0);
		}
	}
}
