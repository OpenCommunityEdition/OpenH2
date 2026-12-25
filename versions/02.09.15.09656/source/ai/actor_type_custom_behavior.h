#ifndef __ACTOR_TYPE_CUSTOM_BEHAVIOR_H__
#define __ACTOR_TYPE_CUSTOM_BEHAVIOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_types.h"
#include "ai/behavior.h"

/* ---------- constants */

enum e_custom_entry_type
{
	_custom_entry_type_pre = 0,
	_custom_entry_type_before,
	_custom_entry_type_replace,
	_custom_entry_type_after,
	_custom_entry_type_post
};

/* ---------- types */

struct custom_child_entry
{
	short type;
	short behavior_index;
	child_entry entry;
};

struct custom_child_list
{
	short parent;
	custom_child_entry *children;
	short num_children;
};

struct custom_behavior_list
{
	custom_child_list *list;
	short num_entries;
};

/* ---------- globals */

extern custom_behavior_list global_custom_behavior_list[k_actor_type_count];

#endif // __ACTOR_TYPE_CUSTOM_BEHAVIOR_H__
