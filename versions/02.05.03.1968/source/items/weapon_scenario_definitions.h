#ifndef __WEAPON_SCENARIO_DEFINITIONS_H__
#define __WEAPON_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "objects/object_scenario_definitions.h"

/* ---------- constants */

/* s_scenario_weapon_datum.flags */
enum
{
	_weapon_created_at_rest_bit = 0,
	_weapon_obsolete_bit,
	_weapon_does_accelerate_bit,
	k_scenario_weapon_flags_count
};

/* ---------- types */

struct s_scenario_weapon_datum
{
	short rounds_total;
	short rounds_loaded;
	unsigned long flags;
};

struct s_scenario_weapon
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
	s_scenario_weapon_datum weapon;
};

#endif // __WEAPON_SCENARIO_DEFINITIONS_H__
