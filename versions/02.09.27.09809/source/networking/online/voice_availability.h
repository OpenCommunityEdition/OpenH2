#ifndef __VOICE_AVAILABILITY_H__
#define __VOICE_AVAILABILITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"

/* ---------- types */

class c_voice_availability
{
public:
	c_voice_availability();
	void initialize();
	void dispose();
	void update();
	unsigned long get_outgoing_player_mask(long local_player_index);

private:
	void update_local_outgoing_player_masks();

	bool m_initialized;
	unsigned long m_outgoing_player_mask[k_maximum_voice_players];
};

/* ---------- globals */

extern c_voice_availability g_voice_availability;

#endif // __VOICE_AVAILABILITY_H__
