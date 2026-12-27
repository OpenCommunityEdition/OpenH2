#ifndef __VOICE_ROUTING_H__
#define __VOICE_ROUTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"

/* ---------- types */

struct s_voice_route
{
	word routed_peer_mask;
	word repeater_peer_mask;
};

class c_voice_routing
{
public:
	c_voice_routing();
	void initialize();
	void dispose();
	long get_repeater_peer_index();
	void set_repeater_usage(e_voice_repeater_usage repeater_usage);
	long get_outgoing_channel_count();
	void set_outgoing_channel_count(long in_game_channel_count, long out_of_game_channel_count);
	void set_forced_repeater_peer_index(long peer_index);
	void update();
	void get_voice_route_by_player_mask(unsigned long player_mask, s_voice_route *voice_route);
	void get_voice_route_by_peer_mask(unsigned long desired_peer_mask, s_voice_route *voice_route);

private:
	void update_repeater_peer_index();
	void consume_voice_channels_by_desired_peer_mask(unsigned long *desired_peer_mask, unsigned long peer_mask, word *routed_peer_mask, long *available_outgoing_voice_channel_count, bool repeater_available, long repeater_peer_index, bool *use_voice_repeater);
	unsigned long get_desired_peer_mask_by_player_mask(unsigned long desired_player_mask);

	bool m_initialized;
	long m_repeater_peer_index;
	e_voice_repeater_usage m_repeater_usage;
	long m_forced_repeater_peer_index;
	long m_in_game_outgoing_channel_count;
	long m_out_of_game_outgoing_channel_count;
};

/* ---------- globals */

extern c_voice_routing g_voice_routing;

#endif // __VOICE_ROUTING_H__
