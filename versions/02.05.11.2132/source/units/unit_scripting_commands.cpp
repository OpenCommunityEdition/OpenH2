/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/object_lists.h"
#include "items/weapons.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "units/unit_scripting_commands.h"
#include "units/units.h"

/* ---------- public code */

void unit_scripting_set_maximum_vitality(long unit_index, real body_vitality, real shield_vitality)
{
	if (unit_index != NONE)
	{
		object_datum *object = object_get(unit_index);

		if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
		{
			object_initialize_vitality(unit_index, &body_vitality, &shield_vitality);
		}
	}
}

void units_scripting_set_maximum_vitality(long object_list_index, real body_vitality, real shield_vitality)
{
	long object_list_reference_index;
	long unit_index;

	unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (unit_index != NONE)
	{
		unit_scripting_set_maximum_vitality(unit_index, body_vitality, shield_vitality);

		unit_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void unit_scripting_set_current_vitality(long unit_index, real body_vitality, real shield_vitality)
{
	if (unit_index != NONE)
	{
		object_datum *object = object_get(unit_index);

		if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
		{
			real shield_vitality_fraction;
			real body_vitality_fraction;

			if (object->object.maximum_shield_vitality <= 0.0f)
			{
				shield_vitality_fraction = 0.0f;
			}
			else if (shield_vitality >= object->object.maximum_shield_vitality)
			{
				shield_vitality_fraction = 1.0f;
			}
			else
			{
				shield_vitality_fraction = shield_vitality / object->object.maximum_shield_vitality;
			}

			if (object->object.maximum_body_vitality <= 0.0f)
			{
				body_vitality_fraction = 0.0f;
			}
			else if (body_vitality >= object->object.maximum_body_vitality)
			{
				body_vitality_fraction = 1.0f;
			}
			else
			{
				body_vitality_fraction = body_vitality / object->object.maximum_body_vitality;
			}

			if (object->object.shield_vitality > 0.0f && shield_vitality_fraction <= 0.0f)
			{
				object_deplete_shield(unit_index);
			}
			object->object.shield_vitality = shield_vitality_fraction;

			if (object->object.body_vitality > 0.0f && body_vitality_fraction <= 0.0f)
			{
				object_deplete_body(unit_index);
			}
			object->object.body_vitality = body_vitality_fraction;
		}
	}
}

void units_scripting_set_current_vitality(long object_list_index, real body_vitality, real shield_vitality)
{
	long object_list_reference_index;
	long unit_index;

	unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (unit_index != NONE)
	{
		unit_scripting_set_current_vitality(unit_index, body_vitality, shield_vitality);

		unit_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

real unit_scripting_get_health(long unit_index)
{
	object_datum *object = object_try_and_get(unit_index);
	real health = -1.0f;

	if (object)
	{
		health = TEST_FLAG(object->object.damage_flags, _object_dead_bit) ? 0.0f : object->object.body_vitality;
	}

	return health;
}

real unit_scripting_get_shield(long unit_index)
{
	object_datum *object = object_try_and_get(unit_index);
	real shield = -1.0f;

	if (object)
	{
		shield = TEST_FLAG(object->object.damage_flags, _object_dead_bit) ? 0.0f : object->object.shield_vitality;
	}

	return shield;
}

short unit_scripting_get_grenade_count(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	short grenade_count = 0;

	if (unit)
	{
		short grenade_index;

		for (grenade_index = 0; grenade_index < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_index++)
		{
			grenade_count += unit->unit.grenade_counts[grenade_index];
		}
	}

	return grenade_count;
}

void unit_scripting_impervious(long object_list_index, bool impervious)
{
	long object_list_reference_index;
	long unit_index;

	unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (unit_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			SET_FLAG(unit->unit.flags, _unit_impervious_bit, impervious);
		}

		unit_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

bool unit_scripting_start_user_animation_list(long object_list_index, long animation_graph_index, char const *animation_name, bool interpolate)
{
	long object_list_reference_index;
	long object_index;
	bool success = true;

	object_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			success = success && unit_start_user_animation(object_index, animation_graph_index, animation_name, interpolate);
		}

		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}

	return success;
}

bool unit_scripting_has_weapon(long unit_index, long weapon_definition_index)
{
	bool result = false;

	if (unit_index != NONE && weapon_definition_index != NONE)
	{
		result = unit_has_weapon_definition_index(unit_index, weapon_definition_index);
	}

	return result;
}

bool unit_scripting_has_weapon_readied(long unit_index, long weapon_definition_index)
{
	bool result = false;

	if (unit_index != NONE && weapon_definition_index != NONE)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			result = weapon_get(weapon_index)->definition_index == weapon_definition_index;
		}
	}

	return result;
}

void unit_scripting_actively_controlled(long unit_index, bool actively_controlled)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_actively_controlled_bit, actively_controlled);
	}
}
