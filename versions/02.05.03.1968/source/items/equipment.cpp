/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "items/equipment.h"
#include "sound/game_sound.h"

/* ---------- code */

void equipment_place(long equipment_index, s_scenario_equipment *scenario_equipment)
{
	equipment_datum *equipment = equipment_get(equipment_index);

	SET_FLAG(equipment->object.flags, _object_at_rest_bit, TEST_BIT(scenario_equipment->equipment.flags, _equipment_created_at_rest_bit));
	SET_FLAG(equipment->object.flags, _object_cannot_be_garbage_bit, true);
	SET_FLAG(equipment->object.flags, _object_shadowless_bit, true);
	SET_FLAG(equipment->item.flags, _item_does_not_accelerate_bit, !TEST_BIT(scenario_equipment->equipment.flags, _equipment_does_accelerate_bit));

	if (!TEST_BIT(scenario_equipment->equipment.flags, _equipment_created_at_rest_bit))
	{
		equipment->object.position.z += 0.05f;
	}
}

void equipment_handle_pickup(long equipment_index)
{
	equipment_datum const *equipment = equipment_get(equipment_index);
	equipment_definition const *equipment_definition = equipment_definition_get(equipment->definition_index);

	if (equipment_definition->equipment.pickup_sound.index != NONE)
	{
		unspatialized_impulse_sound_new(equipment_definition->equipment.pickup_sound.index, 1.0f);
	}
}

void equipment_definition_handle_pickup(long equipment_definition_index)
{
	equipment_definition const *equipment_definition = equipment_definition_get(equipment_definition_index);

	if (equipment_definition->equipment.pickup_sound.index != NONE)
	{
		unspatialized_impulse_sound_new(equipment_definition->equipment.pickup_sound.index, 1.0f);
	}
}
