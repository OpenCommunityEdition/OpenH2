/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_fight.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_fight.cpp"

/* ---------- globals */

long fight_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_passenger);

Primitive_behavior fight_behavior(_fight_behavior, fight_condition_flags, behavior_fight_get_desire, behavior_fight_next, NULL, NULL, NONE, behavior_fight_perform, behavior_fight_update, behavior_fight_control);

/* ---------- code */

short behavior_fight_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE && prop_ref_get(actor->target.target_prop_index)->perception >= _actor_perception_full)
	{
		result = _desire_important;
	}
	return result;
}

short behavior_fight_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		result = k_behavior_return_continue;
		if (prop_ref_get(actor->target.target_prop_index)->perception < _actor_perception_full)
		{
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) &&
				actor->control.path.path.valid &&
				!actor->control.path.at_destination)
			{
				// Keep moving to the firing position.
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	else
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool behavior_fight_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	fight_state_data *data = &state->fight;
	bool result = true;
	match_assert(THIS_FILE, 0x51, !actor->meta.swarm);
	if (actor->meta.timeslice && !actor->input.vehicle_passenger)
	{
		bool need_new_firing_position = false;
		if (!actor->input.vehicle_passenger)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
			if (weapon_properties != NULL)
			{
				need_new_firing_position = pref->distance > weapon_properties->normal_combat_range_upper_bound || pref->distance < weapon_properties->normal_combat_range_lower_bound;
			}
		}
		if (need_new_firing_position)
		{
			firing_position_evaluation_context evaluation_context;
			path_state path_state;
			firing_position_ref new_firing_position_index;
			firing_position_ref previous_firing_position_index;
			long previous_owner;
			bool area_path_valid;

			previous_firing_position_index = actor->firing_positions.current_position_index;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
			new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &path_state, &area_path_valid);
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &path_state, area_path_valid);
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				result = false;
				data->firing_position_timer = 0;
				actor_relinquish_timeslice(actor_index);
			}
			else if (!fp_ref_equals(new_firing_position_index, previous_firing_position_index))
			{
				real timer = _real_random_range(get_global_random_seed_address(), THIS_FILE, 0xd1, 5.0f, 5.0f);
				if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
				{
					vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
					if (vehicle_definition->vehicle.ai_movement_max_time > 0.0f)
					{
						timer = MIN(timer, vehicle_definition->vehicle.ai_movement_max_time);
					}
				}
				data->firing_position_timer = (short)(timer * TICKS_PER_SECOND);
			}
		}
	}
	return result;
}

void behavior_fight_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	fight_state_data *data = &state->fight;
	if (data->firing_position_timer > 0 && actor->control.path.at_destination)
	{
		data->firing_position_timer--;
		if (data->firing_position_timer == 0 &&
			!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) &&
			!actor->firing_positions.current_position_found_outside_range)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
		}
	}
}

void behavior_fight_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_default;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	if (actor->state.combat_status >= _actor_combat_status_visible)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}
