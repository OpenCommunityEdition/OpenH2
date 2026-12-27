/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_scenery.h"

/* ---------- public code */

bool sound_scenery_new(long object_index)
{
	sound_scenery_datum *sound_scenery = sound_scenery_get(object_index);

	SET_FLAG(sound_scenery->object.flags, _object_shadowless_bit, true);

	return true;
}

void sound_scenery_delete(long sound_scenery_index)
{
}
