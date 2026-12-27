/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_wander.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- code */

short behavior_wander_get_desire(long actor_index)
{
	short index;
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	squad_area_iterator area_ref_iter;

	squad_area_iterator_new(&area_ref_iter, (short)actor->meta.squad_index, actor->state.searching);
	while ((index = squad_area_iterator_next(&area_ref_iter)) != NONE)
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(area_ref_iter.zone_index), zone_definition);
		area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, index, area_definition);
		if (area->std_dev >= 0.0f)
		{
			result = _desire_possible;
			break;
		}
	}

	return result;
}

bool behavior_wander_activate(long actor_index, behavior_state *data)
{
	return true;
}

bool behavior_wander_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.timeslice)
	{
		firing_position_evaluation_context evaluation_context;
		path_state area_path_state;
		bool area_path_valid;
		long previous_owner;

		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor->control.path.at_destination)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
		}

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
		evaluation_context.allow_outside_range = true;
		evaluation_context.directional_driving = true;

		firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &area_path_state, &area_path_valid);
		new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &area_path_state, area_path_valid);
		if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			result = false;
		}
	}

	return result;
}

void behavior_wander_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);

	actor->orders.move.destination.keep_moving = true;
}

short behavior_wander_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

/* ---------- globals */

long wander_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior wander_behavior(
	_wander_behavior,
	wander_condition_flags,
	behavior_wander_get_desire,
	behavior_wander_next,
	behavior_wander_activate,
	NULL,
	NONE,
	behavior_wander_perform,
	NULL,
	behavior_wander_control);
