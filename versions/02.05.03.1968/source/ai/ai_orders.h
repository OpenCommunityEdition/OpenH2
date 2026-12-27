#ifndef __AI_ORDERS_H__
#define __AI_ORDERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_order_area_search_bit = 0,
	NUMBER_OF_ORDER_AREA_FLAGS
};

enum
{
	_order_locked = 0,
	_order_always_active,
	_order_debug,
	_order_strict_area,
	_order_follow_player,
	_order_follow_squad,
	NUMBER_OF_ORDER_FLAGS
};

enum
{
	_order_force_none = 0,
	_order_force_asleep,
	_order_force_idle,
	_order_force_alert,
	_order_force_combat,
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
	dword flags;
	short zone_index;
	short area_index;
};

struct order_trigger_reference
{
	dword flags;
	short trigger_index;
};

struct order_ending_definition
{
	short next_order_index;
	short combination_rule;
	byte unknown04[0x18];
	tag_block triggers;                           /* order_trigger_reference */
};

struct orders_definition
{
	char name[32];
	short style;
	dword flags;
	short force_combat_status;
	byte pad2a[0xA];
	char script_name[32];
	short enter_script_index;
	short follow_squad_index;
	real follow_radius;
	tag_block area_set;                           /* orders_area_reference_definition */
	byte unknown68[0x18];
	tag_block order_endings;                      /* order_ending_definition */
};

struct trigger_definition
{
	char name[32];
	dword flags;
	short combination_rule;
	byte unknown26[0x1A];
	tag_block conditions;                         /* order_completion_condition_definition */
};

/* ---------- prototypes/AI_ORDERS.CPP */

void orders_initialize(void);
void orders_initialize_for_new_map(void);
short order_next_order(long squad_index, long squad_group_index, short order_index);
bool trigger_test(short trigger_index, long squad_index, long squad_group_index);
void run_entry_script(long ai_index, short order_index);
bool orders_verify_script_references(orders_definition *orders);
bool trigger_verify_script_references(trigger_definition *trigger);
short orders_get_by_name(char const *name);
bool order_locked(short order_index);

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition triggers_block;
extern tag_block_definition orders_block;
#endif

#endif // __AI_ORDERS_H__
