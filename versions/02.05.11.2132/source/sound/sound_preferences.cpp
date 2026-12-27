/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_preferences.h"

/* ---------- globals */

static sound_preferences default_sound_preferences =
{
	{ 40, 41 },
	{ 36, 36 },
	51,
	46
};

/* ---------- public code */

void read_sound_preferences(sound_preferences **preferences)
{
	*preferences = &default_sound_preferences;
}

void write_sound_preferences(void)
{
}
