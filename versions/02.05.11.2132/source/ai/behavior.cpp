/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/joint_behavior.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior.cpp"

enum
{
	k_max_child_entries = 50,
	k_max_behavior_log_entries = 40,
	k_behavior_log_string_length = 100,
	k_maximum_behavior_name_length = 1000
};

/* ---------- macros */

#define IMPULSE_HEADER(header) ((header)->type == _behavior_type_impulse)
#define MUTEX_HEADER(header) ((header)->type == _behavior_type_mutex)
#define PRIMITIVE_HEADER(header) ((header)->type == _behavior_type_primitive)

#define behavior_in_style(index) BIT_VECTOR_TEST_FLAG(global_style_vector, index)
#define behavior_state_get(actor, layer) ((layer) < MAX_BEHAVIOR_LAYERS ? &(actor)->state.behavior_states[layer] : NULL)

#ifndef DEBUG
#define behavior_log_enter(message, index, is_error) ((void)0)
#define behavior_log_display() ((void)0)
#define behavior_log_reset() ((void)0)
#endif

/* ---------- types */

struct behavior_log_entry
{
	char message[k_behavior_log_string_length];
	long behavior_index;
};

/* ---------- globals */

extern Mutex_group root_behavior;
extern Primitive_behavior null_behavior;
extern Mutex_group obey_behavior;
extern Primitive_behavior fight_behavior;
extern Mutex_group charge_behavior;
extern Primitive_behavior melee_charge_behavior;
extern Primitive_behavior melee_leaping_charge_behavior;
extern Primitive_behavior vehicle_charge_behavior;
extern Primitive_behavior guard_behavior;
extern Mutex_group engage_behavior;
extern Behavior_impulse evasion_impulse;
extern Behavior_impulse panic_impulse;
extern Behavior_impulse grenade_impulse;
extern Joint_primitive_behavior crossfire_behavior;
extern Joint_primitive_behavior surprise_behavior;
extern Mutex_group self_preservation_behavior;
extern Primitive_behavior flee_behavior;
extern Primitive_behavior cover_behavior;
extern Primitive_behavior avoid_behavior;
extern Behavior_impulse danger_avoid_impulse;
extern Mutex_group search_behavior;
extern Primitive_behavior uncover_behavior;
extern Primitive_behavior investigate_behavior;
extern Joint_primitive_behavior vehicle_behavior;
extern Behavior_impulse vehicle_entry_impulse;
extern Mutex_group postcombat_behavior;
extern Primitive_behavior check_friend_behavior;
extern Primitive_behavior shoot_corpse_behavior;
extern Mutex_group alert_behavior;
extern Mutex_group idle_behavior;
extern Behavior_impulse self_preserve_vehicle_exit_impulse;
extern Behavior_impulse vehicle_switch_seats_impulse;
extern Primitive_behavior vehicle_pickup_behavior;
extern Primitive_behavior vehicle_fight_behavior;
extern Behavior_impulse dive_impulse;
extern Behavior_impulse grenade_uncover_impulse;
extern Primitive_behavior follow_behavior;
extern Behavior_impulse charge_when_cornered_impulse;
extern Primitive_behavior wander_behavior;
extern Primitive_behavior patrol_behavior;
extern Joint_primitive_behavior formation_behavior;
extern Behavior_impulse danger_cover_impulse;
extern Behavior_impulse danger_crouch_impulse;
extern Joint_primitive_behavior scared_by_leader_behavior;
extern Primitive_behavior find_pursuit_behavior;
extern Mutex_group presearch_behavior;
extern Behavior_impulse presearch_uncover_impulse;
extern Primitive_behavior suppress_behavior;
extern Primitive_behavior stunned_behavior;

Behavior_header *global_behavior_list[NUMBER_OF_BEHAVIORS + 1] =
{
	&root_behavior,
	&null_behavior,
	&obey_behavior,
	&fight_behavior,
	&charge_behavior,
	&melee_charge_behavior,
	&melee_leaping_charge_behavior,
	&vehicle_charge_behavior,
	&guard_behavior,
	&engage_behavior,
	&evasion_impulse,
	&panic_impulse,
	&grenade_impulse,
	&crossfire_behavior,
	&surprise_behavior,
	&self_preservation_behavior,
	&flee_behavior,
	&cover_behavior,
	&avoid_behavior,
	&danger_avoid_impulse,
	&search_behavior,
	&uncover_behavior,
	&investigate_behavior,
	&vehicle_behavior,
	&vehicle_entry_impulse,
	&postcombat_behavior,
	&check_friend_behavior,
	&shoot_corpse_behavior,
	&alert_behavior,
	&idle_behavior,
	&self_preserve_vehicle_exit_impulse,
	&vehicle_switch_seats_impulse,
	&vehicle_pickup_behavior,
	&vehicle_fight_behavior,
	&dive_impulse,
	&grenade_uncover_impulse,
	&follow_behavior,
	&charge_when_cornered_impulse,
	&wander_behavior,
	&patrol_behavior,
	&formation_behavior,
	&danger_cover_impulse,
	&danger_crouch_impulse,
	&scared_by_leader_behavior,
	&find_pursuit_behavior,
	&presearch_behavior,
	&presearch_uncover_impulse,
	&suppress_behavior,
	&stunned_behavior
};

char const *behavior_names[k_behavior_names_count] =
{
	"root",
	"null",
	"obey",
	"fight",
	"charge",
	"melee_charge",
	"melee_leaping_charge",
	"vehicle_charge",
	"guard",
	"engage",
	"evasion_impulse",
	"panic_impulse",
	"grenade_impulse",
	"crossfire",
	"surprise",
	"self_preservation",
	"flee",
	"cover",
	"avoid",
	"danger_avoid_impulse",
	"search",
	"uncover",
	"investigate",
	"vehicle",
	"enter_friendly_vehicle",
	"postcombat",
	"check_friend",
	"shoot_corpse",
	"alert",
	"idle",
	"defensive_exit_vehicle_impulse",
	"vehicle_switch_seats",
	"vehicle_pickup",
	"vehicle_fight",
	"dive_impulse",
	"grenade_uncover",
	"follow behavior",
	"charge when cornered",
	"wander behavior",
	"patrol",
	"formation",
	"danger cover impulse",
	"danger crouch impulse",
	"scared by leader",
	"pursuit",
	"presearch",
	"presearch uncover",
	"suppressing fire",
	"stunned",
	"", "", "", "", "",
	"", "", "", "", "",
	"", "", "", "", ""
};

long action_selection_nonce = NONE;
long current_actions_nonce = NONE;

behavior_log_entry behavior_log[k_max_behavior_log_entries];
short current_log_entry;
short global_persistent_state_indices[NUMBER_OF_BEHAVIORS + 1];
custom_child_list *global_custom_behaviors[NUMBER_OF_BEHAVIORS];
unsigned long global_style_data[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];
long global_condition_flags;

unsigned long *global_style_vector = global_style_data;

/* ---------- code */

void behaviors_initialize(void)
{
	match_vassert(THIS_FILE, 211, (k_behavior_names_count % 32) == 0, "The behavior_names array must align to 32 elements");
}

void mark_executing_behaviors(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	current_actions_nonce++;
	for (short c = 0; c <= actor->state.leaf_layer; c++)
	{
		if (action_valid(actor->state.behavior_states[c].behavior_index))
		{
			global_behavior_list[actor->state.behavior_states[c].behavior_index]->executing = current_actions_nonce;
		}
	}
}

bool actor_executing(long actor_index, short behavior_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	for (short c = 0; c <= actor->state.leaf_layer; c++)
	{
		result = actor->state.behavior_states[c].behavior_index == behavior_index;
		if (result)
		{
			break;
		}
	}
	return result;
}

short construct_child_list(child_entry **output_children, custom_child_list *custom_child_list, child_entry *default_children, short number_of_default_children)
{
	short number_of_children = 0;
	short custom_child_index = 0;
	short default_child_index = 0;
	short last_default_behavior_index = k_behavior_return_none;
	short number_of_custom_children = 0;

	if (custom_child_list != NULL)
	{
		number_of_custom_children = custom_child_list->num_children;
	}

	while (true)
	{
		bool found = false;
		if (custom_child_index < number_of_custom_children)
		{
			custom_child_entry *custom_child = &custom_child_list->children[custom_child_index];
			switch (custom_child->type)
			{
			case _custom_entry_type_pre:
				found = true;
				break;
			case _custom_entry_type_after:
				if (last_default_behavior_index == custom_child->behavior_index)
				{
					found = true;
				}
				break;
			case _custom_entry_type_replace:
				if (default_children[default_child_index].behavior_index == custom_child->behavior_index)
				{
					default_child_index++;
					found = true;
				}
				break;
			case _custom_entry_type_post:
				if (default_child_index >= number_of_default_children)
				{
					found = true;
				}
				break;
			}

			if (found)
			{
				output_children[number_of_children] = &custom_child->entry;
				custom_child_index++;
			}
		}

		if (!found && default_child_index < number_of_default_children)
		{
			output_children[number_of_children] = &default_children[default_child_index];
			last_default_behavior_index = default_children[default_child_index].behavior_index;
			default_child_index++;
			found = true;
		}

		if (found)
		{
			number_of_children++;
		}
		else
		{
			break;
		}
	}

	return number_of_children;
}

short behavior_decide_prioritized(long actor_index, short layer, behavior_state *new_state_data)
{
	static profile_section profile_section_ai_action_selection_child_list = { "ai_action_selection_child_list", NONE, true };

	child_entry *child_list[k_max_child_entries];
	short number_of_children = 0;
	short result = k_behavior_return_none;
	bool all_children = true;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *state_data = &actor->state.behavior_states[layer];
	behavior_state *child_state_data = &actor->state.behavior_states[layer + 1];
	short running_child_index = NONE;

	if (action_valid(child_state_data->behavior_index) && state_data->selected_child != NONE)
	{
		Behavior_header *current_header = global_behavior_list[actor->state.behavior_states[layer + 1].behavior_index];
		if (behavior_allowed(current_header) && behavior_in_style(child_state_data->behavior_index))
		{
			Behavior *bchild = (Behavior *)current_header;
			result = bchild->next(actor_index, child_state_data, new_state_data);

			if (result == k_behavior_return_continue)
			{
				all_children = false;
				running_child_index = child_state_data->behavior_index;
			}
			else
			{
				child_state_data->status = _behavior_status_finished;
				if (action_valid(result))
				{
					Behavior_header *next_child = global_behavior_list[result];
					if (behavior_allowed(next_child) && behavior_in_style(result))
					{
						all_children = false;
						running_child_index = result;
					}
					else
					{
						state_data->selected_child = NONE;
						result = k_behavior_return_none;
					}
				}
				else
				{
					state_data->selected_child = NONE;
					result = k_behavior_return_none;
				}
			}
		}
		else
		{
			state_data->selected_child = NONE;
		}
	}
	else
	{
		state_data->selected_child = NONE;
	}

	Mutex_group *mutex = (Mutex_group *)global_behavior_list[actor->state.behavior_states[layer].behavior_index];
	{
		custom_child_list *custom_children = NULL;
		if (global_custom_behaviors[state_data->behavior_index] != NULL)
		{
			custom_children = global_custom_behaviors[state_data->behavior_index];
		}

		profile_enter(profile_section_ai_action_selection_child_list);
		number_of_children = construct_child_list(child_list, custom_children, mutex->children, mutex->num_children);
		profile_exit(profile_section_ai_action_selection_child_list);
	}

	short highest_desire = _desire_none;
	short highest_index = k_behavior_return_none;
	short highest_child = NONE;
	short end_child;
	short current_child;

	if (all_children)
	{
		end_child = number_of_children;
	}
	else
	{
		end_child = state_data->selected_child;
	}

	for (current_child = 0; current_child < end_child; current_child++)
	{
		if (running_child_index == child_list[current_child]->behavior_index)
		{
			state_data->selected_child = current_child;
			if (!all_children)
			{
				break;
			}
		}

		if (all_children || child_list[current_child]->override)
		{
			short temp_index = NONE;
			short desire = _desire_none;
			test_child_entry(actor_index, child_list[current_child], &temp_index, &desire, new_state_data);
			if (desire > highest_desire)
			{
				highest_desire = desire;
				highest_index = temp_index;
				highest_child = current_child;
				if (desire > _desire_possible)
				{
					break;
				}
			}
		}
	}

	if ((result == k_behavior_return_none && highest_desire > _desire_none) || highest_desire > _desire_possible)
	{
		result = highest_index;
		state_data->selected_child = highest_child;
	}

	return result;
}

void test_child_entry(long actor_index, child_entry *child, short *bindex, short *desire, behavior_state *new_state_data)
{
	{
		static profile_section profile_section_ai_action_selection_test_child = { "ai_action_selection_test_child", NONE, true };

		profile_enter(profile_section_ai_action_selection_test_child);

		short temp_index = child->behavior_index;
		Behavior_header *header = global_behavior_list[temp_index];

		if (behavior_allowed(header) && behavior_in_style(temp_index))
		{
			actor_datum *actor = actor_get(actor_index);
			if (child->timer_index == NONE ||
				actor->state.behavior_check_timer[child->timer_index] == NONE ||
				game_time_get() - actor->state.behavior_check_timer[child->timer_index] > child->ticks)
			{
				if (IMPULSE_HEADER(header))
				{
					Behavior_impulse *impulse = (Behavior_impulse *)header;
					short target_behavior_index = impulse->get_impulse(actor_index, new_state_data);
					if (action_valid(target_behavior_index))
					{
						Behavior_header *target_header = global_behavior_list[target_behavior_index];
						if (behavior_allowed(target_header) && behavior_in_style(target_behavior_index))
						{
#ifdef DEBUG
							if (ai_debug.render_decisions)
							{
								actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
								strncat(actor_debug->actor_decisions, behavior_names[temp_index], csstrnlen(behavior_names[temp_index], k_maximum_behavior_name_length));
								strncat(actor_debug->actor_decisions, "->", 2);
							}
#endif
							*bindex = target_behavior_index;
							*desire = _desire_important;
						}
					}
				}
				else
				{
					Behavior *btemp = (Behavior *)header;
					*bindex = temp_index;
					static profile_section profile_section_ai_action_selection_get_desire = { "ai_action_selection_get_desire", NONE, true };
					profile_enter(profile_section_ai_action_selection_get_desire);
					*desire = btemp->get_desire(actor_index);
					profile_exit(profile_section_ai_action_selection_get_desire);
				}

				if (child->timer_index != NONE)
				{
					actor->state.behavior_check_timer[child->timer_index] = game_time_get();
				}
			}
		}

		profile_exit(profile_section_ai_action_selection_test_child);
	}
}

void action_selection(long actor_index)
{
	static profile_section profile_section_ai_action_selection_decision = { "ai_action_selection_decision", NONE, true };
	static profile_section profile_section_ai_action_selection_performance = { "ai_action_selection_performance", NONE, true };
	static profile_section profile_section_ai_general_action_selection = { "ai_general_action_selection", NONE, true };

	profile_enter(profile_section_ai_general_action_selection);

	actor_datum *actor = actor_get(actor_index);
	short layer = 0;
	bool finished = false;
	behavior_state new_state;

	action_selection_nonce++;

	bool style_chosen = false;
	if (actor->commands.first_command_script_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
		if (cs->style_index_valid)
		{
			style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, cs->style_index);
			csmemcpy(global_style_vector, style->behavior_flags, sizeof(style->behavior_flags));
			style_chosen = true;
		}
	}

	if (!style_chosen)
	{
		if (actor->meta.squad_index != NONE)
		{
			squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
			csmemcpy(global_style_vector, squad->style_bitvector, sizeof(squad->style_bitvector));
		}
		else
		{
			csmemcpy(global_style_vector, style_all, sizeof(style_all));
		}
	}

	{
		character_definition *character_definition = character_definition_get(actor->meta.character_definition_index);
		if (character_definition->style_reference.index != NONE)
		{
			style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, character_definition->style_reference.index);
			bit_vector_and(NUMBER_OF_BEHAVIORS, global_style_vector, style->behavior_flags, global_style_vector);
		}
	}

	short vstatus = _vehicle_none;
	if (actor->input.vehicle_passenger)
	{
		vstatus = _vehicle_passenger;
	}
	else if (actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown)
	{
		vstatus = _vehicle_driver;
	}
	global_condition_flags = FLAG(actor->state.combat_status) | VEHICLE_CONDITION(vstatus);

	csmemset(global_custom_behaviors, 0, sizeof(global_custom_behaviors));
	custom_behavior_list *actor_custom_behaviors = &global_custom_behavior_list[actor->meta.type];
	short index;
	for (index = 0; index < actor_custom_behaviors->num_entries; index++)
	{
		global_custom_behaviors[actor_custom_behaviors->list[index].parent] = &actor_custom_behaviors->list[index];
	}

	behavior_log_reset();
#ifdef DEBUG
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	actor_debug->action_selection_failed = false;
	if (ai_debug.render_decisions)
	{
		actor_debug->actor_decisions[0] = '\0';
	}
#endif

	do
	{
		if (layer < 0)
		{
#ifdef DEBUG
			if (ai_debug.render_action_selection_failure)
			{
				error(_error_silent, "ERROR: Action-selection FAILED ENTIRELY (tell naimad)\n");
				behavior_log_display();
			}
			actor_debug->action_selection_failed = true;
#endif
			return;
		}

		short bindex = actor->state.behavior_states[layer].behavior_index;
		behavior_log_enter("Executing layer", bindex, false);

		if (!action_valid(bindex))
		{
			bindex = _root_behavior;
			behavior_log_enter("Reverting to root behavior", bindex, false);
			bool success = behavior_change(actor_index, 0, bindex, NULL);
			if (!success)
			{
				behavior_log_enter("Couldn't run root!", bindex, true);
				layer--;
				continue;
			}
		}

		Behavior_header *header = global_behavior_list[bindex];
		match_assert(THIS_FILE, 707, !IMPULSE_HEADER(header));
		Behavior *behavior = (Behavior *)header;
		behavior_state *bstate = behavior_state_get(actor, layer);

#ifdef DEBUG
		if (ai_debug.render_decisions)
		{
			strncat(actor_debug->actor_decisions, behavior_names[bindex], csstrnlen(behavior_names[bindex], k_maximum_behavior_name_length));
			strncat(actor_debug->actor_decisions, ".", 1);
		}
#endif

		if (!(behavior_allowed(header) && behavior_in_style(bindex)))
		{
			behavior_log_enter("ERROR: Running a disallowed behavior", bindex, true);
			layer--;
			continue;
		}

		if (bstate->status == _behavior_status_finished)
		{
			behavior_log_enter("ERROR: Attempting to run a finished behavior", bindex, true);
			header->disallowed = action_selection_nonce;
			layer--;
			continue;
		}

		if (PRIMITIVE_HEADER(behavior))
		{
			profile_enter(profile_section_ai_action_selection_performance);
			Primitive_behavior *pbehavior = (Primitive_behavior *)behavior;
			bool success = pbehavior->perform(actor_index, bstate);
			if (success)
			{
				finished = true;
			}
			else
			{
				pbehavior->disallowed = action_selection_nonce;
				behavior_log_enter("WARNING: Could not perform", bindex, true);
				bstate->status = _behavior_status_failed;
				layer--;
			}
			profile_exit(profile_section_ai_action_selection_performance);
		}
		else
		{
			match_assert(THIS_FILE, 766, MUTEX_HEADER(header));
			Mutex_group *mutex = (Mutex_group *)behavior;
			csmemset(&new_state, 0, sizeof(new_state));

			profile_enter(profile_section_ai_action_selection_decision);
			short child = mutex->decide(actor_index, layer, &new_state);
			profile_exit(profile_section_ai_action_selection_decision);

			if (child == k_behavior_return_none)
			{
				behavior_log_enter("WARNING: Mutex group could not decide on a child", bindex, true);
				behavior->disallowed = action_selection_nonce;
				layer--;
			}
			else
			{
				Behavior_header *behavior_child;
				long child_index;
				if (child == k_behavior_return_continue)
				{
					behavior_log_enter("Continuing child", NONE, false);
					child_index = actor->state.behavior_states[layer + 1].behavior_index;
					behavior_child = global_behavior_list[child_index];
				}
				else
				{
					match_assert(THIS_FILE, 803, action_valid(child));
					behavior_log_enter("Chose child", child, false);
					behavior_child = global_behavior_list[child];
					child_index = child;
				}

				if (!(behavior_allowed(behavior_child) && behavior_in_style(child_index)))
				{
					behavior_log_enter(csprintf(temporary, "ERROR: Mutex %s chose a disallowed child", behavior_names[bindex]), child, true);
					behavior->disallowed = action_selection_nonce;
					layer--;
				}
				else if (child == k_behavior_return_continue)
				{
					layer++;
				}
				else
				{
					match_assert(THIS_FILE, 823, action_valid(child));
					short new_layer = behavior_find_layer(actor, layer, child);
					bool success = behavior_change(actor_index, new_layer, child, &new_state);
					if (success)
					{
						behavior_log_enter("Successfully activated child", child, false);
						layer = new_layer;
					}
					else
					{
						behavior_child->disallowed = action_selection_nonce;
						behavior_log_enter("Could not activate child", child, true);
						behavior_state *parent_state = behavior_state_get(actor, layer);
						parent_state->selected_child = NONE;
					}
				}
			}
		}
	}
	while (!finished);

	actor_stimulus_clear(actor_index);
	mark_executing_behaviors(actor_index);

	profile_exit(profile_section_ai_general_action_selection);
}

short behavior_find_layer(actor_datum *actor, short cur_layer, short child)
{
	Behavior_header *header = global_behavior_list[child];
	match_assert(THIS_FILE, 871, !IMPULSE_HEADER(header));
	Behavior *behavior = (Behavior *)header;

	if (behavior->parent != NONE)
	{
		short parent_layer = NONE;
		for (short temp = cur_layer; temp >= 0; temp--)
		{
			if (actor->state.behavior_states[temp].behavior_index == behavior->parent)
			{
				parent_layer = temp;
				break;
			}
		}
		match_assert(THIS_FILE, 886, parent_layer >= 0);
		return parent_layer + 1;
	}
	else
	{
		return cur_layer + 1;
	}
}

bool behavior_change(long actor_index, short layer, short next, behavior_state *new_data)
{
	static profile_section profile_section_ai_action_selection_deactivate_behavior = { "ai_action_selection_deactivate_behavior", NONE, true };
	static profile_section profile_section_ai_action_selection_activate_behavior = { "ai_action_selection_activate_behavior", NONE, true };

	bool result;
	actor_datum *actor = actor_get(actor_index);
	Behavior_header *header = global_behavior_list[next];

	match_assert(THIS_FILE, 904, !IMPULSE_HEADER(header));
	Behavior *behavior = (Behavior *)header;

	if (new_data != NULL)
	{
		new_data->behavior_index = next;
	}

	if (behavior->activate != NULL)
	{
		profile_enter(profile_section_ai_action_selection_activate_behavior);
		result = behavior->activate(actor_index, new_data);
		profile_exit(profile_section_ai_action_selection_activate_behavior);
	}
	else
	{
		result = true;
	}

	if (result)
	{
		for (short c = actor->state.leaf_layer; c >= layer; c--)
		{
			Behavior *temp = (Behavior *)global_behavior_list[actor->state.behavior_states[c].behavior_index];
			if (temp->deactivate != NULL)
			{
				profile_enter(profile_section_ai_action_selection_deactivate_behavior);
				temp->deactivate(actor_index, behavior_state_get(actor, c));
				profile_exit(profile_section_ai_action_selection_deactivate_behavior);
			}
			actor->state.behavior_states[c].behavior_index = NONE;
			actor->state.behavior_states[c].status = _behavior_status_finished;
		}

		actor->state.leaf_layer = layer;
		behavior_state *new_state = behavior_state_get(actor, layer);
		if (new_data != NULL)
		{
			if (MUTEX_HEADER(header))
			{
				new_data->selected_child = NONE;
			}
			csmemcpy(new_state, new_data, sizeof(behavior_state));
		}
		else
		{
			new_state->behavior_index = next;
		}
		new_state->status = _behavior_status_executing;
	}

	return result;
}

Behavior_header::Behavior_header(short index, short type, long condition_flags)
{
	this->index = index;
	this->type = type;
	this->condition_flags = condition_flags;
	this->disallowed = -2;
}

Behavior_impulse::Behavior_impulse(short index, long condition_flags, short (*get_impulse)(long, behavior_state *)) :
	Behavior_header(index, _behavior_type_impulse, condition_flags)
{
	this->get_impulse = get_impulse;
}

Behavior::Behavior(
	short index,
	short type,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent) :
	Behavior_header(index, type, condition_flags)
{
	this->get_desire = get_desire;
	this->next = next;
	this->activate = activate;
	this->deactivate = deactivate;
	this->parent = parent;
}

Primitive_behavior::Primitive_behavior(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	bool (*perform)(long, behavior_state *),
	void (*update)(long, behavior_state *),
	void (*control)(long, behavior_state *)) :
	Behavior(index, _behavior_type_primitive, condition_flags, get_desire, next, activate, deactivate, parent)
{
	this->perform = perform;
	this->update = update;
	this->control = control;
}

Mutex_group::Mutex_group(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	short (*decide)(long, short, behavior_state *),
	short num_children,
	child_entry *children) :
	Behavior(index, _behavior_type_mutex, condition_flags, get_desire, next, activate, deactivate, parent)
{
	this->decide = decide;
	this->num_children = num_children;
	this->children = children;
}

void verify_behavior_hierarchy(void)
{
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		Behavior_header *header = global_behavior_list[c];
		match_assert(THIS_FILE, 1058, header->index == c);
	}
}

#ifdef DEBUG
void behavior_log_reset(void)
{
	current_log_entry = 0;
}

void behavior_log_enter(char *message, short index, bool is_error)
{
	if (current_log_entry >= k_max_behavior_log_entries)
	{
		match_vwarn(THIS_FILE, 1080, false, "AI WARNING: Ran out of behavior log space: this is almost certainly an action selection error");
	}
	strcpy(behavior_log[current_log_entry].message, message);
	behavior_log[current_log_entry].behavior_index = index;
	current_log_entry++;
}

void behavior_log_display(void)
{
	for (long c = 0; c < current_log_entry; c++)
	{
		if (behavior_log[c].behavior_index != NONE)
		{
			error(_error_silent, "%s: %s", behavior_log[c].message, behavior_names[behavior_log[c].behavior_index]);
		}
		else
		{
			error(_error_silent, "%s: <none>", behavior_log[c].message);
		}
	}
}
#endif

short behavior_index_by_name(char *name)
{
	short result = NONE;
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		if (csstricmp(behavior_names[c], name) == 0)
		{
			result = c;
			break;
		}
	}
	return result;
}
