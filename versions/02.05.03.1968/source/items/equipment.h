#ifndef __EQUIPMENT_H__
#define __EQUIPMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "objects/object_scenario_definitions.h"

/* ---------- constants */

#define EQUIPMENT_DEFINITION_TAG 'eqip'

enum
{
	_equipment_powerup_none = 0,
	_equipment_powerup_double_speed,
	_equipment_powerup_over_shield,
	_equipment_powerup_active_camouflage,
	_equipment_powerup_full_spectrum_vision,
	_equipment_powerup_health,
	_equipment_powerup_grenade,
	NUMBER_OF_EQUIPMENT_POWERUPS
};

enum
{
	_equipment_created_at_rest_bit = 0,
	_equipment_obsolete_bit,
	_equipment_does_accelerate_bit,
	NUMBER_OF_SCENARIO_EQUIPMENT_FLAGS
};

/* ---------- types */

/* Nothing reads these. They are Halo 1's, without its network data at the end, and fill the size exactly. */
struct _equipment_datum
{
	unsigned long flags;
	long ignore_object_index;
	real detonation_timer;
	real detonation_timer_delta;
	real arming_timer;
	real arming_timer_delta;
};

struct equipment_datum
{
	long definition_index;
	_object_datum object;
	_item_datum item;
	_equipment_datum equipment;
};

struct _equipment_definition
{
	short powerup_type;
	short grenade_type;
	real powerup_duration;
	tag_reference pickup_sound;
	long unused[36];
};

struct equipment_definition
{
	_object_definition object;
	_item_definition item;
	_equipment_definition equipment;
};

struct s_scenario_equipment_datum
{
	unsigned long flags;
};

struct s_scenario_equipment
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_equipment_datum equipment;
};

/* ---------- macros */

#define equipment_get(index) ((equipment_datum *)object_get_and_verify_type(index, _object_mask_equipment))
#define equipment_try_and_get(index) ((equipment_datum *)object_try_and_get_and_verify_type(index, _object_mask_equipment))
#define equipment_definition_get(index) ((struct equipment_definition *)tag_get(EQUIPMENT_DEFINITION_TAG, index))

/* ---------- prototypes */

void equipment_place(long equipment_index, s_scenario_equipment *scenario_equipment);
void equipment_handle_pickup(long equipment_index);
void equipment_definition_handle_pickup(long equipment_definition_index);

#endif // __EQUIPMENT_H__
