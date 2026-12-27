/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_vehicle_fight.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "objects/objects.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_vehicle_fight.cpp"

/* ---------- code */

short behavior_vehicle_fight_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;

	if (actor->target.target_prop_index != NONE)
	{
		if (prop_ref_get(actor->target.target_prop_index)->perception >= _actor_perception_full)
		{
			result = _desire_important;
		}
	}

	return result;
}

short behavior_vehicle_fight_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	return k_behavior_return_continue;
}

bool behavior_vehicle_fight_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	fight_state_data *fight_state = &data->fight;

	match_assert(THIS_FILE, 0x3c, !actor->meta.swarm);
	match_assert(THIS_FILE, 0x3d, actor->input.vehicle_driver_type > _actor_vehicle_driver_none);

	if (actor->meta.timeslice)
	{
		firing_position_ref current_position_index = actor->firing_positions.current_position_index;
		firing_position_evaluation_context evaluation_context;
		path_state path_state;
		bool area_path_valid;
		long previous_owner;

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
		if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying || actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_ground)
		{
			evaluation_context.directional_driving = true;
		}

		firing_position_ref new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &path_state, &area_path_valid);
		new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &path_state, area_path_valid);
		if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			fight_state->firing_position_timer = 0;
			actor_relinquish_timeslice(actor_index);
			result = false;
		}
		else if (!fp_ref_equals(new_firing_position_index, current_position_index))
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			fight_state->firing_position_timer = (short)(vehicle_definition->vehicle.ai_movement_max_time * TICKS_PER_SECOND);
		}
	}

	return result;
}

void behavior_vehicle_fight_update(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	fight_state_data *fight_state = &data->fight;

	if (actor->control.path.at_destination && actor->control.path.path.valid)
	{
		if (fight_state->firing_position_timer <= 0)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
		}
		else
		{
			fight_state->firing_position_timer--;
		}
	}
}

void behavior_vehicle_fight_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);

	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.destination.keep_moving = true;
	actor->orders.combat.shoot_at_target = true;
}

/* ---------- globals */

long vehicle_fight_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior vehicle_fight_behavior(
	_vehicle_fight_behavior,
	vehicle_fight_condition_flags,
	behavior_vehicle_fight_get_desire,
	behavior_vehicle_fight_next,
	NULL,
	NULL,
	NONE,
	behavior_vehicle_fight_perform,
	behavior_vehicle_fight_update,
	behavior_vehicle_fight_control);
