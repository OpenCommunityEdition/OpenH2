/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "scenario/scenario.h"

/* ---------- public code */

short scenario_get_animation_by_name(scenario *scenario, char const *animation_name)
{
	short index = NONE;

	for (short animation_index = 0; animation_index < scenario->recorded_animations.count; animation_index++)
	{
		recorded_animation_definition *animation = TAG_BLOCK_GET_ELEMENT(&scenario->recorded_animations, animation_index, recorded_animation_definition);

		if (csstricmp(animation->name, animation_name) == 0)
		{
			index = animation_index;
			break;
		}
	}

	return index;
}
