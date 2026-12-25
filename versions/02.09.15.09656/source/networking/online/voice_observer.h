#ifndef __VOICE_OBSERVER_H__
#define __VOICE_OBSERVER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/static_arrays.h"
#include "networking/online/voice.h"

/* ---------- constants */

enum
{
	k_number_of_directional_speakers = 5
};

enum e_voice_destination
{
	_voice_destination_none = 0,
	_voice_destination_headset,
	_voice_destination_speakers_global,
	_voice_destination_speakers_proximity
};

/* ---------- types */

struct _DSMIXBINS;
struct _DSMIXBINVOLUMEPAIR;
union real_point3d;

struct s_remote_player_voice_destination
{
	long local_player_index;
	e_voice_destination destination;
	real distance;
};

class c_voice_observer
{
public:
	c_voice_observer();
	void initialize();
	void dispose();
	void update();
	unsigned long get_player_in_game_mask(long player_index);
	unsigned long get_player_out_of_game_mask(long player_index);
	unsigned long get_player_proximity_mask(long player_index);
	unsigned long get_player_push_to_talk_mask(long player_index);
	unsigned long get_player_dead_mask(long player_index);
	unsigned long get_player_incoming_voice_to_speakers_mask(long player_index);
	unsigned long get_player_incoming_voice_to_headset_mask(long player_index);
	unsigned long get_incoming_voice_mask();
	void set_local_listeners_to_incoming_remote_player_voice(long remote_player_index, e_voice_packet_header_flag header_flag);
	void set_volume_base(long volume_base);
	void set_volume_range(long volume_range);
	void set_proximity_spatalization_linear(bool linear);
	void set_spatialization_players(long local_player_index, long remote_player_index);
	void print_spatalization_debug(c_static_string<256> *out_buffer);

private:
	real get_voice_proximity_range();
	real get_voice_proximity_inner_range();
	void update_local_player_death_gurgles();
	void update_local_player_proximity_masks();
	bool players_can_team_chat(long local_player_index, long remote_player_index);
	void update_local_player_push_to_talk_masks();
	void local_player_headset_effect(long player_index, long radio_effect_index);
	void local_player_play_sound_through_headset(long player_index, long tag_index);
	void update_local_player_push_to_talk_timers(long player_index, e_controller_index controller_index);
	bool local_player_push_to_talk_allowed(long player_index);
	void update_local_player_dead_masks();
	void update_local_players_out_of_game_incoming_voice_status();
	real get_proximity_voice_distance(long local_player_index, long remote_player_index);
	e_voice_destination get_voice_desired_destination_out_of_game(long local_player_index, long remote_player_index);
	e_voice_destination get_voice_desired_destination_in_game(long local_player_index, long remote_player_index, e_voice_packet_header_flag header_flag);
	e_voice_destination get_voice_actual_destination(long local_player_index, long remote_player_index, e_voice_destination desired_destination);
	void set_voice_destination(long remote_player_index, s_remote_player_voice_destination *remote_player_voice_destinations, long voice_destination_count);
	void set_voice_destination_headset(long local_player_index, long remote_player_index, bool enable);
	void set_voice_destination_speakers(long local_player_index, long remote_player_index, e_voice_destination destination);
	void set_spatialized_mix_bin_volume_pairs_by_positions(long local_player_index, _DSMIXBINS *mix_bin, _DSMIXBINVOLUMEPAIR *volume_pairs, real_point3d const *remote_player_position);
	bool player_is_alive_or_wounded(long player_index);
	bool player_get_unit_body_position(long player_index, real_point3d *position, bool include_dead);

	bool m_initialized;
	unsigned long m_player_proximity_masks[k_maximum_voice_players];
	unsigned long m_player_push_to_talk_masks[k_maximum_voice_players];
	unsigned long m_player_dead_masks[k_maximum_voice_players];
	unsigned long m_incoming_voice_mask;
	unsigned long m_player_incoming_voice_to_speakers_masks[k_maximum_voice_players];
	unsigned long m_player_incoming_voice_to_headset_masks[k_maximum_voice_players];
	long m_last_team_chat_time[k_maximum_voice_players];
	long m_volume_base;
	long m_volume_range;
	bool m_proximity_spatialization_linear;
	/* an original bug: the next two are indexed by player, not by controller: from player 4 on, the times are written over the members that follow */
	long m_local_player_push_to_talk_start_time[k_number_of_controllers];
	long m_local_player_push_to_talk_last_talk_time[k_number_of_controllers];
	long m_spatialization_local_player_index;
	long m_spatialization_remote_player_index;
	long m_spatialization_volumes[k_number_of_directional_speakers];
	unsigned long m_spatialization_mix_bins[k_number_of_directional_speakers];
};

/* ---------- globals */

extern c_voice_observer g_voice_observer;

#endif // __VOICE_OBSERVER_H__
