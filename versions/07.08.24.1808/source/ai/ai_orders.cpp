/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_script.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai_orders.cpp"

enum
{
	k_maximum_triggers = 256
};

enum
{
	_condition_inverted_bit = 0
};

enum
{
	_condition_a_or_greater_alive = 0,
	_condition_a_or_fewer_alive,
	_condition_x_or_greater_strength,
	_condition_x_or_less_strength,
	_condition_if_enemy_sighted,
	_condition_after_a_ticks,
	_condition_alerted_by_squad,
	_condition_script_ref_true,
	_condition_script_ref_false,
	_condition_trigger_volume_any_true,
	_condition_trigger_volume_all_true,
	_condition_combat_status_a_or_more,
	_condition_combat_status_a_or_less,
	_condition_arrived,
	_condition_in_vehicles,
	_condition_sighted_player,
	_condition_a_or_greater_fighting,
	_condition_a_or_fewer_fighting,
	_condition_player_nearby,
	_condition_player_not_shooting,
	_condition_game_safe_to_save,
	k_condition_type_count
};

/* ---------- types */

struct order_completion_condition_definition
{
	short rule_type;
	short squad_index;
	short squad_group_index;
	short a;
	real x;
	short trigger_volume_index;
	byte pad0e[0x2];
	char exit_condition_script[32];
	short exit_condition_script_index;
	dword flags;
};

#ifdef TAG_BUILD
struct orders_area_reference_definition_v1
{
	long flags;
	short zone_index;
	short area_index;
};

struct area_reference_definition
{
	short area_index;
	word pad;
	long deprecated;
	byte pad08[0x2C];
};

struct order_completion_definition
{
	short combination_rule;
	short next_order_index;
	byte pad04[0x30];
	tag_block conditions;                         /* order_completion_condition_definition */
};

struct orders_definition_v1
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
	tag_block old_area_set;                       /* area_reference_definition */
	tag_block area_set;                           /* orders_area_reference_definition */
	byte pad74[0x24];
	tag_block completions;                        /* order_completion_definition */
	byte pada4[0x30];
	tag_block order_endings;                      /* order_ending_definition */
};

struct orders_definition_v2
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
	tag_block special_movement;                   /* special_movement_definition */
	byte pad74[0xC];
	tag_block order_endings;                      /* order_ending_definition */
};
#endif

/* ---------- prototypes */

bool orders_complete(order_ending_definition *ending, long squad_index, long squad_group_index);
bool squad_condition_satisfied(order_completion_condition_definition *condition, long squad_index, bool *error_occurred);
bool group_condition_satisfied(order_completion_condition_definition *condition, long squad_group_index, bool *error_occurred);
bool players_in_trigger_volume(short trigger_volume_index, bool all);
#ifndef TAG_BUILD
static void verify_script_index(short index, char const *name);
#endif
bool ai_verify_order(long order_index, bool report_errors);
bool ai_verify_trigger(long trigger_index, bool report_errors);

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern tag_block_definition style_palette_block;
extern tag_block_definition scenario_trigger_volume_block;
extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
extern tag_block_definition areas_block;
extern tag_block_definition zone_block;
extern tag_block_definition special_movement_block;
extern tag_block_definition order_completion_block;
extern tag_block_definition order_ending_block;

static char *format_order_completion_condition(long tag_index, tag_block *block, long element_index, char *string, long size);
static tag_block *custom_area_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element);
static bool custom_area_block_matches(tag_field const *field, tag_block_definition const *block_definition);
static char *format_area_reference(long tag_index, tag_block *block, long element_index, char *string, long size);
static bool translate_area_reference_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_orders_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_orders_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

TAG_ENUM(order_completion_condition_rule_type_enum, k_condition_type_count)
{
	"A or greater alive",
	"A or fewer alive",
	"X or greater strength",
	"X or less strength",
	"If enemy sighted",
	"After A ticks",
	"If alerted by squad A",
	"Script ref TRUE",
	"Script ref FALSE",
	"If player in trigger volume",
	"If ALL players in trigger volume",
	"Combat status A or more",
	"Combat status A or less",
	"Arrived",
	"In vehicle",
	"Sighted player",
	"A or greater fighting",
	"A or fewer fighting",
	"Player within X world units",
	"Player shot more than X seconds ago",
	"Game safe to save"
};

TAG_FLAGS(order_completion_condition_flags, 1)
{
	"NOT!"
};

TAG_BLOCK(order_completion_condition, 5, sizeof(struct order_completion_condition_definition), NULL, format_order_completion_condition, NULL)
{
	{ _field_enum, "rule type^", &order_completion_condition_rule_type_enum },
	{ _field_short_block_index, "squad", &squads_block },
	{ _field_short_block_index, "squad group", &squad_groups_block },
	{ _field_short_integer, "a" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(12),
	{ _field_real, "x" },
	FIELD_USELESS_PAD(8),
	{ _field_short_block_index, "trigger volume", &scenario_trigger_volume_block },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	{ _field_string, "Exit condition script", NULL, 'hsbl' },
	{ _field_short_integer, "" },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(36),
	{ _field_long_flags, "flags", &order_completion_condition_flags },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(trigger_combination_rule_enum, k_trigger_combination_rule_count)
{
	"OR",
	"AND"
};

static s_block_index_custom_search_definition zone_set_area_search = { custom_area_block_search, custom_area_block_matches };

TAG_ENUM(zone_set_area_type_enum, k_zone_set_type_count)
{
	"deault",
	"search",
	"goal"
};

static tag_field zone_set_fields_v1[] =
{
	{ _field_long_integer, "flags" },
	{ _field_short_block_index, "zone^", &zone_block },
	{ _field_short_block_index_custom_search, "area^", &zone_set_area_search },
	FIELD_TERMINATOR
};

static tag_field zone_set_fields_v2[] =
{
	{ _field_enum, "area type", &zone_set_area_type_enum },
	FIELD_PAD(2),
	{ _field_short_block_index, "zone^", &zone_block },
	{ _field_short_block_index_custom_search, "area^", &zone_set_area_search },
	FIELD_TERMINATOR
};

static tag_field_set zone_set_block_field_sets[] =
{
	TAG_FIELD_SET(zone_set_fields_v1, 0, translate_area_reference_v1_v2, sizeof(orders_area_reference_definition_v1)),
	TAG_FIELD_SET(zone_set_fields_v2, 0, NULL, sizeof(struct orders_area_reference_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(zone_set_block, "zone_set_block", 32, zone_set_block_field_sets, NULL, format_area_reference, NULL, NULL);

static TAG_BLOCK_WITH_FIELD_SETS(secondary_zone_set_block, "secondary_zone_set_block", 32, zone_set_block_field_sets, NULL, format_area_reference, NULL, NULL);

TAG_FLAGS(trigger_flags, NUMBER_OF_TRIGGER_FLAGS)
{
	"Latch ON when triggered"
};

GLOBAL_TAG_BLOCK(triggers_block, 256, sizeof(struct trigger_definition), NULL, NULL, NULL)
{
	{ _field_custom, NULL, (void *)NONE, 'filt' },
	{ _field_string, "name^" },
	{ _field_long_flags, "trigger flags", &trigger_flags },
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(24),
	{ _field_block, "conditions", &order_completion_condition },
	FIELD_TERMINATOR
};

TAG_FLAGS(trigger_reference_flags, NUMBER_OF_ORDER_TRIGGER_REFERENCE_FLAGS)
{
	"not"
};

TAG_ENUM(order_dialogue_type_enum, 12)
{
	"none",
	"advance",
	"charge",
	"fall_back",
	"retreat",
	"moveone",
	"arrival",
	"enter_vehicle",
	"exit_vehicle",
	"follow_player",
	"leave_player",
	"support"
};

GLOBAL_TAG_BLOCK(trigger_references, 10, sizeof(struct order_trigger_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "Trigger flags", &trigger_reference_flags },
	{ _field_short_block_index, "trigger^", &triggers_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(orders_flags, NUMBER_OF_ORDER_FLAGS)
{
	"locked",
	"always active",
	"debug on",
	"strict area def",
	"follow closest player",
	"follow squad",
	"active camo",
	"suppress combat until engaged",
	"inhibit vehicle use"
};

TAG_ENUM(orders_force_combat_status_enum, 5)
{
	"NONE",
	"Asleep",
	"Idle",
	"Alert",
	"Combat"
};

TAG_BLOCK(area_set_block, 32, sizeof(struct area_reference_definition), NULL, NULL, NULL)
{
	{ _field_short_block_index, "area^", &areas_block },
	FIELD_PAD(2),
	{ _field_long_integer, "deprecated" },
	FIELD_PAD(44),
	FIELD_TERMINATOR
};

TAG_BLOCK(order_completion_block, 5, sizeof(struct order_completion_definition), NULL, NULL, NULL)
{
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	{ _field_short_block_index, "next order^", &orders_block },
	FIELD_PAD(48),
	{ _field_block, "conditions", &order_completion_condition },
	FIELD_TERMINATOR
};

TAG_BLOCK(secondary_set_trigger_block, 1, sizeof(struct secondary_set_triggers), NULL, NULL, NULL)
{
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	{ _field_enum, "dialogue type#when this ending is triggered, launch a dialogue event of the given type", &order_dialogue_type_enum },
	{ _field_block, "triggers", &trigger_references },
	FIELD_TERMINATOR
};

static tag_field orders_v1[] =
{
	{ _field_string, "name^" },
	{ _field_short_block_index, "Style", &style_palette_block },
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &orders_flags },
	{ _field_enum, "Force combat status", &orders_force_combat_status_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	{ _field_string, "Entry Script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	{ _field_short_block_index, "Follow squad", &squads_block },
	{ _field_real, "follow radius" },
	{ _field_block, "DEPRECATED", &area_set_block },
	{ _field_block, "Area references", &zone_set_block },
	FIELD_PAD(36),
	{ _field_block, "DEPRECATED", &order_completion_block },
	FIELD_PAD(48),
	{ _field_block, "Order endings", &order_ending_block },
	FIELD_TERMINATOR
};

static tag_field orders_v2[] =
{
	{ _field_custom, NULL, (void *)NONE, 'filt' },
	{ _field_string, "name^" },
	{ _field_short_block_index, "Style", &style_palette_block },
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &orders_flags },
	{ _field_enum, "Force combat status", &orders_force_combat_status_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	{ _field_string, "Entry Script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	{ _field_short_block_index, "Follow squad", &squads_block },
	{ _field_real, "follow radius" },
	{ _field_block, "Area references", &zone_set_block },
	{ _field_block, "Special movement", &special_movement_block },
	FIELD_PAD(12),
	{ _field_block, "Order endings", &order_ending_block },
	FIELD_TERMINATOR
};

static tag_field orders_v3[] =
{
	{ _field_custom, NULL, (void *)NONE, 'filt' },
	{ _field_string, "name^" },
	{ _field_short_block_index, "Style", &style_palette_block },
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &orders_flags },
	{ _field_enum, "Force combat status", &orders_force_combat_status_enum },
	FIELD_PAD(2),
	{ _field_string, "Entry Script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	{ _field_short_block_index, "Follow squad", &squads_block },
	{ _field_real, "follow radius" },
	{ _field_block, "Primary area set", &zone_set_block },
	{ _field_block, "Secondary area set", &secondary_zone_set_block },
	{ _field_block, "Secondary set trigger", &secondary_set_trigger_block },
	{ _field_block, "Special movement", &special_movement_block },
	FIELD_USELESS_PAD(12),
	{ _field_block, "Order endings", &order_ending_block },
	FIELD_TERMINATOR
};

static tag_field_set orders_block_field_sets[] =
{
	TAG_FIELD_SET(orders_v1, 0, translate_orders_v1_v3, sizeof(orders_definition_v1)),
	TAG_FIELD_SET(orders_v2, 0, translate_orders_v2_v3, sizeof(struct orders_definition_v2)),
	TAG_FIELD_SET(orders_v3, 0, NULL, sizeof(struct orders_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(orders_block, "orders_block", 300, orders_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(order_ending_block, 12, sizeof(struct order_ending_definition), NULL, NULL, NULL)
{
	{ _field_short_block_index, "next order^", &orders_block },
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	{ _field_real, "delay time" },
	{ _field_enum, "dialogue type#when this ending is triggered, launch a dialogue event of the given type", &order_dialogue_type_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(16),
	{ _field_block, "triggers", &trigger_references },
	FIELD_TERMINATOR
};

#endif

/* ---------- globals */

c_static_flags<k_maximum_triggers> *g_trigger_activations;

/* ---------- code */

#ifdef TAG_BUILD

static char *format_order_completion_condition(long tag_index, tag_block *block, long element_index, char *string, long size)
{
	order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(block, element_index, order_completion_condition_definition);

	if (TEST_BIT(condition->flags, _condition_inverted_bit))
	{
		csnzprintf(string, size, "NOT %s", order_completion_condition_rule_type_enum_strings[condition->rule_type]);
	}
	else
	{
		csnzprintf(string, size, "%s", order_completion_condition_rule_type_enum_strings[condition->rule_type]);
	}

	return string;
}

static tag_block *custom_area_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element)
{
	tag_block *result = NULL;

	if (tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);
		orders_area_reference_definition const *area_reference = (orders_area_reference_definition const *)parent_element;

		if (area_reference->zone_index != NONE)
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, area_reference->zone_index, zone_definition);

			result = &zone->areas;
		}
	}

	return result;
}

static bool custom_area_block_matches(tag_field const *field, tag_block_definition const *block_definition)
{
	return block_definition == &areas_block;
}

static char *format_area_reference(long tag_index, tag_block *block, long element_index, char *string, long size)
{
	orders_area_reference_definition *area_reference = TAG_BLOCK_GET_ELEMENT(block, element_index, orders_area_reference_definition);

	if (tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

		if (area_reference->zone_index >= 0 && area_reference->zone_index < scenario->ai_zones.count)
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, area_reference->zone_index, zone_definition);

			if (area_reference->area_index == NONE)
			{
				csnzprintf(string, size, "NONE (%s)", zone->name);
			}
			else if (area_reference->area_index >= 0 && area_reference->area_index < zone->areas.count)
			{
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_reference->area_index, area_definition);

				csnzprintf(string, size, "%s (%s)", area->name, zone->name);
			}
			else
			{
				csnzprintf(string, size, "Invalid area (%s)", zone->name);
			}
		}
		else
		{
			csstrnzcpy(string, "Invalid zone", size);
		}
	}
	else
	{
		csnzprintf(string, size, "zone %d: area %d", area_reference->zone_index, area_reference->area_index);
	}

	return string;
}

static bool translate_area_reference_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	orders_area_reference_definition_v1 *old_reference = (orders_area_reference_definition_v1 *)old_elements;
	orders_area_reference_definition *new_reference = (orders_area_reference_definition *)new_elements;

	if (version == 0 && old_element_size == sizeof(orders_area_reference_definition_v1))
	{
		new_reference->zone_index = old_reference->zone_index;
		new_reference->area_index = old_reference->area_index;
		new_reference->area_type = old_reference->flags > 0 ? _zone_set_search : _zone_set_default;
	}
	else
	{
		match_assert(THIS_FILE, 296, 0);
		return false;
	}

	return true;
}

static bool translate_orders_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	orders_definition_v1 *old_orders = (orders_definition_v1 *)old_elements;
	orders_definition *new_orders = (orders_definition *)new_elements;

	if (version == 0 && old_element_size == sizeof(orders_definition_v1))
	{
		tag_block_delete_all_elements(&old_orders->old_area_set);
		tag_block_delete_all_elements(&old_orders->completions);

		csstrnzcpy(new_orders->name, old_orders->name, sizeof(new_orders->name));
		csstrnzcpy(new_orders->script_name, old_orders->script_name, sizeof(new_orders->script_name));
		new_orders->style = old_orders->style;
		new_orders->flags = old_orders->flags;
		new_orders->force_combat_status = old_orders->force_combat_status;
		new_orders->enter_script_index = old_orders->enter_script_index;
		new_orders->follow_squad_index = old_orders->follow_squad_index;
		new_orders->follow_radius = old_orders->follow_radius;
		tag_block_move(&new_orders->primary_area_set, &old_orders->area_set);
		tag_block_move(&new_orders->order_endings, &old_orders->order_endings);
	}
	else
	{
		match_assert(THIS_FILE, 462, 0);
		return false;
	}

	return true;
}

static bool translate_orders_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	orders_definition_v2 *old_orders = (orders_definition_v2 *)old_elements;
	orders_definition *new_orders = (orders_definition *)new_elements;

	if (version == 1 && old_element_size == sizeof(orders_definition_v2))
	{
		csstrnzcpy(new_orders->name, old_orders->name, sizeof(new_orders->name));
		new_orders->style = old_orders->style;
		new_orders->flags = old_orders->flags;
		new_orders->force_combat_status = old_orders->force_combat_status;
		csstrnzcpy(new_orders->script_name, old_orders->script_name, sizeof(new_orders->script_name));
		new_orders->enter_script_index = old_orders->enter_script_index;
		new_orders->follow_squad_index = old_orders->follow_squad_index;
		new_orders->follow_radius = old_orders->follow_radius;
		tag_block_move(&new_orders->primary_area_set, &old_orders->area_set);
		tag_block_move(&new_orders->special_movement, &old_orders->special_movement);
		tag_block_move(&new_orders->order_endings, &old_orders->order_endings);
	}
	else
	{
		match_assert(THIS_FILE, 548, 0);
		return false;
	}

	return true;
}

#endif

void orders_initialize(void)
{
	g_trigger_activations = (c_static_flags<k_maximum_triggers> *)game_state_malloc("orders activations", NULL, sizeof(c_static_flags<k_maximum_triggers>));
}

void orders_initialize_for_new_map(void)
{
	g_trigger_activations->clear();
}

short order_dialogue_type_convert(short type)
{
	short result = NONE;

	if (type == 0)
	{
		result = NONE;
	}
	else
	{
		result = type + _dialogue_new_order_advance - 1;
	}

	return result;
}

short order_next_order(long squad_index, long squad_group_index, short order_index, short *delay_ticks, short *dialogue_type)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	long next = NONE;

	match_assert(THIS_FILE, 755, orders);

	for (short ending_index = 0; ending_index < orders->order_endings.count; ending_index++)
	{
		order_ending_definition *ending = TAG_BLOCK_GET_ELEMENT(&orders->order_endings, ending_index, order_ending_definition);

		if (orders_complete(ending, squad_index, squad_group_index))
		{
			next = ending->next_order_index;
			if (dialogue_type)
			{
				*dialogue_type = order_dialogue_type_convert(ending->dialogue_type);
			}
			if (delay_ticks)
			{
				*delay_ticks = (short)game_seconds_to_ticks_round(ending->delay_time);
			}
		}
	}

	return (short)next;
}

bool orders_complete(order_ending_definition *ending, long squad_index, long squad_group_index)
{
	short satisfied = 0;
	short required = 1;

	match_assert(THIS_FILE, 781, (squad_index == NONE) || (squad_group_index == NONE));

	if (ending->combination_rule == _trigger_combination_rule_or)
	{
		required = 1;
	}
	else
	{
		required = (short)ending->triggers.count;
	}

	for (short i = 0; i < ending->triggers.count; i++)
	{
		order_trigger_reference *trigger_ref = TAG_BLOCK_GET_ELEMENT(&ending->triggers, i, order_trigger_reference);

		if (trigger_ref->trigger_index != NONE)
		{
			bool triggered = trigger_test(trigger_ref->trigger_index, squad_index, squad_group_index);

			if (triggered != TEST_BIT(trigger_ref->flags, _order_trigger_reference_inverted_bit))
			{
				satisfied++;
				if (satisfied >= required)
				{
					break;
				}
			}
		}
		else if (squad_index != NONE)
		{
			squad_definition *squad_def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_definition);
			error(_error_category_design, _error_silent, "AI WARNING: Trigger ref #%d has trigger index of NONE, for squad %s", i, squad_def->name);
		}
		else if (squad_group_index != NONE)
		{
			squad_group_definition *group_def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), squad_group_definition);
			error(_error_category_design, _error_silent, "AI WARNING: Trigger ref #%d has trigger index of NONE, for squad group %s", i, group_def->name);
		}
		else
		{
			error(_error_category_design, _error_silent, "AI WARNING: Trigger ref #%d has trigger index of NONE", i);
		}
	}

	return satisfied >= required;
}

bool trigger_test(short trigger_index, long squad_index, long squad_group_index)
{
	bool result = false;
	trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, trigger_index, trigger_definition);

	if (TEST_BIT(match_assert_return(THIS_FILE, 837, trigger)->flags, _trigger_latch_bit) && g_trigger_activations->test(trigger_index))
	{
		result = true;
	}
	else
	{
		short satisfied = 0;
		bool error_occurred = false;
		short needed;

		if (trigger->combination_rule == _trigger_combination_rule_or)
		{
			needed = 1;
		}
		else
		{
			needed = (short)trigger->conditions.count;
		}

		for (short i = 0; i < trigger->conditions.count; i++)
		{
			order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

			if ((squad_group_index != NONE && group_condition_satisfied(condition, squad_group_index, &error_occurred))
				|| (squad_index != NONE && squad_condition_satisfied(condition, squad_index, &error_occurred))
				|| (squad_index == NONE && squad_group_index == NONE && squad_condition_satisfied(condition, NONE, &error_occurred)))
			{
				satisfied++;
				if (satisfied >= needed)
				{
					break;
				}
			}
		}

		if (error_occurred)
		{
			error(_error_category_ai, _error_silent, "AI ERROR: Error occurred in order-trigger %s", trigger->name);
		}

		if (satisfied >= needed)
		{
			result = true;
			if (TEST_BIT(trigger->flags, _trigger_latch_bit))
			{
				g_trigger_activations->set(trigger_index, true);
			}
		}
	}

	return result;
}

bool squad_condition_satisfied(order_completion_condition_definition *condition, long squad_index, bool *error_occurred)
{
	bool result = false;
	bool active = true;
	hs_script *script_entry;
	long script_result;

	match_assert(THIS_FILE, 902, error_occurred);

	if (condition->squad_index != NONE)
	{
		squad_index = condition->squad_index;
	}
	else if (condition->squad_group_index != NONE)
	{
		return group_condition_satisfied(condition, NONE, error_occurred);
	}

	squad_datum *squad = (squad_index != NONE)
		? DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum)
		: NULL;

	switch (condition->rule_type)
	{
	case _condition_a_or_greater_alive:
	case _condition_a_or_fewer_alive:
	case _condition_x_or_greater_strength:
	case _condition_x_or_less_strength:
	case _condition_if_enemy_sighted:
	case _condition_alerted_by_squad:
	case _condition_combat_status_a_or_more:
	case _condition_combat_status_a_or_less:
	case _condition_arrived:
	case _condition_in_vehicles:
	case _condition_sighted_player:
	case _condition_a_or_greater_fighting:
	case _condition_a_or_fewer_fighting:
	case _condition_player_nearby:
		if (!squad || !TEST_BIT(squad->flags, _squad_runtime_placed_bit))
		{
			active = false;
		}
		break;
	default:
		break;
	}

	if (active)
	{
		switch (condition->rule_type)
		{
		case _condition_a_or_greater_alive:
			result = squad && squad->current_count >= condition->a;
			break;
		case _condition_a_or_fewer_alive:
			result = squad && squad->current_count <= condition->a;
			break;
		case _condition_x_or_greater_strength:
			result = squad && squad->current_strength_fraction >= condition->x;
			break;
		case _condition_x_or_less_strength:
			result = squad && squad->current_strength_fraction <= condition->x;
			break;
		case _condition_if_enemy_sighted:
			result = squad && TEST_BIT(squad->flags, _squad_runtime_sighted_enemy_bit);
			break;
		case _condition_after_a_ticks:
			result = squad && game_time_get() > squad->orders_start_time + condition->a;
			break;
		case _condition_alerted_by_squad:
			error(_error_category_ai, _error_silent, "WARNING! The alerted_by_squad ending condition is NOT IMPLEMENTED!");
			break;
		case _condition_script_ref_true:
			if (squad && condition->exit_condition_script_index != NONE)
			{
				script_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, condition->exit_condition_script_index, hs_script);
				global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index);
				script_result = hs_runtime_internal_evaluate(script_entry->root_expression_index);
				result = *(bool *)&script_result;
			}
			else
			{
				result = false;
			}
			break;
		case _condition_script_ref_false:
			if (squad && condition->exit_condition_script_index != NONE)
			{
				script_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, condition->exit_condition_script_index, hs_script);
				global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index);
				script_result = hs_runtime_internal_evaluate(script_entry->root_expression_index);
				result = !(*(bool *)&script_result);
			}
			else
			{
				result = false;
			}
			break;
		case _condition_trigger_volume_any_true:
			if (condition->trigger_volume_index != NONE)
			{
				result = players_in_trigger_volume(condition->trigger_volume_index, false);
			}
			else
			{
				error(_error_category_design, _error_silent, "AI WARNING: Invalid trigger volume reference in order-trigger condition. Tell the level designer!");
				*error_occurred = true;
			}
			break;
		case _condition_trigger_volume_all_true:
			if (condition->trigger_volume_index != NONE)
			{
				result = players_in_trigger_volume(condition->trigger_volume_index, true);
			}
			else
			{
				error(_error_category_design, _error_silent, "AI WARNING: Invalid trigger volume reference in order-trigger condition. Tell the level designer!");
				*error_occurred = true;
			}
			break;
		case _condition_combat_status_a_or_more:
			if (squad)
			{
				result = squad->highest_combat_status >= condition->a;
			}
			break;
		case _condition_combat_status_a_or_less:
			if (squad)
			{
				result = squad->highest_combat_status <= condition->a;
			}
			break;
		case _condition_arrived:
			if (squad_index != NONE)
			{
				result = squad_arrived(squad_index);
			}
			break;
		case _condition_in_vehicles:
			if (squad_index != NONE)
			{
				result = squad_in_vehicles(squad_index);
			}
			break;
		case _condition_sighted_player:
			if (squad)
			{
				result = TEST_BIT(squad->flags, _squad_runtime_sighted_player_bit);
			}
			break;
		case _condition_a_or_greater_fighting:
			if (squad)
			{
				result = squad->current_in_combat_count >= condition->a;
			}
			break;
		case _condition_a_or_fewer_fighting:
			if (squad)
			{
				result = squad->current_in_combat_count <= condition->a;
			}
			break;
		case _condition_player_nearby:
			if (squad)
			{
				result = ai_index_player_nearby(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), condition->x);
			}
			break;
		case _condition_player_not_shooting:
			result = ai_globals->last_player_shooting_time == NONE
				|| game_time_get() - ai_globals->last_player_shooting_time > game_seconds_to_ticks_round(condition->x);
			break;
		case _condition_game_safe_to_save:
			result = game_safe_to_save();
			break;
		default:
			result = false;
			break;
		}

		if (TEST_BIT(condition->flags, _condition_inverted_bit))
		{
			result = !result;
		}
	}

	return result;
}

bool group_condition_satisfied(order_completion_condition_definition *condition, long squad_group_index, bool *error_occurred)
{
	bool result = false;
	bool active = true;
	hs_script *hss;
	long script_result;

	match_assert(THIS_FILE, 1074, error_occurred);

	if (condition->squad_index != NONE)
	{
		return squad_condition_satisfied(condition, NONE, error_occurred);
	}
	else if (condition->squad_group_index != NONE)
	{
		squad_group_index = condition->squad_group_index;
	}

	squad_group_datum *group = DATUM_GET_ABSOLUTE(squad_group_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), squad_group_datum);

	switch (condition->rule_type)
	{
	case _condition_a_or_greater_alive:
	case _condition_a_or_fewer_alive:
	case _condition_x_or_greater_strength:
	case _condition_x_or_less_strength:
	case _condition_if_enemy_sighted:
	case _condition_alerted_by_squad:
	case _condition_combat_status_a_or_more:
	case _condition_combat_status_a_or_less:
	case _condition_arrived:
	case _condition_in_vehicles:
	case _condition_sighted_player:
	case _condition_a_or_greater_fighting:
	case _condition_a_or_fewer_fighting:
	case _condition_player_nearby:
		if (!group || !group->placed)
		{
			active = false;
		}
		break;
	default:
		break;
	}

	if (active)
	{
		switch (condition->rule_type)
		{
		case _condition_a_or_greater_alive:
			result = group->current_count >= condition->a;
			break;
		case _condition_a_or_fewer_alive:
			result = group->current_count <= condition->a;
			break;
		case _condition_x_or_greater_strength:
			result = group->current_strength_fraction >= condition->x;
			break;
		case _condition_x_or_less_strength:
			result = group->current_strength_fraction <= condition->x;
			break;
		case _condition_if_enemy_sighted:
			result = group->enemy_visible;
			break;
		case _condition_after_a_ticks:
			result = game_time_get() > group->orders_start_time + condition->a;
			break;
		case _condition_alerted_by_squad:
			error(_error_category_ai, _error_silent, "WARNING! The alerted_by_squad ending condition is NOT IMPLEMENTED!");
			break;
		case _condition_script_ref_true:
			if (condition->exit_condition_script_index != NONE)
			{
				hss = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, condition->exit_condition_script_index, hs_script);
				global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30);
				script_result = hs_runtime_internal_evaluate(match_assert_return(THIS_FILE, 1137, hss)->root_expression_index);
				result = *(bool *)&script_result;
			}
			else
			{
				result = false;
			}
			break;
		case _condition_script_ref_false:
			if (condition->exit_condition_script_index != NONE)
			{
				hss = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, condition->exit_condition_script_index, hs_script);
				global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30);
				script_result = hs_runtime_internal_evaluate(hss->root_expression_index);
				result = !(*(bool *)&script_result);
			}
			else
			{
				result = false;
			}
			break;
		case _condition_trigger_volume_any_true:
			if (condition->trigger_volume_index != NONE)
			{
				result = players_in_trigger_volume(condition->trigger_volume_index, false);
			}
			else
			{
				error(_error_category_design, _error_silent, "AI WARNING: Invalid trigger volume reference in order-trigger condition. Tell the level designer!");
				*error_occurred = true;
			}
			break;
		case _condition_trigger_volume_all_true:
			if (condition->trigger_volume_index != NONE)
			{
				result = players_in_trigger_volume(condition->trigger_volume_index, true);
			}
			else
			{
				error(_error_category_design, _error_silent, "AI WARNING: Invalid trigger volume reference in order-trigger condition. Tell the level designer!");
				*error_occurred = true;
			}
			break;
		case _condition_combat_status_a_or_more:
			if (group)
			{
				result = group->highest_combat_status >= condition->a;
			}
			break;
		case _condition_combat_status_a_or_less:
			if (group)
			{
				result = group->highest_combat_status <= condition->a;
			}
			break;
		case _condition_arrived:
			if (squad_group_index != NONE)
			{
				squad_group_squad_iterator iterator;

				squad_group_squad_iterator_new(&iterator, squad_group_index);
				result = true;
				while (result && squad_group_squad_iterator_next(&iterator))
				{
					result &= squad_arrived(iterator.squad_index);
				}
			}
			break;
		case _condition_in_vehicles:
			if (squad_group_index != NONE)
			{
				squad_group_squad_iterator iterator;

				squad_group_squad_iterator_new(&iterator, squad_group_index);
				result = true;
				while (result && squad_group_squad_iterator_next(&iterator))
				{
					result &= squad_in_vehicles(iterator.squad_index);
				}
			}
			break;
		case _condition_sighted_player:
			if (squad_group_index != NONE)
			{
				squad_group_squad_iterator iterator;
				squad_datum *squad;

				squad_group_squad_iterator_new(&iterator, squad_group_index);
				result = false;
				while ((squad = squad_group_squad_iterator_next(&iterator)) != NULL)
				{
					if (TEST_BIT(squad->flags, _squad_runtime_sighted_player_bit))
					{
						result = true;
						break;
					}
				}
			}
			break;
		case _condition_a_or_greater_fighting:
			if (group)
			{
				result = group->current_in_combat_count >= condition->a;
			}
			break;
		case _condition_a_or_fewer_fighting:
			if (group)
			{
				result = group->current_in_combat_count <= condition->a;
			}
			break;
		case _condition_player_nearby:
			if (group)
			{
				result = ai_index_player_nearby(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30), condition->x);
			}
			break;
		case _condition_player_not_shooting:
			result = ai_globals->last_player_shooting_time == NONE
				|| game_time_get() - ai_globals->last_player_shooting_time > game_seconds_to_ticks_round(condition->x);
			break;
		case _condition_game_safe_to_save:
			result = game_safe_to_save();
			break;
		default:
			result = false;
			break;
		}

		if (TEST_BIT(condition->flags, _condition_inverted_bit))
		{
			result = !result;
		}
	}

	return result;
}

bool players_in_trigger_volume(short trigger_volume_index, bool all)
{
	c_data_iterator<player_datum> player_iterator;
	bool result = false;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		bool inside = scenario_trigger_volume_test_object(trigger_volume_index, player->unit_index);

		if (all)
		{
			/* an original bug: result starts as false, so with all set this is never true */
			result &= inside;
		}
		else if (inside)
		{
			result = inside;
			break;
		}
	}

	return result;
}

void run_entry_script(long ai_index, short order_index)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);

#ifdef TAG_BUILD
	if (orders->enter_script_index == NONE && strlen(orders->script_name) > 0)
	{
		orders->enter_script_index = hs_find_script_by_name(orders->script_name);
	}
#endif

	if (match_assert_return(THIS_FILE, 1294, orders)->enter_script_index != NONE)
	{
		global_script_context.current_squad_index = ai_index;
		hs_script *hss = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, orders->enter_script_index, hs_script);
		hs_runtime_evaluate(match_assert_return(THIS_FILE, 1310, hss)->root_expression_index, false);
	}
}

#ifdef TAG_BUILD

bool orders_verify_script_references(orders_definition *orders, bool suppress_errors)
{
	bool valid = true;

	orders->enter_script_index = NONE;
	if (strlen(orders->script_name) > 0)
	{
		orders->enter_script_index = hs_find_script_by_name(orders->script_name);
		if (orders->enter_script_index == NONE && !suppress_errors)
		{
			error(_error_category_design, _error_silent, "AI ERROR: Entry script %s not found for orders %s", orders->script_name, orders->name);
			valid = false;
		}
	}

	return valid;
}

bool trigger_verify_script_references(trigger_definition *trigger, bool suppress_errors)
{
	bool valid = true;

	for (long i = 0; i < trigger->conditions.count; i++)
	{
		order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

		if (condition->rule_type == _condition_script_ref_true || condition->rule_type == _condition_script_ref_false)
		{
			condition->exit_condition_script_index = hs_find_script_by_name(condition->exit_condition_script);
			if (condition->exit_condition_script_index == NONE && !suppress_errors)
			{
				error(_error_category_design, _error_silent, "AI ERROR: Condition script '%s' not found for trigger %s", condition->exit_condition_script, trigger->name);
				valid = false;
			}
		}
	}

	return valid;
}

#else

bool orders_verify_script_references(orders_definition *orders, bool suppress_errors)
{
	bool valid = true;

	verify_script_index(orders->enter_script_index, orders->script_name);

	return valid;
}

static void verify_script_index(short index, char const *name)
{
	match_vassert(
		THIS_FILE,
		709,
		index == NONE || index == hs_find_script_by_name(name),
		csnzprintf(temporary, sizeof(temporary), "script '%s'(%d) doesn't match actual script index '%d'", name, index, hs_find_script_by_name(name)));
}

bool trigger_verify_script_references(trigger_definition *trigger, bool suppress_errors)
{
	bool valid = true;

	for (long i = 0; i < trigger->conditions.count; i++)
	{
		order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

		if (condition->rule_type == _condition_script_ref_true || condition->rule_type == _condition_script_ref_false)
		{
			verify_script_index(condition->exit_condition_script_index, condition->exit_condition_script);
		}
	}

	return valid;
}

#endif

short orders_get_by_name(char const *name)
{
	short index = NONE;
	scenario *scenario = global_scenario_get();

	if (scenario)
	{
		for (short i = 0; i < scenario->ai_orders.count; i++)
		{
			orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&scenario->ai_orders, i, orders_definition);

			if (_strnicmp(orders->name, name, sizeof(orders->name)) == 0)
			{
				index = i;
				break;
			}
		}
	}

	return index;
}

short trigger_get_by_name(char const *name)
{
	short trigger_index = NONE;
	scenario *scenario = global_scenario_get();

	if (scenario)
	{
		for (short i = 0; i < scenario->ai_triggers.count; i++)
		{
			trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, i, trigger_definition);

			if (_strnicmp(trigger->name, name, sizeof(trigger->name)) == 0)
			{
				trigger_index = i;
				break;
			}
		}
	}

	return trigger_index;
}

bool order_locked(short order_index)
{
	orders_definition *order = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);

	return TEST_BIT(match_assert_return(THIS_FILE, 1426, order)->flags, _order_locked);
}

void verify_orders(void)
{
	scenario *scenario = global_scenario_get();

	for (short i = 0; i < scenario->ai_orders.count; i++)
	{
		ai_verify_order(i, true);
	}

	for (short i = 0; i < scenario->ai_triggers.count; i++)
	{
		ai_verify_trigger(i, true);
	}
}

bool ai_verify_order(long order_index, bool report_errors)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	scenario *scenario = global_scenario_get();
	bool result = true;

	match_assert(THIS_FILE, 1457, orders);

	for (short i = 0; i < orders->primary_area_set.count; i++)
	{
		orders_area_reference_definition *area_ref = true
			? TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, i, orders_area_reference_definition)
			: TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, i, orders_area_reference_definition);

		if (area_ref->zone_index < 0 || area_ref->zone_index >= scenario->ai_zones.count)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "ORDERS %s: invalid zone reference", orders->name);
			}
			result = false;
		}
		else
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, area_ref->zone_index, zone_definition);

			if (area_ref->area_index < 0 || area_ref->area_index >= zone->areas.count)
			{
				if (report_errors)
				{
					error(_error_category_design, _error_silent, "ORDERS %s: invalid area reference (zone %s)", orders->name, zone->name);
				}
				result = false;
			}
		}
	}

	for (short i = 0; i < orders->secondary_area_set.count; i++)
	{
		orders_area_reference_definition *area_ref = false
			? TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, i, orders_area_reference_definition)
			: TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, i, orders_area_reference_definition);

		if (area_ref->zone_index < 0 || area_ref->zone_index >= scenario->ai_zones.count)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "ORDERS %s: invalid zone reference", orders->name);
			}
			result = false;
		}
		else
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, area_ref->zone_index, zone_definition);

			if (area_ref->area_index < 0 || area_ref->area_index >= zone->areas.count)
			{
				if (report_errors)
				{
					error(_error_category_design, _error_silent, "ORDERS %s: invalid area reference (zone %s)", orders->name, zone->name);
				}
				result = false;
			}
		}
	}

	for (short i = 0; i < orders->order_endings.count; i++)
	{
		order_ending_definition *ending = TAG_BLOCK_GET_ELEMENT(&orders->order_endings, i, order_ending_definition);

		if (ending->next_order_index < 0 || ending->next_order_index >= scenario->ai_orders.count)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "ORDERS %s: invalid next order in ending %d", orders->name, i);
			}
			result = false;
		}

		for (short j = 0; j < ending->triggers.count; j++)
		{
			order_trigger_reference *trigger_ref = TAG_BLOCK_GET_ELEMENT(&ending->triggers, j, order_trigger_reference);

			if (trigger_ref->trigger_index < 0 || trigger_ref->trigger_index >= scenario->ai_triggers.count)
			{
				if (report_errors)
				{
					error(_error_category_design, _error_silent, "ORDERS %s: invalid trigger reference in ending %d", orders->name, i);
				}
				result = false;
			}
		}
	}

	return result;
}

bool ai_verify_trigger(long trigger_index, bool report_errors)
{
	trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, trigger_index, trigger_definition);
	scenario *scenario = global_scenario_get();
	bool result = true;

	match_assert(THIS_FILE, 1531, trigger);

	for (short i = 0; i < trigger->conditions.count; i++)
	{
		order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

		if (condition->squad_index < NONE || condition->squad_index >= scenario->ai_squads.count)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "TRIGGER %s: invalid squad reference in condition %d", trigger->name, i);
			}
			result = false;
		}

		if (condition->squad_group_index < NONE || condition->squad_group_index >= scenario->ai_squad_groups.count)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "TRIGGER %s: invalid squad group reference in condition %d", trigger->name, i);
			}
			result = false;
		}

		switch (condition->rule_type)
		{
		case _condition_script_ref_true:
		case _condition_script_ref_false:
			if (condition->exit_condition_script_index < 0 || condition->exit_condition_script_index >= scenario->hs_scripts.count)
			{
				if (report_errors)
				{
					error(_error_category_design, _error_silent, "TRIGGER %s: invalid script reference '%s' in condition %d", trigger->name, condition->exit_condition_script, i);
				}
				result = false;
			}
			break;
		case _condition_trigger_volume_any_true:
		case _condition_trigger_volume_all_true:
			if (condition->trigger_volume_index < 0 || condition->trigger_volume_index >= scenario->trigger_volumes.count)
			{
				if (report_errors)
				{
					error(_error_category_design, _error_silent, "TRIGGER %s: invalid trigger volume reference in condition %d", trigger->name, i);
				}
				result = false;
			}
			break;
		}
	}

	return result;
}
