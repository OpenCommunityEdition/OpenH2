#ifndef __CREATURE_DEFINITIONS_H__
#define __CREATURE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "objects/object_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_creature_definition_flags
{
	_creature_definition_unused1_bit = 0,
	_creature_definition_headcrab_bit,
	_creature_definition_immune_to_falling_damage_bit,
	_creature_definition_rotate_while_airborne_bit,
	_creature_definition_zapped_by_shields_bit,
	_creature_definition_attach_upon_impact_bit,
	_creature_definition_does_not_show_in_motion_sensor_bit,
	k_creature_definition_flags_count
};

/* ---------- macros */

#define creature_definition_get(index) ((struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, index))

/* ---------- types */

struct _creature_definition
{
	c_flags_no_init<e_creature_definition_flags, unsigned long, k_creature_definition_flags_count> flags;
	short default_team;
	short blip_type;
	real turning_velocity_maximum;
	real turning_acceleration_maximum;
	real casual_turning_modifier;
	real autoaim_width;
	s_character_physics_definition physics;
	tag_reference impact_damage;
	tag_reference impact_shield_damage;
	real destroy_after_death_timer_min;
	real destroy_after_death_timer_max;
};

struct creature_definition
{
	_object_definition object;
	_creature_definition creature;
};

/* ---------- prototypes */

void creature_definitions_fixup(long creature_definition_index);

#endif // __CREATURE_DEFINITIONS_H__
