#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "sound/sound_preferences.h"

static s_sound_preferences g_sound_preferences = { 1, 1, 128, 100, 28 };

void read_sound_preferences(s_sound_preferences const **preferences)
{
	*preferences = &g_sound_preferences;
}

void write_sound_preferences(void)
{
}
