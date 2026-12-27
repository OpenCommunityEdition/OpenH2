/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_flocks.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_mode_ground.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\swarms.cpp"

enum
{
	k_maximum_swarm_spawners = 5,
	k_default_swarm_count = 10
};

static real const k_swarm_jump_ideal_velocity = 0.9f;
static real const k_swarm_jump_max_velocity = 2.7f;
static real const k_spawner_creation_delay_min = 0.1f;
static real const k_spawner_creation_delay_max = 0.5f;

/* ---------- macros */

#define CREATURE_GET_SWARM_STATE(creature_index, creature) \
	((creature)->creature.ai_state_type == _ai_creature_state_swarm \
		? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET((creature_index), (creature), &(creature)->creature.ai_state_storage) \
		: NULL)

/* ---------- types */

struct s_swarm_spawner
{
	long object_index;
	short node_index;
	real_matrix4x3 local_transform;
	long character_definition_index;
	real velocity_min;
	real velocity_max;
	long swarm_index;
	short remaining_count;
	short ticks_until_next_creation;
};

/* ---------- prototypes */

static void initialize_creature_state(swarm_creature_state *creature_state);
static bool swarm_add_creature(long swarm_index, long creature_index);
static bool swarm_remove_creature(long swarm_index, long creature_index, bool allow_creature_delete, bool allow_actor_delete);
static bool swarm_target_get_info(short target_type, long target_index, long *object_index, real_point3d *position, real_point3d *head_position);
static void creature_generate_up_vector(long creature_index, swarm_creature_state *creature_state);
static bool swarm_creature_infect(long creature_index, long object_index, object_marker const *marker, real_vector3d const *forward_ref);
static bool swarm_action_execute_command_script(long actor_index, long creature_index, real_vector3d *facing_direction, real_vector3d *throttle);
static void creature_state_refresh(long creature_index, swarm_creature_state *creature_state);
static void swarm_freeze_creature(long creature_index);
static bool swarm_creature_moving_jump(long creature_index, real ideal_velocity, real max_velocity, real_point3d const *target_position, real_vector3d *jump_velocity);
static void swarm_spawner_new_at_index(long character_definition_index, short count, long object_index, short node_index, real velocity_min, real velocity_max, real_matrix4x3 *local_transform, short spawner_index);
static bool swarm_spawner_starting_location_new(actor_starting_location_definition *starting_location, long object_index, short node_index, real_matrix4x3 *local_transform);
static void swarm_spawner_accelerate_creature(short spawner_index, long creature_index);
static void swarm_spawner_end(short spawner_index);

/* ---------- globals */

s_data_array *swarm_data;
s_swarm_spawner *g_swarm_spawners;

char *swarm_action_names[k_swarm_action_count] =
{
	"none",
	"attack target",
	"swarm target",
	"hound",
	"attached to enemy",
	"infect",
	"scatter",
	"obey"
};

/* ---------- code */

void swarms_initialize(void)
{
	swarm_data = data_new("swarm", k_maximum_swarms_per_map, sizeof(swarm_datum), 0, THIS_FILE, 91, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 92, swarm_data);
	g_swarm_spawners = (s_swarm_spawner *)game_state_malloc("swarm_spawner", NULL, sizeof(s_swarm_spawner) * k_maximum_swarm_spawners);
	match_assert(THIS_FILE, 95, g_swarm_spawners);

	for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
		spawner->remaining_count = 0;
		spawner->object_index = NONE;
	}
}

void swarms_initialize_for_new_map(void)
{
	data_make_valid(swarm_data);
}

void swarms_dispose_from_old_map(void)
{
	s_object_iterator iterator;
	creature_datum *creature;

	object_iterator_begin(&iterator, _object_mask_creature, 0);
	while ((creature = (creature_datum *)object_iterator_next(&iterator)) != NULL)
	{
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator.index, creature);
		if (creature_state != NULL)
		{
			creature_state->swarm_index = NONE;
			creature_state->actor_index = NONE;
			creature_state->next_swarm_creature_index = NONE;
		}
	}

	data_make_invalid(swarm_data);
}

long swarm_place(
	long character_definition_index,
	actor_starting_location_definition *starting_location)
{
	struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
	character_general_properties *general_properties = character_definition_general_properties_get(character_definition_index);
	long swarm_index = NONE;

	match_assert(THIS_FILE, 162, general_properties);

	if (TEST_BIT(general_properties->flags, _character_general_swarm_bit) && match_assert_return(THIS_FILE, 166, character_definition)->creature_reference.index != NONE)
	{
		swarm_index = datum_new(swarm_data);
		if (swarm_index != NONE)
		{
			swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
			short swarm_count = k_default_swarm_count;
			long creature_definition_index = character_definition->creature_reference.index;

			swarm->actor_index = NONE;
			swarm->first_swarm_creature_index = NONE;
			swarm->member_count = 0;
			swarm->original_member_count = 0;
			swarm->swarm_center = *global_origin3d;
			swarm->num_killed = 0;
			swarm->anchor = *global_origin3d;
			swarm->anchor_valid = false;
			swarm->connected_to_spawner = true;

			if (starting_location->swarm_count > 0)
			{
				swarm_count = starting_location->swarm_count;
			}

			for (short placement_index = 0; placement_index < swarm_count; placement_index++)
			{
				if (swarm_create_creature(swarm_index, character_definition_index, creature_definition_index, starting_location, placement_index == 0) != NONE)
				{
				}
				else
				{
					error(_error_category_ai, _error_silent, "AI WARNING: Unable to create creature for swarm!");
				}
			}

			if (swarm->member_count <= 0)
			{
				swarm_delete(swarm_index);
				swarm_index = NONE;
			}
			else
			{
				swarm->original_member_count = swarm->member_count;
			}
		}
	}

	return swarm_index;
}

long swarm_create_creature(
	long swarm_index,
	long character_definition_index,
	long creature_definition_index,
	actor_starting_location_definition *starting_location,
	bool place_exactly)
{
	long creature_index;
	object_placement_data placement_data;
	bool success;

	creature_index = NONE;
	success = false;

	object_placement_data_new(&placement_data, creature_definition_index, NONE, NULL);
	ai_point_get_position(&starting_location->position, &placement_data.position);

	if (TEST_BIT(starting_location->flags, _actor_swarm_lock_on_position_bit))
	{
		vectors3d_from_euler_angles2d(&placement_data.forward, &placement_data.up, &starting_location->facing_angles);
	}
	else
	{
		real_vector3d forward;
		real facing_angle = _real_random_range(get_random_seed_address(), "swarm-place-random-facing", THIS_FILE, 243, -_pi, _pi);

		vector3d_from_angle(&forward, facing_angle);

		if (TEST_BIT(starting_location->flags, _actor_infection_form_explode_bit))
		{
			real velocity = _real_random_range(get_random_seed_address(), "swarm-exploding-placement-velocity", THIS_FILE, 249, 2.0f, 3.0f);
			real pitch_angle = _real_random_range(get_random_seed_address(), "swarm-exploding-placement-pitch", THIS_FILE, 250, k_degrees_to_radians * 15.0f, 0.5f * _pi);
			real_vector3d right_vector;

			placement_data.forward = forward;
			cross_product3d(&forward, global_up3d, &right_vector);
			rotate_vector_about_axis(&forward, &right_vector, sine(pitch_angle), cosine(pitch_angle));
			point_from_line3d(&placement_data.position, &forward, 0.1f, &placement_data.position);
			point_from_line3d(&placement_data.position, global_up3d, 0.1f, &placement_data.position);
			scale_vector3d(&forward, velocity, &placement_data.translational_velocity);
		}
		else
		{
			if (!place_exactly)
			{
				real_vector3d offset;
				offset.i = _real_random_range(get_random_seed_address(), "random-swarm-member-placement", THIS_FILE, 265, -0.5f, 0.5f);
				offset.j = _real_random_range(get_random_seed_address(), "random-swarm-member-placement", THIS_FILE, 266, -0.5f, 0.5f);
				offset.k = 0.0f;

				point_from_line3d(&placement_data.position, &offset, 1.0f, &placement_data.position);
			}

			placement_data.forward = forward;
		}
	}

	if (starting_location->variant_name == _string_id_empty_string)
	{
		placement_data.variant_name = actor_select_character_variant(character_definition_index);
	}
	else
	{
		placement_data.variant_name = starting_location->variant_name;
	}
	placement_data.ai_state_type = _ai_creature_state_swarm;
	placement_data.ai_state_size = sizeof(swarm_creature_state);

	creature_index = object_new(&placement_data);
	if (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (creature_state != NULL)
		{
			initialize_creature_state(creature_state);

			if (swarm_add_creature(swarm_index, creature_index))
			{
				creature_state_refresh(creature_index, creature_state);
				success = true;
			}
		}

		if (!success)
		{
			object_delete(creature_index);
			creature_index = NONE;
		}
	}

	return creature_index;
}

static void initialize_creature_state(swarm_creature_state *creature_state)
{
	creature_state->flags = 0;
	creature_state->actor_index = NONE;
	creature_state->combat_target_prop_index = NONE;
	creature_state->next_swarm_creature_index = NONE;
	creature_state->surface_index = NONE;
	creature_state->swarm_index = NONE;
	creature_state->position = *global_origin3d;
	creature_state->infection_target_pref_index = NONE;
	creature_state->centering = false;
	perlin_state_reset(&creature_state->perlin);
}

void actor_attach_swarm(long actor_index, long swarm_index)
{
	swarm_creature_iterator iterator;
	creature_datum *creature;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	if (actor->meta.swarm_index != swarm_index)
	{
		if (actor->meta.swarm_index != NONE)
		{
			actor_detach_swarm(actor_index);
		}
		if (swarm->actor_index != NONE)
		{
			actor_detach_swarm(swarm->actor_index);
		}

		actor->meta.swarm_index = swarm_index;
		swarm->actor_index = actor_index;

		swarm_creature_iterator_new(swarm_index, &iterator);
		while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
		{
			swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator.creature_index, creature);
			if (creature_state != NULL)
			{
				creature_state->actor_index = actor_index;
			}
		}
	}
}

void actor_detach_swarm(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.swarm_index != NONE)
	{
		swarm_creature_iterator iterator;
		swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);
		long swarm_index = actor->meta.swarm_index;

		actor->meta.swarm_index = NONE;
		swarm->actor_index = NONE;

		swarm_creature_iterator_new(swarm_index, &iterator);
		creature_datum *creature;
		while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
		{
			swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator.creature_index, creature);
			if (creature_state != NULL)
			{
				creature_state->actor_index = NONE;
			}
		}
	}
}

void swarm_delete(long swarm_index)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	if (swarm->member_count > 0)
	{
		while (swarm->first_swarm_creature_index != NONE)
		{
			swarm_remove_creature(swarm_index, swarm->first_swarm_creature_index, true, false);
		}
	}

	if (swarm->actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, swarm->actor_index, actor_datum);
		if (actor->meta.swarm_index == swarm_index)
		{
			actor->meta.swarm_index = NONE;
		}
	}

	if (swarm->connected_to_spawner)
	{
		for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
		{
			s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
			if (spawner->swarm_index == swarm_index)
			{
				spawner->swarm_index = NONE;
			}
		}
	}

	datum_delete(swarm_data, swarm_index);
}

void swarm_kill(long swarm_index, bool silent)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	long creature_index = swarm->first_swarm_creature_index;

	while (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (creature_state != NULL)
		{
			if (silent)
			{
				creature->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
			}
			else
			{
				creature->object.damage_flags.set(_object_die_act_of_god_bit, true);
			}

			object_wake(creature_index);
			creature_index = creature_state->next_swarm_creature_index;
		}
		else
		{
			creature_index = NONE;
		}
	}
}

static bool swarm_add_creature(long swarm_index, long creature_index)
{
	bool result = false;
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL && creature_state->swarm_index == NONE)
	{
		creature_state->next_swarm_creature_index = swarm->first_swarm_creature_index;
		swarm->first_swarm_creature_index = creature_index;
		creature_state->swarm_index = swarm_index;
		creature_state->actor_index = swarm->actor_index;
		creature_set_actively_controlled(creature_index, true);
		swarm->member_count++;
		result = true;
	}

	return result;
}

static bool swarm_remove_creature(long swarm_index, long creature_index, bool allow_creature_delete, bool allow_actor_delete)
{
	bool found = false;
	long *swarm_creature_index;
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	swarm_creature_index = &swarm->first_swarm_creature_index;

	while (*swarm_creature_index != NONE)
	{
		creature_datum *creature = creature_get(*swarm_creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(*swarm_creature_index, creature);

		if (creature_state != NULL)
		{
			if (*swarm_creature_index == creature_index)
			{
				*swarm_creature_index = creature_state->next_swarm_creature_index;
				creature_set_actively_controlled(creature_index, false);
				found = true;
				break;
			}
			else
			{
				swarm_creature_index = &creature_state->next_swarm_creature_index;
			}
		}
		else
		{
			break;
		}
	}

	if (found)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (allow_creature_delete)
		{
			clump_handle_deleted_object(creature_index);
			object_delete(creature_index);
		}
		if (creature_state != NULL)
		{
			creature_state->swarm_index = NONE;
			creature_state->actor_index = NONE;
			creature_state->next_swarm_creature_index = NONE;
		}

		swarm->member_count--;
		if (swarm->member_count == 0 && allow_actor_delete)
		{
			if (swarm->actor_index != NONE)
			{
				actor_delete(swarm->actor_index, false);
			}
			swarm_delete(swarm_index);
		}
	}

	return found;
}

void swarm_creature_update_timers(long actor_index, long creature_index, swarm_creature_state *creature_state)
{
	creature_datum *creature = creature_get(creature_index);

	if (!creature_state->jump_targeted
		&& !creature->creature.flags.test(_creature_airborne_bit)
		&& creature_state->attack_delay_ticks > 0)
	{
		creature_state->attack_delay_ticks--;
	}
}

void swarm_creature_update(long actor_index, long creature_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	creature_datum *creature = creature_get(creature_index);
	character_swarm_properties *swarm_properties = character_definition_swarm_multi_properties_get(actor_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL && swarm_properties != NULL)
	{
		actor_swarm_orders *orders = &actor->orders.swarm;
		swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);

		match_assert(THIS_FILE, 665, actor->meta.swarm_index == creature_state->swarm_index);

		swarm_creature_update_timers(actor_index, creature_index, creature_state);

		{
			real_point3d target_head_position;
			long object_index;
			short action = orders->action;
			short target_type = orders->target_type;
			long target_index = orders->target_index;

			if (TEST_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit))
			{
				action = _swarm_action_attached_to_enemy;
				target_type = _swarm_target_object;
				target_index = creature->object.parent_object_index;
				match_assert(THIS_FILE, 692, creature->object.parent_object_index != NONE);
			}
			else if (creature_state->infection_target_pref_index != NONE)
			{
				action = _swarm_action_infect;
				target_type = _swarm_target_prop;
				target_index = creature_state->infection_target_pref_index;
			}

			real_point3d target_position;
			bool info_valid = swarm_target_get_info(target_type, target_index, &object_index, &target_position, &target_head_position);

			creature_state->desired_forward = creature->object.forward;
			creature_state->desired_up = creature->object.up;
			creature_state->throttle = *global_zero_vector3d;

			if (action != creature_state->last_action)
			{
				creature_state->action_ticks = 0;
			}
			else
			{
				creature_state->action_ticks++;
			}

			switch (action)
			{
			case _swarm_action_none:
				{
					if (!swarm->anchor_valid)
					{
						swarm->anchor = swarm->swarm_center;
						swarm->anchor_valid = true;
					}
					match_assert(THIS_FILE, 741, swarm->anchor_valid);

					real distance_squared = distance_squared3d(&creature_state->position, &swarm->anchor);
					if (creature_state->centering || distance_squared > 9.0f)
					{
						if (distance_squared < 1.0f)
						{
							creature_state->centering = false;
						}
						else
						{
							real_vector3d creature_to_anchor;
							vector_from_points3d(&creature_state->position, &swarm->anchor, &creature_to_anchor);
							if (normalize3d(&creature_to_anchor) > 0.0f)
							{
								creature_state->desired_forward = creature_to_anchor;
								creature_state->throttle = *global_forward3d;
							}
							creature_state->centering = true;
						}
					}
				}
				break;

			case _swarm_action_attack_target:
			case _swarm_action_swarm_target:
				{
					bool fall_through = false;
					if (info_valid)
					{
						real_vector3d swarm_to_target;
						vector_from_points3d(&creature_state->position, &target_position, &swarm_to_target);
						if (normalize3d(&swarm_to_target) > 0.0f
							&& !creature_state->jump_targeted
							&& !creature->creature.flags.test(_creature_airborne_bit))
						{
							if (creature_state->attack_delay_ticks <= 0)
							{
								creature_state->desired_forward = swarm_to_target;
								creature_state->throttle = *global_forward3d;

								if (dot_product3d(&creature->object.forward, &creature_state->desired_forward) > 0.95f
									&& swarm_creature_moving_jump(creature_index, k_swarm_jump_ideal_velocity, k_swarm_jump_max_velocity, &target_head_position, &creature_state->jump_velocity))
								{
									real delay_time = _real_random_range(get_random_seed_address(), "swarm-creature-attack-delay", THIS_FILE, 794, 1.0f, 3.0f);
									creature_state->jump_targeted = true;
									creature_state->attack_delay_ticks = (short)game_seconds_to_ticks_round(delay_time);
								}
							}
							else
							{
								fall_through = true;
							}
						}
					}
					if (!fall_through)
					{
						break;
					}
				}
			case _swarm_action_hound:
				{
					if (info_valid)
					{
						real_vector3d swarm_to_target;
						vector_from_points3d(&creature_state->position, &target_position, &swarm_to_target);
						real distance = normalize3d(&swarm_to_target);
						if (distance > 0.0f)
						{
							creature_state->desired_forward = swarm_to_target;
							if (distance > swarm_properties->hound_max_distance)
							{
								creature_state->throttle = *global_forward3d;
								if (creature_state->perlin.random_offset.x < 0.0f)
								{
									creature_state->perlin.random_offset.x = 0.0f;
								}
								if (creature_state->perlin.previous_random_offset.x < 0.0f)
								{
									creature_state->perlin.previous_random_offset.x = 0.0f;
								}
							}
							else if (distance < swarm_properties->hound_min_distance)
							{
								creature_state->throttle = *global_backward3d;
								if (creature_state->perlin.random_offset.x > 0.0f)
								{
									creature_state->perlin.random_offset.x = 0.0f;
								}
								if (creature_state->perlin.previous_random_offset.x > 0.0f)
								{
									creature_state->perlin.previous_random_offset.x = 0.0f;
								}
							}
						}
					}
				}
				break;

			case _swarm_action_attached_to_enemy:
				{
					match_assert(THIS_FILE, 844, TEST_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit));
					if (!creature_is_busy(creature_index) && game_ticks_to_seconds((real)creature_state->action_ticks) > 1.0f)
					{
						object_detach(creature_index);
						if (info_valid)
						{
							real_point3d origin;
							real_vector3d target_to_swarm;
							object_get_origin(creature_index, &origin);
							vector_from_points3d(&target_position, &origin, &target_to_swarm);
							target_to_swarm.k = 0.0f;
							if (normalize3d(&target_to_swarm) > 0.0f)
							{
								real_point3d jump_target;
								point_from_line3d(&origin, &target_to_swarm, 1.0f, &jump_target);
								if (swarm_creature_moving_jump(creature_index, k_swarm_jump_ideal_velocity, k_swarm_jump_max_velocity, &jump_target, &creature_state->jump_velocity))
								{
									creature_state->jump_targeted = true;
								}
							}
						}
					}
				}
				break;

			case _swarm_action_infect:
				{
					if (info_valid)
					{
						object_marker marker;
						bool success = false;

						switch (creature_state->infection_target_type)
						{
						case _unit_resurrect_front:
							if (object_get_markers_by_string_id(object_index, _string_id_infection_front, &marker, 1) > 0)
							{
								success = true;
							}
							break;
						case _unit_resurrect_back:
							if (object_get_markers_by_string_id(object_index, _string_id_infection_back, &marker, 1) > 0)
							{
								success = true;
							}
							break;
						}

						if (success)
						{
							real_point3d origin;
							real_vector3d creature_to_target;
							object_get_origin(creature_index, &origin);
							vector_from_points3d(&origin, &marker.matrix.position, &creature_to_target);
							real distance = normalize3d(&creature_to_target);
							if (distance > 0.0f)
							{
								creature_state->desired_forward = creature_to_target;
								creature_state->throttle = *global_forward3d;

								if (distance < 0.2f)
								{
									swarm_creature_infect(creature_index, object_index, &marker, &creature_to_target);
								}
								else if (creature->creature.physics.get_mode() == c_character_physics_component::_mode_ground
									&& !creature->creature.flags.test(_creature_airborne_bit))
								{
									real_vector3d const *plane = creature->creature.physics.get_mode_ground()->get_ground_plane();
									real dot = dot_product3d(plane, &creature_to_target);
									if (dot < -0.99f || (plane->k > 0.70710677f && dot > 0.99f))
									{
										success = false;
									}
								}
							}
						}

						if (!success)
						{
							creature_state->infection_target_pref_index = NONE;
						}
					}
				}
				break;

			case _swarm_action_scatter:
				{
					if (info_valid)
					{
						real_vector3d target_to_creature;
						vector_from_points3d(&target_position, &creature_state->position, &target_to_creature);
						real distance_to_target = normalize3d(&target_to_creature);
						if (distance_to_target > 0.0f)
						{
							if (distance_to_target < swarm_properties->scatter_radius)
							{
								creature_state->desired_forward = target_to_creature;
								creature_state->throttle = *global_forward3d;

								real_vector3d center_to_creature;
								vector_from_points3d(&swarm->swarm_center, &creature_state->position, &center_to_creature);
								real center_distance = normalize3d(&center_to_creature);
								if (center_distance > 0.0f)
								{
									real time = game_ticks_to_seconds((real)creature_state->action_ticks);
									time = PIN(time, 0.0f, 5.0f);
									scale_vector3d(&center_to_creature, (1.0f - time / 3.0f) * 2.0f, &center_to_creature);
									add_vectors3d(&center_to_creature, &creature_state->desired_forward, &creature_state->desired_forward);
									if (normalize3d(&creature_state->desired_forward) == 0.0f)
									{
										creature_state->desired_forward = target_to_creature;
									}
								}
							}
							else
							{
								scale_vector3d(&target_to_creature, -1.0f, &creature_state->desired_forward);
								creature_state->throttle = *global_zero_vector3d;
							}
						}
					}
				}
				break;

			case _swarm_action_obey:
				swarm_action_execute_command_script(actor_index, creature_index, &creature_state->desired_forward, &creature_state->throttle);
				break;
			}

			creature_state->last_action = action;
			if (action != _swarm_action_none)
			{
				swarm->anchor_valid = false;
			}

			creature_generate_up_vector(creature_index, creature_state);
		}
	}
}

static bool swarm_target_get_info(
	short target_type,
	long target_index,
	long *object_index,
	real_point3d *position,
	real_point3d *head_position)
{
	bool result = false;
	*object_index = NONE;

	if (target_index != NONE)
	{
		switch (target_type)
		{
		case _swarm_target_object:
			{
				object_datum *object = (object_datum *)object_get_and_verify_type(target_index, _object_mask_all);
				*object_index = target_index;
				object_get_origin(target_index, position);
				*head_position = object->object.bounding_sphere_center;
				result = true;
			}
			break;

		case _swarm_target_prop:
			{
				prop_ref_datum *pref = DATUM_GET(prop_ref_data, target_index, prop_ref_datum);
				prop_state *state = prop_state_get(pref);
				*object_index = pref->object_index;
				*position = state->body_position;
				*head_position = state->head_position;
				result = true;
			}
			break;

		case _swarm_target_actor:
			{
				actor_datum *actor = DATUM_GET(actor_data, target_index, actor_datum);
				*object_index = actor->meta.unit_index;
				*position = actor->input.position.body_position;
				*head_position = actor->input.position.head_position;
				result = true;
			}
			break;

		default:
			*object_index = NONE;
			break;
		}
	}

	return result;
}

static void creature_generate_up_vector(long creature_index, swarm_creature_state *creature_state)
{
	bool success = false;
	creature_datum *creature = creature_get(creature_index);

	if (creature->creature.physics.get_mode() == c_character_physics_component::_mode_ground
		&& !creature->creature.flags.test(_creature_airborne_bit))
	{
		real_vector3d const *plane = creature->creature.physics.get_mode_ground()->get_ground_plane();
		real_vector3d left;

		creature_state->desired_up = *plane;
		cross_product3d(&creature_state->desired_up, &creature_state->desired_forward, &left);
		if (normalize3d(&left) > 0.0f)
		{
			cross_product3d(&left, &creature_state->desired_up, &creature_state->desired_forward);
			if (normalize3d(&creature_state->desired_forward) != 0.0f)
			{
				success = true;
			}
		}
	}
	else
	{
		generate_up_vector3d(&creature_state->desired_forward, &creature_state->desired_up);
		success = true;
	}

	if (!success)
	{
		object_get_orientation(creature_index, &creature_state->desired_forward, &creature_state->desired_up);
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 648, &creature_state->desired_forward, &creature_state->desired_up);
}

static bool swarm_creature_infect(
	long creature_index,
	long object_index,
	object_marker const *marker,
	real_vector3d const *forward_ref)
{
	bool result;
	creature_datum *creature = creature_get(creature_index);

	result = true;
	match_assert(THIS_FILE, 1036, creature->object.parent_object_index==NONE);

	{
		real_vector3d forward;
		real_vector3d left;
		bool valid = false;

		cross_product3d(&marker->matrix.forward, forward_ref, &left);
		if (normalize3d(&left) > 0.0f)
		{
			cross_product3d(&left, &marker->matrix.forward, &forward);
			if (normalize3d(&forward) > 0.0f)
			{
				valid = true;
			}
		}

		if (valid)
		{
			object_set_position(creature_index, &marker->matrix.position, &forward, &marker->matrix.forward, NULL);
		}
		else
		{
			object_set_position(creature_index, &marker->matrix.position, NULL, NULL, NULL);
		}

		object_attach_to_node(object_index, creature_index, marker->node_index);

		object_header_datum *header = DATUM_GET(object_header_data, creature_index, object_header_datum);
		SET_BIT(header->flags, _object_header_do_not_update_bit, false);
	}

	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);
	if (creature_state != NULL)
	{
		creature_state->animation_request = true;
		creature_state->animation_mode_name = _string_id_combat;
		creature_state->animation_state_name = _string_id_infect;
	}

	return result;
}

static bool swarm_action_execute_command_script(
	long actor_index,
	long creature_index,
	real_vector3d *facing_direction,
	real_vector3d *throttle)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	creature_datum *creature = creature_get(creature_index);
	bool result = false;
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	match_assert(THIS_FILE, 1096, creature_state);

	obey_individual_simple_control *simple_control = &creature_state->obey;
	swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);

	if (creature_state->obey.status == _cs_executing)
	{
		if (TEST_BIT(simple_control->simple_control_flags, _obey_simple_directmovement_bit))
		{
			*facing_direction = simple_control->directmovement.vector;
			*throttle = *global_forward3d;
			result = true;
		}
		else if (TEST_BIT(simple_control->simple_control_flags, _obey_simple_destination_bit))
		{
			real_point3d creature_position;
			real_vector3d direction;
			object_get_origin(creature_index, &creature_position);
			ai_vector_from_points3d(&creature_position, &simple_control->destination, &direction);
			if (normalize3d(&direction) > 0.0f)
			{
				*facing_direction = direction;
				*throttle = *global_forward3d;
				result = true;
			}
		}
	}

	if (!result)
	{
		*throttle = *global_zero_vector3d;
	}

	return result;
}

void swarm_movement_update(long actor_index, long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL)
	{
		character_swarm_properties *swarm_properties = character_definition_swarm_multi_properties_get(actor_index);
		if (swarm_properties != NULL)
		{
			real_vector3d offset = *global_zero_vector3d;
			perlin_state_update(&creature_state->perlin, 1.0f, swarm_properties->perlin_offset_period_min, swarm_properties->perlin_offset_period_max, true, (real_point3d *)&offset);

			{
				actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
				real movement_threshold;
				if (actor->state.combat_status <= _actor_combat_status_idle)
				{
					movement_threshold = swarm_properties->perlin_idle_movement_threshold;
				}
				else
				{
					movement_threshold = swarm_properties->perlin_combat_movement_threshold;
				}

				if (abs(offset.i) < movement_threshold)
				{
					offset.i = 0.0f;
				}
				if (abs(offset.j) < movement_threshold)
				{
					offset.j = 0.0f;
				}
			}

			match_vassert(THIS_FILE, 1178, offset.k == 0.0f, "offset.k == 0.0f");

			if (creature_state->last_action == _swarm_action_none)
			{
				real length = normalize3d(&offset);
				if (length > 0.0f)
				{
					creature_state->desired_forward = offset;
					creature_generate_up_vector(creature_index, creature_state);
					creature_state->throttle.i = swarm_properties->perlin_offset_scale;
					creature_state->throttle.j = 0.0f;
					creature_state->throttle.k = 0.0f;
				}
			}
			else
			{
				scale_vector3d(&offset, swarm_properties->perlin_offset_scale, &offset);
				add_vectors3d(&creature_state->throttle, &offset, &creature_state->throttle);
			}

			creature_state->throttle.i = PIN(creature_state->throttle.i, -1.0f, 1.0f);
			creature_state->throttle.j = PIN(creature_state->throttle.j, -1.0f, 1.0f);
			creature_state->throttle.k = PIN(creature_state->throttle.k, -1.0f, 1.0f);
		}
	}
}

void swarm_creature_control(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL)
	{
		s_creature_control_data control_data;
		creature_control_clear(&control_data);

		SET_BIT(control_data.control_flags, _creature_control_action_jump_bit, creature_state->jump_targeted);
		control_data.forward = creature_state->desired_forward;
		control_data.up = creature_state->desired_up;
		control_data.throttle = creature_state->throttle;
		SET_BIT(control_data.control_flags, _creature_control_impact_bipeds_bit, true);

		if (creature_state->animation_request)
		{
			SET_BIT(control_data.control_flags, _creature_control_action_initiate_bit, true);
			control_data.animation_mode = creature_state->animation_mode_name;
			control_data.animation_state = creature_state->animation_state_name;
			creature_state->animation_request = false;
		}

		creature_control(creature_index, &control_data);
	}
}

void swarm_update(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long current_time = game_time_get();

	match_assert(THIS_FILE, 1254, actor->meta.swarm && (actor->meta.swarm_index != NONE));

	swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);
	if (game_ticks_to_seconds((real)(current_time - swarm->last_kill_time)) > 2.0f)
	{
		swarm->num_killed = 0;
	}

	swarm_creature_iterator iterator;
	creature_datum *creature;

	swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
	while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
	{
		swarm_creature_update(actor_index, iterator.creature_index);
	}

	swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
	while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
	{
		swarm_movement_update(actor_index, iterator.creature_index);
	}

	swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
	while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
	{
		swarm_creature_control(iterator.creature_index);
	}
}

static void creature_state_refresh(long creature_index, swarm_creature_state *creature_state)
{
	creature_datum *creature = creature_get(creature_index);

	object_get_origin(creature_index, &creature_state->position);
	creature_state->surface_index = NONE;

	if (creature->object.parent_object_index != NONE)
	{
		SET_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit, true);
	}
	else
	{
		SET_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit, false);
	}
}

void swarm_input_update(long swarm_index)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	if (swarm->actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, swarm->actor_index, actor_datum);
		long creature_index = swarm->first_swarm_creature_index;

		match_assert(THIS_FILE, 1318, swarm->member_count > 0);
		match_assert(THIS_FILE, 1319, swarm->first_swarm_creature_index != NONE);

		swarm->swarm_center = *global_origin3d;
		swarm->member_count = 0;

		while (creature_index != NONE)
		{
			creature_datum *creature = creature_get(creature_index);

			if (creature != NULL)
			{
				swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);
				match_assert(THIS_FILE, 1331, creature_state);

				creature_state_refresh(creature_index, creature_state);
				add_vectors3d((real_vector3d const *)&creature_state->position, (real_vector3d const *)&swarm->swarm_center, (real_vector3d *)&swarm->swarm_center);
				swarm->member_count++;
				creature_index = creature_state->next_swarm_creature_index;
			}
			else
			{
				break;
			}
		}

		if (swarm->member_count > 0)
		{
			scale_vector3d((real_vector3d const *)&swarm->swarm_center, 1.0f / (real)swarm->member_count, (real_vector3d *)&swarm->swarm_center);
		}

		csmemset(&actor->input, 0, sizeof(actor_input_data));
		actor->input.root_vehicle_index = NONE;
		actor->input.gunning_unit_index = NONE;
		actor->input.pathfinding_sector_index = NONE;
		actor->input.pathfinding_location_valid = false;
		actor_input_sample_position(swarm->actor_index, swarm->first_swarm_creature_index, &actor->input.position);
	}
}

bool swarm_perception_find_sense_position(
	long swarm_index,
	real_point3d const *position,
	actor_position_data *sense_position)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	real best_dist_sq = k_real_max;
	long best_creature_index = NONE;
	swarm_creature_iterator iterator;
	creature_datum *creature;
	bool success = false;

	swarm_creature_iterator_new(swarm_index, &iterator);
	while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
	{
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator.creature_index, creature);
		match_assert(THIS_FILE, 1381, creature_state);
		real dist_sq = distance_squared3d(&creature_state->position, position);
		if (dist_sq < best_dist_sq)
		{
			best_dist_sq = dist_sq;
			best_creature_index = iterator.creature_index;
		}
	}

	if (best_creature_index != NONE)
	{
		actor_input_sample_position(swarm->actor_index, best_creature_index, sense_position);
		success = true;
	}

	return success;
}

long swarm_perception_creature_from_swarm(
	long swarm_index,
	actor_position_data *sense_position,
	long existing_creature_index)
{
	long best_creature_index = NONE;
	real best_dist_sq = k_real_max;
	swarm_creature_iterator iterator;
	creature_datum *creature;

	swarm_creature_iterator_new(swarm_index, &iterator);
	while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
	{
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator.creature_index, creature);
		match_assert(THIS_FILE, 1415, creature_state);
		real dist_sq = distance_squared3d(&creature_state->position, &sense_position->body_position);
		if (TEST_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit))
		{
			dist_sq *= 1.5f * 1.5f;
		}
		else if (iterator.creature_index == existing_creature_index)
		{
			dist_sq *= 0.6f * 0.6f;
		}

		if (dist_sq < best_dist_sq)
		{
			best_dist_sq = dist_sq;
			best_creature_index = iterator.creature_index;
		}
	}

	return best_creature_index;
}

void swarm_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category)
{
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL && creature_state->actor_index != NONE && creature_state->swarm_index != NONE)
	{
		swarm_datum *swarm = DATUM_GET(swarm_data, creature_state->swarm_index, swarm_datum);
		long responsible_unit_index = ai_get_unit_responsible_for_damage(damage_owner_object_index, damage_category != _damage_category_vehicle);
		real fraction = 1.0f / (real)swarm->member_count;

		swarm->num_killed++;
		swarm->last_kill_time = game_time_get();
		actor_handle_damage(creature_state->actor_index, damage_category, responsible_unit_index, fraction, global_zero_vector3d);
	}
}

void swarm_handle_delete_object(long object_index)
{
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);

	if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(object_index, creature);

		if (creature_state != NULL && creature_state->swarm_index != NONE)
		{
			if (creature_state->infection_target_pref_index != NONE)
			{
				prop_ref_datum *pref = DATUM_GET(prop_ref_data, creature_state->infection_target_pref_index, prop_ref_datum);
				prop_datum *cprop = prop_get(pref->prop_index);
				cprop->resurrecting = false;
				creature_state->infection_target_type = NONE;
			}

			swarm_remove_creature(creature_state->swarm_index, object_index, false, true);
		}
	}
}

void swarm_flush_prop(long swarm_index, long pref_index)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	long creature_index = swarm->first_swarm_creature_index;

	while (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (creature_state != NULL)
		{
			if (creature_state->combat_target_prop_index == pref_index)
			{
				creature_state->combat_target_prop_index = NONE;
			}
			if (creature_state->infection_target_pref_index == pref_index)
			{
				creature_state->infection_target_pref_index = NONE;
			}
			creature_index = creature_state->next_swarm_creature_index;
		}
		else
		{
			break;
		}
	}
}

void swarm_flush_structure_indices(long swarm_index)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	long creature_index = swarm->first_swarm_creature_index;

	while (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (creature_state != NULL)
		{
			creature_state->surface_index = NONE;
			creature_index = creature_state->next_swarm_creature_index;
		}
		else
		{
			break;
		}
	}
}

void swarm_creature_handle_action_finished(long creature_index, string_id mode_name, string_id state_name)
{
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL
		&& creature->object.parent_object_index != NONE
		&& object_get_type(creature->object.parent_object_index) == _object_type_biped)
	{
		object_datum *parent_object = (object_datum *)object_get_and_verify_type(creature->object.parent_object_index, _object_mask_all);
		short squad_index = NONE;
		actor_datum *actor = NULL;

		if (creature_state->actor_index != NONE)
		{
			actor = DATUM_GET(actor_data, creature_state->actor_index, actor_datum);
			squad_index = (short)actor->meta.squad_index;
		}

		if (parent_object->object.damage_flags.test(_object_dead_bit))
		{
			long new_actor_index = actor_resurrect(creature->object.parent_object_index, creature->creature.team_index, creature_state->infection_target_type, squad_index);
			if (actor != NULL)
			{
				if (actor->meta.clump_index != NONE && new_actor_index != NONE)
				{
					clump_add_actor(actor->meta.clump_index, new_actor_index);
					if (actor->target.target_prop_index != NONE)
					{
						prop_ref_datum *target_pref = DATUM_GET(prop_ref_data, actor->target.target_prop_index, prop_ref_datum);
						prop_perceive(new_actor_index, target_pref->object_index, NONE, NONE, creature_state->actor_index, actor->target.target_prop_index);
					}
				}

				if (actor->meta.disposable && new_actor_index != NONE)
				{
					actor_datum *new_actor = actor_get(new_actor_index);
					new_actor->meta.disposable = true;
				}
			}

			if (creature_state->swarm_index != NONE)
			{
				swarm_remove_creature(creature_state->swarm_index, creature_index, true, true);
			}
		}
	}
}

bool swarm_is_active(long swarm_index)
{
	bool result = false;
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	if (swarm->actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, swarm->actor_index, actor_datum);
		result = actor->meta.active;
	}

	return result;
}

void swarm_freeze(long swarm_index)
{
	swarm_creature_iterator iterator;
	creature_datum *creature;

	swarm_creature_iterator_new(swarm_index, &iterator);
	while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
	{
		swarm_freeze_creature(iterator.creature_index);
	}
}

static void swarm_freeze_creature(long creature_index)
{
	s_creature_control_data control_data;
	creature_control_clear(&control_data);
	object_get_orientation(creature_index, &control_data.forward, &control_data.up);
	creature_control(creature_index, &control_data);
	creature_set_actively_controlled(creature_index, false);
}

static bool swarm_creature_moving_jump(
	long creature_index,
	real ideal_velocity,
	real max_velocity,
	real_point3d const *target_position,
	real_vector3d *jump_velocity)
{
	bool result = false;
	real_point3d origin;
	real_vector3d aim_vector;
	real result_velocity;
	real minimum_velocity;

	object_get_origin(creature_index, &origin);
	result = projectile_aim_ballistic(ideal_velocity, 1.0f, &origin, target_position, &minimum_velocity, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);
	if (!result && minimum_velocity > 0.0f && minimum_velocity < max_velocity)
	{
		minimum_velocity += 0.01f;
		result = projectile_aim_ballistic(minimum_velocity, 1.0f, &origin, target_position, &minimum_velocity, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);
	}

	if (result)
	{
		scale_vector3d(&aim_vector, result_velocity, jump_velocity);
	}

	return result;
}

bool swarm_creature_aim_jump(long creature_index, real_vector3d *jump_velocity)
{
	bool result = false;
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL && creature_state->jump_targeted)
	{
		*jump_velocity = creature_state->jump_velocity;
		creature_state->jump_targeted = false;
		result = true;
	}

	return result;
}

void swarm_accelerate(long swarm_index, real_vector3d const *acceleration)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	long creature_index = swarm->first_swarm_creature_index;

	while (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		creature_accelerate(creature_index, acceleration);
		if (creature_state != NULL)
		{
			creature_index = creature_state->next_swarm_creature_index;
		}
		else
		{
			creature_index = NONE;
		}
	}
}

void swarm_spawner_new(
	long character_definition_index,
	short count,
	long object_index,
	short node_index,
	real velocity_min,
	real velocity_max,
	real_matrix4x3 *local_transform)
{
	short spawner_index = NONE;

	for (short index = 0; index < k_maximum_swarm_spawners; index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[index];
		if (spawner->remaining_count <= 0)
		{
			spawner_index = index;
			break;
		}
	}

	if (spawner_index != NONE)
	{
		swarm_spawner_new_at_index(character_definition_index, count, object_index, node_index, velocity_min, velocity_max, local_transform, spawner_index);
	}
}

static void swarm_spawner_new_at_index(
	long character_definition_index,
	short count,
	long object_index,
	short node_index,
	real velocity_min,
	real velocity_max,
	real_matrix4x3 *local_transform,
	short spawner_index)
{
	s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
	actor_starting_location_definition starting_location;
	bool success = true;
	success = swarm_spawner_starting_location_new(&starting_location, object_index, node_index, local_transform);

	if (count <= 1)
	{
		starting_location.flags = FLAG(_actor_infection_form_explode_bit);
		starting_location.swarm_count = 3;
	}

	if (success)
	{
		long actor_index = actor_place(character_definition_index, NONE, &starting_location, false);
		if (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			actor_set_active(actor_index, true);

			long swarm_index = actor->meta.swarm_index;
			if (swarm_index != NONE)
			{
				swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
				match_assert(THIS_FILE, 1836, swarm->first_swarm_creature_index != NONE);

				swarm->connected_to_spawner = true;
				spawner->local_transform = *local_transform;
				spawner->node_index = node_index;
				spawner->object_index = object_index;
				spawner->swarm_index = swarm_index;
				spawner->character_definition_index = character_definition_index;
				spawner->velocity_min = velocity_min;
				spawner->velocity_max = velocity_max;
				spawner->remaining_count = count;
				spawner->ticks_until_next_creation = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "swarm-spawn-delay", THIS_FILE, 1848, k_spawner_creation_delay_min, k_spawner_creation_delay_max));
				swarm_spawner_accelerate_creature(spawner_index, swarm->first_swarm_creature_index);
			}
		}
	}
}

static bool swarm_spawner_starting_location_new(
	actor_starting_location_definition *starting_location,
	long object_index,
	short node_index,
	real_matrix4x3 *local_transform)
{
	bool success = true;
	real_point3d world_position = *global_origin3d;
	real_vector3d world_forward;

	if (object_index != NONE)
	{
		long node_count;
		real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);
		if (node_index >= 0 && node_index < node_count)
		{
			real_matrix4x3 *node_matrix = &node_matrices[node_index];
			matrix4x3_transform_point(node_matrix, &local_transform->position, &world_position);
			matrix4x3_transform_vector(node_matrix, &local_transform->forward, &world_forward);
		}
		else
		{
			success = false;
		}
	}
	else
	{
		world_position = local_transform->position;
		world_forward = local_transform->forward;
	}

	if (success)
	{
		starting_location_new(starting_location);
		starting_location->position.point = world_position;
		starting_location->position.reference_frame = NONE;
		euler_angles2d_from_vector3d(&starting_location->facing_angles, &world_forward);
		starting_location->flags = FLAG(_actor_swarm_lock_on_position_bit);
		starting_location->swarm_count = 1;
	}

	return success;
}

void swarm_spawners_update(void)
{
	for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
		if (spawner->remaining_count > 0)
		{
			spawner->ticks_until_next_creation--;
			if (spawner->ticks_until_next_creation <= 0)
			{
				if (spawner->swarm_index == NONE)
				{
					swarm_spawner_new_at_index(
						spawner->character_definition_index,
						spawner->remaining_count,
						spawner->object_index,
						spawner->node_index,
						spawner->velocity_min,
						spawner->velocity_max,
						&spawner->local_transform,
						spawner_index);
				}
				else
				{
					actor_starting_location_definition starting_location;
					if (swarm_spawner_starting_location_new(&starting_location, spawner->object_index, spawner->node_index, &spawner->local_transform))
					{
						struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, spawner->character_definition_index);
						match_assert(THIS_FILE, 1934, character_definition->creature_reference.index != NONE);

						long creature_index = swarm_create_creature(spawner->swarm_index, spawner->character_definition_index, character_definition->creature_reference.index, &starting_location, false);
						if (creature_index != NONE)
						{
							swarm_spawner_accelerate_creature(spawner_index, creature_index);
						}
					}
				}

				spawner->ticks_until_next_creation = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "swarm-spawn-delay", THIS_FILE, 1945, k_spawner_creation_delay_min, k_spawner_creation_delay_max));
			}
			spawner->remaining_count--;
			if (spawner->remaining_count <= 0)
			{
				swarm_spawner_end(spawner_index);
			}
		}
	}
}

static void swarm_spawner_accelerate_creature(short spawner_index, long creature_index)
{
	s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
	real_vector3d forward;

	object_get_orientation(creature_index, &forward, NULL);
	real velocity = _real_random_range(get_random_seed_address(), "swarm-spawner-random-velocity", THIS_FILE, 1967, spawner->velocity_min, spawner->velocity_max);
	scale_vector3d(&forward, velocity, &forward);
	object_set_velocities(creature_index, &forward, NULL);
}

static void swarm_spawner_end(short spawner_index)
{
	s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];

	if (spawner->swarm_index != NONE)
	{
		swarm_datum *swarm = DATUM_GET(swarm_data, spawner->swarm_index, swarm_datum);
		swarm->connected_to_spawner = false;
	}

	spawner->object_index = NONE;
	spawner->swarm_index = NONE;
	spawner->remaining_count = 0;
}

void swarm_spawners_handle_deleted_object(long deleted_object_index)
{
	for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
		if (spawner->object_index == deleted_object_index)
		{
			swarm_spawner_end(spawner_index);
		}
	}
}

void swarm_set_team(long swarm_index, short team_index)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	long creature_index = swarm->first_swarm_creature_index;

	while (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (creature_state != NULL)
		{
			creature->creature.team_index = team_index;
			creature_index = creature_state->next_swarm_creature_index;
		}
		else
		{
			break;
		}
	}
}

void swarm_iterator_new(swarm_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(swarm_data);
		iterator->index = NONE;
	}
}

swarm_datum *swarm_iterator_next(swarm_iterator *iterator)
{
	swarm_datum *swarm = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			swarm = iterator->iterator.m_datum;
		}
		iterator->index = iterator->iterator.get_index();
	}

	return swarm;
}

void swarm_creature_iterator_new(long swarm_index, swarm_creature_iterator *iterator)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	iterator->creature_index = NONE;
	iterator->next_creature_index = swarm->first_swarm_creature_index;
}

creature_datum *swarm_creature_iterator_next(swarm_creature_iterator *iterator)
{
	creature_datum *creature = NULL;

	if (iterator->next_creature_index != NONE)
	{
		creature = creature_get(iterator->next_creature_index);
		iterator->creature_index = iterator->next_creature_index;
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator->next_creature_index, creature);
		if (creature_state != NULL)
		{
			iterator->next_creature_index = creature_state->next_swarm_creature_index;
		}
		else
		{
			iterator->next_creature_index = NONE;
		}
	}

	return creature;
}

void swarm_render_debug(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.swarm_index != NONE)
	{
		swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);

		render_debug_sphere(true, &swarm->swarm_center, 0.5f, global_real_argb_red);
		render_debug_string_at_point(&swarm->swarm_center, "center", global_real_argb_red);

		swarm_creature_iterator iterator;
		creature_datum *creature;

		swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
		while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
		{
			swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(iterator.creature_index, creature);
			real_point3d position;

			object_get_origin(iterator.creature_index, &position);
			render_debug_line(true, &swarm->swarm_center, &position, global_real_argb_red);

			if (creature_state != NULL)
			{
				if (creature_state->last_action >= 0 && creature_state->last_action < k_swarm_action_count)
				{
					render_debug_string_at_point(&position, swarm_action_names[creature_state->last_action], global_real_argb_red);
				}
				else
				{
					render_debug_string_at_point(&position, "invalid action", global_real_argb_red);
				}
			}
			else
			{
				render_debug_string_at_point(&position, "NO CREATURE STATE!", global_real_argb_red);
			}
		}

		if (swarm->anchor_valid)
		{
			render_debug_sphere(true, &swarm->anchor, 0.3f, global_real_argb_pink);
			render_debug_string_at_point(&swarm->anchor, "anchor", global_real_argb_pink);
		}
	}
}
