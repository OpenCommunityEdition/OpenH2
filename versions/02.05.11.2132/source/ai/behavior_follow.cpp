/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/ai_orders.h"
#include "ai/behavior.h"
#include "ai/behavior_follow.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "units/units.h"

/* ---------- globals */

long follow_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior follow_behavior(_follow_behavior, follow_condition_flags, behavior_follow_get_desire, behavior_follow_next, NULL, NULL, NONE, behavior_follow_perform, behavior_follow_update, behavior_follow_control);

/* ---------- code */

short behavior_follow_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.squad_index != NONE)
	{
		squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
		orders_definition *orders = squad_get_orders(squad);
		if (orders != NULL &&
			(TEST_BIT(orders->flags, _order_follow_player) || (TEST_BIT(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)) &&
			squad->follow_target_unit_index != NONE &&
			squad->num_dynamic_areas > 0)
		{
			real closest_distance = REAL_MAX;
			zone_area_ref closest_area = ZONE_AREA_REF_NONE;
			for (short area_index = 0; area_index < squad->num_dynamic_areas; area_index++)
			{
				zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad->current_areas[area_index].zone_index), zone_definition);
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, squad->current_areas[area_index].area_index, area_definition);
				real distance = distance3d(&area->mean_point, &actor->input.position.body_position);
				if (distance < closest_distance)
				{
					closest_distance = distance;
					closest_area = squad->current_areas[area_index];
				}
			}
			if (ZONE_AREA_REF_RAW(closest_area) != ZONE_AREA_REF_RAW(ZONE_AREA_REF_NONE))
			{
				zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(closest_area.zone_index), zone_definition);
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, closest_area.area_index, area_definition);
				if (closest_distance > orders->follow_radius + area->std_dev)
				{
					result = _desire_important;
				}
			}
		}
	}
	return result;
}

short behavior_follow_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	if (behavior_follow_get_desire(actor_index) == _desire_none)
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool behavior_follow_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.timeslice)
	{
		firing_position_evaluation_context evaluation_context;
		squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
		path_state path_state;
		firing_position_ref new_firing_position_index;
		long previous_owner;
		bool area_path_valid;

		if (squad->follow_target_unit_index != NONE)
		{
			unit_datum *unit = unit_get(squad->follow_target_unit_index);
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
			evaluation_context.specific_target_enable = true;
			object_get_origin(squad->follow_target_unit_index, &evaluation_context.specific_target_point);
			evaluation_context.specific_target_sector_index = NONE;
			evaluation_context.specific_target_cluster_index = unit->object.location.cluster_index;
			new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &path_state, &area_path_valid);
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &path_state, area_path_valid);
		}
	}
	return true;
}

void behavior_follow_update(long actor_index, behavior_state *state)
{
}

void behavior_follow_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.move.stationary_crouch = false;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		return;
	}
	if (actor->state.combat_status >= _actor_combat_status_visible)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}
