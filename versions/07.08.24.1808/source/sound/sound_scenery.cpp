/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "sound/sound_manager.h"
#include "sound/sound_scenery.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_scenery.cpp"

/* ---------- public code */

bool sound_scenery_new(long object_index, object_placement_data *data, bool *out_of_memory)
{
	sound_scenery_datum *sound_scenery = sound_scenery_get(object_index);

	sound_scenery->object.flags.set(_object_shadowless_bit, true);

	return true;
}

void sound_scenery_place(long object_index, s_scenario_sound_scenery *scenario_sound_scenery)
{
	sound_scenery_datum *sound_scenery = sound_scenery_get(object_index);

	sound_scenery->sound_scenery.volume_type = scenario_sound_scenery->sound_scenery.volume_type;
	sound_scenery->sound_scenery.height = scenario_sound_scenery->sound_scenery.height;
	sound_scenery->sound_scenery.override_minimum_distance = scenario_sound_scenery->sound_scenery.override_minimum_distance;
	sound_scenery->sound_scenery.override_maximum_distance = scenario_sound_scenery->sound_scenery.override_maximum_distance;
	sound_scenery->sound_scenery.override_inner_cone_angle = scenario_sound_scenery->sound_scenery.override_inner_cone_angle;
	sound_scenery->sound_scenery.override_outer_cone_angle = scenario_sound_scenery->sound_scenery.override_outer_cone_angle;
	sound_scenery->sound_scenery.override_outer_cone_gain_db = scenario_sound_scenery->sound_scenery.override_outer_cone_gain_db;
}

void sound_scenery_render_debug(long sound_scenery_index)
{
	sound_scenery_datum *sound_scenery = match_assert_return(THIS_FILE, 43, sound_scenery_get(sound_scenery_index));
	sound_scenery_definition *sound_scenery_definition = match_assert_return(THIS_FILE, 44, sound_scenery_definition_get(sound_scenery->definition_index));
	real minimum_distance = sound_scenery->sound_scenery.override_minimum_distance > 0.0f ?
		sound_scenery->sound_scenery.override_minimum_distance : sound_scenery_definition->sound_scenery.runtime_minimum_distance;
	real maximum_distance = sound_scenery->sound_scenery.override_maximum_distance > 0.0f ?
		sound_scenery->sound_scenery.override_maximum_distance : sound_scenery_definition->sound_scenery.runtime_maximum_distance;
	real inner_cone_angle = sound_scenery->sound_scenery.override_inner_cone_angle > 0.0f ?
		sound_scenery->sound_scenery.override_inner_cone_angle : sound_scenery_definition->sound_scenery.runtime_inner_cone_angle;
	real outer_cone_angle = sound_scenery->sound_scenery.override_outer_cone_angle > 0.0f ?
		sound_scenery->sound_scenery.override_outer_cone_angle : sound_scenery_definition->sound_scenery.runtime_outer_cone_angle;
	real_point3d sound_point;
	real_vector3d forward;

	object_get_origin(sound_scenery_index, &sound_point);
	object_get_orientation(sound_scenery_index, &forward, NULL);
	render_debug_sound_at_point(sound_scenery->sound_scenery.volume_type, &sound_point, &forward, sound_scenery->sound_scenery.height,
		minimum_distance, maximum_distance, inner_cone_angle, outer_cone_angle, NULL, NULL);
}
