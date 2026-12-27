#ifndef __ITEM_DEFINITIONS_H__
#define __ITEM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ITEM_DEFINITION_TAG 'item'
#define ITEM_COLLECTION_DEFINITION_TAG 'itmc'

/* _item_definition.flags */
enum
{
	_item_always_maintains_z_up_bit = 0,
	_item_destroyed_by_explosions_bit,
	_item_antigravity_bit,
	NUMBER_OF_ITEM_DEFINITION_FLAGS
};

/* ---------- types */

struct _item_definition
{
	unsigned long flags;
	short hud_message_index;
	short inventory_sort_order;
	real scale;
	short hud_message_value_scale;
	short pad;
	long unused1[4];
	short function_modes[4];
	long unused2[41];
	tag_reference material_effects;
	tag_reference collision_sound;
	long unused3[30];
	real detonation_delay_timer_lower_bound;
	real detonation_delay_timer_upper_bound;
	tag_reference detonating_effect;
	tag_reference detonation_effect;
};

struct item_definition
{
	_object_definition object;
	_item_definition item;
};

struct item_permutation_definition
{
	long unused1[8];
	real weight;
	tag_reference item;
	long unused2[8];
};

struct item_collection_definition
{
	tag_block permutations;                       /* item_permutation_definition */
	short spawn_time;
	short pad;
	long unused[19];
};

/* ---------- macros */

#define item_definition_get(index) ((struct item_definition *)tag_get(ITEM_DEFINITION_TAG, index))
#define item_collection_definition_get(index) ((struct item_collection_definition *)tag_get(ITEM_COLLECTION_DEFINITION_TAG, index))

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_item_reference;
#endif

#endif // __ITEM_DEFINITIONS_H__
