/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_preferences.h"

/* ---------- globals */

static s_sound_preferences const default_sound_preferences =
{
	{ 40, 41, 1 },
	{ 36, 36, 1 },
	51
};

/* ---------- public code */

void read_sound_preferences(s_sound_preferences const **preferences)
{
	*preferences = &default_sound_preferences;
}

void write_sound_preferences(void)
{
}
