#ifndef __VOICE_ROUTING_H__
#define __VOICE_ROUTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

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
	void update();
	void get_voice_route_by_player_mask(unsigned long player_mask, s_voice_route *voice_route);
	void get_voice_route_by_peer_mask(unsigned long desired_peer_mask, s_voice_route *voice_route);

private:
	void consume_voice_channels_by_desired_peer_mask(unsigned long *desired_peer_mask, unsigned long peer_mask, word *routed_peer_mask, long *available_outgoing_voice_channel_count, bool repeater_available, long repeater_peer_index, bool *use_voice_repeater);
	unsigned long get_desired_peer_mask_by_player_mask(unsigned long desired_player_mask);

	bool m_initialized;
};

/* ---------- globals */

extern c_voice_routing g_voice_routing;

#endif // __VOICE_ROUTING_H__
