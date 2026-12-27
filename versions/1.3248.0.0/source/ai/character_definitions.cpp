#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/styles.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- public code */

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\character_definitions.cpp"

enum e_perception_mode
{
	_perception_mode_alert = 0,
	_perception_mode_vehicle,
	_perception_mode_focused,
	_perception_mode_idle,
	k_perception_mode_count
};

/* ---------- public code */

/* The assertions of these functions are on eighteen consecutive lines, one per function. The names of the two macros are ours. */
#define CHARACTER_DEFINITION_PROPERTIES_GET(name, line) \
	character_##name##_properties *character_definition_##name##_properties_get(long character_definition_index) \
	{ \
		character_##name##_properties *result = NULL; \
		\
		while (character_definition_index != NONE) \
		{ \
			struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index); \
			match_assert(THIS_FILE, line, character_definition); \
			\
			if (character_definition->name.count > 0) \
			{ \
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->name, 0, character_##name##_properties); \
				break; \
			} \
			\
			character_definition_index = character_definition->parent_reference.index; \
		} \
		\
		return result; \
	}

#define CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(name, line) \
	character_##name##_properties *character_definition_##name##_multi_properties_get(long actor_index) \
	{ \
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum); \
		long character_definition_index = actor->meta.character_definition_index; \
		character_##name##_properties *result = NULL; \
		\
		while (character_definition_index != NONE) \
		{ \
			short attitude = 0; \
			style_definition *style = actor_get_style(actor_index); \
			\
			if (style != NULL) \
			{ \
				if (style->name##_attitude != 0) \
				{ \
					attitude = style->name##_attitude - 1; \
				} \
				else \
				{ \
					attitude = style->attitude; \
				} \
			} \
			\
			struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index); \
			match_assert(THIS_FILE, line, character_definition); \
			\
			if (character_definition->name.count > 0) \
			{ \
				if (attitude < character_definition->name.count) \
				{ \
					result = TAG_BLOCK_GET_ELEMENT(&character_definition->name, attitude, character_##name##_properties); \
				} \
				else \
				{ \
					result = TAG_BLOCK_GET_ELEMENT(&character_definition->name, 0, character_##name##_properties); \
				} \
				break; \
			} \
			\
			character_definition_index = character_definition->parent_reference.index; \
		} \
		\
		return result; \
	}

CHARACTER_DEFINITION_PROPERTIES_GET(general, 2806)
CHARACTER_DEFINITION_PROPERTIES_GET(placement, 2807)
CHARACTER_DEFINITION_PROPERTIES_GET(vitality, 2808)
CHARACTER_DEFINITION_PROPERTIES_GET(movement, 2809)
CHARACTER_DEFINITION_PROPERTIES_GET(vocalization, 2810)
CHARACTER_DEFINITION_PROPERTIES_GET(boarding, 2811)
CHARACTER_DEFINITION_PROPERTIES_GET(boss, 2812)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(swarm, 2813)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(engage, 2814)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(evasion, 2815)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(cover, 2816)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(search, 2817)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(presearch, 2818)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(retreat, 2819)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(charge, 2820)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(ready, 2821)
CHARACTER_DEFINITION_MULTI_PROPERTIES_GET(idle, 2822)
CHARACTER_DEFINITION_PROPERTIES_GET(look, 2823)

character_perception_properties *actor_perception_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_perception_properties *result = NULL;

	while (character_definition_index != NONE && result == NULL)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
		match_assert(THIS_FILE, 2839, character_definition);

		if (character_definition->perception.count > _perception_mode_vehicle && actor->input.root_vehicle_index != NONE)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_vehicle, character_perception_properties);
			break;
		}
		else if (character_definition->perception.count > _perception_mode_focused && actor->state.combat_status >= _actor_combat_status_uninspected)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_focused, character_perception_properties);
			break;
		}
		else if (character_definition->perception.count > _perception_mode_idle && actor->state.combat_status <= _actor_combat_status_idle)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_idle, character_perception_properties);
			break;
		}
		else if (character_definition->perception.count > _perception_mode_alert)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_alert, character_perception_properties);
			break;
		}
		else
		{
			character_definition_index = character_definition->parent_reference.index;
		}
	}

	return result;
}

character_weapon_properties *actor_weapon_properties_get(long actor_index)
{
	character_weapon_properties *result = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = (weapon_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
		long weapon_definition_index = weapon->definition_index;
		result = character_weapon_properties_get(actor_index, weapon_definition_index);
	}

	return result;
}

character_weapon_properties *character_weapon_properties_get(
	long actor_index,
	long weapon_definition_index)
{
	character_weapon_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
		match_assert(THIS_FILE, 2909, character_definition);

		for (short index = 0; index < character_definition->weapon.count; index++)
		{
			character_weapon_properties *weapon_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->weapon, index, character_weapon_properties);

			if (weapon_properties->weapon.index == weapon_definition_index)
			{
				result = weapon_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}

character_firing_pattern_properties *actor_firing_pattern_properties_get(long actor_index)
{
	character_firing_pattern_properties *result = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = (weapon_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
		long weapon_definition_index = weapon->definition_index;
		result = character_firing_pattern_properties_get(actor_index, weapon_definition_index);
	}

	return result;
}

character_firing_pattern_properties *character_firing_pattern_properties_get(
	long actor_index,
	long weapon_definition_index)
{
	character_firing_pattern_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
		match_assert(THIS_FILE, 2958, character_definition);

		for (short firing_pattern_index = 0; firing_pattern_index < character_definition->firing_pattern.count; firing_pattern_index++)
		{
			character_firing_pattern_properties *firing_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->firing_pattern, firing_pattern_index, character_firing_pattern_properties);

			if (firing_properties->weapon.index == weapon_definition_index)
			{
				result = firing_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}

character_grenade_properties *actor_grenade_properties_get(long actor_index)
{
	character_grenade_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.unit_index != NONE)
	{
		short grenade_type = unit_get_current_grenade_type(actor->meta.unit_index);

		if (grenade_type != NONE)
		{
			result = character_grenade_properties_get(actor->meta.character_definition_index, grenade_type);
		}
	}

	return result;
}

character_grenade_properties *character_grenade_properties_get(
	long character_definition_index,
	short type)
{
	character_grenade_properties *result = NULL;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
		match_assert(THIS_FILE, 3011, character_definition);

		for (short grenade_block_index = 0; grenade_block_index < character_definition->grenades.count; grenade_block_index++)
		{
			character_grenade_properties *grenade_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->grenades, grenade_block_index, character_grenade_properties);

			if (grenade_properties->grenade_type == type)
			{
				result = grenade_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}

character_vehicle_properties *character_vehicle_properties_get(
	long actor_index,
	long unit_definition_index)
{
	character_vehicle_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
		match_assert(THIS_FILE, 3048, character_definition);

		for (short vehicle_block_index = 0; vehicle_block_index < character_definition->vehicles.count; vehicle_block_index++)
		{
			character_vehicle_properties *vehicle_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->vehicles, vehicle_block_index, character_vehicle_properties);

			if (vehicle_properties->unit.index == unit_definition_index)
			{
				result = vehicle_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}
