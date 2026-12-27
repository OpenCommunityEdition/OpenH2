#ifndef __VOICE_OBSERVER_H__
#define __VOICE_OBSERVER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"

/* ---------- forward declarations */

union real_point3d;

/* ---------- types */

/* In 2007 there is one local player with voice, so the masks of 2004 have lost their arrays. */
class c_voice_observer
{
public:
	c_voice_observer();
	void initialize();
	void dispose();
	void update();
	unsigned long get_player_in_game_mask();
	unsigned long get_player_out_of_game_mask();
	unsigned long get_player_proximity_mask();
	unsigned long get_player_push_to_talk_mask();
	unsigned long get_player_dead_mask();
	unsigned long get_incoming_voice_mask();
	void set_local_listeners_to_incoming_remote_player_voice(long remote_player_index, e_voice_packet_header_flag header_flag);

private:
	real get_voice_proximity_range();
	real get_voice_proximity_inner_range();
	void update_local_player_death_gurgles();
	void update_local_player_proximity_masks();
	bool players_can_team_chat(long remote_player_index);
	void update_local_player_push_to_talk_masks();
	void local_player_headset_effect(long radio_effect_index);
	void update_local_player_push_to_talk_timers();
	bool local_player_push_to_talk_allowed();
	void update_local_player_dead_masks();
	void update_local_players_out_of_game_incoming_voice_status();
	bool local_player_hears_remote_player_out_of_game(long remote_player_index);
	bool local_player_hears_remote_player_in_game(long remote_player_index, e_voice_packet_header_flag header_flag, bool *is_team_chat, bool *is_proximity);
	bool local_player_and_remote_player_not_muted(long remote_player_index);
	bool player_is_alive_or_wounded(long player_index);
	bool player_get_unit_body_position(long player_index, real_point3d *position, bool include_dead);

	bool m_initialized;
	unsigned long m_incoming_voice_mask;
	unsigned long m_player_dead_mask;
	unsigned long m_player_proximity_mask;
	unsigned long m_player_push_to_talk_mask;
	long m_local_player_push_to_talk_start_time;
	long m_local_player_push_to_talk_last_talk_time;
	long m_last_team_chat_time[k_maximum_voice_players];
};

/* ---------- globals */

extern c_voice_observer g_voice_observer;

#endif // __VOICE_OBSERVER_H__
