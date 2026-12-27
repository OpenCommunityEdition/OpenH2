#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */

/* ---------- headers */

#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/character_definitions.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_training.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/new_hud.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\damage.cpp"

/* global_damage_control_flags */
enum
{
	_damage_control_ai_damage_adjust_bit = 0,
	_damage_control_game_engine_damage_adjust_bit,
	_damage_control_campaign_damage_adjust_bit,
	_damage_control_vehicle_damage_passengers_bit,
	_damage_control_kill_unsuspecting_bit,
	_damage_control_damage_shield_bit,
	_damage_control_damage_body_bit,
	_damage_control_damage_sections_bit,
	k_number_of_damage_control_flags
};

enum
{
	NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS = 4,
	k_black_eye_shield_stun_ticks = 10
};

static real const k_current_damage_decay_delay_default = 0.0f;
static real const k_current_damage_decay_time_default = 2.0f;
static real const k_recent_damage_decay_delay_default = 2.0f;
static real const k_recent_damage_decay_time_default = 2.0f;
static real const k_over_charge_time = 2.0f;
static real const k_over_charge_deplete_time = 90.0f;
static real const k_shield_overcharge_amount = 2.0f;

enum
{
	MAXIMUM_MODEL_TARGETS_PER_MODEL = 32,
	MAXIMUM_OBJECTS_DAMAGED_AT_ONCE = 16
};

/* ---------- types */

struct s_damage_response_data
{
	s_model_material const *model_material;
	s_model_damage_info const *damage_info;
	short body_part;
	long region_index;
	long node_index;
	real_vector3d const *object_normal;
	real total_damage;
	real available_damage;
	real shield_damage;
	real section_damage;
	real body_damage;
	word destroyed_constraints;
	word loosened_constraints;
	unsigned long being_damaged_flags;
};

struct s_global_debug_damage_radius_data
{
	real_point3d center;
	real radius;
	long ticks_remaining;
};

/* ---------- prototypes */

static long damage_group_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
static long armor_modifier_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
static s_model_damage_info const *object_get_damage_info(long object_index);
static void object_destroy_notify_children(long object_index);
static void area_of_effect_cause_damage_to_object(s_damage_data *damage_data, long object_index, bool damage_next_object);
static bool area_effect_damage_test_obstruction(long object_index, real_point3d const *closest_point, s_damage_data const *damage_data);
static bool area_effect_damage_consider_object(long object_index, s_damage_data const *damage_data);
static bool area_effect_infection_form_damage(long object_index, s_damage_data *damage_data, bool *damage_object);
static bool havok_component_has_any_fixed_rigid_bodies(c_havok_component *havok_component);
static void area_of_effect_cause_damage_to_object_targets(s_damage_data *damage_data, real attributable_damage, long object_index, s_damage_response_data *response_data);
static void object_set_damage_taking_internal(long object_list_index, bool can_take_damage);
static bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer);
static void object_damage_body(long object_index, damage_definition const *damage_definition, s_damage_data *damage_data, s_damage_response_data *response_data);
static real compute_adjusted_body_damage(long object_index, damage_definition const *damage_definition, s_damage_data const *damage_data, s_damage_response_data *response_data);
static void object_damage_shield(long object_index, damage_definition const *damage_definition, s_damage_data const *damage_data, s_damage_response_data *response_data);
static void object_compute_damage_aftermath(long object_index, s_damage_data const *damage_data, s_damage_response_data const *response_data, s_damage_aftermath_result_data *result_data);
static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner);
static real compute_total_damage(s_damage_data *damage_data, s_damage_effect_definition *damage_effect_definition, damage_definition *damage_definition, long object_index, bool *damage_adjusted_for_difficulty);
static long get_player_index_from_object_or_parents(long object_index);
static bool material_is_headshotable(s_model_damage_info const *damage_info, s_model_material const *model_material);
static bool damage_section_response_is_valid(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index);
static void damage_section_response_fire(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index, s_damage_response_data *response_data);
static void damage_spawn_effect_from_marker_name(long definition_index, long object_index, s_damage_owner const *damage_owner, string_id marker_name, bool unattached);
static void damage_spawn_damage_effect_from_marker_name(long definition_index, long object_index, s_damage_owner const *damage_owner, string_id marker_name, byte damage_reporting_info);
static void destroy_child_objects_from_marker_name(long object_index, string_id marker_name);
static void damage_section_damage_one_constraint(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, unsigned short object_constraint_damage_flags, unsigned short *damage_response_constraint_damage_flags);
static void damage_section_damage_all_constraints(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, unsigned short object_constraint_damage_flags, unsigned short *damage_response_constraint_damage_flags);
static void damage_section_respond_to_damage(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, real section_relative_damage, s_damage_response_data *response_data);
static void damage_section_deplete(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, s_damage_response_data *response_data);
static real apply_body_damage_to_damage_section(s_model_damage_info const *damage_info, s_model_material const *model_material, long object_index, s_damage_owner const *damage_owner, real body_damage, real one_over_maximum_body_vitality, s_damage_response_data *response_data);
static bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units);
static void handle_vehicle_damage_transfer(s_damage_data *damage_data, long vehicle_index);
static long object_find_constraint_connected_regions(long object_index, long region_index);
static long object_find_constraint_search_initial_region(long object_index);
static real object_determine_rider_damage_scale(s_damage_data *damage_data, long object_index, long parent_object_index);

/* ---------- globals */

bool debug_damage_radius = false;
bool debug_damage_this_event = false;
bool debug_damage_verbose = false;
bool debug_player_damage = false;
bool debug_damage = false;
char const *global_damage_control_name_table[k_number_of_damage_control_flags] =
{
	"damage_adjust_ai",
	"damage_adjust_game_engine",
	"damage_adjust_campaign",
	"damage_apply_vehicle_passengers",
	"kill_unsuspecting",
	"damage_shield",
	"damage_body",
	"damage_sections"
};

long global_damage_control_flags = NONE;
static s_global_debug_damage_radius_data global_debug_damage_radius_data;
static long global_debug_damage_object_index;

static profile_section profile_section_object_cause_damage = { "object_cause_damage", NONE, true };

static profile_section object_compute_damage_aftermath_section = { "object_compute_damage_aftermath", NONE, true };
static profile_section object_apply_damage_aftermath_section = { "object_apply_damage_aftermath", NONE, true };

/* ---------- code */

void damage_initialize(void)
{
}

void damage_dispose(void)
{
}

void damage_initialize_for_new_map(void)
{
	debug_damage_this_event = false;
	global_debug_damage_object_index = NONE;
}

void damage_dispose_from_old_map(void)
{
}

void damage_render_debug(void)
{
}

static s_model_damage_info const *object_get_damage_info(long object_index)
{
	s_model_damage_info const *damage_info = NULL;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 280, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			if (model_definition->damage_info.count > 0)
			{
				damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info const);
			}
		}
	}

	return damage_info;
}

static long damage_group_bsearch_proc(void const *inA, void const *inB, void const *compare_data)
{
	return *(long const *)inA - *(long const *)inB;
}

static long armor_modifier_bsearch_proc(void const *inA, void const *inB, void const *compare_data)
{
	return *(long const *)inA - *(long const *)inB;
}

real damage_armor_table_lookup(string_id default_damage_type, string_id specific_damage_type, string_id default_armor_type, string_id specific_armor_type)
{
	real damage_scale = 1.0f;
	s_damage_globals_definition const *global_damage_table = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->damage_table, 0, s_damage_globals_definition const);
	string_id damage_type_list[2] = { default_damage_type, specific_damage_type };
	string_id armor_type_list[2] = { default_armor_type, specific_armor_type };
	long damage_type_index;

	for (damage_type_index = 0; damage_type_index < NUMBEROF(damage_type_list); damage_type_index++)
	{
		string_id damage_type = damage_type_list[damage_type_index];
		long damage_group_index = bsearch_elements(&damage_type, TAG_BLOCK_GET_ELEMENT(&global_damage_table->damage_groups, 0, s_damage_group_definition), global_damage_table->damage_groups.count, sizeof(s_damage_group_definition), damage_group_bsearch_proc, NULL);

		if (damage_group_index != NONE)
		{
			s_damage_group_definition *damage_group = TAG_BLOCK_GET_ELEMENT(&global_damage_table->damage_groups, damage_group_index, s_damage_group_definition);
			long armor_type_index;

			for (armor_type_index = 0; armor_type_index < NUMBEROF(armor_type_list); armor_type_index++)
			{
				string_id armor_type = armor_type_list[armor_type_index];
				long armor_modifier_index = bsearch_elements(&armor_type, TAG_BLOCK_GET_ELEMENT(&damage_group->armor_modifiers, 0, s_armor_modifier_definition), damage_group->armor_modifiers.count, sizeof(s_armor_modifier_definition), armor_modifier_bsearch_proc, NULL);

				if (armor_modifier_index != NONE)
				{
					s_armor_modifier_definition *armor_modifier = TAG_BLOCK_GET_ELEMENT(&damage_group->armor_modifiers, armor_modifier_index, s_armor_modifier_definition);
					match_assert(THIS_FILE, 388, armor_modifier);

					damage_scale *= armor_modifier->adjustment;
				}
			}
		}
	}

	return damage_scale;
}

void object_initialize_vitality(long object_index, real *custom_body_vitality, real *custom_shield_vitality)
{
	object_datum *object = object_get(object_index);
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	real maximum_body_vitality = 0.0f;
	real maximum_shield_vitality = 0.0f;

	if (damage_info)
	{
		maximum_body_vitality = damage_info->maximum_body_vitality;
		maximum_shield_vitality = damage_info->maximum_shield_vitality;
	}

	if (custom_body_vitality)
	{
		maximum_body_vitality = *custom_body_vitality;
	}

	if (custom_shield_vitality)
	{
		maximum_shield_vitality = *custom_shield_vitality;
	}

	object->object.maximum_body_vitality = maximum_body_vitality;
	object->object.maximum_shield_vitality = maximum_shield_vitality;
	object->object.body_vitality = maximum_body_vitality > 0.0f ? 1.0f : 0.0f;
	object->object.shield_vitality = maximum_shield_vitality > 0.0f ? 1.0f : 0.0f;
}

real object_get_actual_body_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.body_vitality;

	vitality *= object_get_maximum_body_vitality(object_index, ignore_difficulty);

	return vitality;
}

real object_get_actual_shield_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.shield_vitality;

	vitality *= object_get_maximum_shield_vitality(object_index, ignore_difficulty);

	return vitality;
}

real object_get_maximum_body_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.maximum_body_vitality;

	if (!ignore_difficulty && TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		short team_index = ((unit_datum *)object)->unit.team_index;

		vitality *= game_difficulty_get_team_value(_game_difficulty_enemy_vitality_scale, team_index);
	}

	return vitality;
}

real object_get_maximum_shield_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.maximum_shield_vitality;

	if (!ignore_difficulty && TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		short team_index = ((unit_datum *)object)->unit.team_index;

		vitality *= game_difficulty_get_team_value(_game_difficulty_enemy_shield_scale, team_index);
	}

	return vitality;
}

bool object_damage_update(long object_index)
{
	object_datum *object = object_get(object_index);
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	bool awake = false;

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type())
		&& ice_cream_flavor_available(_ice_cream_flavor_black_eye)
		&& ((unit_datum *)object)->unit.player_index != NONE)
	{
		object->object.shield_stun_ticks = k_black_eye_shield_stun_ticks;
	}

	if (damage_info)
	{
		character_vitality_properties const *vitality_properties = NULL;

		if (damage_info->damage_sections.count > 0)
		{
			object_damage_section *object_damage_sections;
			long damage_section_count;

			object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 519, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

			for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
			{
				if (object_damage_sections[damage_section_index].timed_response_timer > 0)
				{
					awake = true;
					object_damage_sections[damage_section_index].timed_response_timer--;

					if (object_damage_sections[damage_section_index].timed_response_timer == 0)
					{
						s_damage_owner damage_owner;

						object_get_damage_owner(object_index, &damage_owner);

						if (damage_section_response_is_valid(damage_info, object_index, &damage_owner, damage_section_index, object_damage_sections[damage_section_index].timed_response_index))
						{
							s_damage_response_data response_data;

							csmemset(&response_data, 0, sizeof(response_data));
							damage_section_response_fire(damage_info, object_index, &damage_owner, damage_section_index, object_damage_sections[damage_section_index].timed_response_index, &response_data);

							if (response_data.destroyed_constraints != 0 || response_data.loosened_constraints != 0)
							{
								object_damage_constraints(object_index, response_data.destroyed_constraints, response_data.loosened_constraints);
							}

							if (TEST_BIT(response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit))
							{
								object_destroy(object_index);
							}
						}
					}
				}
			}
		}

#ifndef TAG_BUILD
		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;

			if (unit->unit.actor_index != NONE)
			{
				actor_datum *actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);

				vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);
			}
		}
#endif

		if (object->object.damage_flags.test(_object_die_from_no_riders_bit))
		{
			s_damage_owner damage_owner;

			damage_compute_damage_owner_from_object_index(object_index, &damage_owner);
			object_deplete_body(object_index, &damage_owner, true, false);
			object->object.damage_flags.set(_object_die_from_no_riders_bit, false);
		}

		if (object->object.damage_flags.test(_object_die_act_of_god_bit)
			|| object->object.damage_flags.test(_object_die_act_of_god_silent_bit)
			|| object->object.damage_flags.test(_object_die_act_of_god_no_statistics_bit))
		{
			if (!game_is_predicted())
			{
				object_kill_instantly(object_index,
					object->object.damage_flags.test(_object_die_act_of_god_silent_bit),
					object->object.damage_flags.test(_object_die_act_of_god_no_statistics_bit),
					false,
					NULL);
			}

			object->object.damage_flags.set(_object_die_act_of_god_bit, false);
			object->object.damage_flags.set(_object_die_act_of_god_silent_bit, false);
			object->object.damage_flags.set(_object_die_act_of_god_no_statistics_bit, false);
		}

		real maximum_shield_vitality = 1.0f;

		if (game_is_multiplayer()
			&& TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type())
			&& ((unit_datum *)object)->unit.player_index != NONE)
		{
			maximum_shield_vitality = game_engine_get_player_value(((unit_datum *)object)->unit.player_index, _player_value_shield_vitality);
		}

		if (!object->object.damage_flags.test(_object_dead_bit) && object->object.maximum_shield_vitality > 0.0f)
		{
			if (object->object.damage_flags.test(_object_shield_over_charging_bit))
			{
				object->object.shield_vitality += k_shield_overcharge_amount / game_seconds_to_ticks_real(k_over_charge_time);

				if (object->object.shield_vitality >= 1.0f + k_shield_overcharge_amount)
				{
					object->object.shield_vitality = 1.0f + k_shield_overcharge_amount;
					object->object.damage_flags.set(_object_shield_over_charging_bit, false);
					object->object.damage_flags.set(_object_shield_charging_bit, false);
				}
				else
				{
					object->object.damage_flags.set(_object_shield_charging_bit, true);
					awake = true;
				}
			}
			else if (object->object.shield_vitality > maximum_shield_vitality && game_is_multiplayer())
			{
				long player_index = player_index_from_unit_index(object_index);
				real deplete_amount = k_shield_overcharge_amount / game_seconds_to_ticks_real(k_over_charge_deplete_time);
				real max_deplete_amount = object->object.shield_vitality - 1.0f;

				object->object.damage_flags.set(_object_shield_charging_bit, false);

				if (deplete_amount > max_deplete_amount)
				{
					object->object.shield_vitality = maximum_shield_vitality;
#ifndef TAG_BUILD

					if (player_index != NONE)
					{
						hud_tick_shield(player_index, max_deplete_amount);
					}
#endif
				}
				else
				{
					object->object.shield_vitality -= deplete_amount;
#ifndef TAG_BUILD

					if (player_index != NONE)
					{
						hud_tick_shield(player_index, deplete_amount);
					}
#endif
				}

				simulation_action_object_update(object_index, FLAG(_simulation_object_update_shield_vitality_bit));
				awake = true;
			}
			else if (object->object.shield_vitality < maximum_shield_vitality)
			{
				if (object->object.shield_stun_ticks == 0)
				{
					real recharge_amount;
					real shield_recharge_velocity;

					if (vitality_properties)
					{
#ifdef TAG_BUILD
						/* the tools have no characters: never here */
#else
						shield_recharge_velocity = vitality_properties->runtime_shield_recharge_velocity;
#endif
					}
					else
					{
						shield_recharge_velocity = damage_info->runtime_shield_recharge_velocity;
					}

					recharge_amount = game_tick_length() * shield_recharge_velocity;

					if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
					{
						short team_index = ((unit_datum *)object)->unit.team_index;

						recharge_amount *= game_difficulty_get_team_value(_game_difficulty_enemy_recharge_scale, team_index);
					}

					if (object->object.damage_flags.test(_object_shield_depleted_bit))
					{
						object->object.damage_flags.set(_object_shield_depleted_bit, false);
						object_set_model_state_property(object_index, NONE, _model_state_property_shield_inactive_bit, false);
					}

					if (!object->object.damage_flags.test(_object_shield_charging_bit))
					{
						s_damage_owner damage_owner;

						damage_compute_damage_owner_from_object_index(object_index, &damage_owner);
						damage_effect_new_on_object(damage_info->shield_recharging_effect.index, object_index, &damage_owner);
					}

					object->object.damage_flags.set(_object_shield_charging_bit, true);
					object->object.shield_vitality += recharge_amount;

					if (object->object.shield_vitality > maximum_shield_vitality)
					{
						object->object.shield_vitality = maximum_shield_vitality;
						object->object.damage_flags.set(_object_shield_charging_bit, false);
						object->object.damage_flags.set(_object_passed_shield_damage_threshold_bit, false);
					}
					else
					{
						awake = true;
					}
				}
				else
				{
					if (!game_is_predicted() && object->object.shield_stun_ticks != SHORT_MAX)
					{
						object->object.shield_stun_ticks -= 1;
						awake = true;
					}

					object->object.damage_flags.set(_object_shield_charging_bit, false);
				}

				simulation_action_object_update(object_index, FLAG(_simulation_object_update_shield_vitality_bit));
			}
			else
			{
				object->object.damage_flags.set(_object_shield_charging_bit, false);
			}
		}

		if (object->object.maximum_body_vitality > 0.0f && !object->object.damage_flags.test(_object_dead_bit))
		{
			real body_recharge_velocity;
			real body_recharge_fraction;

			if (vitality_properties)
			{
#ifdef TAG_BUILD
				/* the tools have no characters: never here */
#else
				body_recharge_velocity = vitality_properties->runtime_body_recharge_velocity;
				body_recharge_fraction = vitality_properties->body_recharge_fraction;
#endif
			}
			else
			{
				body_recharge_velocity = damage_info->runtime_body_recharge_velocity;
				body_recharge_fraction = damage_info->body_recharge_fraction;
			}

			if (object->object.body_vitality < body_recharge_fraction && body_recharge_velocity > 0.0f)
			{
				if (object->object.body_stun_ticks == 0)
				{
					real recharge_amount = game_tick_length() * body_recharge_velocity;

					if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
					{
						short team_index = ((unit_datum *)object)->unit.team_index;

						recharge_amount *= game_difficulty_get_team_value(_game_difficulty_enemy_recharge_scale, team_index);
					}

					object->object.damage_flags.set(_object_body_charging_bit, true);
					object->object.body_vitality += recharge_amount;

					if (object->object.body_vitality > body_recharge_fraction)
					{
						object->object.body_vitality = body_recharge_fraction;
						object->object.damage_flags.set(_object_body_charging_bit, false);
					}
					else
					{
						awake = true;
					}
				}
				else if (!game_is_predicted())
				{
					object->object.body_stun_ticks -= 1;
					awake = true;
				}

				simulation_action_object_update(object_index, FLAG(_simulation_object_update_body_vitality_bit));
			}
		}

		if (object->object.maximum_body_vitality > 0.0f && !object->object.damage_flags.test(_object_dead_bit))
		{
			object_damage_section *object_damage_sections;
			long damage_section_count;

			object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 823, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

			for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
			{
				if (object_damage_sections[damage_section_index].current_damage > 0)
				{
					if (object_damage_sections[damage_section_index].damage_section_recharge_ticks == 0 && damage_info->damage_sections.count > damage_section_index)
					{
						s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

						if (damage_section->runtime_recharge_velocity > 0.0f)
						{
							long recharge_amount = real_to_long_round(game_tick_length() * damage_section->runtime_recharge_velocity * UNSIGNED_CHAR_MAX);

							if (object_damage_sections[damage_section_index].current_damage > recharge_amount)
							{
								object_damage_sections[damage_section_index].current_damage -= recharge_amount;
								awake = true;
							}
							else
							{
								object_damage_sections[damage_section_index].current_damage = 0;
							}
						}
					}
					else
					{
						object_damage_sections[damage_section_index].damage_section_recharge_ticks -= 1;
						awake = true;
					}
				}
			}
		}

		awake |= object_damage_update_decay(vitality_properties, object->object.damage_flags.test(_object_dead_bit), &object->object.current_body_damage, &object->object.recent_body_damage, &object->object.body_damage_decay_timer);

		if (object->object.damage_flags.test(_object_shield_damage_scripted_bit))
		{
			if (object->object.shield_damage_decay_timer > 0)
			{
				object->object.shield_damage_decay_timer -= 1;
				object->object.current_shield_damage += object->object.recent_shield_damage;
			}

			awake = true;
		}
		else
		{
			awake |= object_damage_update_decay(vitality_properties, object->object.damage_flags.test(_object_shield_depleted_bit), &object->object.current_shield_damage, &object->object.recent_shield_damage, &object->object.shield_damage_decay_timer);
		}
	}

	return awake;
}

void damage_data_new(s_damage_data *damage_data, long definition_index)
{
	csmemset(damage_data, 0, sizeof(s_damage_data));
	damage_data->definition_index = definition_index;
	damage_data->global_material_type = k_global_material_type_invalid;
	damage_data->damage_owner.damage_owner_object_index = NONE;
	damage_data->damage_owner.damage_owner_player_index = NONE;
	damage_data->damage_owner.damage_owner_team_index = NONE;
	damage_data->collision_damage_object_index = NONE;
	scenario_location_clear(&damage_data->location);
	damage_data->damage_creating_object_index = NONE;
	damage_data->scale = 1.0f;
	damage_data->shake_scale = 1.0f;
	damage_data->multiplier = 1.0f;
	damage_data->shot_id = NONE;
	damage_data->damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_unknown, _damage_reporting_modifier_none);
}

void damage_compute_damage_owner_from_object_index(long object_index, s_damage_owner *damage_owner)
{
	if (object_index != NONE)
	{
		match_vassert(THIS_FILE, 920, object_try_and_get_and_verify_type(object_index, _object_mask_all), "DAMAGE WARNING: tried to compute a damage owner from an invalid object index");

		object_datum *object = object_get(object_index);
		bool object_controller_found = false;

		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;

			if (unit->unit.motion_control_unit_index != NONE)
			{
				object_controller_found = true;
				damage_compute_damage_owner_from_object_index(unit->unit.motion_control_unit_index, damage_owner);
			}
			else if (unit->unit.actor_index != NONE || unit->unit.player_index != NONE)
			{
				object_controller_found = true;
				damage_owner->damage_owner_object_index = object_index;
				damage_owner->damage_owner_player_index = unit->unit.player_index;
				damage_owner->damage_owner_team_index = unit->unit.team_index;
			}
		}

		if (!object_controller_found)
		{
			object_get_damage_owner(object_index, damage_owner);
		}
	}
	else
	{
		*damage_owner = *global_damage_owner_unknown;
	}
}

bool object_restore_body(long object_index)
{
	object_datum *object = object_get(object_index);
	bool health_restored = false;

	if (!object->object.damage_flags.test(_object_dead_bit) && object->object.body_vitality < 1.0f)
	{
		object->object.body_vitality = 1.0f;
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_body_vitality_bit));
		health_restored = true;
	}

	return health_restored;
}

void object_deplete_body(long object_index, s_damage_owner const *depleter, bool can_euthanize_parents, bool special_death)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 990, depleter);

	if (!object->object.damage_flags.test(_object_dead_bit))
	{
		s_damage_response_data response_data;

		object->object.damage_flags.set(_object_dead_bit, true);
		object_update_collision_culling(object_index);
		csmemset(&response_data, 0, sizeof(response_data));
		SET_BIT(response_data.being_damaged_flags, _object_being_damaged_special_death_bit, special_death);
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_dead_bit));

		if (!game_is_predicted())
		{
			s_model_damage_info const *damage_info = object_get_damage_info(object_index);

			if (damage_info)
			{
				for (long damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
				{
					s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

					if (TEST_BIT(damage_section->flags, _damage_section_takes_full_damage_when_parent_dies_bit))
					{
						damage_section_deplete(damage_info, object_index, depleter, damage_section_index, &response_data);
					}
				}
			}
		}

		if (!game_is_predicted() && object->object.object_identifier.get_type() == _object_type_vehicle)
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);

				if (child_object->object.object_identifier.get_type() == _object_type_biped)
				{
					unit_datum *child_unit = (unit_datum *)child_object;

					if (child_unit->unit.parent_seat_index != NONE)
					{
						object_kill_instantly(child_object_index, false, false, false, depleter);
					}
				}

				child_object_index = child_object->object.next_object_index;
			}
		}

		object_deplete_shield(object_index);

		if (!game_is_predicted() && object->object.parent_object_index != NONE && can_euthanize_parents)
		{
			object_datum *parent_object = object_get(object->object.parent_object_index);

			if (parent_object->object.damage_flags.test(_object_hanging_on_to_life_bit)
				&& TEST_BIT(_object_mask_vehicle, parent_object->object.object_identifier.get_type()))
			{
				c_multi_unit_passenger_iterator passenger_iterator;
				bool last_passenger = true;

				passenger_iterator.begin(object->object.parent_object_index);

				while (passenger_iterator.next())
				{
					if (passenger_iterator.m_passenger_seat_index != NONE && passenger_iterator.m_passenger_unit_index != object_index)
					{
						last_passenger = false;
					}
				}

				if (last_passenger)
				{
					parent_object->object.damage_flags.set(_object_die_from_no_riders_bit, true);
					object_wake(object->object.parent_object_index);
				}
			}
		}

		if (response_data.destroyed_constraints != 0 || response_data.loosened_constraints != 0)
		{
			object_damage_constraints(object_index, response_data.destroyed_constraints, response_data.loosened_constraints);
		}

		if (TEST_BIT(response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit) && !game_is_predicted())
		{
			object_delete(object_index);
		}
	}
}

void object_deplete_shield(long object_index)
{
	object_datum *object = object_get(object_index);

	if (!object->object.damage_flags.test(_object_shield_depleted_bit))
	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);

		if (damage_info && object->object.maximum_shield_vitality > 0.0f)
		{
			damage_effect_new_on_object(damage_info->shield_depleted_effect.index, object_index, global_damage_owner_unknown);
		}

		object->object.current_shield_damage = 0.0f;
		object->object.damage_flags.set(_object_shield_depleted_bit, true);
		object_set_model_state_property(object_index, NONE, _model_state_property_shield_inactive_bit, true);
	}
}

bool object_double_charge_shield(long object_index)
{
	object_datum *object = object_get(object_index);
	bool charged = object->object.shield_vitality <= 1.0f;

	if (charged)
	{
		object->object.damage_flags.set(_object_shield_over_charging_bit, true);

		if (object->object.shield_vitality == 0.0f)
		{
			object->object.shield_vitality = 0.01f;
		}

		object->object.shield_stun_ticks = 0;
	}

	return charged;
}

void object_destroy(long object_index)
{
	object_datum *object = object_get(object_index);

	object_deplete_body(object_index, global_damage_owner_unknown, true, false);

	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);
		s_damage_response_data response_data;

		csmemset(&response_data, 0, sizeof(response_data));

		if (damage_info)
		{
			for (long damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
			{
				s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

				if (TEST_BIT(damage_section->flags, _damage_section_takes_full_damage_when_parent_destroyed_bit))
				{
					damage_section_deplete(damage_info, object_index, global_damage_owner_unknown, damage_section_index, &response_data);
				}
			}
		}
	}

	if (object->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_spawn_death_children(object_index);
	}

	object_destroy_notify_children(object_index);
	object_delete(object_index);
}

static void object_destroy_notify_children(long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		long next_object_index = child_object->object.next_object_index;

		if (object_type_handle_parent_destroyed(child_object_index))
		{
		}
		else
		{
			object_destroy_notify_children(child_object_index);
		}

		child_object_index = next_object_index;
	}
}

long area_of_effect_cause_damage(s_damage_data *damage_data, long ignore_object_index)
{
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	match_assert(THIS_FILE, 1242, damage_effect_definition);
	long const k_aoe_object_count = 64;
	long object_indices[k_aoe_object_count];
	real radius = MAX(damage_effect_definition->cutoff_radius, MAX(damage_effect_definition->ai_stun_radius, damage_effect_definition->emp_radius));
	unsigned long type_flags = TEST_BIT(damage_effect_definition->flags, _damage_effect_area_damage_only_affects_players_bit) ? _object_mask_unit : 0;
	long object_count = objects_in_sphere(0, type_flags, &damage_data->location, &damage_data->origin, radius, object_indices, NUMBEROF(object_indices));
	long result_object_index = NONE;
	long result_unit_index = NONE;

	if (debug_damage_radius)
	{
		global_debug_damage_radius_data.ticks_remaining = game_seconds_integer_to_ticks(2);
		global_debug_damage_radius_data.center = damage_data->origin;
		global_debug_damage_radius_data.radius = radius;
	}

	SET_BIT(damage_data->flags, _damage_area_of_effect_bit, true);

	if (damage_effect_definition->shake_radius > radius)
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index != NONE)
			{
				long top_level_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *top_level_object = object_get(top_level_object_index);

				if (object_count < k_aoe_object_count
					&& !point_in_sphere(&damage_data->origin, &top_level_object->object.bounding_sphere_center, top_level_object->object.bounding_sphere_radius + radius)
					&& point_in_sphere(&damage_data->origin, &top_level_object->object.bounding_sphere_center, (damage_effect_definition->shake_radius) + top_level_object->object.bounding_sphere_radius))
				{
					object_indices[object_count] = player->unit_index;
					object_count++;
				}
			}
		}
	}

	for (long index = 0; index < object_count; index++)
	{
		long object_index = object_indices[index];

		if (TEST_BIT(damage_effect_definition->flags, _damage_effect_area_damage_only_affects_players_bit) && player_index_from_unit_index(object_index) == NONE)
		{
			/* only players are affected */
		}
		else if (object_index == ignore_object_index)
		{
			/* the ignored object is not damaged */
		}
		else
		{
			unit_datum *unit = unit_try_and_get(object_index);
			s_damage_data local_damage_data = *damage_data;

			area_of_effect_cause_damage_to_object(&local_damage_data, object_index, false);
			result_object_index = object_index;

			if (unit && (result_unit_index == NONE || player_index_from_unit_index(object_index) != NONE))
			{
				result_unit_index = object_index;
			}
		}
	}

	if (!game_is_predicted())
	{
		breakable_surface_damage_area_of_effect(damage_data);
	}

	if (result_unit_index != NONE)
	{
		result_object_index = result_unit_index;
	}

	return result_object_index;
}

static bool area_effect_damage_test_obstruction(long object_index, real_point3d const *closest_point, s_damage_data const *damage_data)
{
	object_datum *object = object_get(object_index);
	s_damage_effect_definition const *damage_effect_definition = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	bool obstructed = true;

	collision_log_begin_user(THIS_FILE, 1347, _collision_user_area_damage);

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type())
		&& match_assert_return(THIS_FILE, 1350, damage_effect_definition)->damage.area_of_effect_core_radius > _real_epsilon)
	{
		real_vector3d x_axis;
		real_vector3d y_axis;

		obstructed = true;

		{
			real_vector3d axis;

			vector_from_points3d(&damage_data->epicenter, closest_point, &axis);
			normalize3d(perpendicular3d(&axis, &x_axis));
			normalize3d(cross_product3d(&axis, &x_axis, &y_axis));
		}

		for (long core_index = 0; core_index < NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS; core_index++)
		{
			collision_result collision;
			real_vector3d offset;
			real_point3d offset_point;

			switch (core_index)
			{
			case 0:
				scale_vector3d(&x_axis, damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 1:
				scale_vector3d(&x_axis, -damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 2:
				scale_vector3d(&y_axis, damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 3:
				scale_vector3d(&y_axis, -damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			}

			collision_test_vector(_collision_test_for_damage_flags, &damage_data->epicenter, &offset, object_get_ultimate_parent(object_index), damage_data->damage_creating_object_index, &collision);
			offset_point = collision.point;
			obstructed = collision_test_line(_collision_test_for_damage_obstruction_flags, &offset_point, closest_point, object_get_ultimate_parent(object_index), damage_data->damage_creating_object_index, &collision);

			if (!obstructed)
			{
				break;
			}
		}
	}
	else
	{
		collision_result collision;

		obstructed = collision_test_line(_collision_test_for_damage_obstruction_flags, &damage_data->epicenter, closest_point, object_get_ultimate_parent(object_index), damage_data->damage_creating_object_index, &collision);
	}

	collision_log_end_user(THIS_FILE, 1421);

	return obstructed;
}

static bool area_effect_damage_consider_object(long object_index, s_damage_data const *damage_data)
{
	object_datum *object = object_get(object_index);
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	match_assert(THIS_FILE, 1432, damage_effect_definition);
	bool damage_object = false;

	if (object_is_hidden_non_recursive(object_index))
	{
		goto done;
	}

	if (TEST_BIT(damage_effect_definition->flags, _damage_effect_area_damage_only_affects_players_bit))
	{
		damage_object = player_index_from_unit_index(object_index) != NONE;
		goto done;
	}

	if (TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_owner_bit)
		&& object_index == damage_data->damage_owner.damage_owner_object_index)
	{
		goto done;
	}

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		if (TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_players_bit)
			&& game_is_campaign()
			&& ((unit_datum *)object)->unit.player_index != NONE)
		{
			goto done;
		}

		if (TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_friends_bit)
			&& !game_team_is_enemy(((unit_datum *)object)->unit.team_index, damage_data->damage_owner.damage_owner_team_index))
		{
			goto done;
		}
	}

	damage_object = true;

done:
	return damage_object;
}

static bool area_effect_infection_form_damage(long object_index, s_damage_data *damage_data, bool *damage_object)
{
	s_damage_effect_definition const *damage_effect_definition;
	object_datum *object = object_get(object_index);
	bool infection_form_damage = false;

	match_assert(THIS_FILE, 1489, damage_data);
	match_assert(THIS_FILE, 1490, damage_object);

	damage_effect_definition = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);

	if (*damage_object && TEST_BIT(match_assert_return(THIS_FILE, 1495, damage_effect_definition)->damage.flags, _damage_infection_form_pop_bit))
	{
		*damage_object = false;

		if (TEST_BIT(_object_mask_creature, object->object.object_identifier.get_type()))
		{
			creature_definition *creature_definition = (::creature_definition *)tag_get(CREATURE_DEFINITION_TAG, object->definition_index);

			if (creature_definition->creature.flags.test(_creature_definition_headcrab_bit)
				&& object_index != damage_data->damage_owner.damage_owner_object_index)
			{
				real toughness = game_difficulty_get_value(_game_difficulty_infection_form_toughness);

				*damage_object = true;

				if (TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_infection_forms_bit)
					&& TEST_BIT(damage_data->flags, _damage_damaged_one_object_bit))
				{
					*damage_object = false;
				}

				if (toughness > 0.0f && _real_random(get_random_seed_address(), "infection-form-chainreact", THIS_FILE, 1522) < toughness / 2.0f)
				{
					*damage_object = false;
				}

				if (*damage_object)
				{
					infection_form_damage = true;
				}
			}
		}
	}

	return infection_form_damage;
}

static bool havok_component_has_any_fixed_rigid_bodies(c_havok_component *havok_component)
{
	bool found = false;
	long rigid_body_count = havok_component->get_rigid_body_count();
	for (long rigid_body_index = 0; rigid_body_index < rigid_body_count; rigid_body_index++)
	{
		if (havok_component->get_rigid_body_is_fixed(rigid_body_index))
		{
			found = true;
			break;
		}
	}

	return found;
}

static void area_of_effect_cause_damage_to_object(s_damage_data *damage_data, long object_index, bool damage_next_object)
{
	object_datum *object = object_get(object_index);
	bool damage_object = area_effect_damage_consider_object(object_index, damage_data);
	bool infection_form_damage = area_effect_infection_form_damage(object_index, damage_data, &damage_object);

	if (damage_object)
	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);
		s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
		bool scale_by_distance = false;
		bool aoe_out_of_damage_range = false;
		real composite_scale = 1.0f;
		real angle_from_cone_forward;
		real_point3d closest_point_on_object;
		real_vector3d closest_normal_on_object;

		object_get_closest_point_and_normal(object_index, &damage_data->epicenter, &closest_point_on_object, &closest_normal_on_object);
		vector_from_points3d(&damage_data->epicenter, &closest_point_on_object, &damage_data->direction);
		damage_data->area_of_effect_distance = normalize3d(&damage_data->direction);

		if (object->object.havok_component_index == NONE)
		{
			damage_data->aoe_force_direction = damage_data->direction;
		}
		else
		{
			real const distance_squared_epsilon = 0.05f * 0.05f;
			real_point3d object_center;
			c_havok_component *havok_component = NULL;

			if (object->object.havok_component_index != NONE
				&& (havok_component = havok_component_get(object->object.havok_component_index)) != NULL
				&& havok_component->get_rigid_body_count() != 0
				&& !havok_component_has_any_fixed_rigid_bodies(havok_component))
			{
				havok_component->get_rigid_body_world_center_of_mass(0, &object_center);
			}
			else
			{
				object_center = object->object.bounding_sphere_center;
			}

			vector_from_points3d(&damage_data->epicenter, &object_center, &damage_data->aoe_force_direction);
			normalize3d(&damage_data->aoe_force_direction);

			if (distance_squared3d(&closest_point_on_object, &damage_data->epicenter) < distance_squared_epsilon)
			{
				negate_vector3d(&closest_normal_on_object, &closest_normal_on_object);
				add_vectors3d(&damage_data->aoe_force_direction, &closest_normal_on_object, &damage_data->aoe_force_direction);
			}
			else
			{
				add_vectors3d(&damage_data->aoe_force_direction, &damage_data->direction, &damage_data->aoe_force_direction);
				normalize3d(&damage_data->aoe_force_direction);
			}
		}

		if (damage_effect_definition->damage.area_of_effect_outer_cone_angle != 0.0f)
		{
			if (fabs(1.0f - magnitude_squared3d(&damage_data->area_of_effect_forward)) > _real_epsilon)
			{
				error(_error_silent, "non-unit-length a.o.e. forward passed in to conical damage effect! very bad!");
				scale_by_distance = true;
			}
			else
			{
				real dot_value = dot_product3d(&damage_data->area_of_effect_forward, &damage_data->direction);

				angle_from_cone_forward = acos(PIN(dot_value, -1.0f, 1.0f));

				if (angle_from_cone_forward < (real)(damage_effect_definition->damage.area_of_effect_inner_cone_angle + _real_epsilon))
				{
					scale_by_distance = true;
				}
				else if (angle_from_cone_forward < damage_effect_definition->damage.area_of_effect_outer_cone_angle)
				{
					real angle_theta;

					scale_by_distance = true;
					angle_theta = 1.0f - (angle_from_cone_forward - damage_effect_definition->damage.area_of_effect_inner_cone_angle)
						/ (damage_effect_definition->damage.area_of_effect_outer_cone_angle - damage_effect_definition->damage.area_of_effect_inner_cone_angle);
					damage_data->multiplier = PIN(angle_theta, 0.0f, 1.0f);
				}
				else
				{
					aoe_out_of_damage_range = true;
					composite_scale = 0.0f;
				}
			}
		}
		else
		{
			scale_by_distance = true;
		}

		if (scale_by_distance)
		{
			real radius_range = damage_effect_definition->cutoff_radius - damage_effect_definition->falloff_radius;
			real intensity = 1.0f;

			if (radius_range > 0.0f)
			{
				intensity = 1.0f - (damage_data->area_of_effect_distance - damage_effect_definition->falloff_radius) / radius_range;

				if (intensity < 0.0f)
				{
					aoe_out_of_damage_range = true;
				}

				intensity = PIN(intensity, 0.0f, 1.0f);
			}

			composite_scale *= intensity;
		}

		damage_data->area_of_effect_intensity = composite_scale;
		damage_data->shake_scale = composite_scale;

		if (aoe_out_of_damage_range)
		{
			damage_data->multiplier = 0.0f;
			SET_BIT(damage_data->flags, _damage_outside_aoe_damage_range_bit, true);
		}

		if (!TEST_BIT(damage_effect_definition->flags, _damage_effect_dont_scale_damage_by_distance_bit))
		{
			damage_data->scale = composite_scale;
		}

		if (damage_effect_definition->shake_radius > 0.0f)
		{
			if (player_index_from_unit_index(object_index) != NONE)
			{
				real temp_scale = damage_data->area_of_effect_distance / damage_effect_definition->shake_radius;

				damage_data->shake_scale = 1.0f - PIN(temp_scale, 0.0f, 1.0f);
			}
			else
			{
				damage_data->shake_scale = 0.0f;
			}
		}

		damage_data->area_of_effect_emp = damage_data->area_of_effect_distance < damage_effect_definition->emp_radius;

		if (damage_data->area_of_effect_intensity > 0.0f || damage_data->area_of_effect_emp || damage_data->shake_scale > 0.0f)
		{
			bool obstructed = false;

			if (!damage_next_object)
			{
				obstructed = area_effect_damage_test_obstruction(object_index, &closest_point_on_object, damage_data);
			}

			if (!obstructed)
			{
				if (game_is_predicted())
				{
					if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()) && damage_data->definition_index != NONE)
					{
						unit_datum *unit = unit_get(object_index);
						long user_index = user_index_from_unit_index(object_index);

						if (user_index != NONE)
						{
							s_damage_owner damage_owner = { NONE, NONE, NONE, 0 };
							real_vector3d direction = { 0.0f };

							negate_vector3d(&unit->unit.aiming_vector, &direction);
							player_effect_start(user_index, damage_data->definition_index, &damage_owner, &direction, 1.0f, 1.0f, false);
						}
					}
				}
				else
				{
					object_cause_damage_simple(damage_data, object_index);

					if (infection_form_damage)
					{
						SET_BIT(damage_data->flags, _damage_damaged_one_object_bit, true);
					}

					if (damage_info
						&& TEST_BIT(damage_info->flags, _damage_info_children_take_area_damage_bit)
						&& object->object.first_child_object_index != NONE)
					{
						area_of_effect_cause_damage_to_object(damage_data, object->object.first_child_object_index, true);
					}
				}
			}
		}
	}

	if (damage_next_object && object->object.next_object_index != NONE)
	{
		area_of_effect_cause_damage_to_object(damage_data, object->object.next_object_index, true);
	}
}

static long get_player_index_from_object_or_parents(long object_index)
{
	long current_object_index;
	long player_index = NONE;

	for (current_object_index = object_index; current_object_index != NONE; current_object_index = object_get(current_object_index)->object.parent_object_index)
	{
		long unit_index = current_object_index;
		unit_datum const *unit = unit_try_and_get(current_object_index);

		if (unit)
		{
			player_index = player_index_from_unit_index(unit_index);
			break;
		}
	}

	return player_index;
}

void damage_effect_new_on_object(long object_index, long damage_effect_definition_index)
{
}

void object_cause_damage_simple(s_damage_data *damage_data, long object_index)
{
	match_assert(THIS_FILE, 1847, !game_is_predicted());
	object_cause_damage(damage_data, object_index, NONE, NONE, NONE, NULL);
}

void object_cause_damage(s_damage_data *damage_data, long object_index, short node_index, short region_index, short material_index, real_vector3d const *object_normal)
{
	profile_enter(profile_section_object_cause_damage);

	real total_damage;
	real available_damage;
	bool damage_adjusted_for_difficulty = false;
	bool allow_parent_body_damage_shielding = true;
	bool allow_parent_shield_damage_shielding = true;
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	damage_definition *damage_definition = &damage_effect_definition->damage;

	match_assert(THIS_FILE, 1888, !game_is_predicted());
	match_assert(THIS_FILE, 1889, region_index==NONE || (region_index>=0 && region_index<MAXIMUM_REGIONS_PER_MODEL));

	debug_damage_this_event = damage_data->damage_owner.damage_owner_player_index != NONE;
	if (debug_damage_this_event)
	{
		global_debug_damage_object_index = object_index;
	}

	if (debug_damage_this_event && debug_damage_verbose)
	{
		object_datum *debug_object = object_get(object_index);
		error(_error_silent, "damaging '%s' 0x%08lx with '%s'",
			tag_name_strip_path(tag_get_name(debug_object->definition_index)),
			object_index,
			tag_name_strip_path(tag_get_name(damage_data->definition_index)));
	}

	total_damage = compute_total_damage(damage_data, damage_effect_definition, damage_definition, object_index, &damage_adjusted_for_difficulty);
	available_damage = total_damage;
	{
		long damaged_object_indices[MAXIMUM_OBJECTS_DAMAGED_AT_ONCE];
		long damaged_object_count = 0;
		long damaged_object_num;
		bool caused_damage = false;

		if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit) ||
			TEST_BIT(damage_data->flags, _damage_kill_instantly_bit) ||
			TEST_BIT(damage_data->flags, _damage_transferred_bit))
		{
			damaged_object_indices[damaged_object_count] = object_index;
			damaged_object_count++;
		}
		else
		{
			for (long damaged_object_index = object_index; damaged_object_index != NONE; damaged_object_index = object_get(damaged_object_index)->object.parent_object_index)
			{
				match_assert(THIS_FILE, 1929, damaged_object_count<NUMBEROF(damaged_object_indices));
				damaged_object_indices[damaged_object_count] = damaged_object_index;
				damaged_object_count++;
			}
		}

		{
			s_model_damage_info const *damage_info = object_get_damage_info(object_index);
			if (damage_info)
			{
				allow_parent_body_damage_shielding = !TEST_BIT(damage_info->flags, _damage_info_parent_never_takes_body_damage_for_us_bit);
				allow_parent_shield_damage_shielding = !TEST_BIT(damage_info->flags, _damage_info_parent_never_takes_shield_damage_for_us_bit);
			}
		}

		damaged_object_num = damaged_object_count - 1;
		while (damaged_object_num >= 0)
		{
			long damaged_object_index = damaged_object_indices[damaged_object_num];
			object_datum *damaged_object = object_get(damaged_object_index);
			s_model_damage_info const *damage_info = object_get_damage_info(damaged_object_index);
			object_definition *damaged_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, damaged_object->definition_index);
			s_damage_response_data response_data;

			csmemset(&response_data, 0, sizeof(response_data));
			response_data.total_damage = total_damage;
			response_data.available_damage = available_damage;
			response_data.body_part = NONE;
			if (damaged_object_num == 0)
			{
				response_data.being_damaged_flags |= FLAG(_object_being_damaged_primary_recipient_bit);
			}

			if (damage_data->shot_id != NONE &&
				damage_data->damage_owner.damage_owner_player_index != NONE &&
				TEST_BIT(_object_mask_unit, damaged_object->object.object_identifier.get_type()))
			{
				unit_datum *damaged_unit = (unit_datum *)damaged_object;
				if (damaged_unit->unit.player_index != NONE)
				{
					game_engine_notify_shot_hit_player(damage_data->damage_owner.damage_owner_player_index, damaged_unit->unit.player_index, damage_data->shot_id);
					damage_data->shot_id = NONE;
				}
			}

			if (damage_info && damaged_object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, damaged_object_definition->object.model.index);
				bool ignore_shields = false;

				response_data.damage_info = damage_info;
				if (node_index >= 0 && node_index < response_data.damage_info->runtime_nodes.count)
				{
					response_data.body_part = TAG_BLOCK_GET_ELEMENT(&response_data.damage_info->runtime_nodes, node_index, s_damage_node)->damage_part;
				}

				if (damaged_object_index == object_index && material_index != NONE)
				{
					s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model_definition->materials, material_index, s_model_material);
					damage_data->global_material_type = material->runtime_material_type;
					response_data.model_material = material;
				}
				else if (damaged_object_index == object_index || TEST_BIT(damage_data->flags, _damage_area_of_effect_bit))
				{
					damage_data->global_material_type = response_data.damage_info->runtime_global_indirect_material_type;
				}

				if (damaged_object_num == 0)
				{
					response_data.region_index = region_index;
					response_data.node_index = node_index;
					response_data.object_normal = object_normal;
				}
				else
				{
					response_data.region_index = NONE;
					response_data.node_index = NONE;
					response_data.object_normal = NULL;
				}

				{
					long damage_section_index = response_data.model_material ?
						response_data.model_material->damage_section_index :
						response_data.damage_info->indirect_damage_section_index;
					if (damage_section_index >= 0 && damage_section_index < response_data.damage_info->damage_sections.count)
					{
						s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&response_data.damage_info->damage_sections, damage_section_index, s_model_damage_section);
						if (TEST_BIT(damage_section->flags, _damage_section_ignores_shield_bit))
						{
							ignore_shields = true;
						}
					}
				}

				if (available_damage == 0.0f && damaged_object_num == 0 && damaged_object->object.shield_vitality > 0.0f && !ignore_shields)
				{
					damage_data->global_material_type = response_data.damage_info->runtime_global_shield_material_type;
					damage_data->material_effect_scale = damaged_object->object.shield_vitality;
				}

				if (available_damage > 0.0f || damage_data->area_of_effect_emp || damage_data->shake_scale > 0.0f)
				{
					bool kill_instantly = TEST_BIT(damage_data->flags, _damage_kill_instantly_bit);

					object_set_damage_owner(damaged_object_index, &damage_data->damage_owner);

					if (damage_adjusted_for_difficulty)
					{
						response_data.being_damaged_flags |= FLAG(_object_being_damaged_multiplied_by_difficulty_bit);
					}

					if (damage_data->damage_owner.damage_owner_team_index != NONE &&
						TEST_BIT(_object_mask_unit, damaged_object->object.object_identifier.get_type()) &&
						!game_team_is_enemy(((unit_datum *)damaged_object)->unit.team_index, damage_data->damage_owner.damage_owner_team_index))
					{
						response_data.being_damaged_flags |= FLAG(_object_being_damaged_by_friendly_bit);
					}

					if (cheat.omnipotent && damage_data->damage_owner.damage_owner_player_index != NONE)
					{
						kill_instantly = true;
					}

					if (damaged_object_num == 0 &&
						damaged_object->object.parent_object_index == NONE &&
						!TEST_BIT(damage_data->flags, _damage_transferred_bit) &&
						damage_definition->side_effect == _damage_side_effect_lethal_to_the_unsuspecting &&
						unit_unsuspecting(damaged_object_index, &damage_data->direction) &&
						!damaged_object->object.damage_flags.test(_object_cannot_take_damage_bit) &&
						TEST_BIT(global_damage_control_flags, _damage_control_kill_unsuspecting_bit))
					{
						if (TEST_BIT(_object_mask_unit, object_get_type(damaged_object_index)) &&
							!game_team_is_enemy(damage_data->damage_owner.damage_owner_team_index, unit_get(damaged_object_index)->unit.team_index))
						{
							/* nobody can assassinate a friend */
						}
						else
						{
							kill_instantly = true;
							s_damage_reporting_info temp_reporting_info;
							temp_reporting_info.info = damage_data->damage_reporting_info;
							temp_reporting_info.modifier = _damage_reporting_modifier_silent_melee_or_attached_damage;
							damage_data->damage_reporting_info = temp_reporting_info.info;
						}
					}

					if (damaged_object_num + 1 < damaged_object_count)
					{
						real damage_scale = object_determine_rider_damage_scale(damage_data, damaged_object_indices[damaged_object_num], damaged_object_indices[damaged_object_num + 1]);
						response_data.available_damage *= damage_scale;
					}

					if (cheat.deathless_player && !TEST_BIT(damage_data->flags, _damage_bypass_cheats_bit) && object_is_or_contains_player(object_index))
					{
						kill_instantly = false;
					}

					if (TEST_BIT((long)damage_info->flags, _damage_info_cannot_die_from_damage_bit) || damaged_object->object.damage_flags.test(_object_cannot_die_from_damage_bit))
					{
						kill_instantly = false;
					}

					if (kill_instantly && !damaged_object->object.damage_flags.test(_object_dead_bit))
					{
						if (debug_damage_this_event && debug_damage_verbose)
						{
							error(_error_silent, "object is killed instantly");
						}
						damaged_object->object.shield_vitality = 0.0f;
						object_deplete_shield(damaged_object_index);
						damaged_object->object.body_vitality = 0.0f;
						object_deplete_body(damaged_object_index, &damage_data->damage_owner, !TEST_BIT(damage_data->flags, _damage_no_statistics_bit), false);
						response_data.being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit) | FLAG(_object_being_damaged_killed_instantly_bit);
					}

					if (!TEST_BIT(damage_data->flags, _damage_bypasses_shields_bit) &&
						!TEST_BIT(damage_definition->flags, _damage_skips_shields_bit) &&
						(!ignore_shields || damage_data->area_of_effect_emp) &&
						damaged_object->object.maximum_shield_vitality > 0.0f &&
						TEST_BIT(global_damage_control_flags, _damage_control_damage_shield_bit) &&
						(damaged_object_num == 0 || (allow_parent_shield_damage_shielding && TEST_BIT(response_data.damage_info->flags, _damage_info_takes_shield_damage_for_children_bit))))
					{
						object_damage_shield(damaged_object_index, damage_definition, damage_data, &response_data);
					}

					if (!game_is_predicted() &&
						TEST_BIT(_object_mask_vehicle, object_get_type(damaged_object_index)) &&
						damaged_object_num == 0 &&
						response_data.damage_info &&
						(!TEST_BIT(damage_data->flags, _damage_attached_damage_bit) || TEST_BIT(damage_info->flags, _damage_info_passes_attached_damage_to_riders_bit)))
					{
						handle_vehicle_damage_transfer(damage_data, damaged_object_index);
					}

					if (TEST_BIT(global_damage_control_flags, _damage_control_damage_body_bit) &&
						!TEST_BIT(damage_definition->flags, _damage_only_hurts_shields_bit) &&
						(damaged_object_num == 0 || (allow_parent_body_damage_shielding && TEST_BIT(response_data.damage_info->flags, _damage_info_takes_body_damage_for_children_bit))))
					{
						if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit) || TEST_BIT(damage_data->flags, _damage_collision_bit))
						{
							area_of_effect_cause_damage_to_object_targets(damage_data, response_data.available_damage, damaged_object_index, &response_data);
						}
						object_damage_body(damaged_object_index, damage_definition, damage_data, &response_data);
					}

					if (debug_player_damage &&
						(response_data.body_damage > 0.0f || response_data.shield_damage > 0.0f) &&
						unit_try_and_get(damaged_object_index) &&
						unit_get(damaged_object_index)->unit.player_index != NONE)
					{
						console_printf("B%3.2f-%3.2f S%3.2f-%3.2f %s",
							damaged_object->object.body_vitality,
							response_data.body_damage,
							damaged_object->object.shield_vitality,
							response_data.shield_damage,
							tag_get_name(damage_data->definition_index));
					}

					if (!caused_damage &&
						(response_data.shield_damage > _real_epsilon ||
						response_data.section_damage > _real_epsilon ||
						response_data.body_damage > _real_epsilon))
					{
						if (response_data.shield_damage > MAX(response_data.body_damage, response_data.section_damage))
						{
							damage_data->global_material_type = response_data.damage_info->runtime_global_shield_material_type;
							damage_data->material_effect_scale = damaged_object->object.shield_vitality;
						}
						else
						{
							damage_data->material_effect_scale = PIN(damaged_object->object.body_vitality, 0.0f, 1.0f);
						}

						if ((debug_damage || debug_damage_verbose) && damaged_object_index == global_debug_damage_object_index)
						{
							s_global_material_definition *global_material = global_get_material(damage_data->global_material_type);
							real material_scale = 1.0f;

							if (global_material)
							{
								material_scale = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage, global_material->general_armor, global_material->specific_armor);
							}
							console_printf("armor types: \"%s\" \"%s\" ",
								global_material == NULL ? "NONE" : string_id_get_string_const(global_material->general_armor),
								global_material == NULL ? "NONE" : string_id_get_string_const(global_material->specific_armor));
							console_printf("damage types: \"%s\" \"%s\" ",
								string_id_get_string_const(damage_definition->general_damage),
								string_id_get_string_const(damage_definition->specific_damage));
							console_printf("m=%0.2f k=%0.2f S[%3.2f] D[%3.2f] B[%3.2f]",
								material_scale,
								damage_data->scale,
								response_data.shield_damage,
								response_data.section_damage,
								response_data.body_damage);
						}

						object_wake(damaged_object_index);
						caused_damage = true;
					}
				}
			}

			if (damaged_object->object.havok_component_index != NONE && (response_data.destroyed_constraints || response_data.loosened_constraints))
			{
				object_damage_constraints(object_index, response_data.destroyed_constraints, response_data.loosened_constraints);
			}

			{
				s_damage_aftermath_result_data result_data;
				object_compute_damage_aftermath(damaged_object_index, damage_data, &response_data, &result_data);
				if (game_is_predicted())
				{
					SET_BIT(result_data.flags, _object_damage_aftermath_body_depleted_bit, false);
				}
				object_apply_damage_aftermath(damaged_object_index, &result_data);
				if (TEST_BIT(response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit) && !game_is_predicted())
				{
					object_delete(damaged_object_index);
				}
			}

			available_damage = response_data.available_damage;
			damaged_object_num--;
		}
	}

	debug_damage_this_event = false;

	profile_exit(profile_section_object_cause_damage);
}

static void area_of_effect_cause_damage_to_object_targets(s_damage_data *damage_data, real attributable_damage, long object_index, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	damage_definition *damage_definition = &damage_effect_definition->damage;

	match_assert(THIS_FILE, 2350, !game_is_predicted());

	if (damage_info && object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		byte affected_targets[MAXIMUM_MODEL_TARGETS_PER_MODEL];
		real affected_target_weights[MAXIMUM_MODEL_TARGETS_PER_MODEL];
		long affected_target_count = 0;
		long target_index;

		for (target_index = 0; target_index < model_definition->targets.count; target_index++)
		{
			s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, target_index, s_model_target);
			s_model_damage_section *damage_section = NULL;
			object_marker found_marker;

			if (target->damage_section_index >= 0 && target->damage_section_index < damage_info->damage_sections.count)
			{
				damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, target->damage_section_index, s_model_damage_section);
			}

			if ((!damage_section || damage_section->vitality > 0.0f) &&
				object_get_markers_by_string_id(object_index, target->marker_name, &found_marker, 1) == 1)
			{
				real_vector3d marker_to_epicenter;
				vector_from_points3d(&found_marker.matrix.position, &damage_data->epicenter, &marker_to_epicenter);
				real distance = normalize3d(&marker_to_epicenter) - target->size;
				distance = MAX(distance, 0.0f);

				if (distance <= damage_effect_definition->cutoff_radius &&
					acos(dot_product3d(&marker_to_epicenter, &found_marker.matrix.forward)) < target->cone_angle)
				{
					real radius_range = damage_effect_definition->cutoff_radius - damage_effect_definition->falloff_radius;
					real intensity = radius_range > 0.0f ? 1.0f - (distance - damage_effect_definition->falloff_radius) / radius_range : 1.0f;

					match_assert(THIS_FILE, 2390, affected_target_count<MAXIMUM_MODEL_TARGETS_PER_MODEL);
					intensity = PIN(intensity, 0.0f, 1.0f);
					affected_targets[affected_target_count] = (byte)target_index;
					affected_target_weights[affected_target_count] = intensity;
					affected_target_count++;
				}
			}
		}

		if (affected_target_count > 0)
		{
			real total_damage;
			bool damage_adjusted_for_difficulty = false;

			total_damage = compute_total_damage(damage_data, damage_effect_definition, damage_definition, object_index, &damage_adjusted_for_difficulty);

			long affected_target_index;

			if (global_get_material(damage_data->global_material_type))
			{
				real material_adjustment = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage,
					global_get_material(damage_data->global_material_type)->general_armor,
					global_get_material(damage_data->global_material_type)->specific_armor);
				total_damage *= material_adjustment;
			}

			if (total_damage > 0.0f)
			{
				real total_weight = 0.0f;
				real maximum_body_vitality = object_get_maximum_body_vitality(object_index, damage_adjusted_for_difficulty);
				real one_over_maximum_body_vitality = maximum_body_vitality > 0.0f ? 1.0f / maximum_body_vitality : 0.0f;
				real relative_total_damage = total_damage * one_over_maximum_body_vitality;

				for (affected_target_index = 0; affected_target_index < affected_target_count; affected_target_index++)
				{
					total_weight += affected_target_weights[affected_target_index];
				}

				for (affected_target_index = 0; affected_target_index < affected_target_count; affected_target_index++)
				{
					s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, affected_targets[affected_target_index], s_model_target);
					real relative_target_damage = 0.0f;

					if (total_weight > _real_epsilon)
					{
						relative_target_damage = affected_target_weights[affected_target_index] / total_weight * relative_total_damage;
					}

					if (target->damage_section_index >= 0 && target->damage_section_index < damage_info->damage_sections.count)
					{
						s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, target->damage_section_index, s_model_damage_section);
						match_assert(THIS_FILE, 2450, damage_section->vitality>0.0f);
						real section_relative_damage = relative_target_damage / damage_section->vitality;

						damage_section_respond_to_damage(damage_info, object_index, &damage_data->damage_owner, target->damage_section_index, section_relative_damage, response_data);
						if (debug_damage_this_event && debug_damage_verbose)
						{
							error(_error_silent, "object %s target %s gets %f AOE damage",
								tag_name_strip_path(tag_get_name(object->definition_index)),
								string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&model_definition->targets, affected_targets[affected_target_index], s_model_target)->marker_name),
								relative_target_damage);
						}
					}
				}
			}
		}
	}

	{
		long child_object_index = object->object.first_child_object_index;
		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);
			if (child_object->object.flags.test(_object_created_with_parent_bit) && !child_object->object.damage_flags.test(_object_cannot_take_damage_bit))
			{
				s_damage_response_data child_response_data;
				s_damage_aftermath_result_data result_data;

				csmemset(&child_response_data, 0, sizeof(child_response_data));
				area_of_effect_cause_damage_to_object_targets(damage_data, attributable_damage, child_object_index, &child_response_data);
				object_compute_damage_aftermath(child_object_index, damage_data, &child_response_data, &result_data);
				if (game_is_predicted())
				{
					SET_BIT(result_data.flags, _object_damage_aftermath_body_depleted_bit, false);
				}
				object_apply_damage_aftermath(child_object_index, &result_data);
				if (TEST_BIT(child_response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit) && !game_is_predicted())
				{
					object_delete(child_object_index);
				}
			}
			child_object_index = child_object->object.next_object_index;
		}
	}
}

static void object_set_damage_taking_internal(long object_list_index, bool can_take_damage)
{
	if (object_list_index != NONE)
	{
		long reference_index;
		for (long object_index = object_list_get_first(object_list_index, &reference_index);
			object_index != NONE;
			object_index = object_list_get_next(object_list_index, &reference_index))
		{
			object_datum *object = object_get(object_index);
			object->object.damage_flags.set(_object_cannot_take_damage_bit, !can_take_damage);

			long child_object_index = object->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);
				if (child_object->object.flags.test(_object_created_with_parent_bit))
				{
					child_object->object.damage_flags.set(_object_cannot_take_damage_bit, !can_take_damage);
				}
				child_object_index = child_object->object.next_object_index;
			}
		}
	}
}

void object_can_take_damage(long object_list_index)
{
	object_set_damage_taking_internal(object_list_index, true);
}

void object_cannot_take_damage(long object_list_index)
{
	object_set_damage_taking_internal(object_list_index, false);
}

void object_set_ranged_attack_inhibited(long object_index, bool inhibited)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object->object.inhibited_flags.set(_object_ranged_attack_inhibited_bit, inhibited);
	}
}

void object_set_melee_attack_inhibited(long object_index, bool inhibited)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object->object.inhibited_flags.set(_object_melee_attack_inhibited_bit, inhibited);
	}
}

short object_model_targets_destroyed(long object_index, string_id model_target_name_id)
{
	short destroyed_count = 0;
	long current_object_index = object_index;
	bool found = false;

	while (current_object_index != NONE)
	{
		object_datum *object = (object_datum *)object_try_and_get_and_verify_type(current_object_index, _object_mask_all);
		if (object && (object_index == current_object_index || object->object.flags.test(_object_created_with_parent_bit)))
		{
			object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			match_assert(THIS_FILE, 2624, definition);
			if (definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
				long target_count = model_definition->targets.count;
				long target_index;

				for (target_index = 0; target_index < target_count; target_index++)
				{
					s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, target_index, s_model_target);
					if (target->marker_name == model_target_name_id)
					{
						object_marker marker;
						long found_marker_count = object_get_markers_by_string_id(current_object_index, target->marker_name, &marker, 1);

						found = true;
						if (found_marker_count == 0)
						{
							destroyed_count++;
						}
					}
				}
			}
		}

		if (current_object_index == NONE)
		{
		}
		else if (current_object_index == object_index)
		{
			match_assert(THIS_FILE, 2657, object);
			current_object_index = object->object.first_child_object_index;
		}
		else
		{
			match_assert(THIS_FILE, 2662, object);
			current_object_index = object->object.next_object_index;
		}
	}

	if (!found)
	{
		error(_error_silent, "object_model_target_destroyed: could not find model target [%s]!", string_id_get_string_const(model_target_name_id));
	}

	return destroyed_count;
}

bool object_model_target_destroyed(long object_index, string_id model_target_name_id)
{
	return object_model_targets_destroyed(object_index, model_target_name_id) > 0;
}

void object_damage_damage_section(long object_index, string_id damage_section_string_id, real damage)
{
	if (object_index != NONE)
	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);
		if (damage_info)
		{
			if (damage_section_string_id != _string_id_empty_string && damage_section_string_id != _string_id_invalid)
			{
				long damage_section_index;
				for (damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
				{
					s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
					if (damage_section->name == damage_section_string_id)
					{
						break;
					}
				}

				if (damage_section_index != damage_info->damage_sections.count)
				{
					s_damage_response_data response_data;

					csmemset(&response_data, 0, sizeof(response_data));
					damage_section_respond_to_damage(damage_info, object_index, global_damage_owner_unknown, damage_section_index, damage, &response_data);
					if (response_data.destroyed_constraints || response_data.loosened_constraints)
					{
						object_damage_constraints(object_index, response_data.destroyed_constraints, response_data.loosened_constraints);
					}
					if (TEST_BIT(response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit))
					{
						object_destroy(object_index);
					}
				}
				else
				{
					error(_error_silent, "object_damage_damage_section: damage section name %s not found", string_id_get_string_const(damage_section_string_id));
				}
			}
			else
			{
				error(_error_silent, "object_damage_damage_section: damage section name %s invalid", string_id_get_string_const(damage_section_string_id));
			}
		}
		else
		{
			error(_error_silent, "object_damage_damage_section: object [%s] has no damage info!", object_describe(object_index));
		}
	}
	else
	{
		error(_error_silent, "object_damage_damage_section: object not found!");
	}
}

c_global_material_type object_get_material(long object_index, long collision_material_index)
{
	c_global_material_type global_material_type = k_global_material_type_invalid;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 2767, object_definition);
		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model_definition->materials, collision_material_index, s_model_material);
			global_material_type = material->runtime_material_type;
		}
	}

	return global_material_type;
}

static bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer)
{
	bool awake = false;

	match_assert(THIS_FILE, 2792, current_damage);
	match_assert(THIS_FILE, 2793, recent_damage);
	match_assert(THIS_FILE, 2794, decay_timer);
	match_assert(THIS_FILE, 2796, *decay_timer==NONE || *decay_timer>=0);
	match_assert(THIS_FILE, 2797, *current_damage>=0.0f);
	match_assert(THIS_FILE, 2798, *recent_damage>=0.0f);

	if (*decay_timer != NONE)
	{
		real current_delay_time = k_current_damage_decay_delay_default;
		real current_decay_time = k_current_damage_decay_time_default;
		real recent_delay_time = k_recent_damage_decay_delay_default;
		real recent_decay_time = k_recent_damage_decay_time_default;

#ifndef TAG_BUILD
		if (ai_vitality_properties)
		{
			current_delay_time = ai_vitality_properties->current_damage_decay_delay;
			current_decay_time = ai_vitality_properties->current_damage_decay_time;
			recent_delay_time = ai_vitality_properties->recent_damage_decay_delay;
			recent_decay_time = ai_vitality_properties->recent_damage_decay_time;
		}
#endif

		*decay_timer = MIN(*decay_timer + 1, CHAR_MAX);

		if (*current_damage > 0.0f && *decay_timer >= game_seconds_to_ticks_round(current_delay_time))
		{
			if (current_decay_time > _real_epsilon)
			{
				*current_damage -= 1.0f / (game_tick_rate() * current_decay_time);
				*current_damage = MAX(0.0f, *current_damage);
			}
			else
			{
				*current_damage = 0.0f;
			}
		}

		if (*recent_damage > 0.0f && *decay_timer >= game_seconds_to_ticks_round(recent_delay_time))
		{
			if (recent_decay_time > _real_epsilon)
			{
				*recent_damage -= 1.0f / (game_tick_rate() * recent_decay_time);
				*recent_damage = MAX(0.0f, *recent_damage);
			}
			else
			{
				*recent_damage = 0.0f;
			}
		}

		if (depleted)
		{
			*current_damage = 0.0f;
		}

		if (*current_damage == 0.0f && *recent_damage == 0.0f)
		{
			*decay_timer = NONE;
		}

		awake = true;
	}

	return awake;
}

static void object_damage_body(long object_index, damage_definition const *damage_definition, s_damage_data *damage_data, s_damage_response_data *response_data)
{
	s_model_damage_info const *damage_info = response_data->damage_info;
	object_datum *object = object_get(object_index);
	real body_damage = compute_adjusted_body_damage(object_index, damage_definition, damage_data, response_data);

	match_assert(THIS_FILE, 2872, !game_is_predicted());
	match_assert(THIS_FILE, 2875, damage_info!=NULL);

	if (body_damage > 0.0f)
	{
		bool body_unadjusted_by_difficulty = damage_definition->category == _damage_category_falling;
		real maximum_body_vitality = object_get_maximum_body_vitality(object_index, body_unadjusted_by_difficulty);
		real one_over_maximum_body_vitality = maximum_body_vitality > 0.0f ? 1.0f / maximum_body_vitality : 0.0f;

		if (body_damage > 0.0f &&
			material_is_headshotable(damage_info, response_data->model_material) &&
			TEST_BIT(damage_definition->flags, _damage_can_cause_headshots_bit))
		{
			if (game_is_campaign() &&
				object->object.object_identifier.get_type() == _object_type_biped &&
				unit_get(object_index)->unit.player_index != NONE)
			{
				/* players survive headshots in the campaign */
			}
			else
			{
				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "headshot, instant death");
				}
				s_damage_reporting_info temp_reporting_info;
				temp_reporting_info.info = damage_data->damage_reporting_info;
				temp_reporting_info.modifier = _damage_reporting_modifier_headshot;
				damage_data->damage_reporting_info = temp_reporting_info.info;
				object->object.body_vitality = 0.0f;
				response_data->being_damaged_flags |= FLAG(_object_being_damaged_killed_instantly_bit);
				response_data->being_damaged_flags |= FLAG(_object_being_damaged_headshot_bit);
				response_data->being_damaged_flags |= FLAG(_object_being_damaged_force_hard_ping_bit);
			}
		}

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "body takes %.1f damage, now at %.3f of max", body_damage, object->object.body_vitality);
		}

		if (TEST_BIT(global_damage_control_flags, _damage_control_damage_sections_bit))
		{
			body_damage = apply_body_damage_to_damage_section(damage_info, response_data->model_material, object_index, &damage_data->damage_owner, body_damage, one_over_maximum_body_vitality, response_data);
		}

		{
			real normalized_damage = body_damage * one_over_maximum_body_vitality;
			object->object.body_vitality -= normalized_damage;
			if ((TEST_BIT(damage_info->flags, _damage_info_cannot_die_from_damage_bit) || object->object.damage_flags.test(_object_cannot_die_from_damage_bit)) &&
				object->object.body_vitality < _real_epsilon)
			{
				object->object.body_vitality = _real_epsilon;
			}
			simulation_action_object_update(object_index, FLAG(_simulation_object_update_body_vitality_bit));
			response_data->body_damage = normalized_damage;
		}
	}

	if (!TEST_BIT(damage_data->flags, _damage_bypass_cheats_bit))
	{
		if (cheat.valhalla)
		{
			if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
			{
				object->object.body_vitality = 1.0f;
			}
		}
		else if (cheat.deathless_player && object->object.body_vitality < 0.0f && object_is_or_contains_player(object_index))
		{
			object->object.body_vitality = 0.0f;
		}
	}

	{
		real actual_body_vitality = object_get_actual_body_vitality(object_index, false);
		if (actual_body_vitality <= 0.0f)
		{
			if (object_is_vehicle_occupied_by_object_or_player(object_index, false, false))
			{
				object->object.damage_flags.set(_object_hanging_on_to_life_bit, true);
			}
			else if (!object->object.damage_flags.test(_object_dead_bit))
			{
				bool special_death = TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit);
				object_deplete_body(object_index, &damage_data->damage_owner, true, special_death);
				response_data->being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit);
			}
		}
	}

	if (response_data->damage_info->minimum_body_stun_damage < body_damage)
	{
		real body_stun_time = response_data->damage_info->body_stun_time;

#ifndef TAG_BUILD
		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.actor_index != NONE)
			{
				actor_datum *actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
				character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);
				if (vitality_properties)
				{
					body_stun_time = vitality_properties->body_stun_time;
				}
			}
		}
#endif
		object->object.body_stun_ticks = (short)game_seconds_to_ticks_round(body_stun_time);
	}

	if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit) && object->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_definition *biped_definition = (::biped_definition *)tag_get(BIPED_DEFINITION_TAG, object->definition_index);
		if (biped_definition->biped.area_damage_effect.index != NONE &&
			((!object->object.damage_flags.test(_object_dead_bit) && body_damage > 10.0f) ||
			TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_body_depleted_bit) ||
			TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_killed_instantly_bit)))
		{
			damage_effect_new_on_object(biped_definition->biped.area_damage_effect.index, object_index, &damage_data->damage_owner);
		}
	}

	response_data->available_damage -= body_damage;
}

static real compute_adjusted_body_damage(long object_index, damage_definition const *damage_definition, s_damage_data const *damage_data, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	real body_damage = response_data->available_damage;

	if (object->object.damage_flags.test(_object_cannot_take_damage_bit))
	{
		body_damage = 0.0f;
	}

	if (TEST_BIT(response_data->damage_info->flags, _damage_info_only_hurt_by_explosives_bit) && !TEST_BIT(damage_definition->flags, _damage_detonates_explosives_bit))
	{
		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "object is only hurt by explosives");
		}
		body_damage = 0.0f;
	}

	if (global_get_material(damage_data->global_material_type))
	{
		real material_adjustment = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage,
			global_get_material(damage_data->global_material_type)->general_armor,
			global_get_material(damage_data->global_material_type)->specific_armor);
		body_damage *= material_adjustment;
	}

	return body_damage;
}

static void object_damage_shield(long object_index, damage_definition const *damage_definition, s_damage_data const *damage_data, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	real total_damage = response_data->available_damage;
	real shield_damage = MAX(total_damage, 0.0f);
	real initial_shield_vitality;
	real normalized_shield_damage = 0.0f;

	object->object.shield_vitality = MAX(object->object.shield_vitality, 0.0f);
	initial_shield_vitality = object->object.shield_vitality;
	if (object->object.shield_vitality == 0.0f)
	{
		shield_damage = 0.0f;
	}

	if (object->object.damage_flags.test(_object_shield_over_charging_bit))
	{
		shield_damage = total_damage;
		total_damage = 0.0f;
		goto done;
	}

	if (object->object.damage_flags.test(_object_cannot_take_damage_bit))
	{
		shield_damage = 0.0f;
		goto done;
	}

	{
		bool shield_unadjusted_by_difficulty = damage_definition->category == _damage_category_falling;
		real maximum_shield_vitality = object_get_maximum_shield_vitality(object_index, shield_unadjusted_by_difficulty);
		real one_over_maximum_shield_vitality = maximum_shield_vitality > 0.0f ? 1.0f / maximum_shield_vitality : 0.0f;
		s_global_material_definition *shield_material = global_get_material(response_data->damage_info->runtime_global_shield_material_type);
		real shield_damage_multiplier = 1.0f;

		if (!damage_data->area_of_effect_emp)
		{
			total_damage -= shield_damage;
		}

		if (shield_damage > 0.0f && shield_material)
		{
			real shield_material_scale = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage, shield_material->general_armor, shield_material->specific_armor);
			shield_damage_multiplier *= shield_material_scale;
			if (debug_damage)
			{
				console_printf("shield types: \"%s\" \"%s\" scale %0.2f",
					string_id_get_string_const(shield_material->general_armor),
					string_id_get_string_const(shield_material->specific_armor),
					shield_material_scale);
			}
		}

		shield_damage *= shield_damage_multiplier;
		normalized_shield_damage = shield_damage * one_over_maximum_shield_vitality;
		response_data->shield_damage = normalized_shield_damage;
		object->object.shield_vitality -= normalized_shield_damage;

		if (object->object.shield_vitality > 0.0f && damage_definition->side_effect == _damage_side_effect_emp && damage_data->area_of_effect_emp)
		{
			object->object.shield_vitality = 0.0f;
		}

		if (object->object.shield_vitality <= 0.0f)
		{
			if (object->object.shield_vitality < 0.0f)
			{
				real spillover_damage = (-object->object.shield_vitality) * maximum_shield_vitality;
				if (spillover_damage > 0.0f && shield_damage_multiplier > _real_epsilon)
				{
					total_damage += spillover_damage * (1.0f / shield_damage_multiplier);
				}
				object->object.shield_vitality = 0.0f;
			}

			if (!object->object.damage_flags.test(_object_shield_depleted_bit))
			{
				object_deplete_shield(object_index);
				response_data->being_damaged_flags |= FLAG(_object_being_damaged_shield_depleted_bit);
			}
		}

		if (!object->object.damage_flags.test(_object_passed_shield_damage_threshold_bit) &&
			response_data->damage_info->shield_damaged_effect_threshold > object->object.shield_vitality)
		{
			damage_effect_new_on_object(response_data->damage_info->shield_damaged_effect.index, object_index, &damage_data->damage_owner);
			object->object.damage_flags.set(_object_passed_shield_damage_threshold_bit, true);
		}

		if (response_data->damage_info->minimum_shield_stun_damage < shield_damage ||
			(object->object.shield_vitality == 0.0f && total_damage > _real_epsilon) ||
			(damage_definition->side_effect == _damage_side_effect_emp && damage_data->area_of_effect_emp))
		{
			real shield_stun_time = response_data->damage_info->shield_stun_time;

#ifndef TAG_BUILD
			if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
			{
				unit_datum *unit = (unit_datum *)object;
				if (unit->unit.actor_index != NONE)
				{
					actor_datum *actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
					character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);
					if (vitality_properties)
					{
						shield_stun_time = vitality_properties->shield_stun_time;
					}
				}
			}
#endif

			if (object->object.shield_stun_ticks != SHORT_MAX)
			{
				object->object.shield_stun_ticks = (short)game_seconds_to_ticks_round(shield_stun_time);
			}
		}
	}
done:
	simulation_action_object_update(object_index, FLAG(_simulation_object_update_shield_vitality_bit));
	response_data->available_damage = total_damage;
}

static void object_compute_damage_aftermath(long object_index, s_damage_data const *damage_data, s_damage_response_data const *response_data, s_damage_aftermath_result_data *result_data)
{
	object_datum const *object = object_get(object_index);

	profile_enter(object_compute_damage_aftermath_section);

	result_data->flags = 0;
	result_data->damage_definition_index = damage_data->definition_index;
	result_data->body_damage = response_data->body_damage;
	result_data->shield_damage = response_data->shield_damage;
	result_data->epicenter = damage_data->epicenter;
	result_data->damage_owner = damage_data->damage_owner;
	result_data->scale = damage_data->scale * damage_data->multiplier;
	result_data->shake_scale = damage_data->shake_scale;
	result_data->body_part = response_data->body_part;
	result_data->node_index = (short)response_data->node_index;
	result_data->area_of_effect_distance = damage_data->area_of_effect_distance;
	result_data->ping_type = _unit_ping_none;

	if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit))
	{
		result_data->direction = damage_data->aoe_force_direction;
	}
	else
	{
		result_data->direction = damage_data->direction;
	}

	result_data->damage_reporting_info = damage_data->damage_reporting_info;

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_body_depleted_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_body_destroyed_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_object_destroyed_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_shield_depleted_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_shield_depleted_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_no_statistics_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_no_statistics_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_area_of_effect_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_by_friendly_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_damaged_by_friendly_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_silent_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_silent_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_killed_instantly_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_killed_instantly_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_headshot_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_headshot_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_outside_aoe_damage_range_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_outside_aoe_damage_range_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_primary_recipient_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_primary_recipient_bit, true);
	}

	if (response_data->total_damage > 0.0f)
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_any_damage_dealt_bit, true);
	}

	if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_damage_aftermath_compute(object_index, response_data->being_damaged_flags, damage_data, result_data);
	}
	else if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_creature))
	{
		creature_damage_aftermath_compute(object_index, response_data->being_damaged_flags, damage_data, result_data);
	}

	profile_exit(object_compute_damage_aftermath_section);
}

void object_apply_damage_aftermath(long object_index, s_damage_aftermath_result_data const *result_data)
{
	profile_enter(object_apply_damage_aftermath_section);

	object_datum *object = object_get(object_index);
	object_definition const *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 3379, object_definition);

	{
		real applied_body_damage = result_data->body_damage;

		if (TEST_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit))
		{
			applied_body_damage = MAX(applied_body_damage, 1.0f);
		}

		if (applied_body_damage > 0.0001f)
		{
			object->object.recent_body_damage = MIN(object->object.recent_body_damage + applied_body_damage, 1.0f);
			object->object.current_body_damage = MIN(object->object.current_body_damage + applied_body_damage, 1.0f);
			object->object.body_damage_decay_timer = 0;
		}
	}

	if (TEST_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit) && result_data->damage_owner.damage_owner_object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(result_data->damage_owner.damage_owner_object_index);

		if (unit)
		{
			long weapon_index = unit_get_current_primary_weapon(result_data->damage_owner.damage_owner_object_index);

			if (weapon_index != NONE)
			{
				if (damage_reporting_info_get_type(result_data->damage_reporting_info) == _damage_reporting_type_energy_blade)
				{
					weapon_report_kill(weapon_index, object_index);
				}
				else if (unit->unit.player_index != NONE
					&& ice_cream_flavor_available(_ice_cream_flavor_black_eye)
					&& damage_reporting_info_get_type(result_data->damage_reporting_info) == _damage_reporting_type_melee)
				{
					unit->object.shield_vitality += 1.0f;
					if (unit->object.shield_vitality > 3.0f)
					{
						unit->object.shield_vitality = 3.0f;
					}
				}
			}
		}
	}

	{
		real applied_shield_damage = result_data->shield_damage;

		if (object->object.damage_flags.test(_object_shield_damage_scripted_bit))
		{
			applied_shield_damage = 0.0f;
		}
		else if (TEST_BIT(result_data->flags, _object_damage_aftermath_shield_depleted_bit))
		{
			applied_shield_damage = MAX(applied_shield_damage, 1.0f);
		}

		if (applied_shield_damage > 0.0001f)
		{
			object->object.recent_shield_damage = MIN(object->object.recent_shield_damage + applied_shield_damage, 1.0f);
			object->object.current_shield_damage = MIN(object->object.current_shield_damage + applied_shield_damage, 1.0f);
			object->object.shield_damage_decay_timer = 0;
		}
	}

	if (object_definition->object.acceleration_scale > 0.001f && TEST_BIT(result_data->flags, _object_damage_aftermath_primary_recipient_bit))
	{
		s_damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(result_data->damage_definition_index);
		match_assert(THIS_FILE, 3455, damage_effect_definition);
		real acceleration_magnitude;
		real_vector3d acceleration_direction = result_data->direction;

		acceleration_magnitude = object_definition->object.acceleration_scale * damage_effect_definition->damage.instantaneous_acceleration;

		if (TEST_BIT(result_data->flags, _object_damage_aftermath_outside_aoe_damage_range_bit))
		{
			acceleration_magnitude = 0.0f;
		}

		if (acceleration_magnitude > 0.001f)
		{
			e_object_type object_type = object->object.object_identifier.get_type();
			bool accelerate = true;

			if (!TEST_MASK(FLAG(object_type), _object_mask_projectile))
			{
				object->object.owner_player_index = result_data->damage_owner.damage_owner_player_index;
				object->object.owner_object_index = result_data->damage_owner.damage_owner_object_index;
				object->object.owner_team_index = result_data->damage_owner.damage_owner_team_index;
			}

			if (TEST_MASK(FLAG(object_type), _object_mask_unit))
			{
				unit_datum const *unit = (unit_datum const *)object;

				accelerate = !unit->unit.flags.test(_unit_impervious_bit);
			}

			if (accelerate)
			{
				bool detonate_explosives = result_data->scale > 0.5f && TEST_BIT(damage_effect_definition->damage.flags, _damage_detonates_explosives_bit);
				real_vector3d modified_acceleration;
				real_vector3d slightly_modified_acceleration;
				real_vector3d acceleration;

				scale_vector3d(&acceleration_direction, acceleration_magnitude, &acceleration);

				if (ice_cream_flavor_available(_ice_cream_flavor_sputnik))
				{
					acceleration_magnitude *= 3.0f;
				}

				acceleration_direction.k += 0.15f;
				normalize3d(&acceleration_direction);
				scale_vector3d(&acceleration_direction, acceleration_magnitude, &slightly_modified_acceleration);

				acceleration_direction.k += 0.3f;
				normalize3d(&acceleration_direction);
				scale_vector3d(&acceleration_direction, acceleration_magnitude, &modified_acceleration);

				static real const minimum_havok_object_acceleration = 0.3f;

				if (!TEST_MASK(FLAG(object_type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature)
					|| acceleration_magnitude > minimum_havok_object_acceleration)
				{
					switch (object_type)
					{
					case _object_type_vehicle:
					case _object_type_machine:
					case _object_type_crate:
						if (TEST_BIT(result_data->flags, _object_damage_aftermath_area_of_effect_bit))
						{
							object_apply_acceleration(object_index, NONE, &result_data->epicenter, &slightly_modified_acceleration, NULL);
						}
						else
						{
							object_apply_acceleration(object_index, result_data->node_index, &result_data->epicenter, &acceleration, NULL);
						}
						break;

					case _object_type_projectile:
						projectile_accelerate(object_index, &modified_acceleration);
						break;

					case _object_type_weapon:
					case _object_type_equipment:
					case _object_type_garbage:
						item_accelerate(object_index, &modified_acceleration, detonate_explosives);
						break;

					case _object_type_biped:
						biped_accelerate(object_index, &modified_acceleration);
						break;

					case _object_type_creature:
						creature_accelerate(object_index, &modified_acceleration);
						break;
					}
				}
			}
		}
	}

	if (game_is_authoritative() && !TEST_BIT(result_data->flags, _object_damage_aftermath_no_statistics_bit))
	{
		if (game_engine_get_statborg())
		{
			game_engine_get_statborg()->record_damage(
				object_index,
				result_data->shield_damage + result_data->body_damage,
				result_data->damage_owner.damage_owner_player_index,
				result_data->damage_owner.damage_owner_object_index,
				result_data->damage_owner.damage_owner_team_index);
		}

		if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit)
			&& TEST_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit))
		{
			if (game_engine_get_statborg())
			{
				game_engine_get_statborg()->record_kill(
					object_index,
					result_data->damage_owner.damage_owner_player_index,
					result_data->damage_owner.damage_owner_object_index,
					result_data->damage_owner.damage_owner_team_index,
					result_data->damage_reporting_info);
			}

			if (result_data->damage_owner.damage_owner_player_index != NONE && player_try_and_get(result_data->damage_owner.damage_owner_player_index))
			{
				player_training_notify_kill(result_data->damage_owner.damage_owner_player_index, object_index, result_data->damage_reporting_info);
			}
		}
	}

	if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_damage_aftermath_apply(object_index, result_data);
	}
	else if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_creature))
	{
		creature_damage_aftermath_apply(object_index, result_data);
	}

	if (TEST_BIT(result_data->flags, _object_damage_aftermath_object_destroyed_bit))
	{
		object_destroy(object_index);
	}

	simulation_action_damage_aftermath(object_index, result_data);

	profile_exit(object_apply_damage_aftermath_section);
}

static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner)
{
	effect_new_from_object(effect_definition_index, damage_owner, object_index, 0.0f, 0.0f, NULL, NULL);
}

static real compute_total_damage(s_damage_data *damage_data, s_damage_effect_definition *damage_effect_definition, damage_definition *damage_definition, long object_index, bool *damage_adjusted_for_difficulty)
{
	real damage_maximum;
	real total_damage;

	if (damage_definition->damage_lower_bound == damage_definition->damage_upper_bound)
	{
		damage_maximum = damage_definition->damage_lower_bound;
	}
	else
	{
		damage_maximum = _real_random_range(get_random_seed_address(), "damage-amount", THIS_FILE, 3638, damage_definition->damage_lower_bound, damage_definition->damage_upper_bound);
	}

	total_damage = (1.0f - damage_data->scale) * damage_definition->damage_minimum + damage_data->scale * damage_maximum;
	total_damage *= damage_data->multiplier;

	if (debug_damage_this_event && debug_damage_verbose)
	{
		error(_error_silent, "damage min %.1f max (%.1f-%.1f, random=%.1f) scale %.3f mult %.3f= %.1f",
			damage_definition->damage_minimum,
			damage_definition->damage_lower_bound,
			damage_definition->damage_upper_bound,
			damage_maximum,
			damage_data->scale,
			damage_data->multiplier,
			total_damage);
	}

	if (damage_data->damage_owner.damage_owner_object_index != NONE)
	{
		long owner_unit_index = damage_data->damage_owner.damage_owner_object_index;
		unit_datum const *owner_unit = unit_try_and_get(owner_unit_index);

		if (owner_unit)
		{
			if (owner_unit->unit.weapon_control_unit_index != NONE)
			{
				owner_unit_index = owner_unit->unit.weapon_control_unit_index;
				owner_unit = unit_get(owner_unit_index);
			}

			long owner_actor_index = owner_unit->unit.actor_index;

			if (owner_actor_index != NONE && TEST_BIT(global_damage_control_flags, _damage_control_ai_damage_adjust_bit))
			{
#ifndef TAG_BUILD
				ai_adjust_damage(owner_actor_index, damage_data, &total_damage);

#endif
				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "ai adjusted damage to %.1f", total_damage);
				}
			}

			if (game_is_campaign())
			{
				object_datum const *object = object_get(object_index);

				if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
				{
					unit_datum const *unit = unit_get(object_index);

					if (unit->unit.flags.test(_unit_only_takes_damage_from_players_team_bit))
					{
						if (owner_unit->unit.team_index == _campaign_team_player)
						{
						}
						else
						{
							total_damage = 0.0f;
						}
					}
				}
			}
		}
	}

	if (game_engine_running() && TEST_BIT(global_damage_control_flags, _damage_control_game_engine_damage_adjust_bit))
	{
		real multiplier = game_engine_get_damage_multiplier(damage_data->damage_owner.damage_owner_player_index, get_player_index_from_object_or_parents(object_index));

		total_damage *= multiplier;

		if (multiplier == 0.0f)
		{
			damage_data->area_of_effect_emp = false;
		}

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "multiplayer game engine multiplier= %.3f, adjusted damage %.1f", multiplier, total_damage);
		}
	}
	else if (damage_data->damage_owner.damage_owner_team_index != NONE
		&& game_is_campaign()
		&& game_team_is_enemy(damage_data->damage_owner.damage_owner_team_index, _campaign_team_player)
		&& TEST_BIT(global_damage_control_flags, _damage_control_campaign_damage_adjust_bit))
	{
		real multiplier = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

		total_damage *= multiplier;
		*damage_adjusted_for_difficulty = true;

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "difficulty multiplier= %.3f, adjusted damage %.1f", multiplier, total_damage);
		}
	}

	if (cheat.chevy && TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_vehicle))
	{
		total_damage = 0.0f;
	}

	if (cheat.deathless_player && object_is_or_contains_player(object_index))
	{
		total_damage = 0.0f;
	}

	return total_damage;
}

static bool material_is_headshotable(s_model_damage_info const *damage_info, s_model_material const *model_material)
{
	bool headshottable = false;

	if (damage_info && model_material)
	{
		long damage_section_index = model_material->damage_section_index;

		if (damage_section_index >= 0 && damage_section_index < damage_info->damage_sections.count)
		{
			s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

			if (TEST_BIT(damage_section->flags, _damage_section_headshottable_bit))
			{
				headshottable = true;
			}
		}
	}

	return headshottable;
}

static void damage_spawn_effect_from_marker_name(long definition_index, long object_index, s_damage_owner const *damage_owner, string_id marker_name, bool unattached)
{
	if (!unattached)
	{
		effect_new_attached_from_marker_name(definition_index, damage_owner, object_index, NONE, marker_name, 1.0f, 1.0f, NULL, NULL);
	}
	else
	{
		object_marker marker;
		real_vector3d translational_velocity;
		s_effect_vector effect_vectors[3];

		if (marker_name == _string_id_empty_string)
		{
			marker_name = _string_id_root;
		}

		object_get_markers_by_string_id(object_index, marker_name, &marker, 1);
		object_get_velocities(object_index, &translational_velocity, NULL);
		build_gravity_effect_vectors(&marker.matrix.position, effect_vectors);
		effect_vectors[2].name = marker_name;
		effect_vectors[2].position = marker.matrix.position;
		effect_vectors[2].forward = marker.matrix.forward;
		effect_new_unattached_from_markers_ex(definition_index, damage_owner, marker_name, &translational_velocity, NUMBEROF(effect_vectors), effect_vectors, 1.0f, 1.0f, NULL, NULL, _effect_deterministic);
	}
}

static void damage_spawn_damage_effect_from_marker_name(long definition_index, long object_index, s_damage_owner const *damage_owner, string_id marker_name, byte damage_reporting_info)
{
	object_marker marker;
	long found_marker_count = object_get_markers_by_string_id(object_index, marker_name, &marker, 1);

	if (marker_name != _string_id_invalid && marker_name != _string_id_empty_string && found_marker_count == 0)
	{
		error(_error_silent, "### damage effect error: marker <%s> not found", string_id_get_string_const(marker_name));
	}
	else
	{
		s_damage_data damage_data;

		damage_data_new(&damage_data, definition_index);
		damage_data.damage_owner = *damage_owner;
		damage_data.scale = 1.0f;
		damage_data.damage_reporting_info = damage_reporting_info;
		object_get_location(object_index, &damage_data.location);
		damage_data.origin = damage_data.epicenter = marker.matrix.position;
		damage_data.direction = marker.matrix.forward;
		damage_data.damage_creating_object_index = object_index;
		area_of_effect_cause_damage(&damage_data, NONE);
	}
}

static void destroy_child_objects_from_marker_name(long object_index, string_id marker_name)
{
	object_datum const *object = object_get(object_index);
	object_definition const *definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 3930, definition);

	if (definition->object.model.index != NONE)
	{
		s_model_definition const *model = model_definition_get(definition->object.model.index);
		long variant_count = model->variants.count;
		long variant_index;

		for (variant_index = 0; variant_index < variant_count; variant_index++)
		{
			s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
			long variant_object_count = variant->objects.count;
			long variant_object_index;

			for (variant_object_index = 0; variant_object_index < variant_object_count; variant_object_index++)
			{
				s_model_variant_object const *variant_object = TAG_BLOCK_GET_ELEMENT(&variant->objects, variant_object_index, s_model_variant_object);

				if (variant_object->parent_marker_name == marker_name)
				{
					long unlucky_definition_index = variant_object->child_object.index;

					if (unlucky_definition_index != NONE)
					{
						long child_object_index = object->object.first_child_object_index;

						while (child_object_index != NONE)
						{
							object_datum const *child_object = object_get(child_object_index);
							long next_object_index = child_object->object.next_object_index;

							if (child_object->object.flags.test(_object_created_with_parent_bit)
								&& child_object->definition_index == unlucky_definition_index)
							{
								object_destroy(child_object_index);
							}

							child_object_index = next_object_index;
						}
					}
				}
			}
		}
	}
}

static bool damage_section_response_is_valid(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index)
{
	s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
	bool valid = true;

	match_assert(THIS_FILE, 3901, !game_is_predicted());

	{
		long region_count;
		char *region_permutation_indices;
		char *region_render_permutation_indices;
		object_region_information *region_information;

		object_get_region_information(object_index, &region_count, &region_permutation_indices, &region_render_permutation_indices, &region_information);

		if (response->transition_region_swap.runtime_region_index >= 0
			&& response->transition_region_swap.runtime_region_index < region_count
			&& region_information[response->transition_region_swap.runtime_region_index].region_state >= response->transition_region_swap.new_state)
		{
			valid = false;
		}
	}

	return valid;
}

static void damage_section_response_fire(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
	object_damage_section *object_damage_section;

#ifndef TAG_BUILD
	if (!game_is_predicted())
	{
		simulation_action_damage_section_response(object_index, damage_section_index, response_index, _damage_section_response_fire);
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_region_state_bit));
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_constraints_bit));
	}
#endif

	{
		::object_damage_section *object_damage_sections;
		long damage_section_count;

		object_damage_sections = (::object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4009, object)->object.damage_sections, sizeof(::object_damage_section), &damage_section_count);

		match_assert(THIS_FILE, 4011, damage_section_index>=0 && damage_section_index<damage_section_count);
		object_damage_section = &object_damage_sections[damage_section_index];
	}

	match_assert(THIS_FILE, 4016, !TEST_BIT(object_damage_section->response_flags, response_index));
	SET_BIT(object_damage_section->response_flags, response_index, true);

	if (response->transition_region_swap.runtime_region_index != NONE && response->transition_region_swap.new_state != NONE)
	{
		object_set_at_rest(object_index, false);
		object_set_model_state(object_index, response->transition_region_swap.runtime_region_index, response->transition_region_swap.new_state, false);

		if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit)
			&& response->transition_region_swap.new_state >= _model_state_major_damage)
		{
			unit_definition *unit_definition = unit_definition_get(object->definition_index);
			unit_passenger_iterator passenger_iterator;

			unit_passenger_iterator_new(object_index, &passenger_iterator);
			while (unit_passenger_iterator_next(&passenger_iterator))
			{
				if (passenger_iterator.passenger_seat_index != NONE)
				{
					unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4044, unit_definition)->unit.seats, passenger_iterator.passenger_seat_index, unit_seat);

					if (seat->flags.test(_unit_seat_invisible_under_major_damage_bit)
						&& seat->invisible_seat_runtime_region_index == response->transition_region_swap.runtime_region_index)
					{
						object_set_hidden(passenger_iterator.passenger_unit_index, false);
					}
				}
			}
		}
	}

	if (response->transition_effect.index != NONE)
	{
		damage_spawn_effect_from_marker_name(
			response->transition_effect.index,
			object_index,
			damage_owner,
			response->transition_effect_marker_name,
			TEST_BIT(response->response_flags, _damage_response_force_unattached_effects_bit));
	}

	if (!game_is_predicted() && response->transition_damage_effect.index != NONE)
	{
		damage_spawn_damage_effect_from_marker_name(
			response->transition_damage_effect.index,
			object_index,
			damage_owner,
			response->transition_damage_effect_marker_name,
			damage_reporting_info_build(damage_info->response_damage_reporting_type, _damage_reporting_modifier_none));
	}

	/* nothing is left of what this did */
	if (response->response_delay_seconds > 0.0f)
	{
	}

	if (TEST_BIT(response->response_flags, _damage_response_inhibits_melee_attack_bit))
	{
		object->object.inhibited_flags.set(_object_melee_attack_inhibited_bit, true);
	}

	if (TEST_BIT(response->response_flags, _damage_response_inhibits_ranged_attack_bit))
	{
		object->object.inhibited_flags.set(_object_ranged_attack_inhibited_bit, true);
	}

	if (TEST_BIT(response->response_flags, _damage_response_inhibits_walking_bit))
	{
		object->object.inhibited_flags.set(_object_walking_inhibited_bit, true);
	}

	if (TEST_BIT(response->response_flags, _damage_response_forces_drop_weapon_bit))
	{
		object->object.inhibited_flags.set(_object_hold_weapon_inhibited_bit, true);
	}

	if (TEST_BIT(response->response_flags, _damage_response_triggers_special_death_bit))
	{
		SET_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit, true);
	}

	if (TEST_BIT(response->response_flags, _damage_response_destroys_weapon_primary_trigger_bit)
		|| TEST_BIT(response->response_flags, _damage_response_destroys_weapon_secondary_trigger_bit))
	{
		long trigger_index = TEST_BIT(response->response_flags, _damage_response_destroys_weapon_primary_trigger_bit) ? 0 : 1;

		if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_unit))
		{
			long current_weapon_index = unit_get_current_primary_weapon(object_index);

			if (current_weapon_index != NONE)
			{
				weapon_destroy_barrel(current_weapon_index, trigger_index);
			}
		}
		else if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_weapon))
		{
			weapon_destroy_barrel(object_index, trigger_index);
		}
	}

	if (TEST_BIT(response->response_flags, _damage_response_damages_weapon_primary_trigger_bit)
		|| TEST_BIT(response->response_flags, _damage_response_damages_weapon_secondary_trigger_bit))
	{
		long trigger_index = TEST_BIT(response->response_flags, _damage_response_damages_weapon_primary_trigger_bit) ? 0 : 1;

		if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_unit))
		{
			long current_weapon_index = unit_get_current_primary_weapon(object_index);

			if (current_weapon_index != NONE)
			{
				weapon_damage_barrel(current_weapon_index, trigger_index);
			}
		}
		else if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_weapon))
		{
			weapon_damage_barrel(object_index, trigger_index);
		}
	}

	if (TEST_BIT(response->response_flags, _damage_response_causes_detonation_bit))
	{
		if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_item))
		{
			item_detonate(object_index);
		}
		else if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_projectile))
		{
			projectile_detonate_external(object_index);
		}
	}

	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_vehicle))
	{
		vehicle_datum *vehicle = vehicle_get(object_index);

		if (TEST_BIT(response->response_flags, _damage_response_light_damage_left_turn_bit))
		{
			SET_BIT(vehicle->vehicle.damage_flags, _vehicle_light_damage_left_turn_bit, true);
		}

		if (TEST_BIT(response->response_flags, _damage_response_major_damage_left_turn_bit))
		{
			SET_BIT(vehicle->vehicle.damage_flags, _vehicle_major_damage_left_turn_bit, true);
		}

		if (TEST_BIT(response->response_flags, _damage_response_light_damage_right_turn_bit))
		{
			SET_BIT(vehicle->vehicle.damage_flags, _vehicle_light_damage_right_turn_bit, true);
		}

		if (TEST_BIT(response->response_flags, _damage_response_major_damage_right_turn_bit))
		{
			SET_BIT(vehicle->vehicle.damage_flags, _vehicle_major_damage_right_turn_bit, true);
		}

		if (TEST_BIT(response->response_flags, _damage_response_light_damage_engine_bit))
		{
			SET_BIT(vehicle->vehicle.damage_flags, _vehicle_light_damage_engine_bit, true);
		}

		if (TEST_BIT(response->response_flags, _damage_response_major_damage_engine_bit))
		{
			SET_BIT(vehicle->vehicle.damage_flags, _vehicle_major_damage_engine_bit, true);
		}
	}

	if (TEST_BIT(response->response_flags, _damage_response_forces_object_to_die_bit))
	{
		if (!object_is_vehicle_occupied_by_object_or_player(object_index, false, false))
		{
			object->object.body_vitality = 0.0f;
			object_deplete_body(object_index, damage_owner, true, false);
			response_data->being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit);
		}
	}
	else if (TEST_BIT(response->response_flags, _damage_response_forces_object_to_die_no_player_solo_bit))
	{
		if (game_is_campaign() && object_is_vehicle_occupied_by_object_or_player(object_index, true, false))
		{
			/* a player is inside */
		}
		else
		{
			object->object.body_vitality = 0.0f;
			object_deplete_body(object_index, damage_owner, true, false);
			response_data->being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit);
		}
	}

	if (TEST_BIT(response->response_flags, _damage_response_destroys_object_bit))
	{
		if (game_is_predicted())
		{
			object_set_hidden(object_index, true);
		}
		else
		{
			response_data->being_damaged_flags |= FLAG(_object_being_damaged_body_destroyed_bit);
		}
	}

	if (TEST_BIT(response->response_flags, _damage_response_variant_objects_die_bit))
	{
		long child_object_index = object->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum const *child_object = object_get(child_object_index);

			if (child_object->object.flags.test(_object_created_with_parent_bit))
			{
				object_deplete_body(child_object_index, damage_owner, true, false);
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	if (response->constraint_name_or_group_name != _string_id_empty_string && response->constraint_name_or_group_name != _string_id_invalid)
	{
		long constraint_to_damage_index = NONE;

		for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
		{
			s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

			if (constraint_info->constraint_name == response->constraint_name_or_group_name)
			{
				constraint_to_damage_index = constraint_index;
				break;
			}
		}

		if (constraint_to_damage_index != NONE)
		{
			switch (response->constraint_damage_type)
			{
			case _damage_response_constraint_damage_type_none:
				break;

			case _damage_response_constraint_damage_type_destroy_one:
			case _damage_response_constraint_damage_type_destroy_all:
				SET_BIT(response_data->destroyed_constraints, constraint_to_damage_index, true);
				break;

			case _damage_response_constraint_damage_type_loosen_one:
			case _damage_response_constraint_damage_type_loosen_all:
				SET_BIT(response_data->loosened_constraints, constraint_to_damage_index, true);
				break;

			default:
				match_unreachable(THIS_FILE, 4290);
				break;
			}
		}
		else
		{
			switch (response->constraint_damage_type)
			{
			case _damage_response_constraint_damage_type_none:
				break;

			case _damage_response_constraint_damage_type_destroy_all:
				damage_section_damage_all_constraints(damage_info, response, object->object.destroyed_constraints, &response_data->destroyed_constraints);
				break;

			case _damage_response_constraint_damage_type_loosen_all:
				damage_section_damage_all_constraints(damage_info, response, object->object.loosened_constraints, &response_data->loosened_constraints);
				break;

			case _damage_response_constraint_damage_type_destroy_one:
				damage_section_damage_one_constraint(damage_info, response, object->object.destroyed_constraints, &response_data->destroyed_constraints);
				break;

			case _damage_response_constraint_damage_type_loosen_one:
				damage_section_damage_one_constraint(damage_info, response, object->object.loosened_constraints, &response_data->loosened_constraints);
				break;

			default:
				match_unreachable(THIS_FILE, 4318);
				break;
			}
		}
	}

	if (response->ejecting_seat_name != _string_id_empty_string && response->ejecting_seat_name != _string_id_invalid
		&& TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_datum const *unit = (unit_datum const *)object;
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		long ejecting_seat_index;

		for (ejecting_seat_index = 0; ejecting_seat_index < unit_definition->unit.seats.count; ejecting_seat_index++)
		{
			unit_seat const *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4335, unit_definition)->unit.seats, ejecting_seat_index, unit_seat);

			if (seat_definition->label == response->ejecting_seat_name)
			{
				break;
			}
		}

		if (ejecting_seat_index != unit_definition->unit.seats.count)
		{
			unit_passenger_iterator passenger_iterator;

			unit_passenger_iterator_new(object_index, &passenger_iterator);
			while (unit_passenger_iterator_next(&passenger_iterator))
			{
				if (passenger_iterator.passenger_seat_index == ejecting_seat_index)
				{
					unit_action_submit(passenger_iterator.passenger_unit_index, _unit_action_vehicle_exit_immediate);
				}
			}
		}
		else
		{
			error(_error_silent, "damage tried to eject from seat %s, no seat exists!", string_id_get_string_const(response->ejecting_seat_name));
		}
	}

	if (response->destroyed_child_object_marker_name != _string_id_invalid && response->destroyed_child_object_marker_name != _string_id_empty_string)
	{
		destroy_child_objects_from_marker_name(object_index, response->destroyed_child_object_marker_name);
	}
}

static void damage_section_damage_one_constraint(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, word object_constraint_damage_flags, word *damage_response_constraint_damage_flags)
{
	real total_scale = 0.0f;

	match_assert(THIS_FILE, 4382, damage_info!=NULL);
	match_assert(THIS_FILE, 4383, response!=NULL);
	match_assert(THIS_FILE, 4384, damage_response_constraint_damage_flags!=NULL);

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (!TEST_BIT(object_constraint_damage_flags, constraint_index)
			&& constraint_info->constraint_group_name == response->constraint_name_or_group_name)
		{
			total_scale += constraint_info->group_probability_scale;
		}
	}

	real cutoff = (_real_random_range(get_random_seed_address(), "constraint breakage", THIS_FILE, 4398, 0.0f, total_scale));
	real running_total = 0.0f;

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (!TEST_BIT(object_constraint_damage_flags, constraint_index)
			&& constraint_info->constraint_group_name == response->constraint_name_or_group_name)
		{
			running_total += constraint_info->group_probability_scale;

			if (running_total >= cutoff)
			{
				SET_BIT(*damage_response_constraint_damage_flags, constraint_index, true);
				break;
			}
		}
	}
}

static void damage_section_damage_all_constraints(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, word object_constraint_damage_flags, word *damage_response_constraint_damage_flags)
{
	match_assert(THIS_FILE, 4429, damage_info!=NULL);
	match_assert(THIS_FILE, 4430, response!=NULL);
	match_assert(THIS_FILE, 4431, damage_response_constraint_damage_flags!=NULL);

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (constraint_info->constraint_group_name == response->constraint_name_or_group_name
			&& !TEST_BIT(object_constraint_damage_flags, constraint_index))
		{
			SET_BIT(*damage_response_constraint_damage_flags, constraint_index, true);
		}
	}
}

static void damage_section_respond_to_damage(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, real section_relative_damage, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	object_damage_section *object_damage_section;
	real cutoff_delta;
	real transition_relative_damage;
	long response_index;
	bool cutoff_is_death = false;

	match_assert(THIS_FILE, 4463, !game_is_predicted());

	{
		::object_damage_section *object_damage_sections;
		long damage_section_count;

		object_damage_sections = (::object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4470, object)->object.damage_sections, sizeof(::object_damage_section), &damage_section_count);

		if (damage_section_index < 0 || damage_section_index >= damage_section_count)
		{
			error(_error_silent, "invalid damage section index %d on model %s", damage_section_index, tag_name_strip_path(tag_get_name(object->definition_index)));
			return;
		}

		object_damage_section = &object_damage_sections[damage_section_index];
	}

	{
		real const k_minimum_cutoff_delta = 1.0f / UNSIGNED_CHAR_MAX;
		real previous_cutoff = 1.0f;
		real next_cutoff = 0.0f;

		for (response_index = 0; response_index < damage_section->instantaneous_health_responses.count; response_index++)
		{
			s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);

			if (!TEST_BIT(object_damage_section->response_flags, response_index))
			{
				next_cutoff = response->damage_threshold;
				break;
			}
			else
			{
				previous_cutoff = response->damage_threshold;
			}
		}

		cutoff_is_death = next_cutoff == 0.0f;
		cutoff_delta = MAX(previous_cutoff - next_cutoff, k_minimum_cutoff_delta);
		transition_relative_damage = section_relative_damage / cutoff_delta;
	}

	if (debug_damage_this_event && debug_damage_verbose)
	{
		error(_error_silent, "damage section \"%s\" recieves %f damage", string_id_get_string_const(damage_section->name), section_relative_damage);
	}

	if (transition_relative_damage > 0.0f)
	{
		long new_section_damage = (long)(object_damage_section->current_damage + UNSIGNED_CHAR_MAX * transition_relative_damage);

		object_damage_section->current_damage = (byte)PIN(new_section_damage, 0, UNSIGNED_CHAR_MAX);
		object_damage_section->damage_section_recharge_ticks = (short)game_seconds_to_ticks_round(damage_section->stun_time);
	}

	if (debug_damage_this_event && debug_damage_verbose)
	{
		error(_error_silent, "damage section \"%s\" damage level now %f", string_id_get_string_const(damage_section->name), (real)object_damage_section->current_damage / UNSIGNED_CHAR_MAX);
	}

	if (object_damage_section->current_damage == UNSIGNED_CHAR_MAX)
	{
		bool cuttoff_found = false;
		real cutoff = 0.0f;

		object_damage_section->current_damage = 0;

		for (response_index = 0; response_index < damage_section->instantaneous_health_responses.count; response_index++)
		{
			if (!TEST_BIT(object_damage_section->response_flags, response_index))
			{
				s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
				bool fire = false;
				bool false_fire = false;

				if (!cuttoff_found)
				{
					cuttoff_found = true;
					cutoff = response->damage_threshold;
					fire = true;
				}
				else if (response->damage_threshold == cutoff)
				{
					fire = true;
				}
				else
				{
					break;
				}

				if (cutoff_is_death
					&& TEST_BIT(damage_section->flags, _damage_section_cannot_die_with_riders_bit)
					&& object_is_vehicle_occupied_by_object_or_player(object_index, false, false))
				{
					fire = false;
				}

				if (!damage_section_response_is_valid(damage_info, object_index, damage_owner, damage_section_index, response_index))
				{
					fire = false;
					false_fire = true;
				}

				if (section_relative_damage > response->total_damage_threshold)
				{
					if (TEST_BIT(response->response_flags, _damage_response_fire_only_under_threshold_bit))
					{
						fire = false;
						false_fire = true;
					}
				}
				else if (!TEST_BIT(response->response_flags, _damage_response_fire_only_under_threshold_bit))
				{
					fire = false;
					false_fire = true;
				}

				if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit))
				{
					if (TEST_BIT(response->response_flags, _damage_response_fires_on_non_special_death_bit))
					{
						fire = false;
						false_fire = true;
					}
				}
				else if (TEST_BIT(response->response_flags, _damage_response_fires_on_special_death_bit))
				{
					fire = false;
					false_fire = true;
				}

				if (response->skip_fraction != 0.0f
					&& _real_random(get_random_seed_address(), "damage response skip fraction", THIS_FILE, 4633) < response->skip_fraction)
				{
					fire = false;
					false_fire = true;
				}

				if (fire)
				{
					if (response->response_delay_seconds > 0.0f)
					{
						if (object_damage_section->timed_response_timer != 0 && object_damage_section->timed_response_index != response_index)
						{
							damage_section_response_fire(damage_info, object_index, damage_owner, damage_section_index, object_damage_section->timed_response_index, response_data);
						}

						object_damage_section->timed_response_index = response_index;
						object_damage_section->timed_response_timer = game_seconds_to_ticks_round(response->response_delay_seconds);

						if (response->response_delay_effect.index != NONE)
						{
							damage_spawn_effect_from_marker_name(
								response->response_delay_effect.index,
								object_index,
								damage_owner,
								response->response_delay_effect_effect_marker_name,
								TEST_BIT(response->response_flags, _damage_response_force_unattached_effects_bit));
							simulation_action_damage_section_response(object_index, damage_section_index, response_index, _damage_section_response_effect_only);
						}
					}
					else
					{
						damage_section_response_fire(damage_info, object_index, damage_owner, damage_section_index, response_index, response_data);
					}
				}
				else if (false_fire)
				{
					SET_BIT(object_damage_section->response_flags, response_index, true);
				}
			}
		}
	}
}

static void damage_section_deplete(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	object_damage_section *object_damage_section;
	long response_index;

	match_assert(THIS_FILE, 4700, !game_is_predicted());

	{
		::object_damage_section *object_damage_sections;
		long damage_section_count;

		object_damage_sections = (::object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4707, object)->object.damage_sections, sizeof(::object_damage_section), &damage_section_count);

		match_assert(THIS_FILE, 4709, damage_section_index>=0 && damage_section_index<damage_section_count);

		object_damage_section = &object_damage_sections[damage_section_index];
	}

	for (response_index = 0; response_index < damage_section->instantaneous_health_responses.count; response_index++)
	{
		if (!TEST_BIT(object_damage_section->response_flags, response_index))
		{
			s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
			real section_relative_damage = 1.0f;

			if (response->damage_threshold == 0.0f)
			{
				if (response->skip_fraction != 0.0f && _real_random(get_random_seed_address(), "damage response skip fraction", THIS_FILE, 4728) < response->skip_fraction)
				{
					/* skipped at random */
				}
				else if (section_relative_damage > response->total_damage_threshold && TEST_BIT(response->response_flags, _damage_response_fire_only_under_threshold_bit))
				{
					/* the section is above the threshold */
				}
				else if (section_relative_damage < response->total_damage_threshold && !TEST_BIT(response->response_flags, _damage_response_fire_only_under_threshold_bit))
				{
					/* the section is below the threshold */
				}
				else if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit) && TEST_BIT(response->response_flags, _damage_response_fires_on_non_special_death_bit))
				{
					/* only for normal deaths */
				}
				else if (!TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit) && TEST_BIT(response->response_flags, _damage_response_fires_on_special_death_bit))
				{
					/* only for special deaths */
				}
				else if (response->response_delay_seconds > 0.0f)
				{
					if (object_damage_section->timed_response_timer != 0 && object_damage_section->timed_response_index != response_index)
					{
						damage_section_response_fire(damage_info, object_index, damage_owner, damage_section_index, object_damage_section->timed_response_index, response_data);
					}

					object_damage_section->timed_response_index = response_index;
					object_damage_section->timed_response_timer = game_seconds_to_ticks_round(response->response_delay_seconds);

					if (response->response_delay_effect.index != NONE)
					{
						damage_spawn_effect_from_marker_name(response->response_delay_effect.index, object_index, damage_owner, response->response_delay_effect_effect_marker_name, TEST_BIT(response->response_flags, _damage_response_force_unattached_effects_bit));
						simulation_action_damage_section_response(object_index, damage_section_index, response_index, _damage_section_response_effect_only);
					}
				}
				else
				{
					damage_section_response_fire(damage_info, object_index, damage_owner, damage_section_index, response_index, response_data);
				}
			}
		}
	}

	object_damage_section->current_damage = UNSIGNED_CHAR_MAX;
}

static real apply_body_damage_to_damage_section(s_model_damage_info const *damage_info, s_model_material const *model_material, long object_index, s_damage_owner const *damage_owner, real body_damage, real one_over_maximum_body_vitality, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	real relative_body_damage = body_damage * one_over_maximum_body_vitality;
	long damage_section_index = damage_info->indirect_damage_section_index;

	match_assert(THIS_FILE, 4813, damage_info);

	if (model_material)
	{
		damage_section_index = model_material->damage_section_index;
	}

	if (damage_section_index >= 0 && damage_section_index < damage_info->damage_sections.count)
	{
		s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

		if (damage_section->vitality > 0.0f)
		{
			real section_relative_damage = relative_body_damage / damage_section->vitality;

			damage_section_respond_to_damage(damage_info, object_index, damage_owner, damage_section_index, section_relative_damage, response_data);
		}

		if (TEST_BIT(damage_section->flags, _damage_section_cosmetic_damage_bit))
		{
			if (debug_damage_this_event && debug_damage_verbose)
			{
				error(_error_silent, "damage section \"%s\" absorbs all damage", string_id_get_string_const(damage_section->name));
			}

			body_damage = 0.0f;
		}
	}
	else
	{
		error(_error_category_objects, _error_silent, "###ERROR object %s invalid damage section %d>=%d", tag_get_name(object->definition_index), damage_section_index, damage_info->damage_sections.count);
	}

	return body_damage;
}

void damage_control_get(char const *name)
{
	for (long flag_index = 0; flag_index < k_number_of_damage_control_flags; flag_index++)
	{
		if (strstr(global_damage_control_name_table[flag_index], name) || 0 == strcmp(name, "all"))
		{
			console_printf(" %s: %s\n", global_damage_control_name_table[flag_index], TEST_BIT(global_damage_control_flags, flag_index) ? "true" : "false");
		}
	}
}

void damage_control_set(char const *name, bool value)
{
	for (long flag_index = 0; flag_index < k_number_of_damage_control_flags; flag_index++)
	{
		if (strstr(global_damage_control_name_table[flag_index], name) || 0 == strcmp(name, "all"))
		{
			SET_BIT(global_damage_control_flags, flag_index, value);
			console_printf(" %s: %s\n", global_damage_control_name_table[flag_index], TEST_BIT(global_damage_control_flags, flag_index) ? "true" : "false");
		}
	}
}

void render_debug_object_damage(void)
{
	if (debug_damage_radius)
	{
		global_debug_damage_radius_data.ticks_remaining = MAX(global_debug_damage_radius_data.ticks_remaining - 1, 0);

		if (global_debug_damage_radius_data.ticks_remaining > 0)
		{
			render_debug_sphere(true, &global_debug_damage_radius_data.center, global_debug_damage_radius_data.radius, global_real_argb_red);
		}
	}

	if (debug_damage)
	{
		rectangle2d bounds = render.camera.window_bounds;
		char textstring[2048];

		bounds.x0 += 320;

		if (global_debug_damage_object_index == NONE)
		{
			csnzprintf(textstring, sizeof(textstring), "no object to debug|n(point and press space)");
		}
		else
		{
			object_datum *object = (object_datum *)object_try_and_get_and_verify_type(global_debug_damage_object_index, _object_mask_all);

			if (object)
			{
				csnzprintf(textstring, sizeof(textstring), "%s|nbody %0.3f|n  current %0.3f|n  recent %0.3f|nshield %0.3f|n  current %0.3f|n  recent %0.3f|n",
					strrchr(tag_get_name(object->definition_index), '\\'),
					object->object.body_vitality,
					object->object.current_body_damage,
					object->object.recent_body_damage,
					object->object.shield_vitality,
					object->object.current_shield_damage,
					object->object.recent_shield_damage);

				s_model_damage_info const *damage_info = object_get_damage_info(global_debug_damage_object_index);

				if (damage_info && damage_info->damage_sections.count > 0)
				{
					object_damage_section *object_damage_sections;
					long damage_section_count;

					object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(global_debug_damage_object_index, object, &match_assert_return(THIS_FILE, 4952, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

					damage_section_count = MIN(damage_section_count, damage_info->damage_sections.count);
					csnzappendf(textstring, sizeof(textstring), "damage sections|n");

					for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
					{
						s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

						csnzappendf(textstring, sizeof(textstring), "  %s %0.3f|n", string_id_get_string_const(damage_section->name), 1.0f - object_damage_sections[damage_section_index].current_damage / 255.0f);
					}
				}
			}
			else
			{
				global_debug_damage_object_index = NONE;
			}
		}

		draw_string_set_font(_terminal_font);
		draw_string_set_format(_text_style_plain, _text_justification_left, 0);
		draw_string_set_color(global_real_argb_white);
		draw_string_set_shadow_color(global_real_argb_black);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, textstring);

		if (input_key_frames_down(_key_space) > 0)
		{
			long ignore_object_index = USER_GET_UNIT_INDEX(render.user_index);
			collision_result collision;
			real_vector3d v;

			scale_vector3d(&render.camera.forward, 50.0f, &v);

			if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_objects_bit), &render.camera.position, &v, ignore_object_index, NONE, &collision))
			{
				match_assert(THIS_FILE, 4997, collision.type==_collision_result_object);

				global_debug_damage_object_index = collision.object_index;
			}
		}
	}
}

static bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units)
{
	object_datum *object = object_get(object_index);
	bool is_occupied_vehicle = false;

	if (TEST_BIT(_object_mask_vehicle, object_get_type(object_index)))
	{
		c_multi_unit_passenger_iterator passenger_iterator;

		passenger_iterator.begin(object_index);

		while (passenger_iterator.next())
		{
			if (passenger_iterator.m_passenger_seat_index != NONE && (!players_only || player_index_from_unit_index(passenger_iterator.m_passenger_unit_index) != NONE))
			{
				is_occupied_vehicle = true;
				break;
			}
		}
	}

	if (object->object.first_child_object_index != NONE)
	{
		is_occupied_vehicle = is_occupied_vehicle || object_is_vehicle_occupied_by_object_or_player(object->object.first_child_object_index, players_only, true);
	}

	if (object->object.next_object_index != NONE && include_boarding_units)
	{
		is_occupied_vehicle = is_occupied_vehicle || object_is_vehicle_occupied_by_object_or_player(object->object.next_object_index, players_only, true);
	}

	return is_occupied_vehicle;
}

static void handle_vehicle_damage_transfer(s_damage_data *damage_data, long vehicle_index)
{
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	s_model_damage_info const *vehicle_damage_info = object_get_damage_info(vehicle_index);
	vehicle_definition *vehicle_definition = (::vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	unit_passenger_iterator passenger_iterator;
	s_damage_data local_damage_data = *damage_data;

	match_assert(THIS_FILE, 5061, !game_is_predicted());

	unit_passenger_iterator_new(vehicle_index, &passenger_iterator);
	SET_BIT(local_damage_data.flags, _damage_transferred_bit, true);

	while (unit_passenger_iterator_next(&passenger_iterator))
	{
		unit_datum *passenger = unit_get(passenger_iterator.passenger_unit_index);
		real squared_distance = distance_squared3d(&damage_data->epicenter, &passenger->object.bounding_sphere_center);

		if (passenger->unit.parent_seat_index != NONE &&
			passenger_iterator.passenger_unit_index != damage_data->damage_creating_object_index &&
			(!TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_owner_bit) || passenger_iterator.passenger_unit_index != damage_data->damage_owner.damage_owner_object_index) &&
			(!TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_friends_bit) || game_team_is_enemy(passenger->unit.team_index, damage_data->damage_owner.damage_owner_team_index)))
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5078, vehicle_definition)->unit.seats, passenger->unit.parent_seat_index, unit_seat);

			for (long seat_info_index = 0; seat_info_index < vehicle_damage_info->damage_seat_infos.count; seat_info_index++)
			{
				s_damage_seat_info *seat_info = TAG_BLOCK_GET_ELEMENT(&vehicle_damage_info->damage_seat_infos, seat_info_index, s_damage_seat_info);

				if (seat_info->seat_label == seat->label)
				{
					real damage_multiplier;

					if (SQR(seat_info->damage_transfer_fall_off_radius) > squared_distance)
					{
						damage_multiplier = seat_info->maximum_transfer_damage_scale * damage_effect_definition->damage.rider_maximum_transfer_damage_scale;
					}
					else
					{
						damage_multiplier = seat_info->minimum_transfer_damage_scale * damage_effect_definition->damage.rider_minimum_transfer_damage_scale;
					}

					local_damage_data.multiplier = damage_data->multiplier * damage_multiplier;
					object_cause_damage_simple(&local_damage_data, passenger_iterator.passenger_unit_index);
					break;
				}
			}
		}
	}

	{
		long child_object_index = vehicle->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (TEST_BIT(_object_mask_vehicle, child_object->object.object_identifier.get_type()) && object_get_damage_info(child_object_index))
			{
				handle_vehicle_damage_transfer(&local_damage_data, child_object_index);
			}

			child_object_index = child_object->object.next_object_index;
		}
	}
}

bool object_constraint_is_broken(long object_index, e_physics_model_constraint_type constraint_type, long constraint_index)
{
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	object_datum *object = object_get(object_index);
	bool broken = false;

	if (damage_info)
	{
		for (long damage_constraint_index = 0; damage_constraint_index < damage_info->damage_constraint_infos.count; damage_constraint_index++)
		{
			s_damage_constraint_info *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, damage_constraint_index, s_damage_constraint_info);

			if (constraint_info->runtime_constraint_index == constraint_index && constraint_info->runtime_constraint_type == constraint_type)
			{
				broken = TEST_BIT(object->object.destroyed_constraints, damage_constraint_index);
				break;
			}
		}
	}

	return broken;
}

bool object_constraint_is_loosened(long object_index, e_physics_model_constraint_type constraint_type, long constraint_index)
{
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	object_datum *object = object_get(object_index);
	bool loosend = false;

	if (damage_info)
	{
		for (long damage_constraint_index = 0; damage_constraint_index < damage_info->damage_constraint_infos.count; damage_constraint_index++)
		{
			s_damage_constraint_info *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, damage_constraint_index, s_damage_constraint_info);

			if (constraint_info->runtime_constraint_index == constraint_index && constraint_info->runtime_constraint_type == constraint_type)
			{
				loosend = TEST_BIT(object->object.loosened_constraints, damage_constraint_index);
				break;
			}
		}
	}

	return loosend;
}

void object_damage_handle_resurrection(long object_index)
{
	if (!game_is_predicted())
	{
		object_datum *object = object_get(object_index);
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);

		object->object.damage_flags.set_unsafe(0);

		if (damage_info)
		{
			object_damage_section *object_damage_sections;
			long damage_section_count;

			object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 5206, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);
			long section_index;

			for (section_index = 0; section_index < damage_info->damage_sections.count; section_index++)
			{
				s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, section_index, s_model_damage_section);

				if (TEST_BIT(damage_section->flags, _damage_section_restored_on_resurrection_bit))
				{
					if (!object_damage_sections)
					{
						break;
					}

					object_damage_sections[section_index].response_flags = 0;

					if (damage_section->runtime_resurrection_restored_region_index != NONE)
					{
						object_set_model_state(object_index, damage_section->runtime_resurrection_restored_region_index, _model_state_default, true);
					}
				}
			}
		}
	}
}

void damage_handle_vehicle_exit(long unit_index, long parent_unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (!unit->object.damage_flags.test(_object_dead_bit))
	{
		c_multi_unit_passenger_iterator passenger_iterator;
		bool unoccupied = true;

		passenger_iterator.begin(parent_unit_index);

		while (passenger_iterator.next())
		{
			unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);

			if (TEST_BIT(_object_mask_biped, passenger->object.object_identifier.get_type()))
			{
				unoccupied = false;
			}
		}

		if (unoccupied)
		{
			unit_datum *vehicle = unit_get(parent_unit_index);
			real const k_minimum_body_vitality = 0.25f;

			vehicle->object.damage_flags.set(_object_hanging_on_to_life_bit, false);

			if (vehicle->object.body_vitality < k_minimum_body_vitality)
			{
				vehicle->object.body_vitality = k_minimum_body_vitality;
			}

			object_damage_section *damage_sections;
			long damage_section_count;

			damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 5286, (struct object_datum *)unit)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

			for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
			{
				if (damage_sections[damage_section_index].current_damage > 0)
				{
					damage_sections[damage_section_index].current_damage = 0;
					damage_sections[damage_section_index].damage_section_recharge_ticks = 0;
				}
			}
		}
	}
}

void damage_section_response_fire_from_simulation_event(long object_index, long damage_section_index, long response_index, e_damage_section_response_type response_type)
{
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);

	match_assert(THIS_FILE, 5312, game_is_predicted());
	match_assert(THIS_FILE, 5313, object_index != NONE);
	match_assert(THIS_FILE, 5314, damage_section_index != NONE);
	match_assert(THIS_FILE, 5315, response_index != NONE);

	if (damage_info)
	{
		s_damage_owner damage_owner = { 0 };

		damage_owner.damage_owner_object_index = NONE;
		damage_owner.damage_owner_player_index = NONE;
		damage_owner.damage_owner_team_index = NONE;

		if (response_type == _damage_section_response_effect_only)
		{
			s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
			s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);

			match_assert(THIS_FILE, 5335, response->response_delay_effect.index != NONE);

			damage_spawn_effect_from_marker_name(response->response_delay_effect.index, object_index, &damage_owner, response->response_delay_effect_effect_marker_name, TEST_BIT(response->response_flags, _damage_response_force_unattached_effects_bit));
		}
		else if (response_type == _damage_section_response_fire)
		{
			s_damage_response_data damage_response_data = { 0 };

			damage_section_response_fire(damage_info, object_index, &damage_owner, damage_section_index, response_index, &damage_response_data);
		}
		else
		{
			match_unreachable(THIS_FILE, 5365);
		}
	}
}

void object_damage_constraints(long object_index, word broken_constraints, word loosened_constraints)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);

	match_assert(THIS_FILE, 5513, broken_constraints!=0 || loosened_constraints!=0);

	if (damage_info)
	{
		long damage_constraint_count = damage_info->damage_constraint_infos.count;

		for (long damage_constraint_index = 0; damage_constraint_index < damage_constraint_count; damage_constraint_index++)
		{
			if (TEST_BIT(broken_constraints, damage_constraint_index))
			{
				SET_BIT(object->object.destroyed_constraints, damage_constraint_index, true);
			}

			if (TEST_BIT(loosened_constraints, damage_constraint_index))
			{
				SET_BIT(object->object.loosened_constraints, damage_constraint_index, true);
			}
		}
	}

	long primary_region_index = object_find_constraint_search_initial_region(object_index);
	long connected_regions = object_find_constraint_connected_regions(object_index, primary_region_index);

	if (object_definition->object.model.index != NONE && object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		s_havok_component_rigid_body_state rigid_body_state;

		havok_component->save_rigid_body_state(&rigid_body_state);

		if (broken_constraints != 0)
		{
			long region_count;
			char *region_permutation_indices;
			object_region_information *region_information;
			long detached_regions = 0;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, &region_information);

			for (long region_index = 0; region_index < region_count; region_index++)
			{
				if (region_permutation_indices[region_index] != NONE && !TEST_BIT(connected_regions, region_index))
				{
					model_set_region_permutation_direct(object_definition->object.model.index, region_index, NONE, region_permutation_indices, region_information);
					SET_BIT(detached_regions, region_index, true);
				}
			}

			if (detached_regions > 0 && object_definition->object.crate_object.index != NONE)
			{
				while (detached_regions != 0)
				{
					long unconnected_region_index = NONE;

					for (long region_index = 0; region_index < region_count; region_index++)
					{
						if (TEST_BIT(detached_regions, region_index))
						{
							unconnected_region_index = region_index;
							break;
						}
					}

					match_assert(THIS_FILE, 5585, unconnected_region_index!=NONE);

					long new_regions = object_find_constraint_connected_regions(object_index, unconnected_region_index);

					detached_regions &= ~new_regions;

					object_placement_data placement_data;

					object_placement_data_new(&placement_data, object_definition->object.crate_object.index, object_index, NULL);
					object_placement_data_set_location(&placement_data, &object->object.location);
					object_get_origin(object_index, &placement_data.position);
					placement_data.up = object->object.up;
					placement_data.forward = object->object.forward;
					object_get_velocities(object_index, &placement_data.translational_velocity, &placement_data.angular_velocity);
					placement_data.disabled_regions = ~new_regions;
					placement_data.destroyed_constraints = object->object.destroyed_constraints;
					placement_data.loosened_constraints = object->object.loosened_constraints;

					long new_object_index = object_new(&placement_data);

					if (new_object_index != NONE)
					{
						object_datum *new_object = object_get(new_object_index);

						match_assert(THIS_FILE, 5610, new_object->object.havok_component_index!=NONE);

						if (new_object->object.havok_component_index != NONE)
						{
							c_havok_component *new_havok_component = DATUM_GET(g_havok_component_data, new_object->object.havok_component_index, c_havok_component);

							new_havok_component->restore_rigid_body_state(&rigid_body_state);
						}
					}
				}
			}
		}

		havok_object_rebuild(object_index);
		havok_component->restore_rigid_body_state(&rigid_body_state);
	}
}

static long object_find_constraint_connected_regions(long object_index, long region_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 5379, object_definition);
	long connected_regions = FLAG(region_index);
	long region_count;
	char *region_permutation_indices;

	object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model->physics_model.index != NONE)
		{
			c_runtime_node_to_physics_model_rigid_body_index_mapping mapping(object_index, true);
			s_physics_model_definition *physics_model_definition = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			bool done = false;

			SET_BIT(connected_regions, region_index, true);

			while (!done)
			{
				bool region_added = false;
				s_physics_model_constraint_bodies *body = NULL;

				for (c_physics_model_constraint_bodies_iterator iterator(model->physics_model.index); (body = iterator.get()) != NULL; iterator.next())
				{
					if (!object_constraint_is_broken(object_index, iterator.get_constraint_type(), iterator.get_constraint_type_index()) &&
						body->node_index_a != NONE &&
						body->node_index_b != NONE)
					{
						for (long node_rigid_body_index_a = 0; node_rigid_body_index_a < mapping.get_rigid_body_count(body->node_index_a); node_rigid_body_index_a++)
						{
							for (long node_rigid_body_index_b = 0; node_rigid_body_index_b < mapping.get_rigid_body_count(body->node_index_b); node_rigid_body_index_b++)
							{
								long physics_model_rigid_body_index_a = mapping.get_rigid_body_index(body->node_index_a, node_rigid_body_index_a);
								long physics_model_rigid_body_index_b = mapping.get_rigid_body_index(body->node_index_b, node_rigid_body_index_b);

								if (physics_model_rigid_body_index_a != NONE && physics_model_rigid_body_index_b != NONE)
								{
									s_physics_model_rigid_body *body_a = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, physics_model_rigid_body_index_a, s_physics_model_rigid_body);
									s_physics_model_rigid_body *body_b = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, physics_model_rigid_body_index_b, s_physics_model_rigid_body);
									long body_a_region_index = model_find_region_by_physics_region_index(object_definition->object.model.index, body_a->region_index);
									long body_b_region_index = model_find_region_by_physics_region_index(object_definition->object.model.index, body_b->region_index);

									if (body_a_region_index != NONE &&
										body_b_region_index != NONE &&
										(TEST_BIT(connected_regions, body_a_region_index) ^ TEST_BIT(connected_regions, body_b_region_index)))
									{
										SET_BIT(connected_regions, body_a_region_index, true);
										SET_BIT(connected_regions, body_b_region_index, true);
										region_added = true;
									}
								}
							}
						}
					}
				}

				if (!region_added)
				{
					done = true;
				}
			}
		}
		else
		{
			error(_error_silent, "object_find_constraint_connected_regions: no physics model!");
		}
	}
	else
	{
		error(_error_silent, "object_find_constraint_connected_regions: no model!");
	}

	return connected_regions;
}

static long object_find_constraint_search_initial_region(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 5468, object_definition);
	long best_region_index = LONG_MAX;
	long best_node_index = LONG_MAX;

	if (object_definition->object.model.index != NONE && object->object.havok_component_index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

			for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
			{
				long havok_component_physics_model_rigid_body_count = havok_component->get_physics_model_rigid_body_index_count(rigid_body_index);

				for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_count; havok_component_physics_model_rigid_body_index++)
				{
					long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, havok_component_physics_model_rigid_body_index);
					s_physics_model_rigid_body *physics_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

					if (physics_rigid_body->node_index < best_node_index)
					{
						best_node_index = physics_rigid_body->node_index;
						best_region_index = model_find_region_by_physics_region_index(object_definition->object.model.index, physics_rigid_body->region_index);
					}
				}
			}
		}
	}

	return best_region_index;
}

void object_kill_instantly(long object_index, bool silent, bool no_statistics, bool bypass_cheats, s_damage_owner const *damage_owner)
{
	object_datum *object = object_get(object_index);

	if (!object->object.damage_flags.test(_object_dead_bit))
	{
		s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

		if (falling_damage->falling_damage.index != NONE)
		{
			s_damage_data damage_data;

			damage_data_new(&damage_data, falling_damage->falling_damage.index);
			damage_data.scale = 1.0f;

			if (damage_owner)
			{
				damage_data.damage_owner = *damage_owner;
			}

			SET_BIT(damage_data.flags, _damage_kill_instantly_bit, true);
			SET_BIT(damage_data.flags, _damage_silent_bit, silent);
			SET_BIT(damage_data.flags, _damage_no_statistics_bit, no_statistics);
			SET_BIT(damage_data.flags, _damage_bypass_cheats_bit, bypass_cheats);

			object_cause_damage_simple(&damage_data, object_index);
		}
	}
}

void object_cause_fatal_damage_aftermath(long object_index)
{
	object_datum *object = object_get(object_index);

	if (!object->object.damage_flags.test(_object_dead_bit))
	{
		s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

		match_assert(THIS_FILE, 5680, falling_damage);

		if (falling_damage->falling_damage.index != NONE)
		{
			bool object_is_unit = TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit);
			bool unit_is_already_dying = object_is_unit ? unit_is_dying(object_index) : false;

			if (TEST_BIT(_object_mask_biped, object->object.object_identifier.get_type()))
			{
				biped_datum *biped = biped_get(object_index);
				real falling_velocity;
				real_vector3d translational_velocity;

				object_get_velocities(object_index, &translational_velocity, NULL);
				falling_velocity = -translational_velocity.k;

				if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground &&
					falling_velocity > falling_damage->runtime_maximum_falling_velocity &&
					biped->unit.player_index != NONE)
				{
					director_set_quick_death_camera(object_index);
				}
			}

			object_deplete_shield(object_index);
			object->object.body_vitality = 0.0f;
			object_deplete_body(object_index, global_damage_owner_unknown, true, false);

			{
				s_damage_data damage_data;
				s_damage_response_data response_data;
				s_damage_aftermath_result_data result_data;
				unsigned long being_damaged_flags;

				damage_data_new(&damage_data, falling_damage->falling_damage.index);
				damage_data.scale = 1.0f;
				SET_BIT(damage_data.flags, _damage_kill_instantly_bit, true);

				being_damaged_flags = 0;
				SET_BIT(being_damaged_flags, _object_being_damaged_body_depleted_bit, true);
				SET_BIT(being_damaged_flags, _object_being_damaged_shield_depleted_bit, true);
				SET_BIT(being_damaged_flags, _object_being_damaged_killed_instantly_bit, true);

				csmemset(&response_data, 0, sizeof(response_data));
				response_data.shield_damage = 1.0f;
				response_data.body_damage = 1.0f;
				response_data.being_damaged_flags = being_damaged_flags;
				response_data.body_part = NONE;
				response_data.total_damage = k_real_max;

				object_compute_damage_aftermath(object_index, &damage_data, &response_data, &result_data);

				if (unit_is_already_dying)
				{
					result_data.ping_type = _unit_ping_none;
				}

				object_apply_damage_aftermath(object_index, &result_data);
			}
		}
	}
}

static real object_determine_rider_damage_scale(s_damage_data *damage_data, long object_index, long parent_object_index)
{
	real scale = 1.0f;
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	object_datum *object = object_get(object_index);
	object_datum *parent_object = object_get(parent_object_index);
	s_model_damage_info const *parent_damage_info = object_get_damage_info(parent_object_index);

	if (parent_damage_info &&
		TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit) &&
		TEST_MASK(FLAG(parent_object->object.object_identifier.get_type()), _object_mask_unit) &&
		!TEST_BIT(damage_effect_definition->damage.flags, _damage_ignores_seat_scales_for_direct_damage_bit))
	{
		long seat_index = ((unit_datum *)object)->unit.parent_seat_index;

		if (seat_index != NONE)
		{
			unit_definition *parent_definition = unit_definition_get(parent_object->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5780, parent_definition)->unit.seats, seat_index, unit_seat);

			for (long seat_info_index = 0; seat_info_index < parent_damage_info->damage_seat_infos.count; seat_info_index++)
			{
				s_damage_seat_info *seat_info = TAG_BLOCK_GET_ELEMENT(&parent_damage_info->damage_seat_infos, seat_info_index, s_damage_seat_info);

				if (seat_info->seat_label == seat->label)
				{
					scale = seat_info->direct_damage_to_rider_scale * damage_effect_definition->damage.rider_direct_damage_scale;
					break;
				}
			}
		}
	}

	return scale;
}

void object_scripting_cannot_die(long object_index, bool cannot_die)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object->object.damage_flags.set(_object_cannot_die_from_damage_bit, cannot_die);
	}
}

bool object_scripting_vitality_pinned(long object_index)
{
	bool result = false;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);

		if (object->object.damage_flags.test(_object_cannot_die_from_damage_bit) || (damage_info && TEST_BIT(damage_info->flags, _damage_info_cannot_die_from_damage_bit)))
		{
			if (object->object.body_vitality <= 0.0002f)
			{
				result = true;
			}
		}
	}

	return result;
}
