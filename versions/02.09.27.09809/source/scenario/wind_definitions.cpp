/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/wind_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_GROUP(wind, WIND_DEFINITION_TAG, 1, sizeof(struct wind_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_real_bounds, "velocity:world units#the wind magnitude in the weather region scales the wind between these bounds" },
	{ _field_real_euler_angles2d, "variation area#the wind direction varies inside a box defined by these angles on either side of the direction from the weather region." },
	{ _field_real, "local variation weight" },
	{ _field_real, "local variation rate" },
	{ _field_real, "damping" },
	FIELD_PAD(36),
	FIELD_TERMINATOR
};
