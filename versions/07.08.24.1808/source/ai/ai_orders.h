#ifndef __AI_ORDERS_H__
#define __AI_ORDERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_zone_set_default = 0,
	_zone_set_search,
	_zone_set_goal,
	k_zone_set_type_count
};

enum
{
	_order_locked = 0,
	_order_always_active,
	_order_debug,
	_order_strict_area,
	_order_follow_player,
	_order_follow_squad,
	_order_active_camo,
	_order_suppress_combat,
	_order_inhibit_vehicle_use,
	NUMBER_OF_ORDER_FLAGS
};

enum
{
	_order_force_none = 0,
	_order_force_idle,
	_order_force_alert,
	_order_force_active,
	NUMBER_OF_ORDER_FORCEABLE_STATES
};

enum
{
	_trigger_combination_rule_or = 0,
	_trigger_combination_rule_and,
	k_trigger_combination_rule_count
};

enum
{
	_order_trigger_reference_inverted_bit = 0,
	NUMBER_OF_ORDER_TRIGGER_REFERENCE_FLAGS
};

enum
{
	_trigger_latch_bit = 0,
	NUMBER_OF_TRIGGER_FLAGS
};

/* ---------- types */

struct orders_area_reference_definition
{
	short area_type;
	short flags;
	short zone_index;
	short area_index;
};

struct order_trigger_reference
{
	dword flags;
	short trigger_index;
};

struct secondary_set_triggers
{
	short combination_rule;
	short dialogue_type;
	tag_block triggers;                           /* order_trigger_reference */
};

struct order_ending_definition
{
	short next_order_index;
	short combination_rule;
	real delay_time;
	short dialogue_type;
	tag_block triggers;                           /* order_trigger_reference */
};

struct orders_definition
{
	char name[32];
	short style;
	dword flags;
	short force_combat_status;
	byte pad2a[0x2];
	char script_name[32];
	short enter_script_index;
	short follow_squad_index;
	real follow_radius;
	tag_block primary_area_set;                   /* orders_area_reference_definition */
	tag_block secondary_area_set;                 /* orders_area_reference_definition */
	tag_block secondary_set_triggers;             /* secondary_set_triggers */
	tag_block special_movement;                   /* special_movement_definition */
	tag_block order_endings;                      /* order_ending_definition */
};

struct trigger_definition
{
	char name[32];
	dword flags;
	short combination_rule;
	tag_block conditions;                         /* order_completion_condition_definition */
};

/* ---------- prototypes */

void orders_initialize(void);
void orders_initialize_for_new_map(void);
bool orders_verify_script_references(orders_definition *orders, bool suppress_errors);
void verify_orders(void);
bool trigger_verify_script_references(trigger_definition *trigger, bool suppress_errors);
bool trigger_test(short trigger_index, long squad_index, long squad_group_index);
short trigger_get_by_name(char const *name);
bool order_locked(short order_index);
short order_next_order(long squad_index, long squad_group_index, short order_index, short *delay_ticks, short *dialogue_type);
short order_dialogue_type_convert(short type);
void run_entry_script(long ai_index, short order_index);
short orders_get_by_name(char const *name);

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition trigger_combination_rule_enum;
extern tag_block_definition trigger_references;
extern tag_block_definition triggers_block;
extern tag_block_definition orders_block;
#endif

#endif // __AI_ORDERS_H__
