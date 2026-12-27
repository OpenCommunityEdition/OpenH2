#ifndef __VOICE_ENGINE_H__
#define __VOICE_ENGINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- constants */

#define VOICE_ENGINE_H "e:\\h2v\\main\\source\\networking\\online\\voice_engine.h"

/* ---------- forward declarations */

class c_network_session;
struct IXHV2Engine;

/* ---------- types */

/* The voice of the game over XHV2, new in 2007. The assertions name m_initialized, m_voice_engine, m_local_player_index and m_talker_xuids; the other names, those of the class and its functions included, are ours. */
class c_voice_engine
{
public:
	c_voice_engine();
	void initialize(bool online);
	void dispose();
	void update();
	bool initialized() const;
	e_voice_lifecycle get_lifecycle() const;
	bool get_session(c_network_session **session) const;
	bool get_mute(long source_player_index, long destination_player_index) const;
	bool local_player_has_voice_device() const;
	bool local_player_is_talking() const;
	bool remote_player_has_voice_device(long player_index) const;
	bool remote_player_has_voice(long player_index) const;
	bool remote_player_is_talking(long player_index) const;
	void queue_received_packet(long sending_player_index, void const *audio_data, long size);

private:
	bool player_index_is_local(long player_index) const
	{
		return voice_player_index_valid(player_index) && player_index == m_local_player_index;
	}

	bool player_index_is_remote(long player_index) const
	{
		return voice_player_index_valid(player_index) && player_index != m_local_player_index;
	}

	bool get_player_has_voice_device(long player_index) const
	{
		match_assert(VOICE_ENGINE_H, 124, voice_player_index_valid(player_index));
		return TEST_BIT(m_voice_device_player_mask, player_index);
	}

	void set_player_has_voice_device(long player_index, bool has_voice_device)
	{
		match_assert(VOICE_ENGINE_H, 129, voice_player_index_valid(player_index));
		SET_BIT(m_voice_device_player_mask, player_index, has_voice_device);
	}

	bool get_player_registered(long player_index) const
	{
		match_assert(VOICE_ENGINE_H, 135, voice_player_index_valid(player_index));
		return TEST_BIT(m_registered_player_mask, player_index);
	}

	void set_player_registered(long player_index, bool registered)
	{
		match_assert(VOICE_ENGINE_H, 140, voice_player_index_valid(player_index));
		SET_BIT(m_registered_player_mask, player_index, registered);
	}

	bool get_player_talking(long player_index) const
	{
		match_assert(VOICE_ENGINE_H, 146, voice_player_index_valid(player_index));
		return TEST_BIT(m_talking_player_mask, player_index);
	}

	void set_player_talking(long player_index, bool talking)
	{
		match_assert(VOICE_ENGINE_H, 151, voice_player_index_valid(player_index));
		SET_BIT(m_talking_player_mask, player_index, talking);
	}

	void transmit_local_voice();
	bool register_local_talker(long player_index, t_xuid xuid);
	bool register_remote_talker(long player_index, t_xuid xuid);
	void unregister_local_talker();
	void unregister_remote_talker(long player_index);
	void unregister_all_talkers();
	void update_lifecycle();
	void update_local_player_properties();

	bool m_initialized;
	bool m_local_voice_enabled;
	IXHV2Engine *m_voice_engine;
	e_voice_lifecycle m_lifecycle;
	c_network_session *m_session;
	long m_local_player_index;
	word m_voice_device_player_mask;
	word m_registered_player_mask;
	word m_talking_player_mask;
	t_xuid m_talker_xuids[k_maximum_voice_players];
	word m_player_mute_masks[k_maximum_voice_players];
};

/* ---------- globals */

extern c_voice_engine g_voice_engine;

#endif // __VOICE_ENGINE_H__
