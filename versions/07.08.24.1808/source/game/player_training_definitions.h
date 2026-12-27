#ifndef __PLAYER_TRAINING_DEFINITIONS_H__
#define __PLAYER_TRAINING_DEFINITIONS_H__
#pragma once

/* The name of this file is ours: interface/user_interface_text.cpp reads an entry as well. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_player_training_entry_data
{
	string_id display_string;
	string_id display_string2;
	string_id display_string3;
	word maximum_display_time;
	word display_count;
	word dissapear_delay;
	word redisplay_delay;
	real display_delay;
	word flags;
	word pad;
};

/* ---------- prototypes */

s_player_training_entry_data *player_training_get_current_entry_data(void);

#endif // __PLAYER_TRAINING_DEFINITIONS_H__
