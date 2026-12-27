#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\damage.cpp"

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

long damage_group_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
long armor_modifier_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
s_model_damage_info const *object_get_damage_info(long object_index);
void object_destroy_notify_children(long object_index);
static void object_set_damage_taking_internal(long object_list_index, bool can_take_damage);
bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer);
static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner);
bool damage_section_response_is_valid(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index);
bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units);
long object_find_constraint_connected_regions(long object_index, long region_index);
long object_find_constraint_search_initial_region(long object_index);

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

void damage_initialize_for_new_map(void)
{
	debug_damage_this_event = false;
	global_debug_damage_object_index = NONE;
}

s_model_damage_info const *object_get_damage_info(long object_index)
{
	s_model_damage_info const *damage_info = NULL;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 293, object_definition);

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
					match_assert(THIS_FILE, 401, armor_modifier);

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

void object_destroy_notify_children(long object_index)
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

void damage_effect_new_on_object(long object_index, long damage_effect_definition_index)
{
}

void object_cause_damage_simple(s_damage_data *damage_data, long object_index)
{
	match_assert(THIS_FILE, 1930, !game_is_predicted());
	object_cause_damage(damage_data, object_index, NONE, NONE, NONE, NULL);
}

void object_cause_damage(s_damage_data *damage_data, long object_index, short node_index, short region_index, short material_index, real_vector3d const *object_normal);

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
			match_assert(THIS_FILE, 2716, definition);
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
			match_assert(THIS_FILE, 2749, object);
			current_object_index = object->object.first_child_object_index;
		}
		else
		{
			match_assert(THIS_FILE, 2754, object);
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

c_global_material_type object_get_material(long object_index, long collision_material_index)
{
	c_global_material_type global_material_type = k_global_material_type_invalid;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 2860, object_definition);
		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model_definition->materials, collision_material_index, s_model_material);
			global_material_type = material->runtime_material_type;
		}
	}

	return global_material_type;
}

bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer)
{
	bool awake = false;

	match_assert(THIS_FILE, 2885, current_damage);
	match_assert(THIS_FILE, 2886, recent_damage);
	match_assert(THIS_FILE, 2887, decay_timer);
	match_assert(THIS_FILE, 2889, *decay_timer==NONE || *decay_timer>=0);
	match_assert(THIS_FILE, 2890, *current_damage>=0.0f);
	match_assert(THIS_FILE, 2891, *recent_damage>=0.0f);

	if (*decay_timer != NONE)
	{
		real current_delay_time = k_current_damage_decay_delay_default;
		real current_decay_time = k_current_damage_decay_time_default;
		real recent_delay_time = k_recent_damage_decay_delay_default;
		real recent_decay_time = k_recent_damage_decay_time_default;

		if (ai_vitality_properties)
		{
			current_delay_time = ai_vitality_properties->current_damage_decay_delay;
			current_decay_time = ai_vitality_properties->current_damage_decay_time;
			recent_delay_time = ai_vitality_properties->recent_damage_decay_delay;
			recent_decay_time = ai_vitality_properties->recent_damage_decay_time;
		}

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

static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner)
{
	effect_new_from_object(effect_definition_index, damage_owner, object_index, 0.0f, 0.0f, NULL, NULL);
}

bool damage_section_response_is_valid(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index)
{
	s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
	bool valid = true;

	match_assert(THIS_FILE, 4130, !game_is_predicted());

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
				match_assert(THIS_FILE, 5236, collision.type==_collision_result_object);

				global_debug_damage_object_index = collision.object_index;
			}
		}
	}
}

bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units)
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

long object_find_constraint_connected_regions(long object_index, long region_index);

long object_find_constraint_search_initial_region(long object_index);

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




bool area_effect_damage_test_obstruction(long object_index, real_point3d const *closest_point, s_damage_data const *damage_data)
{
	object_datum *object = object_get(object_index);
	s_damage_effect_definition const *damage_effect_definition = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	bool obstructed = true;

	collision_log_begin_user(THIS_FILE, 1420, _collision_user_area_damage);

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type())
		&& match_assert_return(THIS_FILE, 1423, damage_effect_definition)->damage.area_of_effect_core_radius > _real_epsilon)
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

	collision_log_end_user(THIS_FILE, 1494);

	return obstructed;
}

void damage_section_damage_one_constraint(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, word object_constraint_damage_flags, word *damage_response_constraint_damage_flags)
{
	real total_scale = 0.0f;

	match_assert(THIS_FILE, 4619, damage_info!=NULL);
	match_assert(THIS_FILE, 4620, response!=NULL);
	match_assert(THIS_FILE, 4621, damage_response_constraint_damage_flags!=NULL);

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (!TEST_BIT(object_constraint_damage_flags, constraint_index)
			&& constraint_info->constraint_group_name == response->constraint_name_or_group_name)
		{
			total_scale += constraint_info->group_probability_scale;
		}
	}

	real cutoff = (_real_random_range(get_random_seed_address(), "constraint breakage", THIS_FILE, 4635, 0.0f, total_scale));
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
