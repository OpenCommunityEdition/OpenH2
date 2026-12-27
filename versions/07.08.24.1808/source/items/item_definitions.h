#ifndef __ITEM_DEFINITIONS_H__
#define __ITEM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ITEM_DEFINITION_TAG 'item'
#define ITEM_COLLECTION_DEFINITION_TAG 'itmc'

enum e_item_definition_flags
{
	_item_always_maintains_z_up_bit = 0,
	_item_destroyed_by_explosions_bit,
	_item_antigravity_bit,
	k_item_definition_flags_count
};

/* ---------- types */

/* The names of the messages are those of Halo 3 where it has the same one. */
struct _item_definition
{
	c_flags_no_init<e_item_definition_flags, unsigned long, k_item_definition_flags_count> flags;
	short hud_message_index;
	short inventory_sort_order;
	real multiplayer_scale;
	real campaign_scale;
	string_id pickup_primary_message;
	string_id swap_primary_message;
	string_id pickup_or_dual_wield_message;
	string_id swap_or_dual_wield_message;
	string_id dual_wield_only_message;
	string_id picked_up_message;
	string_id singular_quantity_message;
	string_id plural_quantity_message;
	string_id switch_to_message;
	string_id switch_to_from_ai_message;
	tag_reference unused;
	tag_reference collision_sound;
	tag_block predicted_bitmaps;
	tag_reference detonation_damage_effect;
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
	real weight;
	tag_reference item;
	string_id variant_name;
};

struct item_collection_definition
{
	tag_block permutations;                       /* item_permutation_definition */
	short spawn_time;
	short pad;
};

/* ---------- macros */

#define item_definition_get(index) ((struct item_definition *)tag_get(ITEM_DEFINITION_TAG, index))

#endif // __ITEM_DEFINITIONS_H__
