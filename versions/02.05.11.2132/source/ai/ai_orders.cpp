/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_orders.h"
#include "ai/ai_script.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\ai_orders.cpp"

enum
{
	k_maximum_triggers = 128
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
	k_condition_type_count
};

/* ---------- types */

struct order_completion_condition_definition
{
	short rule_type;
	short squad_index;
	short squad_group_index;
	short a;
	byte unknown08[0x10];
	real x;
	byte unknown1C[0x8];
	short trigger_volume_index;
	byte unknown26[0xA];
	char exit_condition_script[32];
	short exit_condition_script_index;
	byte unknown52[0x26];
	dword flags;
};

#ifdef TAG_BUILD
struct order_area_v1
{
	short area_index;
	word pad;
	dword flags;
	byte unknown08[0x2C];
};

struct order_completion_v1
{
	short combination_rule;
	short next_order_index;
	byte unknown04[0x30];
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
	tag_block old_area_set;                       /* order_area_v1 */
	tag_block area_set;                           /* orders_area_reference_definition */
	byte pad74[0x24];
	tag_block completions;                        /* order_completion_v1 */
	byte pada4[0x30];
	tag_block order_endings;                      /* order_ending_definition */
};
#endif

/* ---------- prototypes */

bool orders_complete(order_ending_definition *ending, long squad_index, long squad_group_index);
bool squad_condition_satisfied(order_completion_condition_definition *condition, long squad_index);
bool group_condition_satisfied(order_completion_condition_definition *condition, long squad_group_index);
bool players_in_trigger_volume(short trigger_volume_index, bool all);

/* ---------- tag definitions */

#ifdef TAG_BUILD

static char *format_order_completion_condition(long tag_index, tag_block *block, long element_index, char *string);
static tag_block *custom_area_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element);
static bool custom_area_block_matches(tag_field const *field, tag_block_definition const *block_definition);
static bool translate_orders_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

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
	"If ALL players in trigger volume"
};

TAG_FLAGS(order_completion_condition_flags, 1)
{
	"NOT!"
};

TAG_BLOCK(order_completion_condition, 5, sizeof(order_completion_condition_definition), NULL, format_order_completion_condition, NULL)
{
	{ _field_enum, "rule type^", &order_completion_condition_rule_type_enum },
	{ _field_short_block_index, "squad", &squads_block },
	{ _field_short_block_index, "squad group", &squad_groups_block },
	{ _field_short_integer, "a" },
	FIELD_PAD(4),
	FIELD_PAD(12),
	{ _field_real, "x" },
	FIELD_PAD(8),
	{ _field_short_block_index, "trigger volume", &scenario_trigger_volume_block },
	FIELD_PAD(2),
	FIELD_PAD(8),
	{ _field_string, "Exit condition script", NULL, 'hsbl' },
	{ _field_short_integer, "" },
	FIELD_PAD(2),
	FIELD_PAD(36),
	{ _field_long_flags, "flags", &order_completion_condition_flags },
	FIELD_TERMINATOR
};

TAG_ENUM(trigger_combination_rule_enum, k_trigger_combination_rule_count)
{
	"OR",
	"AND"
};

TAG_FLAGS(orders_flags, NUMBER_OF_ORDER_FLAGS)
{
	"locked",
	"always active",
	"debug on",
	"strict area def",
	"follow closest player",
	"follow squad"
};

TAG_ENUM(orders_force_combat_status_enum, NUMBER_OF_ORDER_FORCEABLE_STATES)
{
	"NONE",
	"Asleep",
	"Idle",
	"Alert",
	"Combat"
};

TAG_FLAGS(area_set_flags, NUMBER_OF_ORDER_AREA_FLAGS)
{
	"Search area"
};

TAG_BLOCK(area_set_block, 32, sizeof(order_area_v1), NULL, NULL, NULL)
{
	{ _field_short_block_index, "area^", &areas_block },
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &area_set_flags },
	FIELD_PAD(44),
	FIELD_TERMINATOR
};

TAG_FLAGS(zone_set_flags, NUMBER_OF_ORDER_AREA_FLAGS)
{
	"Search area"
};

static s_block_index_custom_search_definition zone_set_area_search = { custom_area_block_search, custom_area_block_matches };

TAG_BLOCK(zone_set_block, 32, sizeof(orders_area_reference_definition), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &zone_set_flags },
	{ _field_short_block_index, "zone^", &zone_block },
	{ _field_short_block_index_custom_search, "area^", &zone_set_area_search },
	FIELD_TERMINATOR
};

TAG_FLAGS(trigger_reference_flags, NUMBER_OF_ORDER_TRIGGER_REFERENCE_FLAGS)
{
	"not"
};

TAG_FLAGS(trigger_flags, NUMBER_OF_TRIGGER_FLAGS)
{
	"Latch ON when triggered"
};

GLOBAL_TAG_BLOCK(triggers_block, 128, sizeof(trigger_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_long_flags, "trigger flags", &trigger_flags },
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	FIELD_PAD(2),
	FIELD_PAD(24),
	{ _field_block, "conditions", &order_completion_condition },
	FIELD_TERMINATOR
};

TAG_BLOCK(trigger_references, 10, sizeof(order_trigger_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "Trigger flags", &trigger_reference_flags },
	{ _field_short_block_index, "trigger^", &triggers_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(order_ending_block, 10, sizeof(order_ending_definition), NULL, NULL, NULL)
{
	{ _field_short_block_index, "next order^", &orders_block },
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	FIELD_PAD(24),
	{ _field_block, "triggers", &trigger_references },
	FIELD_TERMINATOR
};

extern tag_block_definition order_completion_block;

tag_field orders_v1[] =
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

tag_field orders_v2[] =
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
	{ _field_block, "Area references", &zone_set_block },
	FIELD_PAD(24),
	{ _field_block, "Order endings", &order_ending_block },
	FIELD_TERMINATOR
};

static tag_field_set orders_field_sets[] =
{
	TAG_FIELD_SET(orders_v1, 0, translate_orders_v1_v2, sizeof(orders_definition_v1)),
	TAG_FIELD_SET(orders_v2, 0, NULL, sizeof(orders_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(orders_block, "orders_block", 200, orders_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(order_completion_block, 5, sizeof(order_completion_v1), NULL, NULL, NULL)
{
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	{ _field_short_block_index, "next order^", &orders_block },
	FIELD_PAD(48),
	{ _field_block, "conditions", &order_completion_condition },
	FIELD_TERMINATOR
};

#endif

/* ---------- globals */

long *g_trigger_activations;

/* ---------- code */

#ifdef TAG_BUILD

static char *format_order_completion_condition(long tag_index, tag_block *block, long element_index, char *string)
{
	order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(block, element_index, order_completion_condition_definition);

	if (TEST_BIT(condition->flags, _condition_inverted_bit))
	{
		sprintf(string, "NOT %s", order_completion_condition_rule_type_enum_strings[condition->rule_type]);
	}
	else
	{
		sprintf(string, "%s", order_completion_condition_rule_type_enum_strings[condition->rule_type]);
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

static bool translate_orders_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	orders_definition_v1 *old_orders = (orders_definition_v1 *)old_elements;
	orders_definition *new_orders = (orders_definition *)new_elements;

	if (version != 0 || old_element_size != sizeof(orders_definition_v1))
	{
		match_assert(THIS_FILE, 340, 0);
		return false;
	}

	tag_block_delete_all_elements(&old_orders->old_area_set);
	tag_block_delete_all_elements(&old_orders->completions);

	strcpy(new_orders->name, old_orders->name);
	strcpy(new_orders->script_name, old_orders->script_name);
	new_orders->style = old_orders->style;
	new_orders->flags = old_orders->flags;
	new_orders->force_combat_status = old_orders->force_combat_status;
	new_orders->enter_script_index = old_orders->enter_script_index;
	new_orders->follow_squad_index = old_orders->follow_squad_index;
	new_orders->follow_radius = old_orders->follow_radius;
	new_orders->area_set = old_orders->area_set;
	new_orders->order_endings = old_orders->order_endings;

	return true;
}

#endif

void orders_initialize(void)
{
	g_trigger_activations = (long *)game_state_malloc("orders activations", NULL, sizeof(long) * BIT_VECTOR_SIZE_IN_LONGS(k_maximum_triggers));
}

void orders_initialize_for_new_map(void)
{
	csmemset(g_trigger_activations, 0, sizeof(long) * BIT_VECTOR_SIZE_IN_LONGS(k_maximum_triggers));
}

short order_next_order(long squad_index, long squad_group_index, short order_index)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	long next = NONE;

	for (short ending_index = 0; ending_index < orders->order_endings.count; ending_index++)
	{
		order_ending_definition *ending = TAG_BLOCK_GET_ELEMENT(&orders->order_endings, ending_index, order_ending_definition);

		if (orders_complete(ending, squad_index, squad_group_index))
		{
			next = ending->next_order_index;
		}
	}

	return (short)next;
}

bool orders_complete(order_ending_definition *ending, long squad_index, long squad_group_index)
{
	short satisfied = 0;
	short required = 1;

	match_assert(THIS_FILE, 507, (squad_index == NONE) || (squad_group_index == NONE));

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

	return satisfied >= required;
}

bool trigger_test(short trigger_index, long squad_index, long squad_group_index)
{
	bool result = false;
	trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, trigger_index, trigger_definition);

	if (TEST_FLAG(trigger->flags, _trigger_latch_bit) && BIT_VECTOR_TEST_FLAG(g_trigger_activations, trigger_index))
	{
		result = true;
	}
	else
	{
		short satisfied = 0;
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

			if ((squad_group_index != NONE && group_condition_satisfied(condition, squad_group_index))
				|| (squad_index != NONE && squad_condition_satisfied(condition, squad_index)))
			{
				satisfied++;
				if (satisfied >= needed)
				{
					break;
				}
			}
		}

		if (satisfied >= needed)
		{
			result = true;
			if (TEST_FLAG(trigger->flags, _trigger_latch_bit))
			{
				BIT_VECTOR_SET_FLAG(g_trigger_activations, trigger_index, true);
			}
		}
	}

	return result;
}

bool squad_condition_satisfied(order_completion_condition_definition *condition, long squad_index)
{
	bool result;
	hs_script *script_entry;
	long script_result;

	if (condition->squad_index != NONE)
	{
		squad_index = condition->squad_index;
	}
	else if (condition->squad_group_index != NONE)
	{
		return group_condition_satisfied(condition, NONE);
	}

	squad_datum *squad = DATUM_GET(squad_data, squad_index, squad_datum);

	switch (condition->rule_type)
	{
	case _condition_a_or_greater_alive:
		result = squad->current_count >= condition->a;
		break;
	case _condition_a_or_fewer_alive:
		result = squad->current_count <= condition->a;
		break;
	case _condition_x_or_greater_strength:
		result = squad->current_strength_fraction >= condition->x;
		break;
	case _condition_x_or_less_strength:
		result = squad->current_strength_fraction <= condition->x;
		break;
	case _condition_if_enemy_sighted:
		result = squad->enemy_visible;
		break;
	case _condition_after_a_ticks:
		result = game_time_get() > squad->orders_start_time + condition->a;
		break;
	case _condition_alerted_by_squad:
		error(_error_silent, "WARNING! The alerted_by_squad ending condition is NOT IMPLEMENTED!");
		break;
	case _condition_script_ref_true:
		if (condition->exit_condition_script_index != NONE)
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
		if (condition->exit_condition_script_index != NONE)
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
		result = players_in_trigger_volume(condition->trigger_volume_index, false);
		break;
	case _condition_trigger_volume_all_true:
		result = players_in_trigger_volume(condition->trigger_volume_index, true);
		break;
	default:
		result = false;
		break;
	}

	if (TEST_FLAG(condition->flags, _condition_inverted_bit))
	{
		result = !result;
	}

	return result;
}

bool group_condition_satisfied(order_completion_condition_definition *condition, long squad_group_index)
{
	bool result;
	hs_script *script_entry;
	long script_result;

	if (condition->squad_index != NONE)
	{
		return squad_condition_satisfied(condition, NONE);
	}
	else if (condition->squad_group_index != NONE)
	{
		squad_group_index = condition->squad_group_index;
	}

	squad_group_datum *group = DATUM_GET(squad_group_data, squad_group_index, squad_group_datum);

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
		error(_error_silent, "WARNING! The alerted_by_squad ending condition is NOT IMPLEMENTED!");
		match_assert(THIS_FILE, 698, FALSE);
		break;
	case _condition_script_ref_true:
		if (condition->exit_condition_script_index != NONE)
		{
			script_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, condition->exit_condition_script_index, hs_script);
			global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30);
			script_result = hs_runtime_internal_evaluate(script_entry->root_expression_index);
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
			script_entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, condition->exit_condition_script_index, hs_script);
			global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30);
			script_result = hs_runtime_internal_evaluate(script_entry->root_expression_index);
			result = !(*(bool *)&script_result);
		}
		else
		{
			result = false;
		}
		break;
	case _condition_trigger_volume_any_true:
		result = players_in_trigger_volume(condition->trigger_volume_index, false);
		break;
	case _condition_trigger_volume_all_true:
		result = players_in_trigger_volume(condition->trigger_volume_index, true);
		break;
	default:
		result = false;
		break;
	}

	if (TEST_FLAG(condition->flags, _condition_inverted_bit))
	{
		result = !result;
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

	if (orders->enter_script_index != NONE)
	{
		global_script_context.current_squad_index = ai_index;
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, orders->enter_script_index, hs_script);
		hs_runtime_evaluate(script->root_expression_index, false);
	}
}

bool orders_verify_script_references(orders_definition *orders)
{
	bool valid = true;

	orders->enter_script_index = NONE;
	if (strlen(orders->script_name) > 0)
	{
		orders->enter_script_index = hs_find_script_by_name(orders->script_name);
		if (orders->enter_script_index == NONE)
		{
			error(_error_silent, "AI ERROR: Entry script %s not found for orders %s", orders->script_name, orders->name);
			valid = false;
		}
	}

	return valid;
}

bool trigger_verify_script_references(trigger_definition *trigger)
{
	bool valid = true;

	for (long i = 0; i < trigger->conditions.count; i++)
	{
		order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

		if (condition->rule_type == _condition_script_ref_true || condition->rule_type == _condition_script_ref_false)
		{
			condition->exit_condition_script_index = hs_find_script_by_name(condition->exit_condition_script);
			if (condition->exit_condition_script_index == NONE)
			{
				error(_error_silent, "AI ERROR: Condition script %s not found for trigger %s", condition->exit_condition_script, trigger->name);
				valid = false;
			}
		}
	}

	return valid;
}

short orders_get_by_name(char const *name)
{
	short index = NONE;
	scenario *scenario = global_scenario_get();

	if (scenario != NULL)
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

bool order_locked(short order_index)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);

	return TEST_BIT(orders->flags, _order_locked);
}
