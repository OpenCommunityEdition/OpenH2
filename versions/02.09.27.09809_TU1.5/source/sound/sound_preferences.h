#ifndef __SOUND_PREFERENCES_H__
#define __SOUND_PREFERENCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_sound_channel_type
{
	_sound_channel_source_mono = 0,
	_sound_channel_source_stereo,
	_sound_channel_source_codec,
	k_number_of_sound_channel_source_types
};

/* ---------- types */

struct s_sound_preferences
{
	short physical_source_counts[k_number_of_sound_channel_source_types];
	short virtual_source_counts[k_number_of_sound_channel_source_types];
	short physical_3d_voice_count;
};

/* ---------- prototypes */

void read_sound_preferences(s_sound_preferences const **preferences);
void write_sound_preferences(void);

#endif // __SOUND_PREFERENCES_H__
