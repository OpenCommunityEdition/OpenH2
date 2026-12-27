/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\ai.cpp"

enum
{
	k_maximum_line_of_fire_pills = 32
};

/* ---------- types */

struct line_of_fire_pill
{
#ifdef DEBUG
	bool hit;
#endif
	bool sphere;
	real_point3d point;
	real_vector3d axis;
	long prop_ref_index;
	long object_index;
	real radius;
};

/* ---------- prototypes */

static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills);
static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, line_of_fire_pill *pill);
static void ai_place_pending_mounted_weapons(void);
static bool ai_enemies_endanger_player(bool must_be_attacking);
static void ai_flush_spatial_effects(void);

/* ---------- globals */

ai_globals_type *ai_globals;

/* ---------- code */

void ai_initialize(void)
{
	ai_globals = (ai_globals_type *)game_state_malloc("ai globals", NULL, sizeof(ai_globals_type));
	match_assert(THIS_FILE, 155, ai_globals);

	csmemset(ai_globals, 0, sizeof(ai_globals_type));
	ai_debug_initialize();
	ai_profile_initialize();
	paths_initialize();
	actors_initialize();
	props_initialize();
	squads_initialize();
	orders_initialize();
	clumps_initialize();
	event_handling_initialize();
	cs_initialize();
	ai_script_initialize();
	ai_communication_initialize();
	actor_move_initialize();
	behaviors_initialize();
}

void ai_dispose(void)
{
	ai_communication_dispose();
	ai_script_dispose();
	squads_dispose();
	clumps_dispose();
	cs_dispose();
	props_dispose();
	actors_dispose();
	paths_dispose();
	ai_profile_dispose();
	ai_debug_dispose();
}

void ai_initialize_for_new_map(void)
{
	csmemset(ai_globals, 0, sizeof(ai_globals_type));

	ai_globals->ai_active = true;
	ai_globals->ai_has_control_data = true;
	ai_globals->first_squadless_actor_index = NONE;
	ai_globals->grenades_enabled = true;
	ai_globals->dialogue_triggers_enabled = true;
	ai_globals->last_squad_placed = NONE;
	csmemset(ai_globals->last_chatter_time, NONE, sizeof(ai_globals->last_chatter_time));
	csmemset(ai_globals->last_talk_time, NONE, sizeof(ai_globals->last_talk_time));
	csmemset(ai_globals->last_shout_time, NONE, sizeof(ai_globals->last_shout_time));

	ai_debug_initialize_for_new_map();
	ai_profile_initialize_for_new_map();
	paths_initialize_for_new_map();
	actors_initialize_for_new_map();
	props_initialize_for_new_map();
	zones_initialize_for_new_map();
	squads_initialize_for_new_map();
	orders_initialize_for_new_map();
	clumps_initialize_for_new_map();
	cs_initialize_for_new_map();
	ai_script_initialize_for_new_map();
	ai_communication_initialize_for_new_map();
	ai_flush_spatial_effects();

	ai_globals->ai_initialized_for_map = true;
}

void ai_dispose_from_old_map(void)
{
	ai_communication_dispose_from_old_map();
	ai_script_dispose_from_old_map();
	squads_dispose_from_old_map();
	clumps_dispose_from_old_map();
	cs_dispose_from_old_map();
	props_dispose_from_old_map();
	actors_dispose_from_old_map();
	paths_dispose_from_old_map();
	ai_profile_dispose_from_old_map();
	ai_debug_dispose_from_old_map();

	ai_globals->ai_initialized_for_map = false;
}

void ai_initialize_for_new_structure_bsp(void)
{
	short bsp_index = global_structure_bsp_index_get();
	structure_bsp *structure = global_structure_bsp_get();

	long actor_index = ai_globals->first_squadless_actor_index;
	while (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		long next_actor_index = actor->meta.next_actor_index;

		match_assert(THIS_FILE, 321, actor->meta.squadless);

		if (actor->meta.target_squad_index != NONE &&
			squad_get_runtime_structure_bsp_reference_index(actor->meta.target_squad_index) == bsp_index)
		{
			squadless_detach_actor(actor_index);
			squad_attach_actor(actor_index, actor->meta.target_squad_index, true);
		}

		actor_index = next_actor_index;
	}

	squad_iterator iterator;
	squad_datum *squad;
	squad_iterator_new(&iterator);
	while ((squad = squad_iterator_next(&iterator)) != NULL)
	{
		if (squad_runtime_within_structure_bsp(iterator.index, structure))
		{
			squad_set_runtime_structure_bsp_reference_index(iterator.index, bsp_index);
		}
	}

#ifdef TAG_BUILD
	if (!pathfinding_data_valid(global_scenario_index, global_structure_bsp_index))
	{
		pathfinding_data_generate(global_scenario_index, global_structure_bsp_index);
	}

	structure_attach_sectors();
#else
	match_vassert(THIS_FILE, 358, pathfinding_data_valid(global_scenario_index, global_structure_bsp_index), "AI ERROR: Pathfinding out of date in cache file build (rebuild pathfinding in Sapien!)");
#endif
}

void ai_dispose_from_old_structure_bsp(void)
{
	scenario *scenario = global_scenario_get();

	for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
	{
		squad_datum *squad = DATUM_GET(squad_data, squad_index, squad_datum);

		if (squad->active && squad->current_count > 0)
		{
			squad_actor_iterator iterator;
			actor_datum *actor;

			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				bool transition = false;
				char aibuf[256];

				ai_debug_describe_actor(iterator.index, NONE, true, aibuf, sizeof(aibuf));

				if (actor->target.target_prop_index != NONE && target_get_prop_class(actor) >= _prop_class_uninspected_orphan)
				{
				}
				else if (!game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
				{
					actor_prop_ref_iterator pref_iterator;
					prop_ref_datum *pref;

					actor_prop_ref_iterator_new(&pref_iterator, iterator.index);
					while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
					{
						prop_view *view = prop_view_get(pref);

						if (view != NULL && prop_get(pref->prop_index)->player &&
							(view->visibility >= _actor_perception_full || pref->distance < 3.0f))
						{
							transition = true;
						}
					}
				}

				if (transition && actor->meta.swarm)
				{
					if (actor->meta.swarm_cache_index == NONE)
					{
						transition = false;
					}
					else
					{
						swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
						long components_outside_pvs_unit_indices[MAXIMUM_NUMBER_OF_UNITS_PER_SWARM];
						unsigned long const *combined_pvs = players_get_combined_pvs();
						short components_outside_pvs_count = 0;
						short component_index;

						for (component_index = 0; component_index < swarm->unit_count; component_index++)
						{
							long ultimate_parent_index = object_get_ultimate_parent(swarm->unit_indices[component_index]);
							object_datum *object = object_get(ultimate_parent_index);

							if (object->object.location.cluster_index == NONE || !BIT_VECTOR_TEST_FLAG(combined_pvs, object->object.location.cluster_index))
							{
								match_assert(THIS_FILE, 450, components_outside_pvs_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
								components_outside_pvs_unit_indices[components_outside_pvs_count] = swarm->unit_indices[component_index];
								components_outside_pvs_count++;
							}
						}

						if (components_outside_pvs_count == 0)
						{
							if (ai_debug.print_bsp_transition)
							{
								error(_error_silent, "%s: all swarm inside PVS, transition unchanged", aibuf);
							}
						}
						else if (components_outside_pvs_count == swarm->unit_count)
						{
							transition = false;
							if (ai_debug.print_bsp_transition)
							{
								error(_error_silent, "%s: no units inside PVS, do not transition", aibuf);
							}
						}
						else
						{
							long original_unit_count = swarm->unit_count;
							long reattached_count = 0;

							for (component_index = 0; component_index < components_outside_pvs_count; component_index++)
							{
								actor_swarm_detach_from_unit(iterator.index, components_outside_pvs_unit_indices[component_index]);
								long new_actor_index = actor_create_for_unit(true, components_outside_pvs_unit_indices[component_index], actor->meta.character_definition_index, actor->meta.squad_index, false, iterator.index, false);

								if (new_actor_index == NONE)
								{
									object_delete(components_outside_pvs_unit_indices[component_index]);
								}
								else
								{
									reattached_count++;
								}
							}

							if (ai_debug.print_bsp_transition)
							{
								error(_error_silent, "%s: %d of %d units outside PVS, reattached %d%s", aibuf, components_outside_pvs_count, original_unit_count, reattached_count,
									reattached_count < components_outside_pvs_count ? " (deleted some)" : "");
							}
						}
					}
				}

				if (transition)
				{
					if (ai_debug.print_bsp_transition)
					{
						error(_error_silent, "%s: disconnect and transition to new bsp", aibuf);
					}

					actor->meta.target_squad_index = actor->meta.squad_index;
					actor_flush_position_indices(iterator.index);
					squad_detach_actor(iterator.index, false);
					squadless_attach_actor(iterator.index);
				}
			}
		}

		squad_force_deactivate(squad_index);
	}

	{
		long actor_index = ai_globals->first_squadless_actor_index;
		while (actor_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			long next_actor_index = actor->meta.next_actor_index;

			match_assert(THIS_FILE, 553, actor->meta.squadless);

			actor_flush_structure_indices(actor_index);

			{
				actor_prop_ref_iterator iterator;
				prop_ref_datum *pref;

				actor_prop_ref_iterator_new(&iterator, actor_index);
				while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
				{
					prop_state *state = prop_state_get(pref);

					state->body_location.cluster_index = NONE;
					state->body_location.leaf_index = NONE;
					state->pathfinding_surface_index = NONE;
				}
			}

			actor_index = next_actor_index;
		}
	}
}

void ai_place(long game_mode)
{
	if (game_mode == _game_mode_campaign || game_mode == _game_mode_multiplayer)
	{
		squads_create_for_new_map();
		clumps_create_for_new_map();
	}
}

void ai_update(void)
{
	static profile_section profile_section_ai_update = { "ai_update", NONE, true };

	bool execute_ai = ai_globals->ai_initialized_for_map && !ai_profile.disable_ai;
	bool move_randomly = ai_profile.move_randomly;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_ai);
	profile_enter(profile_section_ai_update);

	if (execute_ai)
	{
		ai_debug_update();
		ai_profile_update();
		ai_place_pending_mounted_weapons();
		if (move_randomly)
		{
			actors_move_randomly();
			ai_globals->ai_has_control_data = true;
		}
		else if (ai_globals->ai_active)
		{
			ai_conversation_update();
			squads_update();
			clumps_update();
			actors_update();
			ai_globals->ai_has_control_data = true;
		}
		else if (ai_globals->ai_has_control_data)
		{
			actors_freeze();
			ai_globals->ai_has_control_data = false;
		}
	}

	profile_exit(profile_section_ai_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_ai);
}

bool ai_globals_get_ai_active(void)
{
	match_assert(THIS_FILE, 646, ai_globals);
	return ai_globals->ai_active;
}

void ai_globals_set_ai_active(bool enable)
{
	match_assert(THIS_FILE, 653, ai_globals);
	ai_globals->ai_active = enable;
}

void ai_globals_dialogue_triggers_enabled(bool enable)
{
	match_assert(THIS_FILE, 662, ai_globals);
	ai_globals->dialogue_triggers_enabled = enable;
}

void ai_globals_grenades_enabled(bool enable)
{
	match_assert(THIS_FILE, 671, ai_globals);
	ai_globals->grenades_enabled = enable;
}

void ai_get_major_upgrade_chance(short upgrade_type, bool *force_major, bool *is_random, real *random_chance)
{
	match_assert(THIS_FILE, 683, force_major && is_random && random_chance);

	switch (upgrade_type)
	{
	case _squad_major_upgrade_none:
		*is_random = false;
		*force_major = false;
		break;
	case _squad_major_upgrade_all:
		*is_random = false;
		*force_major = true;
		break;
	case _squad_major_upgrade_few:
		*is_random = true;
		*random_chance = game_difficulty_get_value(_game_difficulty_major_few_placement);
		break;
	case _squad_major_upgrade_many:
		*is_random = true;
		*random_chance = game_difficulty_get_value(_game_difficulty_major_many_placement);
		break;
	default:
		*is_random = true;
		*random_chance = game_difficulty_get_value(_game_difficulty_major_normal_placement);
		break;
	}
}

bool ai_adjust_damage(long owner_actor_index, damage_data *damage_data, real *damage)
{
	bool damage_modified = false;
	if (owner_actor_index != NONE)
	{
		actor_datum *actor = actor_get(owner_actor_index);
		if (TEST_FLAG(damage_data->flags, _damage_from_weapon_bit) && actor->control.burst_damage_modifier > 0.0f)
		{
			*damage *= actor->control.burst_damage_modifier;
			damage_modified = true;
		}
		if (actor->external_orders.playfighting)
		{
			*damage *= 0.3f;
			damage_modified = true;
		}
	}

	return damage_modified;
}

void ai_erase(long squad_index, bool immediate)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (squad_index != NONE)
		{
			squad_actor_iterator iterator;
			actor_datum *actor;
			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				actor_erase(iterator.index, immediate);
			}
		}
		else
		{
			actor_iterator iterator;
			actor_datum *actor;
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				actor_erase(iterator.index, immediate);
			}
		}
	}
}

bool ai_release_inactive_swarms(char *result_description, bool *more_to_release, unsigned char *working_memory, short working_memory_size)
{
	short erased_unit_count = 0;
	actor_iterator iterator;
	actor_datum *actor;

	match_assert(THIS_FILE, 841, result_description && more_to_release);

	actor_iterator_new(&iterator, false);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.swarm && !actor->meta.active && actor->meta.last_active_time != NONE)
		{
			erased_unit_count += actor->meta.swarm_unit_count;
			actor_erase(iterator.index, true);
		}
	}

	sprintf(result_description, "%d swarm units", erased_unit_count);
	*more_to_release = false;

	return erased_unit_count > 0;
}

void ai_find_inactive_encounters(unsigned char *working_memory, short working_memory_size)
{
}

bool ai_release_inactive_encounters(char *result_description, bool *more_to_release, unsigned char *working_memory, short working_memory_size)
{
	bool released = false;
	if (more_to_release != NULL)
	{
		*more_to_release = false;
	}

	return released;
}

bool ai_test_line_of_fire(long actor_index, long ignore_unit_index, real_point3d const *origin, real_vector3d const *vector, long *prop_index_reference)
{
	line_of_fire_pill pills[k_maximum_line_of_fire_pills];
	bool clear_line_of_fire = true;
	long intersected_prop = NONE;

	ai_profile.meters[_ai_meter_line_of_fire].current_count += 1;

	short pill_count = ai_find_line_of_fire_friend_pills(actor_index, k_maximum_line_of_fire_pills, pills);
	short pill_index;
	for (pill_index = 0; pill_index < pill_count; pill_index++)
	{
		bool intersected = false;
		if (pills[pill_index].object_index == ignore_unit_index)
		{
			continue;
		}

		if (pills[pill_index].sphere)
		{
			/* the cast and its parentheses are needed for the match */
			intersected = fast_vector_intersects_sphere(origin, vector, &pills[pill_index].point, (real)(pills[pill_index].radius));
		}
		else
		{
			intersected = vector_intersects_pill3d(origin, vector, &pills[pill_index].point, &pills[pill_index].axis, pills[pill_index].radius);
		}

		if (intersected)
		{
			clear_line_of_fire = false;
			intersected_prop = pills[pill_index].prop_ref_index;
#ifdef DEBUG
			pills[pill_index].hit = true;
#endif
			break;
		}
	}

#ifdef DEBUG
	if (ai_debug.render_lineoffire)
	{
		ai_debug_lineoffire_new((real_point3d *)origin, (real_vector3d *)vector);
		for (pill_index = 0; pill_index < pill_count; pill_index++)
		{
			ai_debug_lineoffire_addpill(&pills[pill_index].point, &pills[pill_index].axis, pills[pill_index].radius, pills[pill_index].hit);
		}
		ai_debug_lineoffire_success(clear_line_of_fire);
	}
#endif

	if (prop_index_reference != NULL)
	{
		*prop_index_reference = intersected_prop;
	}

	return clear_line_of_fire;
}

static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills)
{
	actor_datum *actor = actor_get(actor_index);
	short pill_count = 0;

	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		actor_datum *friend_actor;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		while ((friend_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (iterator.index != actor_index &&
				pill_count < max_pill_count &&
				friend_actor->meta.unit_index != NONE &&
				friend_actor->input.vehicle_index == NONE)
			{
				ai_generate_line_of_fire_pill(friend_actor->meta.unit_index, prop_ref_get_active_by_unit_index(actor_index, friend_actor->meta.unit_index), &pills[pill_count++]);
			}
		}
	}

	{
		actor_prop_ref_iterator prop_iterator;
		prop_ref_datum *pref;
		actor_prop_ref_iterator_new(&prop_iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&prop_iterator)) != NULL)
		{
			prop_state *state = prop_state_get(pref);
			if (!prop_get(pref->prop_index)->enemy &&
				!state->dead &&
				pref->status == _prop_status_acknowledged &&
				state->vehicle_index == NONE)
			{
				object_datum *object = object_get(pref->object_index);
				long actor_index = prop_get(pref->prop_index)->actor_index;
				if (TEST_FLAG(_object_mask_biped, object->object.type))
				{
					if (actor->meta.squad_index != NONE && actor_index != NONE)
					{
						actor_datum *prop_actor = actor_get(actor_index);
						if (prop_actor->meta.clump_index == actor->meta.clump_index)
						{
							continue;
						}
					}

					if (pill_count < max_pill_count)
					{
						ai_generate_line_of_fire_pill(pref->object_index, prop_iterator.index, &pills[pill_count++]);
					}
				}
			}
		}
	}

	return pill_count;
}

static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, line_of_fire_pill *pill)
{
	real biped_height;
	real biped_width;
	biped_get_physics_pill(unit_index, &pill->point, &biped_height, &biped_width);
	pill->sphere = (biped_height == 0.0f);
	set_real_vector3d(&pill->axis, 0.0f, 0.0f, biped_height);
	pill->radius = biped_width + 0.15f;
	pill->prop_ref_index = prop_index;
	pill->object_index = unit_index;
#ifdef DEBUG
	pill->hit = false;
#endif
}

short ai_test_line_of_sight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index, short mode, bool ignore_breakable_surfaces, long ignore_object_index, bool ignore_vehicles, bool allow_early_out)
{
	static profile_section profile_section_game_ai_line_of_sight_primary_expand_target = { "game_ai_line_of_sight_primary_expand_target", NONE, true };
	static profile_section profile_section_game_ai_line_of_sight_primary_expand_source = { "game_ai_line_of_sight_primary_expand_source", NONE, true };
	static profile_section profile_section_game_ai_line_of_sight_primary = { "game_ai_line_of_sight_primary", NONE, true };
	static profile_section profile_section_game_ai_line_of_sight_early_out = { "game_ai_line_of_sight_early_out", NONE, true };
	static profile_section profile_section_game_ai_line_of_sight = { "game_ai_line_of_sight", NONE, true };

	short result;
	bool occluded = false;
	bool clear_line_of_sight;
	real collision_t;
	real fog_density;

#ifdef DEBUG
	if (ai_debug.render_lineofsight)
	{
		ai_debug_lineofsight(p0, p0_cluster_index, p1, p1_cluster_index);
	}
#endif

	profile_enter(profile_section_game_ai_line_of_sight);
	collision_log_begin_user(THIS_FILE, 1206, _collision_user_ai_lineofsight);
	ai_profile.meters[_ai_meter_line_of_sight].current_count += 1;

	if (p0_cluster_index != NONE && p1_cluster_index != NONE && !scenario_test_pvs(p0_cluster_index, p1_cluster_index))
	{
		result = _ai_line_of_sight_obstructed;
	}
	else
	{
		collision_result collision;
		unsigned long collision_test_flags = k_perception_collision_flags;
		if (allow_early_out)
		{
			collision_test_flags |= FLAG(_collision_test_allow_early_out_bit);
		}
		if (!game_is_networked() && ai_debug.fast_los)
		{
			collision_test_flags &= ~(FLAG(_collision_test_objects_bit) | _collision_test_objects_all_types_flags);
		}
		if (ignore_breakable_surfaces)
		{
			collision_test_flags |= FLAG(_collision_test_ignore_breakable_surfaces_bit);
		}
		else
		{
			collision_test_flags |= FLAG(_collision_test_ignore_two_sided_surfaces_bit);
		}
		if (ignore_vehicles)
		{
			collision_test_flags &= ~FLAG(_collision_test_objects_vehicles_bit);
		}

		if (allow_early_out)
		{
			profile_enter(profile_section_game_ai_line_of_sight_early_out);
			profile_exit(profile_section_game_ai_line_of_sight_early_out);
		}

		ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
		profile_enter(profile_section_game_ai_line_of_sight_primary);
		if (!collision_test_line(collision_test_flags, p0, p1, ignore_object_index, &collision))
		{
			clear_line_of_sight = true;
		}
		else
		{
			clear_line_of_sight = false;
			collision_t = collision.t;
		}
		profile_exit(profile_section_game_ai_line_of_sight_primary);

		fog_density = scenario_fog_at_point(&collision.start_location, p0, &collision.point);
		if (fog_density > 0.8f)
		{
			clear_line_of_sight = false;
		}
		else if (fog_density > 0.6f)
		{
			occluded = true;
		}
		else if (mode == _ai_line_of_sight_normal)
		{
		}
		else
		{
			real_vector3d perpendicular;
			set_real_vector3d(&perpendicular, p0->y - p1->y, p1->x - p0->x, 0.0f);
			if (normalize3d(&perpendicular) == 0.0f)
			{
				perpendicular = *global_forward3d;
			}
			collision_test_flags |= FLAG(_collision_test_allow_early_out_bit);

			if (mode == _ai_line_of_sight_expand_source)
			{
				profile_enter(profile_section_game_ai_line_of_sight_primary_expand_source);
				real_point3d p0a;
				real_point3d p0b;
				point_from_line3d(p0, &perpendicular, 0.25f, &p0a);
				point_from_line3d(p0, &perpendicular, -0.25f, &p0b);

				if (clear_line_of_sight)
				{
					ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
					occluded = collision_test_line(collision_test_flags, &p0a, p1, ignore_object_index, &collision);
					if (!occluded)
					{
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						occluded = collision_test_line(collision_test_flags, &p0b, p1, ignore_object_index, &collision);
					}
				}
				else
				{
					ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
					occluded = !collision_test_line(collision_test_flags, &p0a, p1, ignore_object_index, &collision);
					if (!occluded)
					{
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						occluded = !collision_test_line(collision_test_flags, &p0b, p1, ignore_object_index, &collision);
					}
				}
				profile_exit(profile_section_game_ai_line_of_sight_primary_expand_source);
			}
			else
			{
				profile_enter(profile_section_game_ai_line_of_sight_primary_expand_target);
				if (clear_line_of_sight)
				{
					real_point3d p1a;
					real_point3d p1b;
					real_point3d p1c;
					point_from_line3d(p1, &perpendicular, 0.1f, &p1a);
					point_from_line3d(p1, &perpendicular, -0.1f, &p1b);
					point_from_line3d(p1, global_down3d, 0.1f, &p1c);

					ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
					occluded = collision_test_line(collision_test_flags, &p1a, p0, ignore_object_index, &collision);
					if (!occluded)
					{
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						occluded = collision_test_line(collision_test_flags, &p1b, p0, ignore_object_index, &collision);
						if (!occluded)
						{
							ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
							occluded = collision_test_line(collision_test_flags, &p1c, p0, ignore_object_index, &collision);
						}
					}
				}
				profile_exit(profile_section_game_ai_line_of_sight_primary_expand_target);
			}
		}

		if (occluded)
		{
			result = _ai_line_of_sight_occluded;
		}
		else if (clear_line_of_sight)
		{
			result = _ai_line_of_sight_clear;
		}
		else
		{
			real total_distance = distance3d(p0, p1);
			if (total_distance < 1.0f)
			{
				result = _ai_line_of_sight_obstructed;
			}
			else if (collision_t * total_distance < 1.0f)
			{
				result = _ai_line_of_sight_from_cover;
			}
			else if (allow_early_out)
			{
				result = _ai_line_of_sight_obstructed;
			}
			else if ((1.0f - collision_t) * total_distance < 4.0f)
			{
				result = _ai_line_of_sight_to_cover;
			}
			else
			{
				result = _ai_line_of_sight_obstructed;
			}
		}
	}

	collision_log_end_user(THIS_FILE, 1402);
	profile_exit(profile_section_game_ai_line_of_sight);

	return result;
}

bool ai_test_ballistic_line_of_fire(long actor_index, real_point3d const *origin, real arc_time, real_vector3d const *arc_initial_velocity, real arc_acceleration, long ignore_object_index, bool ignore_vehicles)
{
	line_of_fire_pill friend_pills[k_maximum_line_of_fire_pills];
	bool clear_line_of_fire = true;
	short friend_pill_count = 0;

	collision_log_begin_user(THIS_FILE, 1423, _collision_user_ai_lineoffire);

	friend_pill_count = ai_find_line_of_fire_friend_pills(actor_index, k_maximum_line_of_fire_pills, friend_pills);

#ifdef DEBUG
	if (!ai_debug.ballistic_lineoffire_freeze)
	{
		ai_debug.ballistic_valid = true;
		ai_debug.ballistic_origin = *origin;
		ai_debug.ballistic_initial_velocity = *arc_initial_velocity;
		ai_debug.ballistic_numpoints = 0;
		ai_debug.ballistic_numpills = MIN(friend_pill_count, MAXIMUM_BALLISTIC_PILLS);
		for (short pill_index = 0; pill_index < ai_debug.ballistic_numpills; pill_index++)
		{
			ai_debug.ballistic_pillbase[pill_index] = friend_pills[pill_index].point;
			ai_debug.ballistic_pilldirectedheight[pill_index] = friend_pills[pill_index].axis;
			ai_debug.ballistic_pillwidth[pill_index] = friend_pills[pill_index].radius;
		}
	}
#endif

	{
		unsigned long collision_test_flags = k_perception_collision_flags | FLAG(_collision_test_ignore_breakable_surfaces_bit);
		if (ignore_vehicles)
		{
			collision_test_flags &= ~FLAG(_collision_test_objects_vehicles_bit);
		}

		real current_t = 0.0f;
		real_point3d current_point = *origin;
		real_vector3d current_velocity = *arc_initial_velocity;
		real end_t = MIN(6.0f, arc_time);
		real_point3d end_point;

		do
		{
#ifdef DEBUG
			if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_POINTS)
			{
				ai_debug.ballistic_points[ai_debug.ballistic_numpoints] = current_point;
				ai_debug.ballistic_numpoints++;
			}
#endif

			point_from_line3d(&current_point, &current_velocity, end_t - current_t, &end_point);
			end_point.z += arc_acceleration * 0.5f * SQR(end_t - current_t);

			collision_result collision;
			clear_line_of_fire = !collision_test_line(collision_test_flags, &current_point, &end_point, ignore_object_index, &collision);
			if (clear_line_of_fire)
			{
				real_vector3d current_delta;
				vector_from_points3d(&current_point, &end_point, &current_delta);
				for (short pill_index = 0; pill_index < friend_pill_count; pill_index++)
				{
					if (vector_intersects_pill3d(&current_point, &current_delta, &friend_pills[pill_index].point, &friend_pills[pill_index].axis, friend_pills[pill_index].radius))
					{
						clear_line_of_fire = false;
						break;
					}
				}

				if (clear_line_of_fire)
				{
					current_velocity.k += (end_t - current_t) * arc_acceleration;
					current_t = end_t;
					current_point = end_point;
					end_t += 6.0f;
					end_t = MIN(end_t, arc_time);
				}
			}
		} while (clear_line_of_fire && current_t < arc_time);

#ifdef DEBUG
		if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_POINTS)
		{
			ai_debug.ballistic_points[ai_debug.ballistic_numpoints] = end_point;
			ai_debug.ballistic_numpoints++;
		}
		if (!ai_debug.ballistic_lineoffire_freeze)
		{
			ai_debug.ballistic_success = clear_line_of_fire;
		}
#endif
	}

	collision_log_end_user(THIS_FILE, 1535);

	return clear_line_of_fire;
}

bool ai_try_vehicle_eviction(long actor_index, long requesting_unit_index, bool actually_evict)
{
	actor_datum *actor = actor_get(actor_index);
	bool eviction = false;

	if (requesting_unit_index != NONE)
	{
		unit_datum *requesting_unit = unit_get(requesting_unit_index);
		if (requesting_unit->unit.player_index != NONE && !game_team_is_enemy(requesting_unit->object.owner_team_index, actor->meta.team_index))
		{
			eviction = true;
			if (actually_evict)
			{
				actor_stimulus_vehicle_eviction(actor_index);
			}
		}
	}

	return eviction;
}

long ai_get_responsible_unit(long object_index, bool responsible_for_weapon_fire)
{
	long responsible_unit_index = NONE;

	if (object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(object_index);
		if (unit != NULL)
		{
			if (responsible_for_weapon_fire && unit->unit.gunner_object_index != NONE)
			{
				responsible_unit_index = unit->unit.gunner_object_index;
			}
			else if (unit->unit.driver_object_index != NONE)
			{
				responsible_unit_index = unit->unit.driver_object_index;
			}
			else
			{
				responsible_unit_index = object_index;
			}
		}

		if (responsible_unit_index != NONE && !game_is_networked() && ai_debug.ignore_player)
		{
			unit_datum *responsible_unit = unit_get(responsible_unit_index);
			if (responsible_unit->unit.player_index != NONE)
			{
				responsible_unit_index = NONE;
			}
		}
	}

	return responsible_unit_index;
}

void ai_handle_death(long unit_index, long owner_object_index, short damage_category)
{
	static profile_section profile_section_ai_handle_death = { "ai_handle_death", NONE, true };

	profile_enter(profile_section_ai_handle_death);

	long killer_unit_index = ai_get_responsible_unit(owner_object_index, damage_category != _damage_category_vehicle);
	short hostility = _comm_hostility_none;

	if (unit_index == killer_unit_index)
	{
		hostility = _comm_hostility_self;
	}
	else if (killer_unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		unit_datum *killer_unit = unit_get(killer_unit_index);

		hostility = game_team_is_enemy(unit->object.owner_team_index, killer_unit->object.owner_team_index) ? _comm_hostility_enemy : _comm_hostility_friend;
	}

	ai_information_data scream_information = { _ai_information_death_scream, NONE };
	actor_say(NONE, unit_index, killer_unit_index, hostility, damage_category, _recipients_clump, false, &scream_information);
	ai_conversation_unit_died(unit_index, false);
	squads_unit_died(unit_index);

	profile_exit(profile_section_ai_handle_death);
}

bool ai_handle_killing_spree(long unit_index, short killing_spree_count)
{
	unit_datum *unit = unit_get(unit_index);
	short threshold = unit->unit.player_index != NONE ? 5 : 3;
	bool communicated = false;

#ifdef DEBUG
	if (ai_debug.print_killing_sprees)
	{
		char unitbuf[512];
		if (unit->unit.player_index == NONE)
		{
			ai_debug_describe_actor(unit->unit.actor_index, unit_index, true, unitbuf, sizeof(unitbuf));
		}
		else
		{
			sprintf(unitbuf, "player%d", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index));
		}
		console_printf("%s killing spree: %d", unitbuf, killing_spree_count);
	}
#endif

	if (killing_spree_count >= threshold)
	{
		ai_communication_event(_ai_communication_killing_spree, unit_index, NONE, NONE, NONE, NULL);
		communicated = true;
	}

	return communicated;
}

void ai_handle_allegiance_status_changed(short team1_index, short team2_index, bool broken, bool permanently_broken)
{
#ifdef DEBUG
	if (ai_debug.print_allegiance)
	{
		console_printf(
			"allegiance between teams %s and %s %s%s",
			global_campaign_team_names[team1_index],
			global_campaign_team_names[team2_index],
			broken ? "broken" : "reformed",
			permanently_broken ? " permanently" : "");
	}
#endif

	actor_iterator iterator;
	actor_datum *actor;
	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		short team_index = actor->meta.team_index;
		short other_team_index = NONE;
		if (team_index == team1_index)
		{
			other_team_index = team2_index;
		}
		else if (team_index == team2_index)
		{
			other_team_index = team1_index;
		}

		if (other_team_index != NONE)
		{
			actor_prop_ref_iterator pref_iterator;
			prop_ref_datum *pref;
			actor_prop_ref_iterator_new(&pref_iterator, iterator.index);
			while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
			{
				prop_datum *cprop = prop_get(pref->prop_index);
				prop_state *state = prop_state_get(pref);
				prop_view *view = prop_view_get(pref);

				if (cprop->team_index == other_team_index)
				{
					if (!permanently_broken)
					{
						cprop->ally = true;
						state->ally_status_changed = true;
					}

					if (!broken || permanently_broken)
					{
						cprop->enemy = broken;
						if (view != NULL)
						{
							view->unopposable_enemy = actor_compute_prop_unopposable(iterator.index, pref_iterator.index);
							view->target_weight = actor_compute_prop_target_weight(iterator.index, pref_iterator.index);
						}
					}
				}
			}
		}
	}
}

void ai_handle_allegiance_broken_notification(short team1_index, short team2_index, bool broken)
{
#ifdef DEBUG
	if (ai_debug.print_allegiance)
	{
		console_printf(
			"allegiance between teams %s and %s communicated as %s",
			global_campaign_team_names[team1_index],
			global_campaign_team_names[team2_index],
			broken ? "broken" : "reformed");
	}
#endif

	actor_iterator iterator;
	actor_datum *actor;
	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		short team_index = actor->meta.team_index;
		short other_team_index = NONE;
		if (team_index == team1_index)
		{
			other_team_index = team2_index;
		}
		else if (team_index == team2_index)
		{
			other_team_index = team1_index;
		}

		if (other_team_index != NONE)
		{
			actor_prop_ref_iterator pref_iterator;
			prop_ref_datum *pref;
			actor_prop_ref_iterator_new(&pref_iterator, iterator.index);
			while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
			{
				prop_datum *cprop = prop_get(pref->prop_index);
				prop_state *state = prop_state_get(pref);
				prop_view *view = prop_view_get(pref);

				if (cprop->team_index == other_team_index)
				{
					cprop->ally = true;
					state->ally_status_changed = false;
					cprop->enemy = broken;
					if (view != NULL)
					{
						view->unopposable_enemy = actor_compute_prop_unopposable(iterator.index, pref_iterator.index);
						view->target_weight = actor_compute_prop_target_weight(iterator.index, pref_iterator.index);
					}
				}
			}
		}
	}

	game_allegiance_notify_change(team1_index, team2_index);
}

void ai_update_team_status(void)
{
	actor_iterator iterator;
	actor_datum *actor;
	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		actor_prop_ref_iterator pref_iterator;
		prop_ref_datum *pref;
		actor_prop_ref_iterator_new(&pref_iterator, iterator.index);
		while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
		{
			unit_datum *prop_unit = unit_get(pref->object_index);
			prop_datum *cprop = prop_get(pref->prop_index);
			prop_view *view = prop_view_get(pref);

			cprop->team_index = prop_unit->object.owner_team_index;
			cprop->enemy = game_team_is_enemy(actor->meta.team_index, cprop->team_index);
			cprop->ally = game_team_is_ally(actor->meta.team_index, cprop->team_index);

			if (view != NULL)
			{
				view->unopposable_enemy = actor_compute_prop_unopposable(iterator.index, pref_iterator.index);
				view->target_weight = actor_compute_prop_target_weight(iterator.index, pref_iterator.index);
			}
		}
	}
}

void ai_handle_bump(long biped_index, long object_index, real_vector3d const *old_velocity)
{
	long bumped_unit_index = ai_get_responsible_unit(object_index, false);
	if (bumped_unit_index != NONE)
	{
		unit_datum *bump_unit = unit_get(bumped_unit_index);
		if (bump_unit->object.type == _object_type_biped)
		{
			unit_datum *biped = unit_get(biped_index);
			if (biped->unit.actor_index != NONE)
			{
				actor_handle_bump(biped->unit.actor_index, bumped_unit_index);
			}
			if (bumped_unit_index != NONE && bump_unit->unit.actor_index != NONE)
			{
				actor_handle_bump(bump_unit->unit.actor_index, biped_index);
			}
		}
	}
}

void ai_handle_damage(long unit_index, long shooter_object_index, short damage_category, real fraction, real_vector3d *damage_velocity, bool delayed)
{
	static profile_section profile_section_ai_handle_damage = { "ai_handle_damage", NONE, true };

	profile_enter(profile_section_ai_handle_damage);

	unit_datum *unit = unit_get(unit_index);
	long shooter_unit_index = ai_get_responsible_unit(shooter_object_index, damage_category != _damage_category_vehicle);
	unit_datum *shooter_unit = (shooter_unit_index == NONE) ? NULL : unit_get(shooter_unit_index);

	if (shooter_unit != NULL && shooter_unit->unit.actor_index != NONE)
	{
		long pref_index = prop_ref_get_active_by_unit_index(shooter_unit->unit.actor_index, unit_index);
		if (pref_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(pref_index);
			prop_view *view = prop_view_get(pref);
			prop_datum *cprop = prop_get(pref->prop_index);
			if (view != NULL)
			{
				view->awareness_of_me += 0.2f;
				view->damage_inflicted_by_me += fraction;
			}
			cprop->damage_sustained += fraction;
		}
	}

	if (unit->unit.actor_index != NONE)
	{
		if (!delayed && damage_category != _damage_category_falling && unit->unit.actor_index != NONE)
		{
			actor_handle_damage(unit->unit.actor_index, damage_category, shooter_unit_index, fraction, damage_velocity);
		}

		short hostility = _comm_hostility_none;
		if (unit_index == shooter_unit_index)
		{
			hostility = _comm_hostility_self;
		}
		else if (shooter_unit != NULL)
		{
			hostility = game_team_is_enemy(unit->object.owner_team_index, shooter_unit->object.owner_team_index) ? _comm_hostility_enemy : _comm_hostility_friend;
		}

		if (!delayed && hostility == _comm_hostility_friend)
		{
			ai_communication_event(_ai_communication_damage, unit_index, shooter_unit_index, _comm_hostility_friend, damage_category, NULL);
		}
		else if (fraction >= 0.3f)
		{
			ai_communication_event(_ai_communication_hurt, unit_index, shooter_unit_index, hostility, damage_category, NULL);
		}

		if (shooter_unit != NULL)
		{
			game_allegiance_provoke(shooter_unit->object.owner_team_index, unit->object.owner_team_index);
		}
	}

	profile_exit(profile_section_ai_handle_damage);
}

void ai_handle_stun(long unit_index, real stun, real_vector3d *damage_velocity)
{
	unit_datum *unit = unit_get(unit_index);
	if (unit->unit.actor_index != NONE)
	{
		actor_handle_stun(unit->unit.actor_index, stun, damage_velocity);
	}
}

static void ai_place_pending_mounted_weapons(void)
{
	for (short unit_index_index = 0; unit_index_index < ai_globals->mounted_weapon_unit_count; unit_index_index++)
	{
		long unit_index = ai_globals->mounted_weapon_unit_indices[unit_index_index];
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		short seat_index;

		for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);

			if (seat->built_in_actor_reference.index != NONE)
			{
				actor_starting_location_definition fake_starting_location;
				csmemset(&fake_starting_location, 0, sizeof(fake_starting_location));
				object_get_origin(unit_index, &fake_starting_location.position);

				long actor_index = actor_place(seat->built_in_actor_reference.index, NONE, &fake_starting_location, false);
				if (actor_index != NONE)
				{
					actor_datum *actor = actor_get(actor_index);
					unit_action_request request;

					request.type = _unit_action_vehicle_enter;
					request.vehicle_enter.vehicle_index = unit_index;
					request.vehicle_enter.seat_index = seat_index;
					unit_action_submit(actor->meta.unit_index, request);
				}
			}
		}
	}

	ai_globals->mounted_weapon_unit_count = 0;
}

void ai_create_mounted_weapons_for_unit(long unit_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (ai_globals->mounted_weapon_unit_count < MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS)
		{
			ai_globals->mounted_weapon_unit_indices[ai_globals->mounted_weapon_unit_count] = unit_index;
			ai_globals->mounted_weapon_unit_count++;
		}
		else
		{
			unit_datum *unit = unit_get(unit_index);
			error(_error_silent, "WARNING: cannot create mounted weapons for %s, exceeded MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS", tag_name_strip_path(tag_get_name(unit->definition_index)));
		}
	}
}

void ai_handle_deleted_object(long deleted_object_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		object_datum *object = object_get(deleted_object_index);
		if (TEST_FLAG(_object_mask_unit, object->object.type))
		{
			unit_datum *unit = unit_get(deleted_object_index);
			if (unit->unit.actor_index != NONE)
			{
				actor_delete(unit->unit.actor_index, false);
			}
			else if (unit->unit.swarm_actor_index != NONE)
			{
				actor_swarm_unit_died(unit->unit.swarm_actor_index, deleted_object_index);
			}

			if (unit->object.type == _object_type_vehicle)
			{
				vehicle_datum *vehicle = (vehicle_datum *)unit;
				if (vehicle->vehicle.squad_index != NONE)
				{
					squad_remove_vehicle(vehicle->vehicle.squad_index, deleted_object_index);
				}
			}

			{
				c_data_iterator<tracking_datum> diterator;
				clump_iterator citerator;
				clump_datum *clump;
				clump_prop_iterator prop_iterator;

				clump_iterator_new(&citerator);
				while ((clump = clump_iterator_next(&citerator)) != NULL)
				{
					prop_datum *cprop;

					clump_prop_iterator_new(&prop_iterator, citerator.index);
					while ((cprop = clump_prop_iterator_next(&prop_iterator)) != NULL)
					{
						if (cprop->object_index == deleted_object_index)
						{
							clump_delete_prop(clump, prop_iterator.index);
						}
						else if (cprop->state.vehicle_index == deleted_object_index)
						{
							cprop->state.vehicle_index = NONE;
							cprop->state.dangerous_vehicle_driver = false;
							cprop->state.vehicle_gunner = false;
						}
					}
				}

				diterator.begin(tracking_data);
				while (diterator.next())
				{
					tracking_datum *track = diterator.get_datum();
					if (track->state.vehicle_index == deleted_object_index)
					{
						track->state.vehicle_index = NONE;
						track->state.dangerous_vehicle_driver = false;
						track->state.vehicle_gunner = false;
					}
				}
			}

			ai_conversation_unit_died(deleted_object_index, true);

			for (short index = 0; index < ai_globals->mounted_weapon_unit_count; index++)
			{
				if (ai_globals->mounted_weapon_unit_indices[index] == deleted_object_index)
				{
					ai_globals->mounted_weapon_unit_count -= 1;
					if (ai_globals->mounted_weapon_unit_count > 0)
					{
						ai_globals->mounted_weapon_unit_indices[index] = ai_globals->mounted_weapon_unit_indices[ai_globals->mounted_weapon_unit_count];
					}
				}
			}
		}
	}
}

void ai_reset(void)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_editing(void)
{
	console_printf("*** AI Reset ***");
#ifdef DEBUG
	ai_debug.selected_squad_index = NONE;
	ai_debug.selected_actor_index = NONE;
#endif

	actor_iterator iterator;
	actor_datum *actor;
	actor_iterator_new(&iterator, false);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		actor_kill(iterator.index, false, false);
	}

	ai_dispose_from_old_map();
	ai_initialize_for_new_map();
	if (global_structure_bsp_index != NONE)
	{
		ai_initialize_for_new_structure_bsp();
	}
}

void ai_handle_squad_addition(long squad_index)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_deletion(unsigned long const *deleted_squads_bit_vector)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_group_addition(long squad_group_index)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_group_deletion(unsigned long const *deleted_squad_groups_bitvector)
{
	ai_handle_squad_editing();
}

void ai_handle_orders_addition(long unused, long order_index)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	orders->enter_script_index = NONE;
}

void ai_handle_orders_deletion(long unused, unsigned long const *deleted_orders_bit_vector)
{
	squad_group_iterator iterator;
	squad_group_datum *squad_group;
	squad_iterator leaf_iterator;
	squad_datum *squad;

	squad_group_iterator_new(&iterator);
	while ((squad_group = squad_group_iterator_next(&iterator)) != NULL)
	{
		if (BIT_VECTOR_TEST_FLAG(deleted_orders_bit_vector, squad_group->orders_index))
		{
			hierarchical_set_orders(iterator.index, NONE);
		}
	}

	squad_iterator_new(&leaf_iterator);
	while ((squad = squad_iterator_next(&leaf_iterator)) != NULL)
	{
		if (BIT_VECTOR_TEST_FLAG(deleted_orders_bit_vector, squad->orders_index))
		{
			squad_change_orders(leaf_iterator.index, NONE, true);
		}
	}
}

void ai_handle_zone_addition(long new_zone_index)
{
}

void ai_handle_zone_deletion(unsigned long const *deleted_zones_bit_vector)
{
}

bool ai_handle_script_verification(void)
{
	scenario *scenario = global_scenario_get();
	bool success = true;

	for (short index = 0; index < scenario->ai_orders.count; index++)
	{
		orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, index, orders_definition);
		success &= orders_verify_script_references(orders);
	}

	for (short index = 0; index < scenario->ai_triggers.count; index++)
	{
		trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, index, trigger_definition);
		success &= trigger_verify_script_references(trigger);
	}

	if (ai_globals->ai_initialized_for_map)
	{
		c_data_iterator<command_script_datum> cs_iterator;
		cs_iterator.begin(command_script_data);
		while (cs_iterator.next())
		{
			command_script_datum *script = cs_iterator.get_datum();
			script->thread_index = NONE;
		}
	}

	return success;
}

void ai_handle_firing_position_move(short zone_index, short firing_position_index)
{
	zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, zone_index, zone_definition);
	firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);

	if (global_structure_bsp_index < global_scenario_get()->ai_pathfinding_data.count)
	{
		firing_position->sector_index = sector_index_from_point(global_pathfinding_data_get(), global_collision_bsp_get(), &firing_position->position);
	}
	else
	{
		error(_error_silent, "AI WARNING: No pathfinding data for structure bsp %d", global_structure_bsp_index);
	}
}

void ai_handle_cs_data_point_move(short point_set_index, short point_index)
{
	cs_point_set *point_set = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cs_script_data, 0, cs_script_data)->point_sets, point_set_index, cs_point_set);
	cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);

	if (global_structure_bsp_index < global_scenario_get()->ai_pathfinding_data.count)
	{
		point->sector_index = sector_index_from_point(global_pathfinding_data_get(), global_collision_bsp_get(), &point->position);
	}
	else
	{
		error(_error_silent, "AI WARNING: No pathfinding data for structure bsp %d", global_structure_bsp_index);
	}
}

void ai_handle_unit_effect(long owner_unit_index, short effect_type, short volume)
{
	static profile_section profile_section_game_ai_unit_effects = { "game_ai_unit_effects", NONE, true };

	if (ai_globals->ai_initialized_for_map)
	{
		match_assert(THIS_FILE, 2396, volume>=0 && volume<NUMBER_OF_AI_SOUND_VOLUMES);
		match_assert(THIS_FILE, 2397, effect_type>=0 && effect_type<NUMBER_OF_SOUND_TYPES);

		profile_enter(profile_section_game_ai_unit_effects);

		if (owner_unit_index != NONE && volume > _ai_sound_volume_silent)
		{
			unit_datum *unit = unit_get(owner_unit_index);
			long current_time = game_time_get();
			if (!game_is_networked() && ai_debug.ignore_player && unit->unit.player_index != NONE)
			{
			}
			else if (effect_type <= unit->unit.last_unit_effect_type && current_time <= unit->unit.game_time_at_last_unit_effect + TICKS_PER_SECOND)
			{
			}
			else
			{
				unit->unit.last_unit_effect_type = effect_type;
				unit->unit.game_time_at_last_unit_effect = current_time;
				ai_sound_data sound = { effect_type, volume };

				if (unit->object.type == _object_type_vehicle)
				{
					long rider_index = unit->object.first_child_object_index;
					while (rider_index != NONE)
					{
						object_datum *rider = object_get(rider_index);
						if (rider->object.type == _object_type_biped)
						{
							handle_sound(((unit_datum *)rider)->unit.actor_index, rider_index, _recipients_all, true, &sound);
						}
						rider_index = rider->object.next_object_index;
					}
				}
				else if (unit->object.type == _object_type_biped)
				{
					handle_sound(unit->unit.actor_index, owner_unit_index, _recipients_all, true, &sound);
				}
			}
		}

		profile_exit(profile_section_game_ai_unit_effects);
	}
}

void ai_handle_enter_vehicle(long unit_index, long vehicle_index)
{
	unit_datum *unit = unit_get(unit_index);
	if (unit->unit.actor_index != NONE)
	{
		ai_communication_event(_ai_communication_vehicle_entry, unit_index, NONE, NONE, NONE, NULL);
	}
}

void ai_handle_exit_vehicle(long unit_index, long vehicle_index)
{
	unit_datum *unit = unit_get(unit_index);
	if (unit->unit.actor_index != NONE)
	{
		actor_datum *actor = actor_get(unit->unit.actor_index);
		if (!actor->emotions.last_vehicle_exit_forced)
		{
			ai_communication_event(_ai_communication_vehicle_exit, unit_index, NONE, NONE, NONE, NULL);
		}
		actor->emotions.last_vehicle_exit_forced = false;
	}
}

bool ai_enemies_can_see_player(void)
{
	return ai_enemies_endanger_player(false);
}

static bool ai_enemies_endanger_player(bool must_be_attacking)
{
	long current_time = game_time_get();
	c_data_iterator<prop_ref_datum> prop_ref_iterator;
	prop_ref_iterator.begin(prop_ref_data);
	while (prop_ref_iterator.next())
	{
		prop_ref_datum *pref = prop_ref_iterator.get_datum();
		prop_datum *cprop = prop_get(pref->prop_index);
		if (cprop->player && cprop->enemy)
		{
			unit_datum *prop_unit = unit_get(cprop->object_index);
			if (prop_unit->unit.player_index != NONE)
			{
				actor_datum *actor = actor_get(pref->actor_index);
				long actor_unit_index = actor->meta.swarm ? actor->meta.swarm_unit_index : actor->meta.unit_index;
				unit_datum *actor_unit = unit_get(actor_unit_index);
				unit_definition *unit_definition = unit_definition_get(actor_unit->definition_index);
				bool irrelevant = false;

				if (TEST_FLAG(unit_definition->unit.flags, _unit_is_inconsequential_bit) && pref->distance > 4.0f)
				{
					irrelevant = true;
				}

				if (!irrelevant)
				{
					prop_view *view = prop_view_get(pref);

					if (pref->status < _prop_status_orphan && view != NULL && view->last_visible_time != NONE && view->last_visible_time + 3 * TICKS_PER_SECOND >= current_time)
					{
						return true;
					}
					if (pref->status < _prop_status_orphan && pref->distance < 4.0f)
					{
						return true;
					}

					if (actor->target.target_prop_index == prop_ref_iterator.get_index())
					{
						if (pref->status >= _prop_status_acknowledged)
						{
							return true;
						}
						else if (pref->status >= _prop_status_orphan)
						{
							prop_state *state = prop_state_get(pref);
							real_point3d origin;
							object_get_origin(pref->object_index, &origin);

							if (uninspected_orphan(pref) && pref->distance < 12.0f && distance_squared3d(&origin, &state->body_position) < 16.0f)
							{
								return true;
							}
						}
					}
				}
			}
		}
	}

	return false;
}

bool ai_enemies_attacking_player(void)
{
	return ai_enemies_endanger_player(true);
}

static void ai_flush_spatial_effects(void)
{
	match_assert(THIS_FILE, 2631, NEXT_SPATIAL_EFFECT_INDEX(NUMBER_OF_CACHED_SPATIAL_EFFECTS-1)==0);
	ai_globals->spatial_effects_last_index = 0;
	ai_globals->spatial_effects_first_index = 0;
	csmemset(ai_globals->spatial_effects, 0, sizeof(ai_globals->spatial_effects));
}

/* this function is not optimized in the release version either */
#pragma optimize("", off)

void ai_handle_spatial_effect(long object_index, real_point3d const *position, short effect_type, short volume, short count)
{
	if (ai_globals->ai_initialized_for_map)
	{
		long current_time = game_time_get();

		match_assert(THIS_FILE, 2653, count>0);
		match_assert(THIS_FILE, 2654, volume>=0 && volume<NUMBER_OF_AI_SOUND_VOLUMES);
		match_assert(THIS_FILE, 2656, effect_type>=0 && effect_type<NUMBER_OF_SOUND_TYPES);

		if (volume > _ai_sound_volume_silent)
		{
			long resubmit_start_time = current_time - TICKS_PER_SECOND;
			long repeating_start_time = current_time - TICKS_PER_SECOND;
			long discard_start_time = repeating_start_time - 3 * TICKS_PER_SECOND;
			ai_sound_data *spatial_effect = NULL;
			bool submit = true;
			short empty_effect_index = NONE;
			short effect_index;

			for (effect_index = ai_globals->spatial_effects_first_index;
				effect_index != ai_globals->spatial_effects_last_index;
				effect_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index))
			{
				bool redundant = false;
				if (effect_type == ai_globals->spatial_effects[effect_index].type &&
					distance_squared3d(&ai_globals->spatial_effects[effect_index].spatial.position, position) < 1.0f)
				{
					redundant = true;
				}

				if (ai_globals->spatial_effects[effect_index].spatial.last_tick <= discard_start_time)
				{
					ai_globals->spatial_effects[effect_index].type = NONE;
					if (effect_index == ai_globals->spatial_effects_first_index)
					{
						ai_globals->spatial_effects_first_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index);
					}
					else
					{
						empty_effect_index = effect_index;
					}
				}
				else if (redundant)
				{
					spatial_effect = &ai_globals->spatial_effects[effect_index];
					spatial_effect->spatial.count += 1;
					submit = spatial_effect->spatial.last_tick < resubmit_start_time;
					if (spatial_effect->spatial.last_tick < repeating_start_time)
					{
						spatial_effect->spatial.position = *position;
						match_assert(THIS_FILE, 2714, submit);
					}
					else
					{
						real weight = 1.0f / (real)spatial_effect->spatial.count;
						real one_minus_weight = 1.0f - weight;
						spatial_effect->spatial.position.x = one_minus_weight * spatial_effect->spatial.position.x + weight * position->x;
						spatial_effect->spatial.position.y = one_minus_weight * spatial_effect->spatial.position.y + weight * position->y;
						spatial_effect->spatial.position.z = one_minus_weight * spatial_effect->spatial.position.z + weight * position->z;
					}
					break;
				}
			}

			if (spatial_effect == NULL)
			{
				if (empty_effect_index == NONE)
				{
					effect_index = ai_globals->spatial_effects_last_index;
					ai_globals->spatial_effects_last_index = NEXT_SPATIAL_EFFECT_INDEX(ai_globals->spatial_effects_last_index);
					if (ai_globals->spatial_effects_last_index == ai_globals->spatial_effects_first_index)
					{
						ai_globals->spatial_effects_first_index = NEXT_SPATIAL_EFFECT_INDEX(ai_globals->spatial_effects_first_index);
					}
				}
				else
				{
					effect_index = empty_effect_index;
				}

#ifdef DEBUG
				short distance_to_effect = ((effect_index - ai_globals->spatial_effects_first_index + NUMBER_OF_CACHED_SPATIAL_EFFECTS) & (NUMBER_OF_CACHED_SPATIAL_EFFECTS - 1));
				short distance_to_end_of_queue = ((ai_globals->spatial_effects_last_index - ai_globals->spatial_effects_first_index + NUMBER_OF_CACHED_SPATIAL_EFFECTS) & (NUMBER_OF_CACHED_SPATIAL_EFFECTS - 1));
				match_assert(THIS_FILE, 2756, (distance_to_effect >= 0) && (distance_to_effect < distance_to_end_of_queue));
#endif

				spatial_effect = &ai_globals->spatial_effects[effect_index];
				spatial_effect->type = effect_type;
				spatial_effect->volume = volume;
				spatial_effect->spatial.count = 1;
				spatial_effect->spatial.position = *position;
				spatial_effect->spatial.last_tick = current_time;
			}

			if (submit)
			{
				handle_sound(NONE, object_index, _recipients_all, true, spatial_effect);
			}
		}
	}
}

#pragma optimize("", on)

short ai_get_race_from_team_index(short team_index)
{
	short race = _race_none;

	if (team_index == _campaign_team_player)
	{
		race = _race_player;
	}
	else if (team_index == _campaign_team_human)
	{
		race = _race_human;
	}
	else if (team_index == _campaign_team_covenant)
	{
		race = _race_covenant;
	}
	else if (team_index == _campaign_team_flood)
	{
		race = _race_flood;
	}
	else if (team_index == _campaign_team_sentinel)
	{
		race = _race_sentinel;
	}

	return race;
}
