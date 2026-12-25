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
	_style_subattitude_default = 0,
	_style_subattitude_normal,
	_style_subattitude_timid,
	_style_subattitude_aggressive,
	k_style_subattitude_count
};

/* ---------- forward declarations */

struct orders_definition;

/* ---------- types */

struct style_definition
{
	char name[32];
	short status_decay_option;
	byte unknown22[0x2];
	short attitude;
	byte unknown26[0x2];
	char engage_attitude;
	char evasion_attitude;
	char cover_attitude;
	char search_attitude;
	char presearch_attitude;
	char retreat_attitude;
	char charge_attitude;
	char ready_attitude;
	char idle_attitude;
	char weapon_attitude;
	char swarm_attitude;
	unsigned long control_flags;
	c_static_flags<k_behavior_names_count> behavior_flags;
	tag_block special_movement;
	tag_block behavior_names;
};

/* ---------- prototypes */

style_definition *orders_get_style(orders_definition const *orders);
style_definition *actor_get_style(long actor_index);
long style_get_by_name(char *style_name);
short actor_get_attitude(long actor_index);
short style_get_weapon_attitude(style_definition *style);

/* ---------- globals */

extern short global_style_status_mapping[k_style_combat_status_count];
extern char const *global_attitude_names[k_style_attitude_count];
extern char const *global_subattitude_names[k_style_subattitude_count];

#endif // __STYLES_H__
