/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "sound/sound_definitions.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- prototypes */

static bool sound_scenery_definition_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_GROUP(sound_scenery, SOUND_SCENERY_DEFINITION_TAG, 1, sizeof(struct _sound_scenery_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, sound_scenery_definition_postprocess)
{
	FIELD_PAD(16),
	FIELD_USELESS_PAD(112),
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool sound_scenery_definition_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		sound_scenery_definition *definition = (sound_scenery_definition *)tag_get(SOUND_SCENERY_DEFINITION_TAG, tag_index);

		definition->sound_scenery.runtime_inner_cone_angle = _pi;
		definition->sound_scenery.runtime_outer_cone_angle = _pi;
		definition->sound_scenery.runtime_minimum_distance = k_real_max;

		long attachment_count = definition->object.attachments.count;

		for (long attachment_index = 0; attachment_index < attachment_count; attachment_index++)
		{
			object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&definition->object.attachments, attachment_index, object_attachment_definition);

			if (attachment->type.group_tag == LOOPING_SOUND_DEFINITION_TAG && attachment->type.index != NONE)
			{
				looping_sound_definition const *looping_sound = (looping_sound_definition const *)tag_get(LOOPING_SOUND_DEFINITION_TAG, attachment->type.index);

				definition->sound_scenery.runtime_minimum_distance = MIN(definition->sound_scenery.runtime_minimum_distance, looping_sound->runtime_minimum_distance);
				definition->sound_scenery.runtime_maximum_distance = MAX(definition->sound_scenery.runtime_maximum_distance, looping_sound->runtime_maximum_distance);

				if (looping_sound->tracks.count)
				{
					looping_sound_track const *track = TAG_BLOCK_GET_ELEMENT(&looping_sound->tracks, 0, looping_sound_track);

					if (track->loop_sound.index != NONE)
					{
						sound_definition const *sound = sound_definition_get(track->loop_sound.index);

						if (!TEST_FLAG(sound->flags, _sound_definition_no_directional_attenuation_bit))
						{
							definition->sound_scenery.runtime_inner_cone_angle = sound->playback.inner_cone_angle;
							definition->sound_scenery.runtime_outer_cone_angle = sound->playback.outer_cone_angle;
						}
					}
				}
			}
		}

		definition->sound_scenery.runtime_minimum_distance = MIN(definition->sound_scenery.runtime_maximum_distance, definition->sound_scenery.runtime_minimum_distance);
	}

	return true;
}

#endif // TAG_BUILD
