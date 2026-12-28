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
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: the active scenario supplies the AI definitions. */
#include "cache/cache_files.h"
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\ai_orders.cpp"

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

/* ---------- prototypes */

bool orders_complete(order_ending_definition *ending, long squad_index, long squad_group_index);
bool squad_condition_satisfied(order_completion_condition_definition *condition, long squad_index, bool *error_occurred);
bool group_condition_satisfied(order_completion_condition_definition *condition, long squad_group_index, bool *error_occurred);
bool players_in_trigger_volume(short trigger_volume_index, bool all);
static void verify_script_index(short index, char const *name);
bool ai_verify_order(long order_index, bool report_errors);
bool ai_verify_trigger(long trigger_index, bool report_errors);

/* ---------- globals */

c_static_flags<k_maximum_triggers> *g_trigger_activations;

/* ---------- code */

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

	match_assert(THIS_FILE, 779, (squad_index == NONE) || (squad_group_index == NONE));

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

#ifdef OPENH2_NATIVE
/* port: each trigger owns one activation flag, shared by orders and dialogue. */
static void trigger_definitions_check(tag_block const &triggers)
{
	if (triggers.count > k_maximum_triggers || !cache_file_tag_block_valid<trigger_definition>(triggers))
		throw std::runtime_error("Invalid AI trigger definitions");
}

static trigger_definition *trigger_definition_get(long index)
{
	tag_block const &triggers = global_scenario_get()->ai_triggers;
	trigger_definitions_check(triggers);
	if (!VALID_INDEX(index, triggers.count))
		throw std::runtime_error("Invalid AI trigger reference");

	trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&triggers, index, trigger_definition);
	if (trigger->conditions.count > SHORT_MAX ||
		!cache_file_tag_block_valid<order_completion_condition_definition>(trigger->conditions))
		throw std::runtime_error("Invalid AI trigger conditions");
	return trigger;
}
#endif

bool trigger_test(short trigger_index, long squad_index, long squad_group_index)
{
	bool result = false;
#ifdef OPENH2_NATIVE
	/* port: reject invalid references before applying inversion or latch state. */
	trigger_definition *trigger = trigger_definition_get(trigger_index);
#else
	trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, trigger_index, trigger_definition);
#endif

	if (TEST_BIT(trigger->flags, _trigger_latch_bit) && g_trigger_activations->test(trigger_index))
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

	match_assert(THIS_FILE, 898, error_occurred);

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
	hs_script *script_entry;
	long script_result;

	match_assert(THIS_FILE, 1070, error_occurred);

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

	if (orders->enter_script_index != NONE)
	{
		global_script_context.current_squad_index = ai_index;
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, orders->enter_script_index, hs_script);
		hs_runtime_evaluate(script->root_expression_index, false);
	}
}

bool orders_verify_script_references(orders_definition *orders, bool report_errors)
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

bool trigger_verify_script_references(trigger_definition *trigger, bool report_errors)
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
#ifdef OPENH2_NATIVE
		/* port: name lookup scans the same table as trigger_test. */
		trigger_definitions_check(scenario->ai_triggers);
#endif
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
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);

	return TEST_BIT(orders->flags, _order_locked);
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

	for (short i = 0; i < orders->primary_area_set.count; i++)
	{
		order_area_reference *area_ref = true
			? TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, i, order_area_reference)
			: TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, i, order_area_reference);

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
		order_area_reference *area_ref = false
			? TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, i, order_area_reference)
			: TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, i, order_area_reference);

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
#ifdef OPENH2_NATIVE
	/* port: reject invalid references before applying inversion or latch state. */
	trigger_definition *trigger = trigger_definition_get(trigger_index);
#else
	trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, trigger_index, trigger_definition);
#endif
	scenario *scenario = global_scenario_get();
	bool result = true;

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
