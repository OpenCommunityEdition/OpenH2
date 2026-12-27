#ifndef __STYLES_H__
#define __STYLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/behavior.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	STYLE_DEFINITION_TAG = 'styl'
};

enum
{
	_style_combat_status_idle = 0,
	_style_combat_status_alert,
	_style_combat_status_combat,
	k_style_combat_status_count
};

enum
{
	_style_attitude_normal = 0,
	_style_attitude_timid,
	_style_attitude_aggressive,
	k_style_attitude_count
};

enum
{
	_style_new_behaviors_default_on_bit = 0,
	k_style_control_flags_count
};

#define MAXIMUM_STYLES_PER_PALETTE 50

/* ---------- forward declarations */

struct orders_definition;

/* ---------- types */

struct style_behavior_name
{
	char name[32];
};

struct style_definition
{
	char name[32];
	short status_decay_option;
	short pad22;
	short attitude;
	short pad26;
	unsigned long unused28[9];
	unsigned long flags;
	unsigned long behavior_flags[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];
	unsigned long unused_behavior_flags[3];
	unsigned long unused64[21];
	tag_block behavior_list; /* style_behavior_name */
};

/* ---------- prototypes */

style_definition *orders_get_style(orders_definition const *orders);
style_definition *actor_get_style(long actor_index);
long style_get_by_name(char *style_name);

/* ---------- globals */

extern short global_style_status_mapping[k_style_combat_status_count];
extern char const *global_attitude_names[k_style_attitude_count];

#ifdef TAG_BUILD
extern tag_block_definition style_palette_block;
#endif

#endif // __STYLES_H__
