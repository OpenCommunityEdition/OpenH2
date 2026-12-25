/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "items/weapons.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

enum e_perception_mode
{
	_perception_mode_alert = 0,
	_perception_mode_vehicle,
	_perception_mode_focused,
	_perception_mode_idle,
	k_perception_mode_count
};

/* ---------- public code */

character_general_properties *character_definition_general_properties_get(long character_definition_index)
{
	character_general_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->general.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->general, 0, character_general_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_placement_properties *character_definition_placement_properties_get(long character_definition_index)
{
	character_placement_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->placement.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->placement, 0, character_placement_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_vitality_properties *character_definition_vitality_properties_get(long character_definition_index)
{
	character_vitality_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->vitality.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->vitality, 0, character_vitality_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_movement_properties *character_definition_movement_properties_get(long character_definition_index)
{
	character_movement_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->movement.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->movement, 0, character_movement_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_vocalization_properties *character_definition_vocalization_properties_get(long character_definition_index)
{
	character_vocalization_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->vocalization.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->vocalization, 0, character_vocalization_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_boarding_properties *character_definition_boarding_properties_get(long character_definition_index)
{
	character_boarding_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->boarding.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->boarding, 0, character_boarding_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_boss_properties *character_definition_boss_properties_get(long character_definition_index)
{
	character_boss_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->boss.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->boss, 0, character_boss_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_swarm_properties *character_definition_swarm_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_swarm_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->swarm_attitude != 0)
			{
				attitude = style->swarm_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->swarm.count > 0)
		{
			if (attitude < character_definition->swarm.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->swarm, attitude, character_swarm_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->swarm, 0, character_swarm_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_engage_properties *character_definition_engage_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_engage_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->engage_attitude != 0)
			{
				attitude = style->engage_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->engage.count > 0)
		{
			if (attitude < character_definition->engage.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->engage, attitude, character_engage_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->engage, 0, character_engage_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_evasion_properties *character_definition_evasion_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_evasion_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->evasion_attitude != 0)
			{
				attitude = style->evasion_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->evasion.count > 0)
		{
			if (attitude < character_definition->evasion.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->evasion, attitude, character_evasion_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->evasion, 0, character_evasion_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_cover_properties *character_definition_cover_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_cover_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->cover_attitude != 0)
			{
				attitude = style->cover_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->cover.count > 0)
		{
			if (attitude < character_definition->cover.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->cover, attitude, character_cover_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->cover, 0, character_cover_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_search_properties *character_definition_search_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_search_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->search_attitude != 0)
			{
				attitude = style->search_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->search.count > 0)
		{
			if (attitude < character_definition->search.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->search, attitude, character_search_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->search, 0, character_search_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_presearch_properties *character_definition_presearch_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_presearch_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->presearch_attitude != 0)
			{
				attitude = style->presearch_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->presearch.count > 0)
		{
			if (attitude < character_definition->presearch.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->presearch, attitude, character_presearch_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->presearch, 0, character_presearch_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_retreat_properties *character_definition_retreat_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_retreat_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->retreat_attitude != 0)
			{
				attitude = style->retreat_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->retreat.count > 0)
		{
			if (attitude < character_definition->retreat.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->retreat, attitude, character_retreat_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->retreat, 0, character_retreat_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_charge_properties *character_definition_charge_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_charge_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->charge_attitude != 0)
			{
				attitude = style->charge_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->charge.count > 0)
		{
			if (attitude < character_definition->charge.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->charge, attitude, character_charge_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->charge, 0, character_charge_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_ready_properties *character_definition_ready_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_ready_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->ready_attitude != 0)
			{
				attitude = style->ready_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->ready.count > 0)
		{
			if (attitude < character_definition->ready.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->ready, attitude, character_ready_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->ready, 0, character_ready_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_idle_properties *character_definition_idle_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_idle_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->idle_attitude != 0)
			{
				attitude = style->idle_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->idle.count > 0)
		{
			if (attitude < character_definition->idle.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->idle, attitude, character_idle_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->idle, 0, character_idle_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_look_properties *character_definition_look_properties_get(long character_definition_index)
{
	character_look_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->look.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->look, 0, character_look_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_perception_properties *actor_perception_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_perception_properties *result = NULL;

	while (character_definition_index != NONE && result == NULL)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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
