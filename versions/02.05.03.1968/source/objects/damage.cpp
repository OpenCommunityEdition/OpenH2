/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/character_definitions.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/hud_unit.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_resistances.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\damage.cpp"

enum
{
	_damage_control_adjust_ai_bit = 0,
	_damage_control_adjust_game_engine_bit,
	_damage_control_adjust_campaign_bit,
	_damage_control_apply_vehicle_passengers_bit,
	_damage_control_kill_unsuspecting_bit,
	_damage_control_damage_shield_bit,
	_damage_control_damage_body_bit,
	k_number_of_damage_control_flags
};

enum
{
	_damage_effect_marker_normal = 0,
	_damage_effect_marker_incident,
	_damage_effect_marker_negative_incident,
	_damage_effect_marker_reflection,
	_damage_effect_marker_gravity,
	NUMBER_OF_DAMAGE_EFFECT_MARKERS
};

enum
{
	_damage_area_of_effect_collision_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | _collision_test_objects_sight_blocking_flags
};

enum
{
	NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS = 4,
	MAXIMUM_OBJECTS_DAMAGED_AT_ONCE = 16
};

#define MAXIMUM_SHIELD_OVERCHARGE 3.0f
#define SHIELD_OVERCHARGE_RATE (1.0f / TICKS_PER_SECOND)
#define SHIELD_OVERCHARGE_DECAY_RATE ((MAXIMUM_SHIELD_OVERCHARGE - 1.0f) / (90 * TICKS_PER_SECOND))
#define DAMAGE_DECAY_RATE (0.5f / TICKS_PER_SECOND)
#define RECENT_DAMAGE_DECAY_DELAY (2.0f * TICKS_PER_SECOND)
#define BODY_RESTORE_TICKS (60 * TICKS_PER_SECOND)
#define DAMAGE_ACCELERATION_UPWARD_BIAS 0.45f

/* ---------- prototypes */

static void damage_effect_new_on_object(long effect_definition_index, long object_index);
static void damage_effect_new_at_location(long effect_definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal);
static void object_destroy_region(long object_index, short region_index);

/* ---------- globals */

bool debug_damage_disable_damage_info = false;
bool debug_damage_this_event = false;
bool debug_damage_verbose = false;
bool debug_damage = false;
char const *global_damage_control_name_table[k_number_of_damage_control_flags] =
{
	"damage_adjust_ai",
	"damage_adjust_game_engine",
	"damage_adjust_campaign",
	"damage_apply_vehicle_passengers",
	"kill_unsuspecting",
	"damage_shield",
	"damage_body"
};
long global_damage_control_flags = NONE;

static long global_debug_damage_object_index;

/* ---------- classes */

/* the damage information of a model, which is either s_model_damage_info or the older damage_resistance */
class c_damage_resistance_wrapper
{
public:
	c_damage_resistance_wrapper()
	{
		m_damage_resistance = NULL;
		m_damage_info = NULL;
		m_model_material = NULL;
	}

	void initialize(s_model_definition const *model_definition)
	{
		if (model_definition->old_damage_info.count > 0)
		{
			m_damage_resistance = TAG_BLOCK_GET_ELEMENT(&model_definition->old_damage_info, 0, damage_resistance const);
		}
		if (model_definition->damage_info.count > 0 && !debug_damage_disable_damage_info)
		{
			m_damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info const);
		}
	}

	bool valid() const
	{
		return m_damage_resistance != NULL || m_damage_info != NULL;
	}

	void set_model_material(s_model_material const *model_material)
	{
		m_model_material = model_material;
	}

	bool uses_damage_sections() const
	{
		return m_damage_info != NULL;
	}

	bool test_flag(long flag) const
	{
		bool result = false;

		if (m_damage_info != NULL)
		{
			result = TEST_FLAG(m_damage_info->flags, flag);
		}
		else if (m_damage_resistance != NULL)
		{
			result = TEST_FLAG(m_damage_resistance->flags, flag);
		}

		return result;
	}

	void get_body_and_shield_vitality(real *body_vitality, real *shield_vitality)
	{
		if (m_damage_info != NULL)
		{
			*body_vitality = m_damage_info->maximum_body_vitality;
			*shield_vitality = m_damage_info->maximum_shield_vitality;
		}
		else if (m_damage_resistance != NULL)
		{
			*body_vitality = m_damage_resistance->maximum_body_vitality;
			*shield_vitality = m_damage_resistance->maximum_shield_vitality;
		}
	}

	real get_runtime_shield_recharge_velocity()
	{
		real result;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->runtime_shield_recharge_velocity;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->runtime_shield_recharge_velocity;
		}

		return result;
	}

	long get_shield_recharging_effect_index() const
	{
		long result = NONE;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->shield_recharging_effect.index;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->shield_recharging_effect.index;
		}

		return result;
	}

	long get_shield_depleted_effect_index() const
	{
		long result = NONE;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->shield_depleted_effect.index;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->shield_depleted_effect.index;
		}

		return result;
	}

	long get_body_depleted_effect_index() const
	{
		long result = NONE;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->body_depleted_effect.index;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->body_depleted_effect.index;
		}

		return result;
	}

	long get_body_destroyed_effect_index() const
	{
		long result = NONE;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->body_destroyed_effect.index;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->body_destroyed_effect.index;
		}

		return result;
	}

	real get_body_destroyed_threshold() const
	{
		real result;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->body_destroyed_threshold;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->body_destroyed_threshold;
		}

		return result;
	}

	real get_friendly_damage_resistance() const
	{
		real result;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->friendly_damage_resistance;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->friendly_damage_resistance;
		}

		return result;
	}

	short get_body_part(long node_index) const
	{
		short body_part = NONE;

		if (m_damage_info != NULL)
		{
			if (node_index >= 0 && node_index < m_damage_info->nodes.count)
			{
				body_part = TAG_BLOCK_GET_ELEMENT(&m_damage_info->nodes, node_index, damage_node const)->damage_part;
			}
		}
		else if (m_damage_resistance != NULL)
		{
			if (node_index >= 0 && node_index < m_damage_resistance->nodes.count)
			{
				body_part = TAG_BLOCK_GET_ELEMENT(&m_damage_resistance->nodes, node_index, damage_node const)->damage_part;
			}
		}

		return body_part;
	}

	s_global_material_index get_global_shield_material_index() const
	{
		s_global_material_index result;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->runtime_global_shield_material_index;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->runtime_shield_global_material_index;
		}

		return result;
	}

	bool material_ignores_shields() const
	{
		bool result = false;

		if (m_damage_info != NULL && m_model_material != NULL)
		{
			long damage_section_index = m_model_material->damage_section_index;

			if (damage_section_index >= 0 && damage_section_index < m_damage_info->damage_sections.count)
			{
				s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&m_damage_info->damage_sections, damage_section_index, s_model_damage_section const);

				if (TEST_FLAG(damage_section->flags, _damage_section_ignores_shield_bit))
				{
					result = true;
				}
			}
		}

		return result;
	}

	bool material_is_headshotable() const
	{
		bool result = false;

		if (m_damage_info != NULL && m_model_material != NULL)
		{
			long damage_section_index = m_model_material->damage_section_index;

			if (damage_section_index >= 0 && damage_section_index < m_damage_info->damage_sections.count)
			{
				s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&m_damage_info->damage_sections, damage_section_index, s_model_damage_section const);

				if (TEST_FLAG(damage_section->flags, _damage_section_headshottable_bit))
				{
					result = true;
				}
			}
		}

		return result;
	}

	real get_minimum_shield_stun_damage() const
	{
		real result;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->minimum_shield_stun_damage;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->minimum_shield_stun_damage;
		}
		else
		{
			match_unreachable(THIS_FILE, 683);
		}

		return result;
	}

	real get_shield_stun_time() const
	{
		real result;

		if (m_damage_info != NULL)
		{
			result = m_damage_info->shield_stun_time;
		}
		else if (m_damage_resistance != NULL)
		{
			result = m_damage_resistance->shield_stun_time;
		}
		else
		{
			match_unreachable(THIS_FILE, 704);
		}

		return result;
	}

	void test_and_fire_body_damaged_effect(real body_vitality, long object_index, object_datum *object) const
	{
		if (m_damage_info != NULL)
		{
			if (m_damage_info->body_damaged_effect_threshold > body_vitality && !TEST_FLAG(object->object.damage_flags, _object_passed_body_damage_threshold_bit))
			{
				damage_effect_new_on_object(m_damage_info->body_damaged_effect.index, object_index);
				object->object.damage_flags |= FLAG(_object_passed_body_damage_threshold_bit);
			}
		}
		else if (m_damage_resistance != NULL)
		{
			if (m_damage_resistance->body_damaged_effect_threshold > body_vitality && !TEST_FLAG(object->object.damage_flags, _object_passed_body_damage_threshold_bit))
			{
				damage_effect_new_on_object(m_damage_resistance->body_damaged_effect.index, object_index);
				object->object.damage_flags |= FLAG(_object_passed_body_damage_threshold_bit);
			}
		}
	}

	void test_and_fire_shield_damaged_effect(long object_index, object_datum *object) const
	{
		if (m_damage_info != NULL)
		{
			if (!TEST_FLAG(object->object.damage_flags, _object_passed_shield_damage_threshold_bit) && m_damage_info->shield_damaged_effect_threshold > object->object.shield_vitality)
			{
				damage_effect_new_on_object(m_damage_info->shield_damaged_effect.index, object_index);
				object->object.damage_flags |= FLAG(_object_passed_shield_damage_threshold_bit);
			}
		}
		else if (m_damage_resistance != NULL)
		{
			if (!TEST_FLAG(object->object.damage_flags, _object_passed_shield_damage_threshold_bit) && m_damage_resistance->shield_damaged_effect_threshold > object->object.shield_vitality)
			{
				damage_effect_new_on_object(m_damage_resistance->shield_damaged_effect.index, object_index);
				object->object.damage_flags |= FLAG(_object_passed_shield_damage_threshold_bit);
			}
		}
	}

	void do_damage_effects(damage_data const *damage_data, damage_definition const *damage_definition, long object_index, long node_index, real_vector3d const *object_normal, real body_damage) const
	{
		if (m_damage_info != NULL)
		{
			if (TEST_FLAG(damage_data->flags, _damage_create_localized_effect_bit) && m_damage_info->localized_damage_effect.index != NONE)
			{
				damage_effect_new_at_location(m_damage_info->localized_damage_effect.index, object_index, node_index, &damage_data->epicenter, &damage_data->direction, object_normal);
			}
			if (TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) &&
				m_damage_info->area_damage_effect_threshold < body_damage &&
				m_damage_info->area_damage_effect.index != NONE &&
				damage_definition->category != _damage_category_flame)
			{
				damage_effect_new_on_object(m_damage_info->area_damage_effect.index, object_index);
			}
		}
		else if (m_damage_resistance != NULL)
		{
			/* an original bug: m_damage_info is NULL here */
			if (TEST_FLAG(damage_data->flags, _damage_create_localized_effect_bit) && m_damage_info->localized_damage_effect.index != NONE)
			{
				damage_effect_new_at_location(m_damage_info->localized_damage_effect.index, object_index, node_index, &damage_data->epicenter, &damage_data->direction, object_normal);
			}
			if (TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) &&
				m_damage_resistance->area_damage_effect_threshold < body_damage &&
				m_damage_resistance->area_damage_effect.index != NONE &&
				damage_definition->category != _damage_category_flame)
			{
				damage_effect_new_on_object(m_damage_resistance->area_damage_effect.index, object_index);
			}
		}
	}

	void apply_region_damage(long region_index, long object_index, object_datum *object, real body_damage, unsigned long *being_damaged_flags) const
	{
		if (m_damage_resistance != NULL && region_index != NONE && !TEST_FLAG(object->object.regions_destroyed_flags, region_index))
		{
			if (region_index >= m_damage_resistance->regions.count)
			{
				char const *object_name = tag_get_name(object->definition_index);

				error(_error_silent, "object_damage_body: object %s does not have enough damage_resistance regions (expected %d < %d)", object_name, region_index, m_damage_resistance->regions.count);
			}
			else
			{
				damage_region const *region = TAG_BLOCK_GET_ELEMENT(&m_damage_resistance->regions, region_index, damage_region const);

				object->object.region_damage[region_index] = (byte)(255.0f * body_damage + object->object.region_damage[region_index]);

				if (region->damage_threshold > 0.0f && object->object.region_damage[region_index] / 255.0f > region->damage_threshold)
				{
					object_destroy_region(object_index, region_index);
					SET_FLAG(*being_damaged_flags, _object_being_damaged_region_destroyed_bit, true);
				}
			}
		}
	}

	void destroy_all_regions(long object_index) const
	{
		if (m_damage_resistance != NULL)
		{
			for (long region_index = 0; region_index < m_damage_resistance->regions.count; region_index++)
			{
				damage_region const *region = TAG_BLOCK_GET_ELEMENT(&m_damage_resistance->regions, region_index, damage_region const);

				if (TEST_FLAG(region->flags, _object_region_dies_when_object_dies_bit))
				{
					object_destroy_region(object_index, region_index);
				}
			}
		}
	}

	real apply_damage_to_damage_section(long object_index, object_datum *object, real body_damage) const;

private:
	damage_resistance const *m_damage_resistance;
	s_model_damage_info const *m_damage_info;
	s_model_material const *m_model_material;
};

static void object_destroy_notify_children(long object_index);
static void area_of_effect_cause_damage_to_object(damage_data *damage_data, long object_index, bool damage_next_object);
static long get_player_index_from_object_or_parents(long object_index);
static void object_damage_body(long object_index, short region_index, short node_index, real_vector3d const *object_normal, c_damage_resistance_wrapper const *damage_wrapper, damage_definition const *damage_definition, damage_data const *damage_data, unsigned long *being_damaged_flags, real *body_damage_reference, real total_damage);
static bool object_is_or_contains_player(long object_index);
static void object_damage_shield(long object_index, c_damage_resistance_wrapper const *damage_wrapper, damage_definition const *damage_definition, damage_data const *damage_data, unsigned long *being_damaged_flags, real *shield_damage_reference, real *total_damage_reference);
static void object_damage_aftermath(long object_index, damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, short body_part);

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
		long damage_group_index = bsearch_elements(&damage_type, global_damage_table->damage_groups.address, global_damage_table->damage_groups.count, sizeof(s_damage_group_definition), damage_group_bsearch_proc, NULL);

		if (damage_group_index != NONE)
		{
			s_damage_group_definition *damage_group = TAG_BLOCK_GET_ELEMENT(&global_damage_table->damage_groups, damage_group_index, s_damage_group_definition);
			long armor_type_index;

			for (armor_type_index = 0; armor_type_index < NUMBEROF(armor_type_list); armor_type_index++)
			{
				string_id armor_type = armor_type_list[armor_type_index];
				long armor_modifier_index = bsearch_elements(&armor_type, damage_group->armor_modifiers.address, damage_group->armor_modifiers.count, sizeof(s_armor_modifier_definition), armor_modifier_bsearch_proc, NULL);

				if (armor_modifier_index != NONE)
				{
					s_armor_modifier_definition *armor_modifier = TAG_BLOCK_GET_ELEMENT(&damage_group->armor_modifiers, armor_modifier_index, s_armor_modifier_definition);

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
	object_definition *object_definition = object_definition_get(object->definition_index);
	real maximum_body_vitality = 0.0f;
	real maximum_shield_vitality = 0.0f;

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		c_damage_resistance_wrapper wrapper;

		wrapper.initialize(model_definition);
		wrapper.get_body_and_shield_vitality(&maximum_body_vitality, &maximum_shield_vitality);
	}

	if (custom_body_vitality != NULL)
	{
		maximum_body_vitality = *custom_body_vitality;
	}
	if (custom_shield_vitality != NULL)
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
	object_datum const *object = object_get(object_index);
	real vitality = object->object.body_vitality;

	vitality *= object_get_maximum_body_vitality(object_index, ignore_difficulty);
	return vitality;
}

real object_get_actual_shield_vitality(long object_index, bool ignore_difficulty)
{
	object_datum const *object = object_get(object_index);
	real vitality = object->object.shield_vitality;

	vitality *= object_get_maximum_shield_vitality(object_index, ignore_difficulty);
	return vitality;
}

real object_get_maximum_body_vitality(long object_index, bool ignore_difficulty)
{
	object_datum const *object = object_get(object_index);
	real vitality = object->object.maximum_body_vitality;

	if (!ignore_difficulty)
	{
		vitality *= game_difficulty_get_team_value(_game_difficulty_enemy_vitality_scale, object->object.owner_team_index);
	}

	return vitality;
}

real object_get_maximum_shield_vitality(long object_index, bool ignore_difficulty)
{
	object_datum const *object = object_get(object_index);
	real vitality = object->object.maximum_shield_vitality;

	if (!ignore_difficulty)
	{
		vitality *= game_difficulty_get_team_value(_game_difficulty_enemy_shield_scale, object->object.owner_team_index);
	}

	return vitality;
}

void object_damage_update(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		c_damage_resistance_wrapper wrapper;

		wrapper.initialize(model_definition);

		if (wrapper.valid())
		{
			if (TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_no_statistics_bit) ||
				TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_bit) ||
				TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_silent_bit))
			{
				if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
				{
					s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

					if (falling_damage->falling_damage.index != NONE)
					{
						damage_data damage_data;

						damage_data_new(&damage_data, falling_damage->falling_damage.index);
						damage_data.scale = 1.0f;
						SET_FLAG(damage_data.flags, _damage_kill_instantly_bit, true);

						if (TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_silent_bit))
						{
							SET_FLAG(damage_data.flags, _damage_silent_bit, true);
						}
						if (TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_no_statistics_bit))
						{
							SET_FLAG(damage_data.flags, _damage_no_statistics_bit, true);
						}

						object_cause_damage_simple(&damage_data, object_index);
					}
				}

				SET_FLAG(object->object.damage_flags, _object_die_act_of_god_bit, false);
				SET_FLAG(object->object.damage_flags, _object_die_act_of_god_silent_bit, false);
				SET_FLAG(object->object.damage_flags, _object_die_act_of_god_no_statistics_bit, false);
			}

			SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, false);

			if (object->object.maximum_shield_vitality > 0.0f && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
			{
				if (TEST_FLAG(object->object.damage_flags, _object_shield_over_charging_bit))
				{
					object->object.shield_vitality += SHIELD_OVERCHARGE_RATE;

					if (object->object.shield_vitality >= MAXIMUM_SHIELD_OVERCHARGE)
					{
						object->object.shield_vitality = MAXIMUM_SHIELD_OVERCHARGE;
						SET_FLAG(object->object.damage_flags, _object_shield_over_charging_bit, false);
					}
					else
					{
						SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, true);
					}
				}
				else if (object->object.shield_vitality > 1.0f && game_is_multiplayer())
				{
					long player_index = player_index_from_unit_index(object_index);
					real deplete_amount = SHIELD_OVERCHARGE_DECAY_RATE;
					real max_deplete_amount = object->object.shield_vitality - 1.0f;

					if (deplete_amount > max_deplete_amount)
					{
						object->object.shield_vitality = 1.0f;
						hud_tick_shield(player_index, max_deplete_amount);
					}
					else
					{
						object->object.shield_vitality -= deplete_amount;
						hud_tick_shield(player_index, deplete_amount);
					}
				}
				else if (object->object.shield_vitality < 1.0f)
				{
					if (object->object.shield_stun_ticks == 0)
					{
						real recharge_amount = wrapper.get_runtime_shield_recharge_velocity();

						recharge_amount *= game_difficulty_get_team_value(_game_difficulty_enemy_recharge_scale, object->object.owner_team_index);

						if (TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
						{
							damage_effect_new_on_object(wrapper.get_shield_recharging_effect_index(), object_index);
							SET_FLAG(object->object.damage_flags, _object_shield_depleted_bit, false);
							object_set_model_state(object_index, NONE, _model_state_shield_active);
						}

						SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, true);
						object->object.shield_vitality += recharge_amount;

						if (object->object.shield_vitality > 1.0f)
						{
							object->object.shield_vitality = 1.0f;
							SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, false);
						}
					}
					else
					{
						object->object.shield_stun_ticks -= 1;
					}
				}
			}

			if (object->object.body_vitality < 1.0f)
			{
				if (object->object.body_stun_ticks > 0)
				{
					object->object.body_stun_ticks -= 1;
				}
				else
				{
					object->object.body_vitality = 1.0f;
				}
			}

			if (object->object.body_damage_decay_timer != NONE)
			{
				real current_delay = 0.0f;
				real current_decay = DAMAGE_DECAY_RATE;
				real recent_delay = RECENT_DAMAGE_DECAY_DELAY;
				real recent_decay = DAMAGE_DECAY_RATE;

				object->object.body_damage_decay_timer++;

				if (object->object.type == _object_type_biped && ((unit_datum *)object)->unit.actor_index != NONE)
				{
					actor_datum *actor = actor_get(((unit_datum *)object)->unit.actor_index);
					character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);

					if (vitality_properties != NULL)
					{
						current_delay = vitality_properties->runtime_current_damage_decay_delay;
						current_decay = vitality_properties->runtime_current_damage_decay_rate;
						recent_delay = vitality_properties->runtime_recent_damage_decay_delay;
						recent_decay = vitality_properties->runtime_recent_damage_decay_rate;
					}
				}

				if (object->object.body_damage_decay_timer >= current_delay)
				{
					object->object.current_body_damage -= current_decay;
				}
				if (object->object.body_damage_decay_timer >= recent_delay)
				{
					object->object.recent_body_damage -= recent_decay;
				}

				object->object.current_body_damage = MAX(0.0f, object->object.current_body_damage);
				object->object.recent_body_damage = MAX(0.0f, object->object.recent_body_damage);

				if (object->object.current_body_damage == 0.0f && object->object.recent_body_damage == 0.0f)
				{
					object->object.body_damage_decay_timer = NONE;
				}
			}

			if (TEST_FLAG(object->object.damage_flags, _object_shield_damage_scripted_bit))
			{
				if (object->object.shield_damage_decay_timer > 0)
				{
					object->object.shield_damage_decay_timer--;
					object->object.current_shield_damage += object->object.recent_shield_damage;
				}
			}
			else if (object->object.shield_damage_decay_timer != NONE)
			{
				real current_delay = 0.0f;
				real current_decay = DAMAGE_DECAY_RATE;
				real recent_delay = RECENT_DAMAGE_DECAY_DELAY;
				real recent_decay = DAMAGE_DECAY_RATE;

				object->object.shield_damage_decay_timer++;

				if (object->object.type == _object_type_biped && ((unit_datum *)object)->unit.actor_index != NONE)
				{
					actor_datum *actor = actor_get(((unit_datum *)object)->unit.actor_index);
					character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);

					if (vitality_properties != NULL)
					{
						current_delay = vitality_properties->runtime_current_damage_decay_delay;
						current_decay = vitality_properties->runtime_current_damage_decay_rate;
						recent_delay = vitality_properties->runtime_recent_damage_decay_delay;
						recent_decay = vitality_properties->runtime_recent_damage_decay_rate;
					}
				}

				if (object->object.shield_damage_decay_timer >= current_delay)
				{
					object->object.current_shield_damage -= current_decay;
				}
				if (object->object.shield_damage_decay_timer >= recent_delay)
				{
					object->object.recent_shield_damage -= recent_decay;
				}

				object->object.current_shield_damage = MAX(0.0f, object->object.current_shield_damage);
				object->object.recent_shield_damage = MAX(0.0f, object->object.recent_shield_damage);

				if (object->object.current_shield_damage == 0.0f && object->object.recent_shield_damage == 0.0f)
				{
					object->object.shield_damage_decay_timer = NONE;
				}
			}
		}
	}
}

void damage_data_new(damage_data *damage_data, long definition_index)
{
	csmemset(damage_data, 0, sizeof(*damage_data));
	damage_data->definition_index = definition_index;
	damage_data->global_material_index = k_global_material_index_none;
	damage_data->owner_player_index = NONE;
	damage_data->owner_object_index = NONE;
	damage_data->owner_team_index = NONE;
	damage_data->location.cluster_index = NONE;
	damage_data->scale = 1.0f;
	damage_data->multiplier = 1.0f;
}

bool object_restore_body(long object_index)
{
	object_datum *object = object_get(object_index);
	bool restored = false;

	if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit) && object->object.body_vitality < 1.0f)
	{
		object->object.body_vitality = 1.0f;
		restored = true;
	}

	return restored;
}

void object_deplete_body(long object_index)
{
	object_datum *object = object_get(object_index);

	if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
	{
		SET_FLAG(object->object.damage_flags, _object_dead_bit, true);

		object_definition *object_definition = object_definition_get(object->definition_index);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
			c_damage_resistance_wrapper wrapper;

			wrapper.initialize(model_definition);

			if (wrapper.valid())
			{
				damage_effect_new_on_object(wrapper.get_body_depleted_effect_index(), object_index);
			}
		}

		if (object->object.type == _object_type_vehicle)
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);

				if (child_object->object.type == _object_type_biped)
				{
					unit_datum *unit = (unit_datum *)child_object;

					if (unit->unit.player_index != NONE && cheat.deathless_player)
					{
					}
					else if (unit->unit.parent_seat_index != NONE)
					{
						unit_kill(child_object_index);
					}
				}

				child_object_index = child_object->object.next_object_index;
			}
		}

		object_deplete_shield(object_index);
	}
}

void object_deplete_shield(long object_index)
{
	object_datum *object = object_get(object_index);

	if (!TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
	{
		object_definition *object_definition = object_definition_get(object->definition_index);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
			c_damage_resistance_wrapper wrapper;

			wrapper.initialize(model_definition);

			if (wrapper.valid())
			{
				damage_effect_new_on_object(wrapper.get_shield_depleted_effect_index(), object_index);
			}
		}

		object->object.current_shield_damage = 0.0f;
		SET_FLAG(object->object.damage_flags, _object_shield_depleted_bit, true);
		object_set_model_state(object_index, NONE, _model_state_shield_inactive);
	}
}

bool object_double_charge_shield(long object_index)
{
	object_datum *object = object_get(object_index);
	bool charged = object->object.shield_vitality <= 1.0f;

	if (charged)
	{
		SET_FLAG(object->object.damage_flags, _object_shield_over_charging_bit, true);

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
	object_definition *object_definition = object_definition_get(object->definition_index);

	object_deplete_body(object_index);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		c_damage_resistance_wrapper wrapper;

		wrapper.initialize(model_definition);

		if (wrapper.valid())
		{
			damage_effect_new_on_object(wrapper.get_body_destroyed_effect_index(), object_index);
		}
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

void area_of_effect_cause_damage(damage_data *damage_data, long unlucky_object_index)
{
	long object_indices[64];
	long i;
	damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
	real radius = MAX(damage_effect_definition->cutoff_radius, damage_effect_definition->ai_stun_radius);
	long object_count = objects_in_sphere(0, 0, &damage_data->location, &damage_data->origin, radius, object_indices, NUMBEROF(object_indices));

	for (i = 0; i < object_count; i++)
	{
		area_of_effect_cause_damage_to_object(damage_data, object_indices[i], false);
	}

	breakable_surface_damage_area_of_effect(damage_data);
}

bool area_effect_damages_object(long object_index, damage_data *damage_data)
{
	object_datum *object = object_get(object_index);
	damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
	bool result = false;

	if (TEST_FLAG(object->object.flags, _object_hidden_bit))
	{
	}
	else
	{
		bool obstructed = true;

		collision_log_begin_user(THIS_FILE, 1481, _collision_user_area_damage);

		if (TEST_FLAG(_object_mask_unit, object->object.type) && damage_effect_definition->damage.area_of_effect_core_radius > _real_epsilon)
		{
			real_vector3d x_axis;
			real_vector3d y_axis;
			bool blocked = true;

			{
				real_vector3d core_axis;

				vector_from_points3d(&damage_data->epicenter, &object->object.bounding_sphere_center, &core_axis);
				normalize3d(perpendicular3d(&core_axis, &x_axis));
				normalize3d(cross_product3d(&core_axis, &x_axis, &y_axis));
			}

			for (long core_index = 0; core_index < NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS; core_index++)
			{
				real_vector3d offset;
				real_point3d offset_point;
				collision_result collision;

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

				collision_test_vector(_damage_area_of_effect_collision_flags, &damage_data->epicenter, &offset, object_get_ultimate_parent(object_index), &collision);
				offset_point = collision.point;
				blocked = collision_test_line(_damage_area_of_effect_collision_flags, &offset_point, &object->object.bounding_sphere_center, object_get_ultimate_parent(object_index), &collision);

				if (!blocked)
				{
					break;
				}
			}
		}
		else
		{
			collision_result collision;

			obstructed = collision_test_line(_damage_area_of_effect_collision_flags, &damage_data->epicenter, &object->object.bounding_sphere_center, object_get_ultimate_parent(object_index), &collision);
		}

		collision_log_end_user(THIS_FILE, 1551);

		if (obstructed)
		{
		}
		else if (TEST_FLAG(damage_effect_definition->damage.flags, _damage_does_not_hurt_owner_bit) && object_index == damage_data->owner_object_index)
		{
		}
		else if (TEST_FLAG(damage_effect_definition->damage.flags, _damage_does_not_hurt_friends_bit) &&
			!game_team_is_enemy(object->object.owner_team_index, damage_data->owner_team_index))
		{
		}
		else
		{
			result = true;
		}
	}

	return result;
}

static void area_of_effect_cause_damage_to_object(damage_data *damage_data, long object_index, bool damage_next_object)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
		bool did_damage = false;
		bool infection_form = false;
		c_damage_resistance_wrapper wrapper;
		bool damage_object = area_effect_damages_object(object_index, damage_data);

		wrapper.initialize(model_definition);

		if (damage_object && TEST_FLAG(damage_effect_definition->damage.flags, _damage_infection_form_pop_bit))
		{
			damage_object = false;

			if (TEST_FLAG(_object_mask_unit, object->object.type))
			{
				unit_definition *unit_definition = unit_definition_get(object->definition_index);

				if (TEST_FLAG(unit_definition->unit.flags, _unit_is_inconsequential_bit) && object_index != damage_data->owner_object_index)
				{
					real toughness = game_difficulty_get_value(_game_difficulty_infection_form_toughness);

					damage_object = true;

					if ((toughness > 0.0f || TEST_FLAG(damage_effect_definition->damage.flags, _damage_does_not_hurt_infection_forms_bit)) &&
						TEST_FLAG(damage_data->flags, _damage_damaged_one_object_bit))
					{
						damage_object = false;
					}

					if (toughness > 0.0f && _real_random(get_global_random_seed_address(), THIS_FILE, 1624) < toughness / 4.0f)
					{
						damage_object = false;
					}

					infection_form = true;
				}
			}
		}

		SET_FLAG(damage_data->flags, _damage_area_of_effect_bit, true);

		if (damage_object)
		{
			real distance;
			real scale;
			real falloff_range;

			vector_from_points3d(&damage_data->epicenter, &object->object.bounding_sphere_center, &damage_data->direction);
			distance = normalize3d(&damage_data->direction);
			falloff_range = damage_effect_definition->cutoff_radius - damage_effect_definition->falloff_radius;
			scale = falloff_range > 0.0f ? 1.0f - (distance - damage_effect_definition->falloff_radius) / falloff_range : 1.0f;
			scale = PIN(scale, 0.0f, 1.0f);

			if (!TEST_FLAG(damage_effect_definition->flags, _damage_effect_dont_scale_damage_by_distance_bit))
			{
				damage_data->scale = scale;
			}

			if (scale > 0.0f)
			{
				did_damage = true;
				object_cause_damage_simple(damage_data, object_index);
			}

			if (TEST_FLAG(_object_mask_unit, object->object.type))
			{
				unit_datum *unit = (unit_datum *)object;

				if (unit->unit.actor_index != NONE && distance < damage_effect_definition->ai_stun_radius)
				{
					match_assert(THIS_FILE, 1680, damage_effect_definition->ai_stun_radius > 0);

					real stun = (damage_effect_definition->ai_stun_max - damage_effect_definition->ai_stun_min) * (damage_effect_definition->ai_stun_radius - distance) / damage_effect_definition->ai_stun_radius + damage_effect_definition->ai_stun_min;

					ai_handle_stun(object_index, stun, &damage_data->direction);
				}
			}

			if (wrapper.valid() && wrapper.test_flag(_damage_resistance_children_take_area_damage_bit) && object->object.first_child_object_index != NONE)
			{
				area_of_effect_cause_damage_to_object(damage_data, object->object.first_child_object_index, true);
			}
		}

		if (infection_form)
		{
			if (damage_object && !did_damage)
			{
			}
			else
			{
				SET_FLAG(damage_data->flags, _damage_damaged_one_object_bit, true);
			}
		}
	}

	if (damage_next_object && object->object.next_object_index != NONE)
	{
		area_of_effect_cause_damage_to_object(damage_data, object->object.next_object_index, true);
	}
}

void object_cause_damage_simple(damage_data *damage_data, long object_index)
{
	object_cause_damage(damage_data, object_index, NONE, NONE, NONE, NULL);
}

void object_cause_damage(damage_data *damage_data, long object_index, short node_index, short region_index, short material_index, real_vector3d const *object_normal)
{
	static profile_section profile_section_object_cause_damage = { "object_cause_damage", NONE, true };

	profile_enter(profile_section_object_cause_damage);

	damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
	damage_definition *damage_definition = &damage_effect_definition->damage;
	bool damage_adjusted_for_difficulty = false;
	real total_damage;
	bool allow_parent_body_damage_shielding = true;

	match_assert(THIS_FILE, 1768, region_index==NONE || (region_index>=0 && region_index<MAXIMUM_REGIONS_PER_MODEL));

	debug_damage_this_event = damage_data->owner_player_index != NONE;

	if (debug_damage_this_event)
	{
		global_debug_damage_object_index = object_index;
	}

	if (debug_damage_this_event && debug_damage_verbose)
	{
		object_datum *debug_object = object_get(object_index);

		error(_error_silent, "damaging '%s' 0x%08lx with '%s'", tag_name_strip_path(tag_get_name(debug_object->definition_index)), object_index, tag_name_strip_path(tag_get_name(damage_data->definition_index)));
	}

	{
		real damage_maximum = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1784, damage_definition->damage_lower_bound, damage_definition->damage_upper_bound);

		total_damage = (1.0f - damage_data->scale) * damage_definition->damage_minimum + damage_data->scale * damage_maximum;
		total_damage *= damage_data->multiplier;

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "damage min %.1f max (%.1f-%.1f, random=%.1f) scale %.3f mult %.3f= %.1f", damage_definition->damage_minimum, damage_definition->damage_lower_bound, damage_definition->damage_upper_bound, damage_maximum, damage_data->scale, damage_data->multiplier, total_damage);
		}
	}

	if (damage_data->owner_object_index != NONE)
	{
		long owner_unit_index = damage_data->owner_object_index;
		unit_datum *owner_unit = unit_try_and_get(owner_unit_index);

		if (owner_unit != NULL)
		{
			if (owner_unit->unit.gunner_object_index != NONE)
			{
				owner_unit_index = owner_unit->unit.gunner_object_index;
				owner_unit = unit_get(owner_unit_index);
			}

			long owner_actor_index = owner_unit->unit.swarm_actor_index != NONE ? owner_unit->unit.swarm_actor_index : owner_unit->unit.actor_index;

			if (owner_actor_index != NONE && TEST_FLAG(global_damage_control_flags, _damage_control_adjust_ai_bit))
			{
				ai_adjust_damage(owner_actor_index, damage_data, &total_damage);

				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "ai adjusted damage to %.1f", total_damage);
				}
			}
		}
	}

	if (game_engine_running() && TEST_FLAG(global_damage_control_flags, _damage_control_adjust_game_engine_bit))
	{
		real multiplier = game_engine_get_damage_multiplier(get_player_index_from_object_or_parents(damage_data->owner_object_index), get_player_index_from_object_or_parents(object_index));

		total_damage *= multiplier;

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "multiplayer game engine multiplier= %.3f, adjusted damage %.1f", multiplier, total_damage);
		}
	}
	else if (damage_data->owner_team_index != NONE &&
		game_is_campaign() &&
		game_team_is_enemy(damage_data->owner_team_index, _campaign_team_player) &&
		TEST_FLAG(global_damage_control_flags, _damage_control_adjust_campaign_bit))
	{
		real multiplier = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

		total_damage *= multiplier;
		damage_adjusted_for_difficulty = true;

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "difficulty multiplier= %.3f, adjusted damage %.1f", multiplier, total_damage);
		}
	}

	{
		long damaged_object_count = 0;
		long damaged_object_indices[MAXIMUM_OBJECTS_DAMAGED_AT_ONCE];
		bool caused_damage = false;

		if (TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) || TEST_FLAG(damage_data->flags, _damage_kill_instantly_bit))
		{
			damaged_object_indices[damaged_object_count++] = object_index;
		}
		else
		{
			for (long damaged_object_index = object_index; damaged_object_index != NONE; damaged_object_index = object_get(damaged_object_index)->object.parent_object_index)
			{
				match_assert(THIS_FILE, 1882, damaged_object_count<NUMBEROF(damaged_object_indices));
				damaged_object_indices[damaged_object_count++] = damaged_object_index;
			}
		}

		{
			object_datum *target_object = object_get(object_index);
			object_definition *object_definition = object_definition_get(target_object->definition_index);

			if (object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
				c_damage_resistance_wrapper wrapper;

				wrapper.initialize(model_definition);

				if (wrapper.valid())
				{
					allow_parent_body_damage_shielding = !wrapper.test_flag(_damage_resistance_parent_never_takes_body_damage_for_us_bit);
				}
			}

			if (!TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) &&
				target_object->object.type == _object_type_vehicle &&
				TEST_FLAG(global_damage_control_flags, _damage_control_apply_vehicle_passengers_bit))
			{
				unit_datum *vehicle = unit_get(object_index);
				unit_definition *definition = unit_definition_get(vehicle->definition_index);
				long child_index = vehicle->object.first_child_object_index;

				damage_data->multiplier = (1.0f - damage_definition->vehicle_passthrough_penalty) * definition->unit.child_damage_fraction;

				while (child_index != NONE)
				{
					object_datum *child_object = object_get(child_index);

					match_assert(THIS_FILE, 1925, damaged_object_count<NUMBEROF(damaged_object_indices));

					if (child_object->object.type == _object_type_biped)
					{
						unit_datum *child_unit = unit_get(child_index);
						bool should_damage = false;
						bool bypass_shields = false;

						if (child_unit->unit.player_index != NONE)
						{
							should_damage = true;
						}
						else if (child_index == vehicle->unit.driver_object_index)
						{
							should_damage = true;
							bypass_shields = true;
						}

						if (should_damage)
						{
							SET_FLAG(damage_data->flags, _damage_bypasses_shields_bit, bypass_shields);
							object_cause_damage_simple(damage_data, child_index);
							SET_FLAG(damage_data->flags, _damage_bypasses_shields_bit, false);
						}
					}

					child_index = child_object->object.next_object_index;
				}

				damage_data->multiplier = 1.0f;
			}
		}

		for (long damaged_object_number = 0; damaged_object_number < damaged_object_count; damaged_object_number++)
		{
			unit_datum *unit = unit_try_and_get(damaged_object_indices[damaged_object_number]);

			if (unit != NULL)
			{
				long user_index = USER_INDEX_FROM_UNIT_INDEX(damaged_object_indices[damaged_object_number]);

				if (user_index != NONE)
				{
					player_effect_start(user_index, damage_data, &damage_data->direction, damage_data->scale, total_damage);
				}
				else if (cheat.reflexive_damage_effects)
				{
					long first_user_index = players_first_active_user();

					if (first_user_index != NONE)
					{
						player_effect_start(first_user_index, damage_data, &damage_data->direction, damage_data->scale, total_damage);
					}
				}
			}
		}

		while (total_damage > 0.0f && damaged_object_count-- > 0)
		{
			long damaged_object_index = damaged_object_indices[damaged_object_count];
			object_datum *damaged_object = object_get(damaged_object_index);
			object_definition *damaged_object_definition = object_definition_get(damaged_object->definition_index);
			real shield_damage = 0.0f;
			real body_damage = 0.0f;
			unsigned long being_damaged_flags = 0;
			short body_part = NONE;

			if (damaged_object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(damaged_object_definition->object.model.index);
				c_damage_resistance_wrapper wrapper;

				wrapper.initialize(model_definition);

				if (wrapper.valid())
				{
					bool kill_instantly = TEST_FLAG(damage_data->flags, _damage_kill_instantly_bit);

					body_part = wrapper.get_body_part(node_index);

					if (damage_adjusted_for_difficulty)
					{
						being_damaged_flags |= FLAG(_object_being_damaged_multiplied_by_difficulty_bit);
					}

					if (damage_data->owner_team_index != NONE && !game_team_is_enemy(damaged_object->object.owner_team_index, damage_data->owner_team_index))
					{
						being_damaged_flags |= FLAG(_object_being_damaged_by_friendly_bit);
					}

					if (damaged_object_index == object_index && material_index != NONE)
					{
						s_model_material *model_material = TAG_BLOCK_GET_ELEMENT(&model_definition->materials, material_index, s_model_material);

						damage_data->global_material_index = model_material->runtime_material_index;
						wrapper.set_model_material(model_material);
					}

					if (cheat.omnipotent && damage_data->owner_player_index != NONE)
					{
						kill_instantly = true;
					}

					if (damage_definition->side_effect == _damage_side_effect_lethal_to_the_unsuspecting &&
						unit_unsuspecting(damaged_object_index, &damage_data->epicenter) &&
						!TEST_FLAG(damaged_object->object.damage_flags, _object_cannot_take_damage_bit) &&
						TEST_FLAG(global_damage_control_flags, _damage_control_kill_unsuspecting_bit))
					{
						kill_instantly = true;
					}

					if (kill_instantly && !TEST_FLAG(damaged_object->object.damage_flags, _object_dead_bit))
					{
						if (debug_damage_this_event && debug_damage_verbose)
						{
							error(_error_silent, "object is killed instantly");
						}

						damaged_object->object.body_vitality = 0.0f;
						object_deplete_body(damaged_object_index);
						being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit) | FLAG(_object_being_damaged_killed_instantly_bit);
					}

					if (!TEST_FLAG(damage_data->flags, _damage_bypasses_shields_bit) &&
						!TEST_FLAG(damage_definition->flags, _damage_skips_shields_bit) &&
						!wrapper.material_ignores_shields() &&
						damaged_object->object.maximum_shield_vitality > 0.0f &&
						TEST_FLAG(global_damage_control_flags, _damage_control_damage_shield_bit) &&
						(damaged_object_count == 0 || wrapper.test_flag(_damage_resistance_takes_shield_damage_for_children_bit)))
					{
						object_damage_shield(damaged_object_index, &wrapper, damage_definition, damage_data, &being_damaged_flags, &shield_damage, &total_damage);
					}

					if ((damaged_object_count == 0 ||
						(allow_parent_body_damage_shielding && wrapper.test_flag(_damage_resistance_takes_body_damage_for_children_bit) && TEST_FLAG(global_damage_control_flags, _damage_control_damage_body_bit))) &&
						!TEST_FLAG(damage_definition->flags, _damage_only_hurts_shields_bit))
					{
						if (wrapper.test_flag(_damage_resistance_only_hurt_by_explosives_bit) && !TEST_FLAG(damage_definition->flags, _damage_detonates_explosives_bit))
						{
							if (debug_damage_this_event && debug_damage_verbose)
							{
								error(_error_silent, "object is only hurt by explosives");
							}

							total_damage = 0.0f;
						}

						object_damage_body(
							damaged_object_index,
							damaged_object_count == 0 ? region_index : NONE,
							damaged_object_count == 0 ? node_index : NONE,
							damaged_object_count == 0 ? object_normal : NULL,
							&wrapper,
							damage_definition,
							damage_data,
							&being_damaged_flags,
							&body_damage,
							total_damage);
						damaged_object_count = 0;
					}

					if (!caused_damage && (shield_damage > _real_epsilon || body_damage > _real_epsilon))
					{
						if (shield_damage > body_damage)
						{
							damage_data->global_material_index = wrapper.get_global_shield_material_index();
							damage_data->material_effect_scale = damaged_object->object.shield_vitality;
						}
						else
						{
							damage_data->material_effect_scale = PIN(damaged_object->object.body_vitality, 0.0f, 1.0f);
						}

						if ((debug_damage || debug_damage_verbose) && damaged_object_index == global_debug_damage_object_index)
						{
							s_global_material_definition *global_material = global_get_material(damage_data->global_material_index);
							real material_scale = 1.0f;

							if (global_material != NULL)
							{
								material_scale = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage, global_material->general_armor, global_material->specific_armor);
							}

							console_printf("armor types: \"%s\" \"%s\" ",
								global_material == NULL ? "NONE" : string_id_get_string_const(global_material->general_armor),
								global_material == NULL ? "NONE" : string_id_get_string_const(global_material->specific_armor));
							console_printf("damage types: \"%s\" \"%s\" ",
								string_id_get_string_const(damage_definition->general_damage),
								string_id_get_string_const(damage_definition->specific_damage));
							console_printf("m=%0.2f k=%0.2f S[%3.2f] B[%3.2f]", material_scale, damage_data->scale, shield_damage, body_damage);
						}

						caused_damage = true;
					}
				}
			}

			object_damage_aftermath(damaged_object_index, damage_data, being_damaged_flags, shield_damage, body_damage, body_part);

			if (TEST_FLAG(being_damaged_flags, _object_being_damaged_body_destroyed_bit))
			{
				object_delete(damaged_object_index);
			}
		}
	}

	debug_damage_this_event = false;

	profile_exit(profile_section_object_cause_damage);
}

static long get_player_index_from_object_or_parents(long object_index)
{
	long player_index = NONE;
	long current_object_index;

	for (current_object_index = object_index; current_object_index != NONE; current_object_index = object_get(current_object_index)->object.parent_object_index)
	{
		long unit_index = current_object_index;
		unit_datum *unit = unit_try_and_get(current_object_index);

		if (unit != NULL)
		{
			player_index = player_index_from_unit_index(unit_index);
			break;
		}
	}

	return player_index;
}

void object_can_take_damage(long object_list_index)
{
	long reference_index;

	for (long object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit, false);
	}
}

void object_cannot_take_damage(long object_list_index)
{
	long reference_index;

	for (long object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit, true);
	}
}

void object_set_ranged_attack_inhibited(long object_index, bool inhibited)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_ranged_attack_inhibited_bit, inhibited);
	}
}

void object_set_melee_attack_inhibited(long object_index, bool inhibited)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_melee_attack_inhibited_bit, inhibited);
	}
}

void object_get_material(long object_index, long collision_material_index, short *model_material_index, s_global_material_index *global_material_index)
{
	long material_index = NONE;
	s_global_material_index global_material_type = k_global_material_index_none;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = object_definition_get(object->definition_index);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

			for (long index = 0; index < model_definition->materials.count; index++)
			{
				s_model_material *model_material = TAG_BLOCK_GET_ELEMENT(&model_definition->materials, index, s_model_material);

				if (model_material->runtime_collision_material_index == collision_material_index)
				{
					material_index = index;
					global_material_type = model_material->runtime_material_index;
					break;
				}
			}
		}
	}
	else
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();

		if (collision_material_index >= 0 && collision_material_index < structure_bsp->collision_materials.count)
		{
			structure_collision_material *collision_material = TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_materials, collision_material_index, structure_collision_material);

			material_index = collision_material_index;
			global_material_type = collision_material->runtime_global_material_type;
		}
	}

	if (model_material_index != NULL)
	{
		*model_material_index = material_index;
	}
	if (global_material_index != NULL)
	{
		*global_material_index = global_material_type;
	}
}

/* ---------- private code */

static void object_damage_body(long object_index, short region_index, short node_index, real_vector3d const *object_normal, c_damage_resistance_wrapper const *damage_wrapper, damage_definition const *damage_definition, damage_data const *damage_data, unsigned long *being_damaged_flags, real *body_damage_reference, real total_damage)
{
	object_datum *object = object_get(object_index);
	real body_damage = total_damage;

	match_assert(THIS_FILE, 2369, damage_wrapper->valid());

	if (TEST_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit))
	{
		body_damage = 0.0f;
	}
	else if (damage_wrapper->test_flag(_damage_resistance_only_hurt_while_occupied_bit) &&
		object->object.type == _object_type_vehicle &&
		unit_get(object_index)->unit.driver_object_index == NONE)
	{
		body_damage = 0.0f;
	}
	else
	{
		bool ignore_difficulty = damage_definition->category == _damage_category_falling;
		real maximum_body_vitality = object_get_maximum_body_vitality(object_index, ignore_difficulty);
		real one_over_maximum_body_vitality = maximum_body_vitality > 0.0f ? 1.0f / maximum_body_vitality : 0.0f;

		if (TEST_FLAG(*being_damaged_flags, _object_being_damaged_by_friendly_bit))
		{
			body_damage *= 1.0f - damage_wrapper->get_friendly_damage_resistance();

			if (debug_damage_this_event && debug_damage_verbose)
			{
				error(_error_silent, "friendly damage resistance %.3f, effective damage %.1f", damage_wrapper->get_friendly_damage_resistance(), body_damage);
			}

			if (TEST_FLAG(*being_damaged_flags, _object_being_damaged_multiplied_by_difficulty_bit))
			{
				real difficulty_scale = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

				if (difficulty_scale > 0.0f)
				{
					body_damage *= 1.0f / difficulty_scale;

					if (debug_damage_this_event && debug_damage_verbose)
					{
						error(_error_silent, "reversing difficulty multiplier %.3f, effective damage %.1f", difficulty_scale, body_damage);
					}
				}
			}
		}

		if (global_get_material(damage_data->global_material_index))
		{
			real material_adjustment = damage_armor_table_lookup(
				damage_definition->general_damage,
				damage_definition->specific_damage,
				global_get_material(damage_data->global_material_index)->general_armor,
				global_get_material(damage_data->global_material_index)->specific_armor);

			body_damage *= material_adjustment;
		}

		if (body_damage > 0.0f && damage_wrapper->material_is_headshotable())
		{
			if (TEST_FLAG(damage_definition->flags, _damage_can_cause_headshots_bit))
			{
				if (game_is_campaign() &&
					object->object.type == _object_type_biped &&
					unit_get(object_index)->unit.player_index != NONE)
				{
				}
				else
				{
					if (debug_damage_this_event && debug_damage_verbose)
					{
						error(_error_silent, "headshot, instant death");
					}

					object->object.body_vitality = 0.0f;
					*being_damaged_flags |= FLAG(_object_being_damaged_killed_instantly_bit);

					if (game_is_multiplayer())
					{
						*being_damaged_flags |= FLAG(_object_being_damaged_force_hard_ping_bit);
					}
				}
			}
			else if (TEST_FLAG(damage_definition->flags, _damage_can_cause_multiplayer_headshots_bit) && game_is_multiplayer())
			{
				body_damage *= 2.0f;

				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "multiplayer headshot, extra damage, effective damage %.1f", body_damage);
				}

				if (body_damage > object->object.body_vitality * maximum_body_vitality)
				{
					*being_damaged_flags |= FLAG(_object_being_damaged_force_hard_ping_bit);
				}
			}
		}

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "body takes %.1f damage, now at %.3f of max", body_damage, object->object.body_vitality);
		}

		if (damage_wrapper->uses_damage_sections())
		{
			body_damage = damage_wrapper->apply_damage_to_damage_section(object_index, object, body_damage * one_over_maximum_body_vitality) * maximum_body_vitality;
		}
		else
		{
			damage_wrapper->apply_region_damage(region_index, object_index, object, body_damage, being_damaged_flags);
		}

		object->object.body_vitality -= body_damage * one_over_maximum_body_vitality;
		object->object.body_damage_decay_timer = 0;
		object->object.current_body_damage = CEILING(object->object.current_body_damage + body_damage, 1.0f);
		object->object.recent_body_damage = CEILING(object->object.recent_body_damage + body_damage, 1.0f);

		if (cheat.valhalla)
		{
			if (object->object.body_vitality < 0.0f && TEST_FLAG(_object_mask_unit, object->object.type))
			{
				object->object.body_vitality = 0.0f;
			}
		}
		else if (cheat.deathless_player && object->object.body_vitality < 0.0f && object_is_or_contains_player(object_index))
		{
			object->object.body_vitality = 0.0f;
		}

		{
			real body_vitality = object_get_actual_body_vitality(object_index, false);

			if (damage_wrapper->get_body_destroyed_threshold() < 0.0f && damage_wrapper->get_body_destroyed_threshold() > body_vitality)
			{
				object_destroy(object_index);
				*being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit) | FLAG(_object_being_damaged_body_destroyed_bit);
			}
			else if (body_vitality < 0.0f)
			{
				if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
				{
					damage_wrapper->destroy_all_regions(object_index);
					object_deplete_body(object_index);
					*being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit);
				}
			}
			else
			{
				damage_wrapper->test_and_fire_body_damaged_effect(body_vitality, object_index, object);
			}
		}

		damage_wrapper->do_damage_effects(damage_data, damage_definition, object_index, node_index, object_normal, body_damage);

		if (body_damage > 0.0f)
		{
			object->object.body_stun_ticks = BODY_RESTORE_TICKS;
		}
	}

	*body_damage_reference = body_damage;
}

real c_damage_resistance_wrapper::apply_damage_to_damage_section(long object_index, object_datum *object, real body_damage) const
{
	if (m_damage_info != NULL && m_model_material != NULL)
	{
		long damage_section_index = m_model_material->damage_section_index;

		if (damage_section_index >= 0 && damage_section_index < m_damage_info->damage_sections.count)
		{
			s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&m_damage_info->damage_sections, damage_section_index, s_model_damage_section const);

			if (damage_section->vitality > 0.0f)
			{
				real section_relative_damage = body_damage / damage_section->vitality;
				long new_section_damage = object->object.damage_section_damage[damage_section_index] + 255.0f * section_relative_damage;

				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "damage section \"%s\" recieves %f damage", string_id_get_string_const(damage_section->name), section_relative_damage);
				}

				object->object.damage_section_damage[damage_section_index] = PIN(new_section_damage, 0, UNSIGNED_CHAR_MAX);

				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "damage section \"%s\" damage level now %f", string_id_get_string_const(damage_section->name), object->object.damage_section_damage[damage_section_index] / 255.0f);
				}

				while (object->object.damage_section_responses[damage_section_index] < damage_section->instantaneous_responses.count)
				{
					s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_responses, object->object.damage_section_responses[damage_section_index], s_instantaneous_damage_response const);

					if (object->object.damage_section_damage[damage_section_index] / 255.0f >= response->damage_threshold)
					{
						if (response->transition_region_swap.runtime_region_index != NONE)
						{
							object_set_model_state(object_index, response->transition_region_swap.runtime_region_index, response->transition_region_swap.new_state);
						}

						if (response->transition_effect.index != NONE)
						{
							object_marker marker;
							long found_marker_count = object_get_markers_by_string_id(object_index, response->transition_effect_marker_name, &marker, 1);

							if (response->transition_effect_marker_name != NONE && response->transition_effect_marker_name != _string_id_empty_string && found_marker_count == 0)
							{
								error(_error_silent, "### transition effect error: marker <%s> not found", string_id_get_string_const(response->transition_effect_marker_name));
							}

							if (found_marker_count == 0)
							{
								damage_effect_new_on_object(response->transition_effect.index, object_index);
							}
							else
							{
								string_id marker_name = response->transition_effect_marker_name;

								effect_new_attached_from_markers(
									response->transition_effect.index,
									NONE,
									object_index,
									marker.node_index,
									1,
									&marker_name,
									&marker.matrix.position,
									&marker.matrix.forward,
									1.0f,
									1.0f,
									NULL,
									NULL);
							}
						}

						if (TEST_FLAG(response->response_flags, _damage_response_inhibits_melee_attack_bit))
						{
							SET_FLAG(object->object.damage_flags, _object_melee_attack_inhibited_bit, true);
						}
						if (TEST_FLAG(response->response_flags, _damage_response_inhibits_ranged_attack_bit))
						{
							SET_FLAG(object->object.damage_flags, _object_ranged_attack_inhibited_bit, true);
						}
						if (TEST_FLAG(response->response_flags, _damage_response_inhibits_walking_bit))
						{
							SET_FLAG(object->object.damage_flags, _object_walking_inhibited_bit, true);
						}
						if (TEST_FLAG(response->response_flags, _damage_response_forces_drop_weapon_bit))
						{
							SET_FLAG(object->object.damage_flags, _object_cannot_hold_weapon_bit, true);
						}
						if (TEST_FLAG(response->response_flags, _damage_response_forces_object_to_die_bit))
						{
							object_deplete_body(object_index);
						}

						object->object.damage_section_responses[damage_section_index]++;
					}
					else
					{
						break;
					}
				}

				if (TEST_FLAG(damage_section->flags, _damage_section_absorbs_body_damage_bit))
				{
					if (debug_damage_this_event && debug_damage_verbose)
					{
						error(_error_silent, "damage section \"%s\" absorbs all damage", string_id_get_string_const(damage_section->name));
					}

					body_damage = 0.0f;
				}
			}
		}
		else
		{
			error(_error_silent, "###ERROR object %s invalid damage section %d>=%d", tag_get_name(object->definition_index), damage_section_index, m_damage_info->damage_sections.count);
		}
	}

	return body_damage;
}

static bool object_is_or_contains_player(long object_index)
{
	object_datum *object = object_get(object_index);
	bool player_controlled = false;

	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		player_controlled = unit_get(object_index)->unit.player_index != NONE;
	}

	if (!player_controlled && object->object.type == _object_type_vehicle)
	{
		long child_object_index = object->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (TEST_FLAG(_object_mask_unit, child_object->object.type))
			{
				unit_datum *child_unit = (unit_datum *)child_object;

				if (child_unit->unit.player_index != NONE)
				{
					player_controlled = true;
					break;
				}
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	return player_controlled;
}

static void object_damage_shield(long object_index, c_damage_resistance_wrapper const *damage_wrapper, damage_definition const *damage_definition, damage_data const *damage_data, unsigned long *being_damaged_flags, real *shield_damage_reference, real *total_damage_reference)
{
	object_datum *object = object_get(object_index);
	real total_damage = *total_damage_reference;
	real shield_damage = MAX(total_damage, 0.0f);
	real initial_shield_vitality;

	object->object.shield_vitality = MAX(object->object.shield_vitality, 0.0f);
	initial_shield_vitality = object->object.shield_vitality;

	if (object->object.shield_vitality == 0.0f)
	{
		shield_damage = 0.0f;
	}
	else if (TEST_FLAG(object->object.damage_flags, _object_shield_over_charging_bit))
	{
		shield_damage = total_damage;
		total_damage = 0.0f;
	}
	else if (TEST_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit))
	{
		shield_damage = 0.0f;
	}
	else
	{
		bool shield_unadjusted_by_difficulty = damage_definition->category == _damage_category_falling;
		real maximum_shield_vitality = object_get_maximum_shield_vitality(object_index, shield_unadjusted_by_difficulty);
		real one_over_maximum_shield_vitality = maximum_shield_vitality > 0.0f ? 1.0f / maximum_shield_vitality : 0.0f;
		s_global_material_definition *shield_material = global_get_material(damage_wrapper->get_global_shield_material_index());
		real shield_damage_multiplier = 1.0f;

		total_damage -= shield_damage;

		if (TEST_FLAG(*being_damaged_flags, _object_being_damaged_by_friendly_bit) && TEST_FLAG(*being_damaged_flags, _object_being_damaged_multiplied_by_difficulty_bit))
		{
			real difficulty_scale = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

			if (difficulty_scale > _real_epsilon)
			{
				shield_damage_multiplier *= 1.0f / difficulty_scale;
			}
		}

		if (shield_material != NULL)
		{
			real shield_material_scale = damage_armor_table_lookup(
				damage_definition->general_damage,
				damage_definition->specific_damage,
				global_get_material(damage_wrapper->get_global_shield_material_index())->general_armor,
				global_get_material(damage_wrapper->get_global_shield_material_index())->specific_armor);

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
		object->object.shield_vitality -= shield_damage * one_over_maximum_shield_vitality;

		if (object->object.shield_vitality > 0.0f && damage_definition->side_effect == _damage_side_effect_emp)
		{
			object->object.shield_vitality = 0.0f;
		}

		if (object->object.shield_vitality <= 0.0f)
		{
			if (object->object.shield_vitality < 0.0f)
			{
				real excess_damage = (-object->object.shield_vitality) * maximum_shield_vitality;

				if (excess_damage > 0.0f && shield_damage_multiplier > _real_epsilon)
				{
					total_damage += (1.0f / shield_damage_multiplier) * excess_damage;
				}

				object->object.shield_vitality = 0.0f;
			}

			if (!TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
			{
				object_deplete_shield(object_index);
				*being_damaged_flags |= FLAG(_object_being_damaged_shield_depleted_bit);
			}
		}

		damage_wrapper->test_and_fire_shield_damaged_effect(object_index, object);

		if (shield_damage > _real_epsilon && !TEST_FLAG(object->object.damage_flags, _object_shield_damage_scripted_bit))
		{
			real normalized_damage = (initial_shield_vitality - object->object.shield_vitality) * maximum_shield_vitality;

			object->object.shield_damage_decay_timer = 0;

			if (!TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
			{
				object->object.current_shield_damage = 1.0f;
			}

			object->object.recent_shield_damage = CEILING(object->object.recent_shield_damage + normalized_damage, 1.0f);
			object->object.current_shield_damage = CEILING(object->object.current_shield_damage, 1.0f);
		}

		if (shield_damage >= damage_wrapper->get_minimum_shield_stun_damage() || object->object.shield_vitality == 0.0f)
		{
			object->object.shield_stun_ticks = (short)(damage_wrapper->get_shield_stun_time() * TICKS_PER_SECOND);
		}
	}

	*shield_damage_reference = shield_damage;
	*total_damage_reference = total_damage;
}

static void object_damage_aftermath(long object_index, damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, short body_part)
{
	static profile_section profile_section_object_damage_aftermath = { "object_damage_aftermath", NONE, true };

	profile_enter(profile_section_object_damage_aftermath);

	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);

	if (object_definition->object.acceleration_scale > _real_epsilon)
	{
		real_vector3d acceleration;
		real_vector3d adjusted_direction = damage_data->direction;

		adjusted_direction.k += DAMAGE_ACCELERATION_UPWARD_BIAS;
		normalize3d(&adjusted_direction);
		scale_vector3d(&adjusted_direction, object_definition->object.acceleration_scale * damage_effect_definition->damage.instantaneous_acceleration / TICKS_PER_SECOND, &acceleration);

		switch (object->object.type)
		{
		case _object_type_scenery:
			scenery_accelerate(object_index, &acceleration);
			break;
		case _object_type_projectile:
			projectile_accelerate(object_index, &acceleration);
			break;
		case _object_type_weapon:
		case _object_type_equipment:
		case _object_type_garbage:
			item_accelerate(object_index, &acceleration, damage_data->scale > 0.5f && TEST_FLAG(damage_effect_definition->damage.flags, _damage_detonates_explosives_bit));
			break;
		case _object_type_biped:
		case _object_type_vehicle:
			{
				unit_datum *unit = (unit_datum *)object;

				if (damage_effect_definition->damage.instantaneous_acceleration > _real_epsilon && !TEST_FLAG(unit->unit.flags, _unit_impervious_bit))
				{
					if (object->object.type == _object_type_biped)
					{
						biped_accelerate(object_index, &acceleration);
					}
					else if (object->object.type == _object_type_vehicle)
					{
						if (TEST_FLAG(damage_effect_definition->damage.flags, _damage_detonates_explosives_bit))
						{
							scale_vector3d(&acceleration, 2.0f, &acceleration);
						}

						vehicle_accelerate(object_index, &acceleration);
					}
				}
			}
			break;
		}
	}

	if (game_engine_can_score() && !TEST_FLAG(damage_data->flags, _damage_no_statistics_bit))
	{
		game_statistics_record_damage(object_index, shield_damage + body_damage, damage_data->owner_player_index, damage_data->owner_object_index, damage_data->owner_team_index);

		if (TEST_FLAG(being_damaged_flags, _object_being_damaged_body_depleted_bit))
		{
			game_statistics_record_kill(object_index, damage_data->owner_player_index, damage_data->owner_object_index, damage_data->owner_team_index);
		}
	}
	else if (game_engine_can_score())
	{
		long player_index = player_index_from_unit_index(object_index);

		game_engine_player_killed(player_index, object_index, player_index, true);
	}

	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		unit_damage_aftermath(object_index, damage_data, being_damaged_flags, shield_damage, body_damage, body_part);
	}

	profile_exit(profile_section_object_damage_aftermath);
}

static void damage_effect_new_on_object(long effect_definition_index, long object_index)
{
	effect_new_from_object(effect_definition_index, object_index, object_index, 0.0f, 0.0f, NULL, NULL);
}

static void damage_effect_new_at_location(long effect_definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal)
{
	string_id effect_marker_names[NUMBER_OF_DAMAGE_EFFECT_MARKERS] =
	{
		_string_id_normal,
		_string_id_incident,
		_string_id_negative_incident,
		_string_id_reflection,
		_string_id_gravity
	};
	real_vector3d effect_vectors[NUMBER_OF_DAMAGE_EFFECT_MARKERS];
	real_point3d effect_points[NUMBER_OF_DAMAGE_EFFECT_MARKERS];
	real_vector3d approximate_incident;
	short marker_index;

	effect_vectors[_damage_effect_marker_gravity] = *global_down3d;
	approximate_incident = *direction;

	if (normalize3d(&approximate_incident) == 0.0f)
	{
		approximate_incident = *global_forward3d;
	}

	effect_vectors[_damage_effect_marker_negative_incident] = approximate_incident;
	scale_vector3d(&approximate_incident, -1.0f, &effect_vectors[_damage_effect_marker_incident]);

	if (normal == NULL)
	{
		real_point3d object_origin;
		real_vector3d approximate_normal;

		object_get_origin(object_index, &object_origin);
		vector_from_points3d(&object_origin, position, &approximate_normal);

		if (normalize3d(&approximate_normal) == 0.0f)
		{
			object_datum *object = object_get(object_index);

			approximate_normal = object->object.forward;
		}

		effect_vectors[_damage_effect_marker_normal] = approximate_normal;
		reflect_vector3d(&approximate_incident, &approximate_normal, &effect_vectors[_damage_effect_marker_reflection]);
	}
	else
	{
		effect_vectors[_damage_effect_marker_normal] = *normal;
		reflect_vector3d(&approximate_incident, normal, &effect_vectors[_damage_effect_marker_reflection]);
	}

	for (marker_index = 0; marker_index < NUMBER_OF_DAMAGE_EFFECT_MARKERS; marker_index++)
	{
		effect_points[marker_index] = *position;
	}

	if (object_index != NONE && node_index != NONE)
	{
		effect_new_attached_from_markers(
			effect_definition_index,
			object_index,
			object_index,
			node_index,
			NUMBER_OF_DAMAGE_EFFECT_MARKERS,
			effect_marker_names,
			effect_points,
			effect_vectors,
			1.0f,
			0.0f,
			NULL,
			NULL);
	}
	else
	{
		effect_new_unattached_from_markers(
			effect_definition_index,
			object_index,
			global_zero_vector3d,
			NUMBER_OF_DAMAGE_EFFECT_MARKERS,
			effect_marker_names,
			effect_points,
			effect_vectors,
			1.0f,
			0.0f,
			NULL,
			NULL,
			false);
	}
}

static void object_destroy_region(long object_index, short region_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	match_assert(THIS_FILE, 2965, region_index>=0 && region_index<MAXIMUM_REGIONS_PER_MODEL);

	if (!TEST_FLAG(object->object.regions_destroyed_flags, region_index))
	{
		object_set_model_state(object_index, region_index, _model_state_destroyed);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

			if (model_definition->old_damage_info.count > 0)
			{
				damage_resistance *damage_resistance = TAG_BLOCK_GET_ELEMENT(&model_definition->old_damage_info, 0, ::damage_resistance);
				damage_region *region = TAG_BLOCK_GET_ELEMENT(&damage_resistance->regions, region_index, damage_region);

				if (region_index >= damage_resistance->regions.count)
				{
					char const *object_name = tag_get_name(object->definition_index);

					error(_error_silent, "object_destroy_region: object %s does not have enough damage_resistance regions (expected %d < %d)", object_name, region_index, damage_resistance->regions.count);
				}
				else
				{
					damage_effect_new_on_object(region->destroyed_effect.index, object_index);

					if (TEST_FLAG(region->flags, _object_region_inhibits_melee_attack_bit))
					{
						SET_FLAG(object->object.damage_flags, _object_melee_attack_inhibited_bit, true);
					}
					if (TEST_FLAG(region->flags, _object_region_inhibits_ranged_attack_bit))
					{
						SET_FLAG(object->object.damage_flags, _object_ranged_attack_inhibited_bit, true);
					}
					if (TEST_FLAG(region->flags, _object_region_inhibits_walking_bit))
					{
						SET_FLAG(object->object.damage_flags, _object_walking_inhibited_bit, true);
					}
					if (TEST_FLAG(region->flags, _object_region_forces_drop_weapon_bit))
					{
						SET_FLAG(object->object.damage_flags, _object_cannot_hold_weapon_bit, true);
					}
					if (TEST_FLAG(region->flags, _object_region_forces_object_to_die_bit))
					{
						object_deplete_body(object_index);
					}

					SET_FLAG(object->object.regions_destroyed_flags, region_index, true);
					object_type_handle_region_destroyed(object_index, region_index, region->flags);
				}
			}
		}
	}
}

void damage_control_get(char const *name)
{
	for (long flag_index = 0; flag_index < k_number_of_damage_control_flags; flag_index++)
	{
		if (strstr(global_damage_control_name_table[flag_index], name) || strcmp(name, "all") == 0)
		{
			console_printf(" %s: %s\n", global_damage_control_name_table[flag_index], TEST_FLAG(global_damage_control_flags, flag_index) ? "true" : "false");
		}
	}
}

void damage_control_set(char const *name, bool value)
{
	for (long flag_index = 0; flag_index < k_number_of_damage_control_flags; flag_index++)
	{
		if (strstr(global_damage_control_name_table[flag_index], name) || strcmp(name, "all") == 0)
		{
			SET_FLAG(global_damage_control_flags, flag_index, value);
			console_printf(" %s: %s\n", global_damage_control_name_table[flag_index], TEST_FLAG(global_damage_control_flags, flag_index) ? "true" : "false");
		}
	}
}

void render_debug_object_damage(void)
{
	if (debug_damage)
	{
		char textstring[2048];
		rectangle2d bounds = render.camera.window_bounds;

		bounds.x0 += 320;

		if (global_debug_damage_object_index == NONE)
		{
			_snprintf(textstring, sizeof(textstring), "no object to debug|n(point and press space)");
		}
		else
		{
			object_datum *object = object_try_and_get(global_debug_damage_object_index);

			if (object != NULL)
			{
				_snprintf(
					textstring,
					sizeof(textstring),
					"%s|nbody %0.3f|n  current %0.3f|n  recent %0.3f|nshield %0.3f|n  current %0.3f|n  recent %0.3f|n",
					strrchr(tag_get_name(object->definition_index), '\\'),
					object->object.body_vitality,
					object->object.current_body_damage,
					object->object.recent_body_damage,
					object->object.shield_vitality,
					object->object.current_shield_damage,
					object->object.recent_shield_damage);
			}
			else
			{
				global_debug_damage_object_index = NONE;
			}
		}

		draw_string_set_format(NONE, 0, 0);
		draw_string_set_color(global_real_argb_white);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, textstring);

		if (input_key_ticks_down(_key_space) > 0)
		{
			collision_result collision;
			real_vector3d v;
			long unit_index = USER_GET_UNIT_INDEX(render.user_index);

			scale_vector3d(&render.camera.forward, 50.0f, &v);

			if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_objects_bit), &render.camera.position, &v, unit_index, &collision))
			{
				match_assert(THIS_FILE, 3123, collision.type==_collision_result_object);
				global_debug_damage_object_index = collision.object_index;
			}
		}
	}
}
