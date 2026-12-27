/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animations.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_action_system.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\cl_engine.cpp"

enum
{
	MAXIMUM_NUMBER_OF_COMMAND_SCRIPTS = 40,
	MAXIMUM_NUMBER_OF_JOINT_COMMAND_SCRIPTS = 10
};

enum
{
	_ai_atom_action_berserk = 0,
	_ai_atom_action_surprise_front,
	_ai_atom_action_surprise_back,
	_ai_atom_action_evade_left,
	_ai_atom_action_evade_right,
	_ai_atom_action_dive_forward,
	_ai_atom_action_dive_back,
	_ai_atom_action_dive_left,
	_ai_atom_action_dive_right,
	_ai_atom_action_vehicle_woohoo,
	_ai_atom_action_vehicle_scared,
	NUMBER_OF_AI_ATOM_ACTIONS
};

enum
{
	_ai_atom_grenade_modifier_toss = 0,
	_ai_atom_grenade_modifier_lob,
	_ai_atom_grenade_modifier_bounce,
	NUMBER_OF_AI_ATOM_GRENADE_MODIFIERS
};

enum
{
	_ai_atom_wait_modifier_alerted = 0,
	_ai_atom_wait_modifier_visible_enemy,
	_ai_atom_wait_modifier_told_to_advance,
	NUMBER_OF_AI_ATOM_WAIT_MODIFIERS
};

/* ---------- types */

struct ai_recording_reference_definition
{
	char recording_name[32];
	unsigned long unused[2];
};

/* ---------- prototypes */

static long command_script_new(long script_index, long thread_index);
static long joint_command_script_new(long script_index);
static short cs_advance_script(long actor_index, long cs_index);
static void cs_command_reset(cs_command *command);
static short cs_helper(long actor_index, short (*function)(long, long, obey_individual_simple_control *, long), long cs_index);
static short cs_engine_command_reset(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index);
static short cs_engine_command_start(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index);
static short cs_engine_command_execute(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index);
static short cs_engine_command_end(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index);
static bool cs_movement_perform(long actor_index, long cs_index);
static void cs_directmovement_update_facing(long actor_index, long unit_index, obey_individual_simple_control *simple_control);

/* ---------- globals */

char *g_atom_names[NUMBER_OF_AI_ATOMS] =
{
	"Pause",
	"Go to",
	"Go by",
	"Go to and face",
	"Move direction",
	"Grenade",
	"Vehicle",
	"Jump",
	"Targeted jump",
	"Recording",
	"Action",
	"Vocalize",
	"Wait",
	"Die",
	"Behavior",
	"Fly to",
	"Fly by",
	"Fly to and face",
	"Formation",
	"Switch",
	"Finished",
};

s_data_array *joint_command_script_data;
s_data_array *command_script_data;
command_script_globals cs_globals;

/* ---------- private variables */

static behavior_state *global_new_state_data;
static short *global_new_behavior;

/* ---------- code */

void cs_initialize(void)
{
	command_script_data = game_state_data_new("command scripts", MAXIMUM_NUMBER_OF_COMMAND_SCRIPTS, sizeof(command_script_datum));
	match_assert(THIS_FILE, 0x73, command_script_data);

	joint_command_script_data = game_state_data_new("joint command scripts", MAXIMUM_NUMBER_OF_JOINT_COMMAND_SCRIPTS, sizeof(joint_command_script_datum));
	match_assert(THIS_FILE, 0x76, joint_command_script_data);
}

void cs_initialize_for_new_map(void)
{
	data_make_valid(command_script_data);
	data_make_valid(joint_command_script_data);
}

void cs_create_for_new_map(void)
{
}

void cs_dispose(void)
{
}

void cs_dispose_from_old_map(void)
{
	data_make_invalid(command_script_data);
	data_make_invalid(joint_command_script_data);
}

long cs_attach_command_script(long actor_index, short script_index, long thread_index)
{
	actor_datum *actor = actor_get(actor_index);
	long current_cs_index = actor->commands.first_command_script_index;

	while (current_cs_index != NONE)
	{
		long old_cs_index = current_cs_index;
		command_script_datum *cs = command_script_get(old_cs_index);
		current_cs_index = cs->next_cs;
		if (cs->thread_index != NONE)
		{
			hs_thread_delete(cs->thread_index);
		}
		datum_delete(command_script_data, old_cs_index);
	}

	long cs_index = command_script_new(script_index, thread_index);
	actor->commands.first_command_script_index = cs_index;
	actor->commands.active_list = cs_index;
	if (cs_index != NONE)
	{
		cs_helper(actor_index, cs_engine_command_reset, cs_index);
	}

	return cs_index;
}

static long command_script_new(long script_index, long thread_index)
{
	long cs_index = datum_new(command_script_data);
	if (cs_index != NONE)
	{
		command_script_datum *cs = command_script_get(cs_index);
		cs->script_index = script_index;
		if (thread_index != NONE)
		{
			cs->thread_index = thread_index;
		}
		else
		{
			cs->thread_index = hs_runtime_command_script_begin((short)script_index);
		}
		cs->status = _cs_status_sleeping;
		cs->joint_cs_index = NONE;
		cs->next_cs = NONE;
		cs->shoot_at_target = false;
		cs->look_at_target = false;
		cs->aim_at_target = false;
		cs->crouch = false;
		cs->vehicle_speed_valid = false;
		cs->turn_urgency_valid = false;
		cs->ignore_obstacles = false;
		cs->abort_on_alert = false;
		cs->abort_on_damage = false;
		cs->enable_targeting = false;
		cs->enable_looking = false;
		cs->enable_moving = false;
		cs->forced_combat_status = 0;
		cs->style_index_valid = false;
		cs->action_pending = false;
		cs->action_animation_impulse = NONE;
		cs->action_communication_type = NONE;
		cs->grenade_throw_depress_trigger = false;
		cs->grenade_throw_started = false;
		cs->grenade_throw_trajectory_type = NONE;
		cs->movement_started = false;
	}
	else
	{
		error(_error_silent, "Warning: ran out of command-script datums!");
	}

	return cs_index;
}

long cs_attach_command_script(long actor_index, short script_index)
{
	return cs_attach_command_script(actor_index, script_index, NONE);
}

long cs_stack_command_script(long actor_index, short script_index, long thread_index)
{
	actor_datum *actor = actor_get(actor_index);
	long cs_index = command_script_new(script_index, thread_index);
	if (cs_index != NONE)
	{
		if (actor->commands.first_command_script_index != NONE)
		{
			command_script_datum *old_cs = command_script_get(actor->commands.first_command_script_index);
			if (old_cs->status == _cs_status_executing)
			{
				old_cs->status = _cs_status_interrupted;
			}
		}
		command_script_datum *cs = command_script_get(cs_index);
		cs->next_cs = actor->commands.first_command_script_index;
		actor->commands.first_command_script_index = cs_index;
		actor->commands.active_list = cs_index;
		cs_helper(actor_index, cs_engine_command_reset, cs_index);
	}

	return cs_index;
}

long cs_stack_command_script(long actor_index, short script_index)
{
	return cs_stack_command_script(actor_index, script_index, NONE);
}

long cs_queue_command_script(long actor_index, short script_index, long thread_index)
{
	actor_datum *actor = actor_get(actor_index);
	long cs_index = command_script_new(script_index, thread_index);
	if (cs_index != NONE)
	{
		long *link = &actor->commands.first_command_script_index;
		while (*link != NONE)
		{
			command_script_datum *cs = command_script_get(*link);
			link = &cs->next_cs;
		}
		*link = cs_index;
		if (actor->commands.first_command_script_index == cs_index)
		{
			actor->commands.active_list = cs_index;
		}
	}

	return cs_index;
}

long cs_queue_command_script(long actor_index, short script_index)
{
	return cs_queue_command_script(actor_index, script_index, NONE);
}

bool cs_attach_joint_command_script(short script_index, long *actor_indices, short actor_count)
{
	bool result = true;
	long joint_cs_index = joint_command_script_new(script_index);
	if (joint_cs_index != NONE)
	{
		bool first_member = true;
		joint_command_script_datum *joint_cs = joint_command_script_get(joint_cs_index);
		joint_cs->member_count = MIN(actor_count, MAXIMUM_JOINT_CS_MEMBERS);

		for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
		{
			long cs_index = cs_stack_command_script(actor_indices[member_index], script_index, joint_cs->thread_index);
			if (cs_index != NONE)
			{
				command_script_datum *cs = command_script_get(cs_index);
				cs->joint_cs_index = joint_cs_index;
				if (first_member)
				{
					first_member = false;
					joint_cs->active_member = member_index;
				}
				else
				{
					cs->waiting_for_joint = true;
				}
				joint_cs->members[member_index].actor_index = actor_indices[member_index];
				joint_cs->members[member_index].cs_index = cs_index;
			}
			else
			{
				actor_indices[member_index] = NONE;
			}
		}

		/* an original bug: active_member and the members start as 0, not NONE, so this is true even if no actor got the script */
		result = joint_cs->active_member != NONE;
	}
	else
	{
		result = false;
	}

	if (!result && joint_cs_index != NONE)
	{
		cs_remove_joint_command_script(joint_cs_index);
	}

	return result;
}

static long joint_command_script_new(long script_index)
{
	long joint_cs_index = datum_new(joint_command_script_data);
	if (joint_cs_index != NONE)
	{
		joint_command_script_datum *joint_cs = joint_command_script_get(joint_cs_index);
		joint_cs->member_count = 0;
		joint_cs->script_index = script_index;
		joint_cs->thread_index = hs_runtime_command_script_begin((short)script_index);
		if (joint_cs->thread_index == NONE)
		{
			datum_delete(joint_command_script_data, joint_cs_index);
			joint_cs_index = NONE;
		}
	}

	return joint_cs_index;
}

bool cs_transfer(long cs_index, short transfer_mode, long from_actor_index, long to_actor_index)
{
	long new_cs_index = NONE;
	command_script_datum *cs = command_script_get(cs_index);
	long thread_index = cs->thread_index;
	long joint_cs_index;
	bool result;
	command_script_datum *new_cs;

	switch (transfer_mode)
	{
	case _cs_transfer_replace:
		new_cs_index = cs_attach_command_script(to_actor_index, (short)cs->script_index, thread_index);
		break;
	case _cs_transfer_stack:
		new_cs_index = cs_stack_command_script(to_actor_index, (short)cs->script_index, thread_index);
		break;
	case _cs_transfer_queue:
		new_cs_index = cs_queue_command_script(to_actor_index, (short)cs->script_index, thread_index);
		break;
	}

	if (new_cs_index != NONE)
	{
		new_cs = command_script_get(new_cs_index);
		joint_cs_index = cs->joint_cs_index;
		if (joint_cs_index != NONE)
		{
			joint_command_script_datum *joint_cs = joint_command_script_get(joint_cs_index);
			for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
			{
				if (joint_cs->members[member_index].actor_index == from_actor_index)
				{
					joint_cs->members[member_index].actor_index = to_actor_index;
					joint_cs->members[member_index].cs_index = new_cs_index;
					break;
				}
			}
		}
		new_cs->status = _cs_status_sleeping;
		new_cs->waiting_for_joint = cs->waiting_for_joint;
		cs->joint_cs_index = NONE;
		cs->thread_index = NONE;
		cs->command.atom_type = _ai_atom_finished;
		result = true;
	}
	else
	{
		result = false;
	}

	return result;
}

bool cs_joint_switch(long joint_cs_index, short member_index)
{
	bool valid = true;
	joint_command_script_datum *joint_cs = joint_command_script_get(joint_cs_index);

	if (member_index < joint_cs->member_count)
	{
		long old_cs_index = joint_cs->members[joint_cs->active_member].cs_index;
		if (old_cs_index != NONE)
		{
			command_script_datum *old_cs = command_script_get(old_cs_index);
			old_cs->waiting_for_joint = true;
		}
		long new_cs_index = joint_cs->members[member_index].cs_index;
		if (new_cs_index != NONE)
		{
			command_script_datum *new_cs = command_script_get(new_cs_index);
			new_cs->waiting_for_joint = false;
			joint_cs->active_member = member_index;
		}
		else
		{
			valid = false;
			cs_remove_joint_command_script(joint_cs_index);
		}
	}
	else
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, joint_cs->script_index, hs_script);
		error(_error_silent, "CS WARNING: Invalid switch to member %i in command script %s", member_index, script->name);
	}

	return valid;
}

void cs_remove_joint_command_script(long joint_cs_index)
{
	joint_command_script_datum *joint_cs = joint_command_script_get(joint_cs_index);
	for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
	{
		if (joint_cs->members[member_index].actor_index != NONE)
		{
			long cs_index = joint_cs->members[member_index].cs_index;
			command_script_datum *cs = command_script_get(cs_index);
			cs->thread_index = NONE;
			cs->joint_cs_index = NONE;
			cs_remove_command_script(joint_cs->members[member_index].actor_index, cs_index);
		}
	}
	if (joint_cs->thread_index != NONE)
	{
		hs_thread_delete(joint_cs->thread_index);
	}
	datum_delete(joint_command_script_data, joint_cs_index);
}

void cs_remove_from_joint_cs(long joint_cs_index, long actor_index)
{
	joint_command_script_datum *joint_cs = joint_command_script_get(joint_cs_index);
	bool any_remaining = false;

	for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
	{
		if (joint_cs->members[member_index].actor_index == actor_index)
		{
			command_script_datum *cs = command_script_get(joint_cs->members[member_index].cs_index);
			cs->joint_cs_index = NONE;
			joint_cs->members[member_index].actor_index = NONE;
			joint_cs->members[member_index].cs_index = NONE;
		}
		else if (joint_cs->members[member_index].actor_index != NONE)
		{
			any_remaining = true;
		}
	}

	if (!any_remaining)
	{
		if (joint_cs->thread_index != NONE)
		{
			hs_thread_delete(joint_cs->thread_index);
		}
		datum_delete(joint_command_script_data, joint_cs_index);
	}
}

void cs_remove_command_script(long actor_index, long cs_index)
{
	command_script_datum *script = command_script_get(cs_index);

	if (script->joint_cs_index != NONE)
	{
		cs_remove_from_joint_cs(script->joint_cs_index, actor_index);
	}
	else if (script->thread_index != NONE)
	{
		hs_thread_delete(script->thread_index);
	}

	actor_datum *actor = actor_get(actor_index);
	long *next = &actor->commands.first_command_script_index;
	while (*next != NONE)
	{
		if (*next == cs_index)
		{
			*next = script->next_cs;
			break;
		}
		command_script_datum *cs = command_script_get(*next);
		next = &cs->next_cs;
	}

	datum_delete(command_script_data, cs_index);
}

void cs_remove_all(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long cs_index = actor->commands.first_command_script_index;
	while (cs_index != NONE)
	{
		command_script_datum *cs = command_script_get(cs_index);
		long next_cs_index = cs->next_cs;
		cs_remove_command_script(actor_index, cs_index);
		cs_index = next_cs_index;
	}
}

void cs_actor_update(long actor_index)
{
	static profile_section profile_section_ai_general_command_scripts = { "ai_general_command_scripts", NONE, true };

	profile_enter(profile_section_ai_general_command_scripts);
	actor_datum *actor = actor_get(actor_index);
	bool repeat = true;

	while (actor->commands.first_command_script_index != NONE && repeat)
	{
		repeat = false;
		long cs_index = actor->commands.first_command_script_index;
		command_script_datum *cs = command_script_get(cs_index);
		bool abort = false;

		if (cs->abort_on_alert)
		{
			abort = actor->state.combat_status >= _actor_combat_status_alert;
		}
		if (!abort && cs->abort_on_damage)
		{
			abort = actor->input.recent_body_damage > 0.0f || actor->input.recent_shield_damage > 0.0f;
		}
		if (abort)
		{
			cs->status = _cs_status_finished;
		}

		switch (cs->status)
		{
		case _cs_status_failed:
			cs_remove_command_script(actor_index, cs_index);
			actor->commands.active_list = NONE;
			cs_helper(actor_index, cs_engine_command_reset, cs_index);
			repeat = true;
			break;
		case _cs_status_finished:
			if (cs->joint_cs_index != NONE)
			{
				cs_remove_joint_command_script(cs->joint_cs_index);
			}
			else
			{
				cs_remove_command_script(actor_index, cs_index);
			}
			actor->commands.active_list = NONE;
			cs_helper(actor_index, cs_engine_command_reset, cs_index);
			repeat = true;
			break;
		case _cs_status_sleeping:
			{
				short advance_result = cs_advance_script(actor_index, cs_index);
				if (advance_result == _hs_command_script_atom)
				{
					short start_result = cs_helper(actor_index, cs_engine_command_start, cs_index);
					if (start_result == _cs_executing)
					{
						actor->commands.active_list = cs_index;
						break;
					}
					if (start_result == _cs_failed)
					{
						hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
						error(_error_silent, "CS WARNING: Command script atom %s:%s failed. Skipping ...", script->name, g_atom_names[cs->command.atom_type]);
						cs->status = _cs_status_sleeping;
						repeat = true;
					}
					else
					{
						cs->status = _cs_status_finished;
						repeat = true;
					}
				}
				else if (advance_result == _hs_command_script_finished || advance_result == _hs_command_script_none)
				{
					repeat = true;
				}
				else if (advance_result == _hs_command_script_running)
				{
					/* a waiting script stays on the actor until the next update */
				}

				actor->commands.active_list = NONE;
			}
			break;
		case _cs_status_executing:
		case _cs_status_interrupted:
			actor->commands.active_list = cs_index;
			break;
		}
	}

	if (actor->commands.first_command_script_index != NONE)
	{
		long cs_index = actor->commands.first_command_script_index;
		command_script_datum *cs = command_script_get(cs_index);
		if (!cs->enable_targeting)
		{
			actor_perception_set_target(actor_index, NONE);
		}
	}

	profile_exit(profile_section_ai_general_command_scripts);
}

static short cs_advance_script(long actor_index, long cs_index)
{
	command_script_datum *cs = command_script_get(cs_index);
	actor_datum *actor = actor_get(actor_index);
	short result;

	if (cs->thread_index != NONE)
	{
		if (!cs->waiting_for_joint)
		{
			global_script_context.current_actor_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index) | (_ai_index_actor << 30);
			global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index);
			cs_globals.actor_index = actor_index;
			cs_globals.cs_index = cs_index;
			cs_command_reset(&cs->command);
			result = hs_runtime_command_script_evaluate(cs->thread_index);

			if (cs->waiting_for_joint)
			{
				cs->status = _cs_status_sleeping;
				result = _hs_command_script_running;
			}
			else if (cs->command.atom_type == _ai_atom_switch)
			{
				return cs_advance_script(actor_index, cs_index);
			}
			else if (cs->command.atom_type == _ai_atom_finished)
			{
				cs->status = _cs_status_finished;
				result = _hs_command_script_finished;
			}
			else if (result == _hs_command_script_running)
			{
				cs->status = _cs_status_sleeping;
			}
			else if (result == _hs_command_script_finished)
			{
				cs->status = _cs_status_finished;
			}
			else if (result == _hs_command_script_atom)
			{
				cs->status = _cs_status_executing;
			}
		}
		else
		{
			cs->status = _cs_status_sleeping;
			result = _hs_command_script_running;
		}
	}
	else
	{
		cs->status = _cs_status_failed;
		result = _hs_command_script_none;
	}

	return result;
}

static void cs_command_reset(cs_command *command)
{
	command->atom_type = NONE;
	command->ref_index = NONE;
	command->ref_index2 = NONE;
}

short cs_actor_execute_command_script(long actor_index, long cs_index, short *new_behavior, behavior_state *new_state_data)
{
	static profile_section profile_section_ai_general_command_scripts_execution = { "ai_general_command_scripts_execution", NONE, true };

	command_script_datum *cs = command_script_get(cs_index);
	short result = _cs_executing;

	profile_enter(profile_section_ai_general_command_scripts_execution);
	global_new_behavior = new_behavior;
	global_new_state_data = new_state_data;

	while (true)
	{
		if (cs->status == _cs_status_executing)
		{
			result = cs_helper(actor_index, cs_engine_command_execute, cs_index);
			if (result == _cs_finished)
			{
				cs_helper(actor_index, cs_engine_command_end, cs_index);
				cs->status = _cs_status_sleeping;
			}
			else if (result == _cs_failed)
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: Command script atom %s:%s failed. Skipping ...", script->name, g_atom_names[cs->command.atom_type]);
				cs->status = _cs_status_sleeping;
			}
			else
			{
				break;
			}
		}
		else if (cs->status == _cs_status_interrupted)
		{
			result = cs_helper(actor_index, cs_engine_command_start, cs_index);
			match_assert(THIS_FILE, 0x3bf, result != _cs_finished);
			if (result == _cs_failed)
			{
				cs->status = _cs_status_sleeping;
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: Command script atom %s:%s failed. Skipping ...", script->name, g_atom_names[cs->command.atom_type]);
			}
			else
			{
				cs->status = _cs_status_executing;
			}
		}
		else if (cs->status == _cs_status_sleeping)
		{
			short advance_result = cs_advance_script(actor_index, cs_index);
			if (advance_result == _hs_command_script_running)
			{
				result = _cs_executing;
				break;
			}
			else if (advance_result == _hs_command_script_finished)
			{
				result = _cs_finished;
				break;
			}
			else if (advance_result == _hs_command_script_atom)
			{
				result = cs_helper(actor_index, cs_engine_command_start, cs_index);
				match_assert(THIS_FILE, 0x3e1, result != _cs_finished);
				if (result == _cs_failed)
				{
					cs->status = _cs_status_sleeping;
					hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
					error(_error_silent, "CS WARNING: Command script atom %s:%s failed. Skipping ...", script->name, g_atom_names[cs->command.atom_type]);
				}
			}
			else if (advance_result == _hs_command_script_none)
			{
				result = _cs_failed;
				break;
			}
		}
		else
		{
			if (cs->status == _cs_status_finished)
			{
				result = _cs_finished;
				break;
			}
			else
			{
				result = _cs_failed;
				break;
			}
		}
	}

	profile_exit(profile_section_ai_general_command_scripts_execution);
	return result;
}

void cs_actor_interrupt_command_script(long actor_index, long cs_index)
{
	command_script_datum *cs = command_script_get(cs_index);
	cs_helper(actor_index, cs_engine_command_end, cs_index);
	cs->status = _cs_status_interrupted;
}

static short cs_helper(long actor_index, short (*function)(long, long, obey_individual_simple_control *, long), long cs_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _cs_executing;

	if (actor->meta.swarm)
	{
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		for (short swarm_unit_index = 0; swarm_unit_index < swarm->unit_count; swarm_unit_index++)
		{
			swarm_component_datum *swarm_component = swarm_component_get(swarm->component_indices[swarm_unit_index]);
			short component_status = _cs_executing;
			if (TEST_BIT(swarm_component->flags, _swarm_component_obey_bit))
			{
				component_status = function(actor_index, swarm->unit_indices[swarm_unit_index], &swarm_component->obey, cs_index);
			}
			if (component_status < result)
			{
				result = component_status;
			}
		}
	}
	else
	{
		result = function(actor_index, actor->meta.unit_index, &actor->commands.simple_control, cs_index);
	}

	return result;
}

static short cs_engine_command_reset(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index)
{
	csmemset(control, 0, sizeof(obey_individual_simple_control));
	return _cs_finished;
}

static short cs_engine_command_start(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	command_script_datum *cs_data = command_script_get(cs_index);
	cs_command *parameters = &cs_data->command;

	switch (parameters->atom_type)
	{
	case _ai_atom_pause:
		control->pause_timer = (short)parameters->parameter1;
		success = true;
		break;
	case _ai_atom_fly_to_and_face:
		if (!valid_point_ref(parameters->ref_index2))
		{
			success = false;
			break;
		}
		// fall through
	case _ai_atom_fly_to:
	case _ai_atom_fly_by:
		if (valid_point_ref(parameters->ref_index))
		{
			success = cs_movement_perform(actor_index, cs_index);
			if (success)
			{
				cs_data->movement_started = true;
			}
			else if (cs_data->failsafe_pathfinding)
			{
				success = true;
				cs_data->movement_started = false;
			}
		}
		else
		{
			success = false;
			error(_error_silent, "AI WARNING: Invalid secondary point-reference in command script");
		}
		break;
	case _ai_atom_go_to_and_face:
		control->pause_timer = 0;
		// fall through
	case _ai_atom_go_by:
		if (!valid_point_ref(parameters->ref_index2))
		{
			success = false;
			error(_error_silent, "AI WARNING: Invalid secondary point-reference in command script");
			break;
		}
		// fall through
	case _ai_atom_go_to:
		if (valid_point_ref(parameters->ref_index))
		{
			success = cs_movement_perform(actor_index, cs_index);
			if (success)
			{
				cs_data->movement_started = true;
			}
			else if (cs_data->failsafe_pathfinding)
			{
				success = true;
				cs_data->movement_started = false;
			}
		}
		else
		{
			success = false;
			error(_error_silent, "AI WARNING: Invalid primary point reference in command script");
		}
		break;
	case _ai_atom_move_direction:
		if (object_index == actor->meta.unit_index)
		{
			control->directmovement.start_position = actor->input.position.body_position;
		}
		else
		{
			object_get_origin(object_index, &control->directmovement.start_position);
		}
		if (parameters->parameter2 >= 0.0f && parameters->parameter2 < 360.0f)
		{
			real angle = parameters->parameter2 * (_pi / 180.0f);
			vector3d_from_angle(&control->directmovement.vector, angle);
			success = true;
		}
		if (success)
		{
			if (parameters->atom_modifier >= _ai_atom_move_direction_modifier_forward && parameters->atom_modifier <= _ai_atom_move_direction_modifier_backward)
			{
				control->directmovement.facing = parameters->atom_modifier;
			}
			else
			{
				control->directmovement.facing = NONE;
			}
			if (object_index == actor->meta.unit_index)
			{
				actor_move_halt(actor_index);
			}
			SET_BIT(control->simple_control_flags, _obey_simple_directmovement_bit, true);
			SET_BIT(control->simple_control_flags, _obey_simple_directmovement_update_continuously_bit, false);
		}
		break;
	case _ai_atom_jump:
		if (object_index != actor->meta.unit_index || actor->input.vehicle_index == NONE)
		{
			bool moving_forward;
			SET_BIT(control->simple_control_flags, _obey_simple_jump_bit, true);
			SET_BIT(control->simple_control_flags, _obey_simple_jump_jumped_bit, false);
			SET_BIT(control->simple_control_flags, _obey_simple_jump_targeted_bit, false);
			if (object_index == actor->meta.unit_index)
			{
				moving_forward = actor->control.moving && actor->control.moving_facing_direction == _actor_facing_forward;
			}
			else
			{
				unit_datum *unit = unit_get(object_index);
				moving_forward = unit->object.parent_object_index == NONE && dot_product3d(&unit->object.translational_velocity, &unit->object.forward) > 2.0f / TICKS_PER_SECOND;
			}
			control->jump.delay_ticks = moving_forward ? 0 : TICKS_PER_SECOND / 3;
			control->pause_timer = 2 * TICKS_PER_SECOND;
			success = true;
		}
		break;
	case _ai_atom_targeted_jump:
		if (object_index != actor->meta.unit_index || actor->input.vehicle_index == NONE)
		{
			SET_BIT(control->simple_control_flags, _obey_simple_jump_bit, true);
			SET_BIT(control->simple_control_flags, _obey_simple_jump_jumped_bit, false);
			SET_BIT(control->simple_control_flags, _obey_simple_jump_targeted_bit, true);
			control->jump.delay_ticks = 0;
			control->jump.target_horizontal_vel = parameters->parameter1;
			control->jump.target_vertical_vel = parameters->parameter2;
			control->pause_timer = 2 * TICKS_PER_SECOND;
			success = true;
		}
		break;
	case _ai_atom_action:
		cs_data->action_pending = false;
		switch (parameters->atom_modifier)
		{
		case _ai_atom_action_berserk:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_berserk;
			cs_data->action_communication_type = _ai_communication_berserk;
			break;
		case _ai_atom_action_surprise_front:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_surprise_front;
			cs_data->action_communication_type = _ai_communication_surprise;
			break;
		case _ai_atom_action_surprise_back:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_surprise_back;
			cs_data->action_communication_type = _ai_communication_surprise;
			break;
		case _ai_atom_action_evade_left:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_evade_left;
			cs_data->action_communication_type = NONE;
			break;
		case _ai_atom_action_evade_right:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_evade_right;
			cs_data->action_communication_type = NONE;
			break;
		case _ai_atom_action_dive_forward:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_dive_front;
			cs_data->action_communication_type = _ai_communication_dive;
			break;
		case _ai_atom_action_dive_back:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_dive_back;
			cs_data->action_communication_type = _ai_communication_dive;
			break;
		case _ai_atom_action_dive_left:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_dive_left;
			cs_data->action_communication_type = _ai_communication_dive;
			break;
		case _ai_atom_action_dive_right:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = _string_id_dive_right;
			cs_data->action_communication_type = _ai_communication_dive;
			break;
		case _ai_atom_action_vehicle_woohoo:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = NONE;
			cs_data->action_communication_type = _ai_communication_vehicle_woohoo;
			break;
		case _ai_atom_action_vehicle_scared:
			cs_data->action_pending = true;
			cs_data->action_animation_impulse = NONE;
			cs_data->action_communication_type = _ai_communication_vehicle_scared;
			break;
		}
		success = cs_data->action_pending;
		break;
	case _ai_atom_grenade:
		{
			character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
			if (grenade_properties && valid_point_ref(parameters->ref_index))
			{
				cs_point *point = cs_point_get(parameters->ref_index);
				unit_add_grenade_type_to_inventory(actor->meta.unit_index, grenade_properties->grenade_type, 1);
				cs_data->grenade_throw_started = false;
				cs_data->grenade_throw_depress_trigger = false;
				cs_data->grenade_target = point->position;
				cs_data->grenade_throw_trajectory_type = _ai_atom_grenade_modifier_toss;
				if (parameters->atom_modifier >= 0 && parameters->atom_modifier < NUMBER_OF_AI_ATOM_GRENADE_MODIFIERS)
				{
					cs_data->grenade_throw_trajectory_type = parameters->atom_modifier;
				}
				control->pause_timer = 2 * TICKS_PER_SECOND;
				success = true;
			}
		}
		break;
	case _ai_atom_recording:
		if (parameters->ref_index >= 0 && parameters->ref_index < global_scenario_get()->ai_recording_references.count)
		{
			ai_recording_reference_definition *recording_reference = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_recording_references, parameters->ref_index, ai_recording_reference_definition);
			short recorded_animation_index = scenario_get_animation_by_name(global_scenario_get(), recording_reference->recording_name);
			if (recorded_animation_index != NONE)
			{
				success = recorded_animation_play(object_index, recorded_animation_index);
			}
		}
		break;
	case _ai_atom_wait:
		success = true;
		break;
	case _ai_atom_die:
		{
			unit_datum *unit = unit_get(object_index);
			if (parameters->atom_modifier == _ai_atom_die_modifier_silent)
			{
				SET_BIT(unit->object.damage_flags, _object_die_act_of_god_silent_bit, true);
			}
			else
			{
				SET_BIT(unit->object.damage_flags, _object_die_act_of_god_bit, true);
			}
			success = true;
		}
		break;
	case _ai_atom_vocalize:
		{
			short vocalization_type = parameters->atom_modifier;
			long sound_definition_index = NONE;
			short play_type = unit_test_speech(object_index, _unit_speech_scripted, true, true, NULL, &vocalization_type, &sound_definition_index);
			if (play_type > _unit_play_speech_none)
			{
				unit_speech_item speech;
				csmemset(&speech, 0, sizeof(speech));
				speech.vocalization_type = vocalization_type;
				speech.sound_definition_index = sound_definition_index;
				speech.priority = _unit_speech_scripted;
				ai_communication_packet_new(&speech.ai);
				unit_speak(object_index, play_type, &speech);
				success = true;
			}
		}
		break;
	case _ai_atom_vehicle:
	case _ai_atom_behavior:
	case _ai_atom_formation:
		success = true;
		break;
	}

	if (success)
	{
		return _cs_executing;
	}
	else
	{
		return _cs_failed;
	}
}

static short cs_engine_command_execute(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index)
{
	actor_datum *actor = actor_get(actor_index);
	command_script_datum *script = command_script_get(cs_index);
	cs_command *current_command = &script->command;
	bool finished = true;
	short result = _cs_executing;

	switch (current_command->atom_type)
	{
	case _ai_atom_pause:
		finished = !control->pause_timer;
		break;
	case _ai_atom_fly_to:
	case _ai_atom_fly_by:
	case _ai_atom_fly_to_and_face:
		actor->orders.move.destination.destination_tolerance = current_command->parameter1;
		// fall through
	case _ai_atom_go_to:
	case _ai_atom_go_by:
	case _ai_atom_go_to_and_face:
		if (!script->movement_started)
		{
			finished = false;
			if (actor->meta.timeslice)
			{
				bool started = cs_movement_perform(actor_index, cs_index);
				if (started)
				{
					script->movement_started = true;
				}
				else if (!script->failsafe_pathfinding)
				{
					finished = true;
				}
			}
		}
		else
		{
			finished = actor_path_at_destination(actor_index);
			if (finished && actor->control.path.destination_orders.desired_facing_valid && actor->input.vehicle_driver_type == _actor_vehicle_driver_none)
			{
				real facing_dot = 1.0f;
				match_assert_valid_real_normal3d(THIS_FILE, 0x5e4, &actor->control.path.destination_orders.desired_facing);
				real_vector2d desired_facing2d = *(real_vector2d *)&actor->control.path.destination_orders.desired_facing;
				if (normalize2d(&desired_facing2d) > 0.0f)
				{
					facing_dot = dot_product2d(&desired_facing2d, (real_vector2d *)&actor->input.facing_vector);
				}
				if (facing_dot < 0.984f)
				{
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_vector;
					actor->orders.look.aim_direction.vector = actor->control.path.destination_orders.desired_facing;
					finished = false;
				}
			}
			if (finished)
			{
				actor_move_halt(actor_index);
			}
		}
		break;
	case _ai_atom_move_direction:
		{
			real_point3d current_position;
			real_vector3d movement_vector;
			if (object_index == actor->meta.unit_index)
			{
				current_position = actor->input.position.body_position;
			}
			else
			{
				object_get_origin(object_index, &current_position);
			}
			vector_from_points3d(&control->directmovement.start_position, &current_position, &movement_vector);
			real distance = dot_product3d(&control->directmovement.vector, &movement_vector);
			finished = distance > current_command->parameter1;
		}
		break;
	case _ai_atom_jump:
	case _ai_atom_targeted_jump:
		if (!TEST_BIT(control->simple_control_flags, _obey_simple_jump_bit))
		{
			finished = true;
		}
		else
		{
			bool in_midair;
			if (object_index == actor->meta.unit_index)
			{
				in_midair = actor->input.in_midair;
			}
			else
			{
				in_midair = unit_flying_through_air(object_index);
			}
			if (TEST_BIT(control->simple_control_flags, _obey_simple_jump_jumped_bit) && in_midair)
			{
				control->pause_timer = 0;
			}
			finished = !control->pause_timer;
		}
		break;
	case _ai_atom_grenade:
		if (object_index != actor->meta.unit_index)
		{
			finished = true;
		}
		else
		{
			if (script->grenade_throw_started)
			{
				unit_datum *unit = unit_get(object_index);
				control->pause_timer = unit->unit.action_state.throw_state ? TICKS_PER_SECOND : 0;
			}
			else if (!unit_is_busy(object_index))
			{
				real_point3d grenade_target = script->grenade_target;
				if (actor_combat_plan_grenade_trajectory(actor_index, script->grenade_throw_trajectory_type, &grenade_target, NONE, NONE))
				{
					script->grenade_throw_depress_trigger = true;
				}
			}
			finished = !control->pause_timer;
		}
		break;
	case _ai_atom_recording:
		finished = !recorded_animation_controlling_unit(object_index);
		break;
	case _ai_atom_action:
		finished = !script->action_pending;
		break;
	case _ai_atom_wait:
		switch (current_command->atom_modifier)
		{
		case _ai_atom_wait_modifier_alerted:
			finished = actor->state.combat_status > _actor_combat_status_idle;
			break;
		case _ai_atom_wait_modifier_visible_enemy:
			finished = actor->state.combat_status >= _actor_combat_status_visible;
			break;
		case _ai_atom_wait_modifier_told_to_advance:
			if (TEST_BIT(control->metadata_flags, _obey_metadata_told_to_advance_bit))
			{
				SET_BIT(control->metadata_flags, _obey_metadata_told_to_advance_bit, false);
				SET_BIT(control->metadata_flags, _obey_metadata_waiting_for_advance_notification_bit, false);
				finished = true;
			}
			else
			{
				SET_BIT(control->metadata_flags, _obey_metadata_waiting_for_advance_notification_bit, true);
				finished = false;
			}
			break;
		default:
			finished = true;
			break;
		}
		break;
	case _ai_atom_vocalize:
		{
			unit_datum *unit = unit_get(object_index);
			finished = unit->unit.speech.current.priority != _unit_speech_scripted;
		}
		break;
	case _ai_atom_die:
		finished = true;
		break;
	case _ai_atom_vehicle:
		if (TEST_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit))
		{
			finished = true;
		}
		else if (object_index == actor->meta.unit_index)
		{
			behavior_vehicle_setup_impromptu(current_command->ref_index, 1000.0f, 1000.0f, &global_new_state_data->joint.vehicle);
			SET_BIT(global_new_state_data->joint.vehicle.flags, _vehicle_state_find_new_seat_bit, true);
			SET_BIT(global_new_state_data->joint.vehicle.flags, _vehicle_state_scripted_bit, true);
			SET_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit, true);
			finished = false;
			*global_new_behavior = _vehicle_behavior;
		}
		break;
	case _ai_atom_formation:
		if (TEST_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit))
		{
			finished = true;
		}
		else if (valid_point_ref(current_command->ref_index) && valid_point_ref(current_command->ref_index2))
		{
			behavior_formation_setup(actor_index, current_command->atom_modifier, current_command->integer_parameter1, current_command->ref_index, current_command->ref_index2, &global_new_state_data->joint.formation);
			SET_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit, true);
			*global_new_behavior = _formation_behavior;
			finished = false;
		}
		break;
	case _ai_atom_behavior:
		if (TEST_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit))
		{
			finished = true;
		}
		else
		{
			SET_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit, true);
			finished = false;
			*global_new_behavior = current_command->atom_modifier;
		}
		break;
	}

	if (finished)
	{
		result = _cs_finished;
	}
	else
	{
		if (control->pause_timer > 0)
		{
			control->pause_timer = control->pause_timer - 1;
		}
		if (TEST_BIT(control->simple_control_flags, _obey_simple_jump_bit) && control->jump.delay_ticks > 0)
		{
			control->jump.delay_ticks = control->jump.delay_ticks - 1;
		}
		if (TEST_BIT(control->simple_control_flags, _obey_simple_directmovement_bit) && TEST_BIT(control->simple_control_flags, _obey_simple_directmovement_update_continuously_bit))
		{
			cs_directmovement_update_facing(actor_index, object_index, control);
		}
		if (!actor->meta.swarm)
		{
			if (script->grenade_throw_depress_trigger)
			{
				actor->orders.combat.throw_grenade = true;
				script->grenade_throw_depress_trigger = false;
			}
			if (script->action_pending && !actor_move_animation_busy(actor_index))
			{
				if (script->action_animation_impulse != NONE)
				{
					real_vector2d alignment_vector = *(real_vector2d *)&actor->control.desired_facing_vector;
					normalize2d(&alignment_vector);
					unit_action_submit_impulse(actor->meta.unit_index, script->action_animation_impulse, &alignment_vector);
				}
				if (script->action_communication_type != NONE)
				{
					ai_communication_event(script->action_communication_type, actor->meta.unit_index, NONE, NONE, NONE, NULL);
				}
				script->action_pending = false;
			}
			if (TEST_BIT(control->simple_control_flags, _obey_simple_directmovement_bit))
			{
				actor->orders.move.override_movement_direction = true;
				actor->orders.move.override_movement_direction_vector = control->directmovement.vector;
				actor->orders.move.override_movement_facing = control->directmovement.facing;
			}
			if (TEST_BIT(control->simple_control_flags, _obey_simple_jump_bit))
			{
				bool move_forwards = false;
				if (TEST_BIT(control->simple_control_flags, _obey_simple_jump_jumped_bit))
				{
					move_forwards = control->jump.delay_ticks > 0;
				}
				else if (control->jump.delay_ticks == 0 && !actor->input.in_midair && !unit_is_busy(actor->meta.unit_index))
				{
					real_vector2d alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
					if (normalize2d(&alignment_vector) == 0.0f)
					{
						alignment_vector = *global_forward2d;
					}
					actor->orders.move.jump = true;
					actor->orders.move.jump_leap = 0.7f * control->jump.target_horizontal_vel > control->jump.target_vertical_vel;
					actor->orders.move.jump_targeted = TEST_BIT(control->simple_control_flags, _obey_simple_jump_targeted_bit);
					actor->orders.move.jump_alignment_vector = alignment_vector;
					actor->orders.move.jump_target_horizontal_vel = control->jump.target_horizontal_vel;
					actor->orders.move.jump_target_vertical_vel = control->jump.target_vertical_vel;
					SET_BIT(control->simple_control_flags, _obey_simple_jump_jumped_bit, true);
					if (!TEST_BIT(control->simple_control_flags, _obey_simple_jump_targeted_bit))
					{
						control->jump.delay_ticks = TICKS_PER_SECOND / 2;
					}
				}
				else
				{
					move_forwards = true;
				}
				if (move_forwards)
				{
					actor->orders.move.override_movement_direction = true;
					actor->orders.move.override_movement_direction_vector = actor->input.facing_vector;
					actor->orders.move.override_movement_facing = 0;
				}
			}
		}
	}

	return result;
}

static short cs_engine_command_end(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _cs_finished;
	command_script_datum *script = command_script_get(cs_index);
	cs_command *current_command = &script->command;

	switch (current_command->atom_type)
	{
	case _ai_atom_go_to:
	case _ai_atom_go_by:
	case _ai_atom_go_to_and_face:
	case _ai_atom_fly_to:
	case _ai_atom_fly_by:
	case _ai_atom_fly_to_and_face:
		if (object_index == actor->meta.unit_index)
		{
			actor_move_halt(actor_index);
		}
		break;
	case _ai_atom_move_direction:
		SET_BIT(control->simple_control_flags, _obey_simple_directmovement_bit, false);
		control->directmovement.facing = NONE;
		break;
	case _ai_atom_jump:
	case _ai_atom_targeted_jump:
		SET_BIT(control->simple_control_flags, _obey_simple_jump_bit, false);
		control->jump.delay_ticks = 0;
		break;
	case _ai_atom_vehicle:
	case _ai_atom_behavior:
	case _ai_atom_formation:
		SET_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit, false);
		break;
	}

	return result;
}

static bool cs_movement_perform(long actor_index, long cs_index)
{
	actor_datum *actor = actor_get(actor_index);
	command_script_datum *script = command_script_get(cs_index);
	cs_command *current_command = &script->command;
	bool result = true;

	match_assert(THIS_FILE, 0x785, valid_point_ref(current_command->ref_index));
	cs_point *point = cs_point_get(current_command->ref_index);
	bool keep_moving = current_command->atom_type == _ai_atom_go_by || current_command->atom_type == _ai_atom_fly_by;
	actor->orders.move.ignore_obstacles = script->ignore_obstacles;

	switch (current_command->atom_type)
	{
	case _ai_atom_fly_to:
	case _ai_atom_fly_by:
	case _ai_atom_fly_to_and_face:
		result = actor_fly_to_point(actor_index, &point->position, NONE, keep_moving);
		break;
	case _ai_atom_go_to:
	case _ai_atom_go_by:
	case _ai_atom_go_to_and_face:
		if (point->sector_index != NONE)
		{
			keep_moving |= current_command->parameter1 != 0.0f;
			result = actor_move_to_point(actor_index, &point->position, point->sector_index, NONE, keep_moving);
			if (result && keep_moving)
			{
				actor->control.path.destination_orders.scripted_goal_throttle = current_command->parameter1;
			}
		}
		else
		{
			error(_error_silent, "AI WARNING: destination has no sector_index");
			result = false;
		}
		break;
	}

	if (result)
	{
		if (current_command->atom_type == _ai_atom_fly_to_and_face || current_command->atom_type == _ai_atom_go_to_and_face)
		{
			match_assert(THIS_FILE, 0x7af, valid_point_ref(current_command->ref_index2));
			cs_point *facing_point = cs_point_get(current_command->ref_index2);
			vector_from_points3d(&point->position, &facing_point->position, &actor->control.path.destination_orders.desired_facing);
			if (normalize3d(&actor->control.path.destination_orders.desired_facing) != 0.0f)
			{
				actor->control.path.destination_orders.desired_facing_valid = true;
			}
		}
		else if (current_command->atom_type == _ai_atom_go_by)
		{
			match_assert(THIS_FILE, 0x7ba, valid_point_ref(current_command->ref_index2));
			cs_point *point2 = cs_point_get(current_command->ref_index2);
			vector_from_points3d(&point->position, &point2->position, &actor->control.path.destination_orders.desired_facing);
			if (normalize3d(&actor->control.path.destination_orders.desired_facing) != 0.0f)
			{
				actor->control.path.destination_orders.desired_facing_go_by = true;
			}
		}
	}

	return result;
}

static void cs_directmovement_update_facing(long actor_index, long unit_index, obey_individual_simple_control *simple_control)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d forward;

	if (unit_index == actor->meta.unit_index)
	{
		forward = actor->input.facing_vector;
	}
	else
	{
		unit_get_facing_vector(unit_index, &forward);
	}

	switch (simple_control->directmovement.facing)
	{
	case _actor_facing_forward:
		simple_control->directmovement.vector = forward;
		break;
	case _actor_facing_backward:
		negate_vector3d(&forward, &simple_control->directmovement.vector);
		break;
	case _actor_facing_left:
	case _actor_facing_right:
		{
			real_vector3d left;
			cross_product3d(global_up3d, &forward, &left);
			if (normalize3d(&left) == 0.0f)
			{
				unit_datum *unit = unit_get(unit_index);
				cross_product3d(&unit->object.up, &forward, &left);
				if (normalize3d(&left) == 0.0f)
				{
					left = *global_forward3d;
				}
			}
			if (simple_control->directmovement.facing == _actor_facing_left)
			{
				simple_control->directmovement.vector = left;
			}
			else
			{
				negate_vector3d(&left, &simple_control->directmovement.vector);
			}
		}
		break;
	}
}

void cs_apply_persistent_state(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->commands.first_command_script_index != NONE && !actor->meta.swarm)
	{
		command_script_datum *script = command_script_get(actor->commands.first_command_script_index);
		if (script->status == _cs_status_executing || script->status == _cs_status_sleeping)
		{
			if (script->shoot_at_target)
			{
				actor->orders.combat.shoot_at_target = true;
			}

			if (script->look_at_target)
			{
				bool look_success = false;
				switch (script->look_target.type)
				{
				case _cs_target_specification_object:
					actor->orders.look.look_type = _look_type_default;
					actor->orders.look.look_direction.type = _direction_specification_object;
					actor->orders.look.look_direction.object_index = script->look_target.index;
					actor->orders.look.idle_look_type = NONE;
					look_success = true;
					break;
				case _cs_target_specification_point:
					if (valid_point_ref(script->look_target.index))
					{
						cs_point *pref = cs_point_get(script->look_target.index);
						actor->orders.look.look_type = _look_type_default;
						actor->orders.look.look_direction.type = _direction_specification_point;
						actor->orders.look.look_direction.point = pref->position;
						actor->orders.look.idle_look_type = NONE;
						look_success = true;
					}
					break;
				}
				if (!look_success)
				{
					actor->orders.look.look_type = _look_type_default;
					actor->orders.look.look_direction.type = _direction_specification_vector;
					actor->orders.look.look_direction.vector = actor->input.facing_vector;
					actor->orders.look.idle_look_type = NONE;
				}
			}
			else if (script->status == _cs_status_sleeping && !script->enable_looking && !script->aim_at_target)
			{
				actor->orders.look.look_type = _look_type_default;
				actor->orders.look.look_direction.type = _direction_specification_vector;
				actor->orders.look.look_direction.vector = actor->input.facing_vector;
				actor->orders.look.idle_look_type = NONE;
			}

			if (script->aim_at_target)
			{
				bool aim_success = false;
				real_point3d aim_position;
				switch (script->aim_target.type)
				{
				case _cs_target_specification_object:
					{
						object_datum *object = (object_datum *)object_try_and_get_and_verify_type(script->aim_target.index, NONE);
						if (object)
						{
							actor->orders.look.aim_type = _aim_type_facing;
							actor->orders.look.aim_direction.type = _direction_specification_object;
							actor->orders.look.aim_direction.object_index = script->aim_target.index;
							if (TEST_MASK(FLAG(object->object.type), _object_mask_unit))
							{
								unit_get_head_position(script->aim_target.index, &aim_position);
							}
							else
							{
								object_get_origin(script->aim_target.index, &aim_position);
							}
							aim_success = true;
						}
					}
					break;
				case _cs_target_specification_point:
					if (valid_point_ref(script->aim_target.index))
					{
						cs_point *pref = cs_point_get(script->aim_target.index);
						actor->orders.look.aim_type = _aim_type_facing;
						actor->orders.look.aim_direction.type = _direction_specification_point;
						actor->orders.look.aim_direction.point = pref->position;
						aim_position = pref->position;
						aim_success = true;
					}
					break;
				}
				if (aim_success)
				{
					if (script->shoot_at_target)
					{
						actor->orders.combat.use_manual_target_point = true;
						actor->orders.combat.target_point = aim_position;
						actor->orders.combat.disregard_visibility = true;
						actor->orders.combat.override_firing_restrictions = true;
					}
				}
				else
				{
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_vector;
					actor->orders.look.aim_direction.vector = actor->input.facing_vector;
				}
				actor->orders.look.face_exactly = script->face_exactly;
			}
			else if (script->status == _cs_status_sleeping && !script->enable_looking)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_vector;
				actor->orders.look.aim_direction.vector = actor->input.facing_vector;
			}
			else if (script->enable_targeting)
			{
				if (script->shoot_at_target)
				{
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
				else
				{
					actor->orders.look.aim_type = _aim_type_default;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
			}

			actor->orders.move.ignore_obstacles = script->ignore_obstacles;
			if (script->status == _cs_status_sleeping && !script->enable_moving)
			{
				actor->orders.move.scripted_disallow_movement = true;
			}
			if (script->turn_urgency_valid)
			{
				actor->orders.move.scripted_turn_urgency = script->turn_urgency;
			}
			else
			{
				actor->orders.move.scripted_turn_urgency = 0.0f;
			}
			if (script->vehicle_speed_valid)
			{
				actor->control.path.destination_orders.scripted_speed = script->vehicle_speed;
			}
			else
			{
				actor->control.path.destination_orders.scripted_speed = 0.0f;
			}
			actor->orders.move.stationary_crouch = script->crouch;
			actor->orders.move.moving_crouch = script->crouch;
		}
	}
}

void cs_atom_string(long cs_index, char *buffer, short buffer_size)
{
	command_script_datum *cs = command_script_get(cs_index);
	cs_command *command = &cs->command;

	if (cs->command.atom_type >= 0 && cs->command.atom_type < NUMBER_OF_AI_ATOMS)
	{
		switch (cs->command.atom_type)
		{
		case _ai_atom_fly_by:
			if (valid_point_ref(command->ref_index))
			{
				cs_point_set *point_set = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index));
				cs_point *point = cs_point_get(command->ref_index);
				csnzprintf(buffer, buffer_size, "cs_fly_by %s/%s", point_set->name, point->name);
			}
			break;
		case _ai_atom_fly_to:
			if (valid_point_ref(command->ref_index))
			{
				cs_point_set *point_set = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index));
				cs_point *point = cs_point_get(command->ref_index);
				csnzprintf(buffer, buffer_size, "cs_fly_to %s/%s", point_set->name, point->name);
			}
			break;
		case _ai_atom_fly_to_and_face:
			if (valid_point_ref(command->ref_index) && valid_point_ref(command->ref_index2))
			{
				cs_point_set *pset1 = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index));
				cs_point *point1 = cs_point_get(command->ref_index);
				cs_point_set *pset2 = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index2));
				cs_point *point2 = cs_point_get(command->ref_index2);
				csnzprintf(buffer, buffer_size, "cs_fly_to_and_face %s/%s %s/%s", pset1->name, point1->name, pset2->name, point2->name);
			}
			break;
		case _ai_atom_go_to:
			if (valid_point_ref(command->ref_index))
			{
				cs_point_set *point_set = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index));
				cs_point *point = cs_point_get(command->ref_index);
				csnzprintf(buffer, buffer_size, "cs_go_to %s/%s", point_set->name, point->name);
			}
			break;
		case _ai_atom_go_by:
			if (valid_point_ref(command->ref_index) && valid_point_ref(command->ref_index2))
			{
				cs_point_set *pset1 = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index));
				cs_point *point1 = cs_point_get(command->ref_index);
				cs_point_set *pset2 = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index2));
				cs_point *point2 = cs_point_get(command->ref_index2);
				csnzprintf(buffer, buffer_size, "cs_go_by %s/%s %s/%s", pset1->name, point1->name, pset2->name, point2->name);
			}
			break;
		case _ai_atom_go_to_and_face:
			if (valid_point_ref(command->ref_index) && valid_point_ref(command->ref_index2))
			{
				cs_point_set *pset1 = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index));
				cs_point *point1 = cs_point_get(command->ref_index);
				cs_point_set *pset2 = cs_get_point_set(CS_POINT_REF_SET_INDEX(command->ref_index2));
				cs_point *point2 = cs_point_get(command->ref_index2);
				csnzprintf(buffer, buffer_size, "cs_go_to_and_face %s/%s %s/%s", pset1->name, point1->name, pset2->name, point2->name);
			}
			break;
		default:
			strncpy(buffer, g_atom_names[cs->command.atom_type], buffer_size);
			break;
		}
	}
	else
	{
		strcpy(buffer, "INVALID ATOM");
	}
}
