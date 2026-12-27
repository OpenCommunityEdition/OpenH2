/*
HUD_SOUNDS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/hud_sounds.h"
#include "interface/hud_definitions.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

void hud_play_sound(long user_index, long type_flags, tag_block *sounds, long *sound_handles, word *sound_flags)
{
	short sound_index;

	for (sound_index = 0; sound_index < sounds->count; sound_index++)
	{
		sound_hud_element_definition *sound = TAG_BLOCK_GET_ELEMENT(sounds, sound_index, sound_hud_element_definition);

		if (type_flags & sound->type_flags)
		{
			switch (sound->sound.group_tag)
			{
			case LOOPING_SOUND_DEFINITION_TAG:
				if (sound_handles[sound_index] == NONE)
				{
					sound_handles[sound_index] = unattached_looping_sound_start(sound->sound.index, NONE, sound->scale);
				}
				break;
			case SOUND_DEFINITION_TAG:
				if (sound_handles[sound_index] == NONE || !TEST_BIT(*sound_flags, sound_index))
				{
					if (sound_handles[sound_index] != NONE)
					{
						sound_stop_impulse(sound_handles[sound_index]);
					}
					sound_handles[sound_index] = unspatialized_impulse_sound_new(sound->sound.index, sound->scale);
				}
				break;
			default:
				break;
			}
			SET_BIT(*sound_flags, sound_index, true);
		}
		else if (sound_handles[sound_index] != NONE)
		{
			switch (sound->sound.group_tag)
			{
			case SOUND_DEFINITION_TAG:
				break;
			case LOOPING_SOUND_DEFINITION_TAG:
				unattached_looping_sound_stop(sound_handles[sound_index]);
				break;
			default:
				break;
			}
			sound_handles[sound_index] = NONE;
			SET_BIT(*sound_flags, sound_index, false);
		}
	}
}
