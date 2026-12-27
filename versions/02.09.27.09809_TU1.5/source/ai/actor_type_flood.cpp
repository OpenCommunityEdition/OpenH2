/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/gravemind.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\actor_type_flood.cpp"

/* ---------- prototypes */

short behavior_flood_self_preservation_get_desire(long actor_index);
bool behavior_flood_self_preservation_activate(long actor_index, behavior_state *data);
short behavior_flood_self_preservation_next(long actor_index, behavior_state *data, behavior_state *new_data);
short behavior_flood_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data);

static short behavior_flood_eject_parasite_get_desire(long actor_index);
static bool behavior_flood_eject_parasite_activate(long actor_index, behavior_state *data);
static short behavior_flood_eject_parasite_next(long actor_index, behavior_state *data, behavior_state *next_data);
static void behavior_flood_eject_parasite_control(long actor_index, behavior_state *data);

/* ---------- globals */

static short _actor_action_null = -1;
static short _actor_action_continue = -2;

child_entry behavior_flood_self_preservation_children[4] =
{
	{ _proximity_melee_impulse, true, NONE, 0.0f },
	{ _evasion_impulse, true, NONE, 0.0f },
	{ _cover_behavior, true, NONE, 0.0f },
	{ _guard_behavior, false, NONE, 0.0f }
};

Primitive_behavior flood_eject_parasite_behavior(
	_flood_eject_parasite_behavior,
	NONE,
	behavior_flood_eject_parasite_get_desire,
	behavior_flood_eject_parasite_next,
	behavior_flood_eject_parasite_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_flood_eject_parasite_control);

Mutex_group flood_self_preservation_behavior(
	_flood_self_preservation_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none),
	behavior_flood_self_preservation_get_desire,
	behavior_flood_self_preservation_next,
	behavior_flood_self_preservation_activate,
	NULL,
	NONE,
	behavior_flood_self_preservation_decide,
	NUMBEROF(behavior_flood_self_preservation_children),
	behavior_flood_self_preservation_children,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL);

/* ---------- public code */

short behavior_flood_self_preservation_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (gravemind_get_state() == _gravemind_state_retreating && actor->target.target_prop_index != NONE)
	{
		desire = _desire_important;
	}

	return desire;
}

bool behavior_flood_self_preservation_activate(long actor_index, behavior_state *data)
{
	return true;
}

short behavior_flood_self_preservation_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = _actor_action_null;

	if (behavior_flood_self_preservation_get_desire(actor_index) > _desire_none)
	{
		result = _actor_action_continue;
	}

	return result;
}

short behavior_flood_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = behavior_decide_prioritized(actor_index, layer, new_state_data);

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);

		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			gravemind_handle_retreating_visible_target(actor_index);
		}
	}

	return result;
}

/* ---------- private code */

static short behavior_flood_eject_parasite_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);

		if (object_get_type(actor->meta.unit_index) == _object_type_biped
			&& unit->object.inhibited_flags.test(_object_melee_attack_inhibited_bit)
			&& unit->object.inhibited_flags.test(_object_ranged_attack_inhibited_bit))
		{
			result = _desire_important;
		}
	}

	return result;
}

static bool behavior_flood_eject_parasite_activate(long actor_index, behavior_state *data)
{
	real ejection_time = _real_random_range(get_random_seed_address(), "infection-form-ejection-time", THIS_FILE, 49, 2.0f, 4.0f);

	data->infection_form_eject.ejection_ticks = (short)game_seconds_to_ticks_round(ejection_time);

	return true;
}

static short behavior_flood_eject_parasite_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _actor_action_continue;

	data->infection_form_eject.ejection_ticks--;

	if (data->infection_form_eject.ejection_ticks <= 0)
	{
		real_point3d position;
		object_marker marker;
		long child_character_index = NONE;
		long spawn_creature_definition_index = NONE;

		if (object_get_markers_by_string_id(actor->meta.unit_index, _string_id_infection_front, &marker, 1) > 0)
		{
			position = marker.matrix.position;
		}
		else
		{
			position = actor->input.position.head_position;
		}

		real_vector3d forward = actor->input.facing_vector;

		if (forward.k != 0.0f)
		{
			forward.k = 0.0f;

			if (normalize3d(&forward) == 0.0f)
			{
				forward = *global_forward3d;
			}
		}

		actor_starting_location_definition starting_location;

		starting_location_new(&starting_location);
		starting_location.position.point = position;
		starting_location.position.reference_frame = NONE;
		starting_location.facing_angles.yaw = signed_angle_between_vectors2d(global_forward2d, (real_vector2d *)&forward);
		starting_location.facing_angles.pitch = 0.0f;
		starting_location.flags = FLAG(_actor_swarm_lock_on_position_bit);
		starting_location.swarm_count = 1;

		biped_datum *biped = biped_get(actor->meta.unit_index);
		biped_definition *biped_def = biped_definition_get(biped->definition_index);

		child_character_index = biped_def->biped.death_spawn_character.index;
		character_definition *character_definition;

		if (child_character_index != NONE)
		{
			character_definition = character_definition_get(child_character_index);
			spawn_creature_definition_index = character_definition->creature_reference.index;
		}

		if (child_character_index != NONE && spawn_creature_definition_index != NONE)
		{
			long creature_index = NONE;
			long swarm_index = NONE;
			character_general_properties *general_properties = character_definition_general_properties_get(child_character_index);

			if (general_properties != NULL && TEST_BIT(general_properties->flags, _character_general_swarm_bit))
			{
				real best_distance_squared = 25.0f;
				swarm_iterator iterator;
				swarm_datum *swarm;

				swarm_iterator_new(&iterator);
				while ((swarm = swarm_iterator_next(&iterator)) != NULL)
				{
					real distance_sq = distance_squared3d(&swarm->swarm_center, &position);

					if (distance_sq < best_distance_squared)
					{
						best_distance_squared = distance_sq;
						swarm_index = iterator.index;
					}
				}
			}

			if (swarm_index != NONE)
			{
				creature_index = swarm_create_creature(swarm_index, child_character_index, spawn_creature_definition_index, &starting_location, false);
			}
			else
			{
				long new_actor_index = actor_place(child_character_index, actor->meta.squad_index, &starting_location, false);

				if (new_actor_index != NONE)
				{
					actor_datum *new_actor = actor_get(new_actor_index);

					if (actor->meta.squad_index == NONE)
					{
						actor_set_active(new_actor_index, true);
					}

					swarm_index = new_actor->meta.swarm_index;
					if (swarm_index != NONE)
					{
						swarm_datum *swarm = swarm_get(swarm_index);

						creature_index = swarm->first_swarm_creature_index;
						match_assert(THIS_FILE, 177, swarm->member_count == 1);
					}
				}
			}

			if (creature_index != NONE)
			{
				real_vector3d velocity;

				scale_vector3d(&forward, 0.03f, &velocity);
				object_set_velocities(creature_index, &velocity, NULL);
			}
		}

		actor_kill(actor_index, true, true);
		result = _actor_action_null;
	}

	return result;
}

static void behavior_flood_eject_parasite_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);

	actor->orders.move.override_movement_direction = true;
	actor->orders.move.override_movement_direction_vector = actor->input.facing_vector;
	actor->orders.move.override_movement_type = _string_id_patrol;
	actor->orders.move.override_movement_facing = 0;
}
