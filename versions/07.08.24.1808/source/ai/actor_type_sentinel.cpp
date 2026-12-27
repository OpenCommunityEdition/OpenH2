/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "units/units.h"

/* ---------- constants */

enum
{
	_enforcer_weapon_beam = 0,
	_enforcer_weapon_rockets,
	_enforcer_weapon_needlers
};

/* ---------- prototypes */

short sentinel_enforcer_weapon_control_get_impulse(long actor_index, behavior_state *new_data);

/* ---------- globals */

static short _actor_action_null = NONE;

Behavior_impulse sentinel_enforcer_weapon_control_impulse(
	_sentinel_enforcer_weapon_control_impulse,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none),
	sentinel_enforcer_weapon_control_get_impulse);

/* ---------- public code */

short sentinel_enforcer_weapon_control_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index != NONE && actor->control.fire_state != _actor_fire_state_bursting)
	{
		object_marker marker;
		unit_datum *unit = unit_get(actor->meta.unit_index);
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(pref);
		short desired_weapon = NONE;
		long beam_weapon_index = NONE;
		long needler_weapon_index = NONE;
		long rocket_weapon_index = NONE;
		weapon_datum *beam_weapon = NULL;
		weapon_datum *needler_weapon = NULL;
		weapon_datum *rocket_weapon = NULL;
		character_weapon_properties *beam_properties = NULL;
		character_weapon_properties *needler_properties = NULL;
		character_weapon_properties *rocket_properties = NULL;
		short current_weapon = unit->unit.current_weapon_set.weapon_indices[0];
		bool major_target = state->vehicle_index != NONE || actor_prop_is_majorly_scary(actor->target.target_prop_index);
		real target_distance = distance2d(
			(real_point2d const *)&actor->input.position.body_position,
			(real_point2d const *)&state->body_position);

		beam_weapon_index = unit_inventory_get_weapon(actor->meta.unit_index, 0);
		if (beam_weapon_index != NONE
			&& object_get_markers_by_string_id(actor->meta.unit_index, _string_id_eye_trigger, &marker, 1) > 0)
		{
			beam_weapon = weapon_get(beam_weapon_index);
			beam_properties = character_weapon_properties_get(actor_index, beam_weapon->definition_index);
		}

		needler_weapon_index = unit_inventory_get_weapon(actor->meta.unit_index, 1);
		if (needler_weapon_index != NONE
			&& object_get_markers_by_string_id(actor->meta.unit_index, _string_id_needler_trigger, &marker, 1) > 0)
		{
			needler_weapon = weapon_get(needler_weapon_index);
			needler_properties = character_weapon_properties_get(actor_index, needler_weapon->definition_index);
		}

		rocket_weapon_index = unit_inventory_get_weapon(actor->meta.unit_index, 1);
		if (rocket_weapon_index != NONE
			&& object_get_markers_by_string_id(actor->meta.unit_index, _string_id_rocket_trigger, &marker, 1) > 0)
		{
			rocket_weapon = weapon_get(rocket_weapon_index);
			rocket_properties = character_weapon_properties_get(actor_index, rocket_weapon->definition_index);
		}

		if (beam_properties != NULL
			&& major_target
			&& (rocket_properties == NULL
				|| target_distance < rocket_properties->minimum_firing_range
				|| (current_weapon == _enforcer_weapon_beam && target_distance < 1.5f * rocket_properties->minimum_firing_range)))
		{
			desired_weapon = _enforcer_weapon_beam;
		}
		else if (beam_properties != NULL
			&& needler_properties == NULL
			&& (rocket_properties == NULL || pref->distance < rocket_properties->minimum_firing_range))
		{
			desired_weapon = _enforcer_weapon_beam;
		}
		else if (rocket_properties != NULL
			&& target_distance >= rocket_properties->minimum_firing_range
			&& (actor_executing(actor_index, _suppress_behavior) || major_target))
		{
			desired_weapon = _enforcer_weapon_rockets;
		}
		else if (rocket_properties != NULL && needler_properties == NULL)
		{
			desired_weapon = _enforcer_weapon_rockets;
		}
		else if (needler_properties != NULL)
		{
			desired_weapon = _enforcer_weapon_needlers;
			if (rocket_properties != NULL)
			{
				short enemy_count = 0;
				if (actor_combat_check_collateral_damage(actor_index, 2.5f, 3.0f, &state->body_position, &enemy_count)
					&& enemy_count > 3)
				{
					desired_weapon = _enforcer_weapon_rockets;
				}
			}
		}

		if (desired_weapon != NONE)
		{
			unit->unit.desired_weapon_set.weapon_indices[0] = (char)desired_weapon;
			unit->unit.desired_weapon_set.weapon_indices[1] = NONE;
		}
	}

	return _actor_action_null;
}
