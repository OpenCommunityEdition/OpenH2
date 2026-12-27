#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "ai/actor_types.h"
#include "ai/ai.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/behavior.h"
#include "ai/cl_engine.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "cutscene/recorded_animation_definitions.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_function.h"
#include "hs/hs_globals_external.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/object_lists.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "saved_games/game_state_reference.h"
#include "tag_files/tag_group_tags.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"

#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs.cpp"

enum
{
	MAXIMUM_TEMPORARY_HS_SYNTAX_NODES = 128
};

enum
{
	_hs_fakery_none = 0,
	_hs_fakery_parenthesize,
	_hs_fakery_set,
	NUMBER_OF_HS_FAKERY_TYPES
};

#ifndef DATA_ARRAY_GET_DATA
#define DATA_ARRAY_GET_DATA(data) ((data)->data_ofs ? (void *)((unsigned char *)(data) + (data)->data_ofs) : NULL)
#endif

extern bool string_is_not_empty(char const *s);

extern c_normal_allocation *g_normal_allocation;
extern void hs_disabled_evaluate(short function_index, long thread_index, bool initialize);
extern char *csstrnlwr(char *s, size_t size);
extern char *csstrnzcat(char *s1, char const *s2, size_t size);
extern char *csnzappendf(char *buffer, size_t size, char const *format, ...);
#undef memset
#undef csmemset
#define csmemset memset
extern "C" __declspec(dllimport) int __cdecl isspace(int c);
extern "C" int __cdecl sprintf(char *buffer, char const *format, ...);

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

void hs_tokens_enumerate_add_string(char const *string);
void hs_enumerate_from_string_list(char const **strings, short start_index, short count);
void hs_enumerate_block_data(tag_block *block, short element_offset, long size);
static void hs_enumerate_block_data_string_id(tag_block *block, short element_offset, long size);
static void hs_enumerate_scenario_data(short block_offset, short element_offset, long size);
static void hs_enumerate_scenario_data_string_id(short block_offset, short element_offset, long size);
void hs_enumerate_special_form_names(void);
void hs_enumerate_script_type_names(void);
void hs_enumerate_type_names(void);
void hs_enumerate_function_names(void);
void hs_enumerate_script_names(void);
void hs_enumerate_variable_names(void);
void hs_enumerate_ai_names(void);
static void hs_enumerate_ai_command_list_names(void);
void hs_enumerate_ai_command_script_names(void);
void hs_enumerate_ai_behavior_names(void);
void hs_enumerate_starting_profile_names(void);
void hs_enumerate_conversation_names(void);
void hs_enumerate_object_names(void);
void hs_enumerate_trigger_volume_names(void);
void hs_enumerate_cutscene_flag_names(void);
void hs_enumerate_cutscene_camera_point_names(void);
void hs_enumerate_cutscene_title_names(void);
void hs_enumerate_cutscene_recording_names(void);
void hs_enumerate_navpoints(void);
void hs_enumerate_hud_messages(void);
bool alphabetize(void const *string1_address, void const *string2_address, void const *compare_data);
void hs_compile_source_error(char const *file_name, char const *error_message, char const *error_source, char const *source);
void hs_rebuild_and_compile(char *error_buffer, long buffer_length);
static bool hs_compile_source(bool fail_on_error);
void hs_get_function_parameters_string(short function_index, char *buffer, long buffer_size);
static void hs_get_function_documentation_string(short function_index, char *buffer, long buffer_size);

static void (*hs_token_enumerators[NUMBER_OF_HS_TOKEN_TYPES])(void) =
{
	hs_enumerate_special_form_names,
	hs_enumerate_script_type_names,
	hs_enumerate_type_names,
	hs_enumerate_function_names,
	hs_enumerate_script_names,
	hs_enumerate_variable_names,
	hs_enumerate_ai_names,
	hs_enumerate_ai_command_list_names,
	hs_enumerate_ai_command_script_names,
	hs_enumerate_ai_behavior_names,
	hs_enumerate_starting_profile_names,
	hs_enumerate_conversation_names,
	hs_enumerate_object_names,
	hs_enumerate_trigger_volume_names,
	hs_enumerate_cutscene_flag_names,
	hs_enumerate_cutscene_camera_point_names,
	hs_enumerate_cutscene_title_names,
	hs_enumerate_cutscene_recording_names,
	hs_enumerate_navpoints,
	hs_enumerate_hud_messages
};

/* ---------- code */

void hs_dispose_from_old_map(void)
{
	hs_node_gc();

	if (!TEST_BIT(g_hs_syntax_data->flags, _data_array_disconnected_bit))
	{
		data_disconnect(g_hs_syntax_data);
	}

	hs_runtime_dispose_from_old_map();
	object_lists_dispose_from_old_map();
}

real hs_ticks_to_seconds(long hs_ticks)
{
	return (real)hs_ticks / 30.0f;
}

void hs_node_gc(void);

#ifdef DEBUG
hs_function_definition const *hs_function_get(short function_index)
{
	match_assert(THIS_FILE, 690, function_index>=0 && function_index<hs_function_table_count);

	return hs_function_table[function_index];
}
#endif

short hs_find_function_by_name(char const *name, short num_arguments)
{
	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_function_definition const *function_definition = hs_function_table[function_index];

		if (!csstricmp(function_definition->name, name) &&
			(TEST_BIT(function_definition->flags, _hs_function_flag_internal) || num_arguments == NONE || hs_function_table[function_index]->formal_parameter_count == num_arguments))
		{
			return (short)function_index;
		}
	}

	return NONE;
}

void hs_enumerate_special_form_names(void)
{
	hs_tokens_enumerate_add_string("script");
	hs_tokens_enumerate_add_string("global");
}

void hs_enumerate_script_type_names(void)
{
	hs_enumerate_from_string_list(hs_script_type_names, 0, NUMBER_OF_HS_SCRIPT_TYPES);
}

void hs_enumerate_type_names(void)
{
	hs_enumerate_from_string_list(hs_type_names, FIRST_HS_TYPE, NUMBER_OF_HS_NODE_TYPES);
}

void hs_enumerate_function_names(void)
{
	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_tokens_enumerate_add_string(hs_function_get(function_index)->name);
	}
}

static short enumeration_count;
static short enumeration_maximum_count;
static char const **enumeration_results;
static char const *enumeration_substring;
static bool recompile;
static char *g_error_output_buffer;
static long g_error_buffer_length;
bool hs_scenario_postprocess(bool hack);
short hs_find_script_by_name(char const *name);

void hs_initialize_for_new_map(void)
{
	scenario *scenario = global_scenario_index != NONE ? global_scenario_get() : NULL;

	match_assert(THIS_FILE, 538, TEST_BIT(g_hs_syntax_data->flags, _data_array_disconnected_bit));

	if (scenario)
	{
		hs_scenario_postprocess(false);
	}

	object_lists_initialize_for_new_map();
	hs_runtime_initialize_for_new_map();
}

void hs_recompile(void)
{
	recompile = true;
}

short hs_find_script_by_name(char const *name)
{
	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		short script_index;

		for (script_index = 0; script_index < scenario->hs_scripts.count; script_index++)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, hs_script);

			if (!csstricmp(name, script->name))
			{
				return script_index;
			}
		}
	}

	return NONE;
}

hs_global_external *hs_global_external_get(short global_index)
{
	match_assert(THIS_FILE, 744, global_index>=0 && global_index<k_hs_external_global_count);

	return hs_external_globals[global_index];
}

short hs_global_get_type(short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return match_assert_return(THIS_FILE, 755, HS_GLOBAL_EXTERNAL_GET(HS_GLOBAL_INDEX(designator)))->type;
	}
	else
	{
		return match_assert_return(THIS_FILE, 759, HS_GLOBAL_INTERNAL_GET(HS_GLOBAL_INDEX(designator)))->type;
	}
}

char const *hs_global_get_name(short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return match_assert_return(THIS_FILE, 769, HS_GLOBAL_EXTERNAL_GET(HS_GLOBAL_INDEX(designator)))->name;
	}
	else
	{
		return match_assert_return(THIS_FILE, 773, HS_GLOBAL_INTERNAL_GET(HS_GLOBAL_INDEX(designator)))->name;
	}
}

short hs_find_global_by_name(char const *name)
{
	short global_index;

	for (global_index = 0; global_index < k_hs_external_global_count; global_index++)
	{
		if (!csstricmp(name, match_assert_return(THIS_FILE, 784, HS_GLOBAL_EXTERNAL_GET(global_index))->name))
		{
			return HS_GLOBAL_INDEX(global_index) | FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT);
		}
	}

	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		for (global_index = 0; global_index < scenario->hs_globals.count; global_index++)
		{
			if (!csstricmp(name, match_assert_return(THIS_FILE, 793, HS_GLOBAL_INTERNAL_GET(global_index))->name))
			{
				return HS_GLOBAL_INDEX(global_index);
			}
		}
	}

	return NONE;
}

void hs_tokens_enumerate_add_string(char const *string)
{
	match_assert(THIS_FILE, 848, enumeration_results);

	if (enumeration_count < enumeration_maximum_count && !csstrnicmp(string, enumeration_substring, strlen(enumeration_substring)))
	{
		enumeration_results[enumeration_count++] = string;
	}
}

void hs_enumerate_from_string_list(char const **strings, short start_index, short count)
{
	for (short index = start_index; index < count; index++)
	{
		hs_tokens_enumerate_add_string(strings[index]);
	}
}

void hs_enumerate_ai_names(void)
{
#ifndef TAG_BUILD
	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		for (long squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, squad_definition)->name);
		}

		for (long squad_group_index = 0; squad_group_index < scenario->ai_squad_groups.count; squad_group_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_squad_groups, squad_group_index, squad_group_definition)->name);
		}

		for (long zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition)->name);
		}

		for (long order_index = 0; order_index < scenario->ai_orders.count; order_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_orders, order_index, orders_definition)->name);
		}

		if (scenario->cs_script_data.count > 0)
		{
			cs_script_data *sdata = cs_scenario_get_script_data(scenario);

			for (long cs_index = 0; cs_index < sdata->point_sets.count; cs_index++)
			{
				hs_tokens_enumerate_add_string(cs_get_point_set(cs_index)->name);
			}
		}
	}
#endif
}

void hs_enumerate_navpoints(void)
{
#ifndef TAG_BUILD
	if (global_scenario_index != NONE && interface_get_tag_index(_interface_hud_globals) != NONE)
	{
		hud_globals_definition *hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));

		match_assert(THIS_FILE, 1144, hud_globals);

		hs_enumerate_block_data(&hud_globals->waypoint.arrows, offsetof(hud_waypoint_arrow, name), sizeof(hud_waypoint_arrow));
	}
#endif
}

bool hs_evaluate_by_name(char const *script_name, bool interactive)
{
	bool success;
	short script_index = hs_find_script_by_name(script_name);

	if (script_index != NONE)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);

		hs_runtime_evaluate(script->root_expression_index, interactive);
		success = true;
	}
	else
	{
		success = false;
	}

	return success;
}

void hs_initialize(void)
{
	g_hs_syntax_data = data_new_disconnected("script node", 0xfc00, sizeof(hs_syntax_node), 0, THIS_FILE, 331, g_normal_allocation);
	object_lists_initialize();
	hs_runtime_initialize();
	hs_initialize_for_new_map();
}

void hs_dispose(void)
{
	data_dispose(g_hs_syntax_data, THIS_FILE, 586);
	hs_runtime_dispose();
	object_lists_dispose();
}

long hs_ticks_to_game_ticks(long hs_ticks)
{
	return game_seconds_to_ticks_round(hs_ticks_to_seconds(hs_ticks));
}

long hs_seconds_to_ticks(real seconds)
{
	real ticks = seconds * 30.0f;

	return (long)(ticks >= 0.0f ? ticks + 0.5f : ticks - 0.5f);
}

void hs_update(void)
{
	profile_enter(L"hs_update");
	hs_runtime_update();
	profile_exit();
}

struct s_hs_saved_stack_frame
{
	byte parent_reference[16];
	long expression_index;
};

inline s_hs_saved_stack_frame *hs_stack_frame_get(void const *reference)
{
	return static_cast<s_hs_saved_stack_frame *>(static_cast<s_game_state_reference const *>(reference)->get());
}

void hs_node_gc(void)
{
	if (hs_runtime_initialized())
	{
		for (long thread_index = data_next_index(hs_thread_data, NONE); thread_index != NONE; thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = DATUM_GET(hs_thread_data, thread_index, hs_thread);

			if (thread->type == _hs_thread_type_runtime_evaluate)
			{
				hs_thread_delete(thread_index);
			}
		}
	}

	for (long node_index = data_next_index(g_hs_syntax_data, NONE); node_index != NONE; node_index = data_next_index(g_hs_syntax_data, node_index))
	{
		if (!TEST_BIT(hs_syntax_get(node_index)->flags, _hs_syntax_node_permanent_bit))
		{
			datum_delete(g_hs_syntax_data, node_index);
		}
	}

	if (hs_runtime_initialized())
	{
		for (long thread_index = data_next_index(hs_thread_data, NONE); thread_index != NONE; thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = DATUM_GET(hs_thread_data, thread_index, hs_thread);

			if (!(hs_stack_frame_get(&thread->stack)))
			{
				match_display_assert(THIS_FILE, 674, false, "thread->stack", true);
			}

			if (hs_stack_frame_get(&thread->stack)->expression_index != NONE)
			{
				if (!(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)!=NULL))
				{
					match_display_assert(THIS_FILE, 677, false, "hs_syntax_get(thread->stack->expression_index)!=NULL", true);
				}
			}
		}
	}
}

short hs_find_tag_reference_by_index(long tag_index)
{
	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		short reference_index;

		for (reference_index = 0; reference_index < scenario->hs_references.count; reference_index++)
		{
			hs_tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->hs_references, reference_index, hs_tag_reference);

			if (reference->reference.index == tag_index)
			{
				return reference_index;
			}
		}
	}

	return NONE;
}

bool alphabetize(void const *string1_address, void const *string2_address, void const *compare_data)
{
	char const *string1 = *(char const * const *)string1_address;
	char const *string2 = *(char const * const *)string2_address;

	return csstricmp(string1, string2) > 0;
}

void hs_enumerate_block_data(tag_block *block, short element_offset, long size)
{
	for (short block_index = 0; block_index < block->count; block_index++)
	{
		char *element = (char *)tag_block_get_element_with_size(block, block_index, size);

		hs_tokens_enumerate_add_string(element + element_offset);
	}
}

static void hs_enumerate_block_data_string_id(tag_block *block, short element_offset, long size)
{
	for (short block_index = 0; block_index < block->count; block_index++)
	{
		char *element = (char *)tag_block_get_element_with_size(block, block_index, size);
		string_id name_id = *(string_id *)(element + element_offset);

		hs_tokens_enumerate_add_string(string_id_get_string_const(name_id));
	}
}

static void hs_enumerate_scenario_data(short block_offset, short element_offset, long size)
{
	if (global_scenario_index != NONE)
	{
		tag_block *block = (tag_block *)((unsigned char *)global_scenario_get() + block_offset);

		hs_enumerate_block_data(block, element_offset, size);
	}
}

static void hs_enumerate_scenario_data_string_id(short block_offset, short element_offset, long size)
{
	if (global_scenario_index != NONE)
	{
		tag_block *block = (tag_block *)((unsigned char *)global_scenario_get() + block_offset);

		hs_enumerate_block_data_string_id(block, element_offset, size);
	}
}

void hs_enumerate_script_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, hs_scripts), (short)offsetof(hs_script, name), sizeof(hs_script));
}

void hs_enumerate_variable_names(void)
{
	for (short global_index = 0; global_index < k_hs_external_global_count; global_index++)
	{
		hs_tokens_enumerate_add_string(hs_global_external_get(global_index)->name);
	}

	hs_enumerate_scenario_data((short)offsetof(scenario, hs_globals), (short)offsetof(hs_global_internal, name), sizeof(hs_global_internal));
}

static void hs_enumerate_ai_command_list_names(void)
{
}

void hs_enumerate_ai_command_script_names(void)
{
	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		for (short script_index = 0; script_index < scenario->hs_scripts.count; script_index++)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, hs_script);

			if (script->script_type == _hs_script_command_script)
			{
				hs_tokens_enumerate_add_string(script->name);
			}
		}
	}
}

void hs_enumerate_ai_behavior_names(void)
{
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		hs_tokens_enumerate_add_string(behavior_names[c]);
	}
}

void hs_enumerate_starting_profile_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, starting_profiles), (short)offsetof(scenario_starting_profile, name), sizeof(scenario_starting_profile));
}

void hs_enumerate_conversation_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, ai_conversations), (short)offsetof(ai_conversation, name), sizeof(ai_conversation));
}

void hs_enumerate_object_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, object_names), (short)offsetof(scenario_object_name, name), sizeof(scenario_object_name));
}

void hs_enumerate_trigger_volume_names(void)
{
	hs_enumerate_scenario_data_string_id((short)offsetof(scenario, trigger_volumes), (short)offsetof(scenario_trigger_volume, name), sizeof(scenario_trigger_volume));
}

void hs_enumerate_cutscene_flag_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, cutscene_flags), (short)offsetof(scenario_cutscene_flag, name), sizeof(scenario_cutscene_flag));
}

void hs_enumerate_cutscene_camera_point_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, cutscene_camera_points), (short)offsetof(scenario_cutscene_camera_point, name), sizeof(scenario_cutscene_camera_point));
}

void hs_enumerate_cutscene_title_names(void)
{
	hs_enumerate_scenario_data_string_id((short)offsetof(scenario, cutscene_chapter_titles), (short)offsetof(s_scenario_cutscene_title, name), sizeof(s_scenario_cutscene_title));
}

void hs_enumerate_cutscene_recording_names(void)
{
	hs_enumerate_scenario_data((short)offsetof(scenario, recorded_animations), (short)offsetof(recorded_animation_definition, name), sizeof(recorded_animation_definition));
}

void hs_enumerate_hud_messages(void)
{
	if (global_scenario_index != NONE)
	{
		long hud_messages_index = global_scenario_get()->hud_messages.index;

		if (hud_messages_index != NONE)
		{
			hud_state_messages *hud_messages = (hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, hud_messages_index);

			hs_enumerate_block_data(&hud_messages->messages, (short)offsetof(hud_state_message_definition, name), sizeof(hud_state_message_definition));
		}
	}
}

short hs_tokens_enumerate(char const *substring, long type_flags, char const **results, short maximum_count)
{
	short type_index;

	match_assert(THIS_FILE, 1204, !enumeration_results);

	enumeration_count = 0;
	enumeration_maximum_count = maximum_count;
	enumeration_results = results;
	enumeration_substring = substring ? substring : "";

	for (type_index = 0; type_index < NUMBER_OF_HS_TOKEN_TYPES && type_index < LONG_BITS; type_index++)
	{
		match_assert(THIS_FILE, 1216, hs_token_enumerators[type_index]);

		if (TEST_BIT(type_flags, type_index))
		{
			hs_token_enumerators[type_index]();
		}
	}

	qsort_elements(results, enumeration_count, sizeof(char const *), alphabetize, NULL);
	enumeration_results = NULL;

	return enumeration_count;
}

void hs_help(char const *function_name)
{
	bool found_function = false;
	bool found_global = false;
	size_t name_len = strlen_debug(function_name);

	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_function_definition const *function = hs_function_get((short)function_index);

		if (function->evaluate != hs_disabled_evaluate &&
			!csstrnicmp(function->name, function_name, name_len))
		{
			char printbuffer[2048];

			hs_get_function_parameters_string((short)function_index, printbuffer, sizeof(printbuffer));
			console_printf("%s", printbuffer);
			hs_get_function_documentation_string((short)function_index, printbuffer, sizeof(printbuffer));

			if (string_is_not_empty(printbuffer))
			{
				console_printf("; %s", printbuffer);
			}

			found_function = true;
		}
	}

	for (short global_index = 0; global_index < k_hs_external_global_count; global_index++)
	{
		hs_global_external *global = hs_global_external_get(global_index);

		if (global->pointer && !csstrnicmp(global->name, function_name, name_len))
		{
			if (!found_global && found_function)
			{
				console_printf("");
			}

			console_printf("(<%s> %s)", hs_type_names[global->type], global->name);
			found_global = true;
		}
	}

	if (!found_function && !found_global)
	{
		console_printf("I don't know any hs functions or globals named '%s'", function_name);
	}
}

void hs_doc(void)
{
	FILE *file = NULL;
	char printbuffer[2048];

	fopen_s(&file, "hs_doc.txt", "w");

	if (file)
	{
		fprintf(file, "; %s\n\n", "AVAILABLE FUNCTIONS:");

		for (long function_index = 0; function_index < hs_function_table_count; function_index++)
		{
			if (hs_function_get((short)function_index)->evaluate != hs_disabled_evaluate)
			{
				hs_get_function_parameters_string((short)function_index, printbuffer, sizeof(printbuffer));
				fprintf(file, "%s\n", printbuffer);
				hs_get_function_documentation_string((short)function_index, printbuffer, sizeof(printbuffer));

				if (string_is_not_empty(printbuffer))
				{
					fprintf(file, "; %s\n", printbuffer);
				}

				fprintf(file, "\n");
			}
		}

		fprintf(file, "; %s\n\n", "AVAILABLE EXTERNAL GLOBALS:");

		for (short global_index = 0; global_index < k_hs_external_global_count; global_index++)
		{
			hs_global_external *global = hs_global_external_get(global_index);

			if (global->pointer)
			{
				sprintf(printbuffer, "(<%s> %s)", hs_type_names[global->type], global->name);
				fprintf(file, "%s\n\n", printbuffer);
			}
		}

		fclose(file);
	}
}

bool hs_compile_and_evaluate(char const *expression, bool interactive)
{
	long expression_index;
	char expressionbuf[HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES];
	bool empty;
	bool success = false;
	char *source;

	random_seed_allow_use();
	csstrnzcpy(expressionbuf, expression, sizeof(expressionbuf));
	csstrnlwr(expressionbuf, sizeof(expressionbuf));
	source = strchr(expressionbuf, ';');

	if (source)
	{
		expressionbuf[0] = '\0';
	}

	empty = true;

	for (source = expressionbuf; *source; source++)
	{
		if (!isspace((unsigned char)*source))
		{
			empty = false;
			break;
		}
	}

	if (!empty)
	{
		char fakery_buffer[HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES];
		char const *error_message;
		char const *error_source;
		short fakery_type = _hs_fakery_none;
		hs_syntax_node temporary_syntax_data[MAXIMUM_TEMPORARY_HS_SYNTAX_NODES];
		bool use_temporary_syntax_data;

		if (g_hs_syntax_data && g_hs_syntax_data->valid && hs_runtime_safe_to_gc())
		{
			hs_node_gc();
		}

		hs_compile_initialize(false);
		match_assert(THIS_FILE, 1686, g_hs_syntax_data);

		use_temporary_syntax_data = false;
		use_temporary_syntax_data |= TEST_BIT(g_hs_syntax_data->flags, _data_array_disconnected_bit);

		if (use_temporary_syntax_data)
		{
			s_data_array *data = g_hs_syntax_data;

			csmemset(temporary_syntax_data, 0, sizeof(temporary_syntax_data));
			data_connect(data, NUMBEROF(temporary_syntax_data), temporary_syntax_data);
		}

		if (expressionbuf[0] != '(')
		{
			char *space = strchr(expressionbuf, ' ');

			if (space)
			{
				*space = '\0';
			}

			if (hs_find_global_by_name(expressionbuf) != NONE)
			{
				if (space)
				{
					fakery_type = _hs_fakery_set;
				}
			}
			else
			{
				fakery_type = _hs_fakery_parenthesize;
			}

			if (space)
			{
				*space = ' ';
			}
		}

		switch (fakery_type)
		{
		case _hs_fakery_parenthesize:
			csnzprintf(fakery_buffer, sizeof(fakery_buffer), "(%s)", expressionbuf);
			expression = fakery_buffer;
			break;
		case _hs_fakery_set:
			csnzprintf(fakery_buffer, sizeof(fakery_buffer), "(set %s)", expressionbuf);
			expression = fakery_buffer;
			break;
		case _hs_fakery_none:
			csstrnzcpy(fakery_buffer, expressionbuf, sizeof(fakery_buffer));
			expression = fakery_buffer;
			break;
		default:
			match_halt(THIS_FILE, 1738);
		}

		expression_index = hs_compile_expression((long)strlen_debug(expression), expression, &error_message, &error_source);

		if (expression_index != NONE)
		{
			success = true;
			hs_runtime_evaluate(expression_index, interactive);
		}
		else if (error_message)
		{
			hs_compile_source_error(NULL, error_message, error_source, expression);
		}

		if (DATA_ARRAY_GET_DATA(g_hs_syntax_data) == temporary_syntax_data)
		{
			data_disconnect(g_hs_syntax_data);
		}

		hs_compile_dispose();
	}

	if (recompile)
	{
		hs_rebuild_and_compile(NULL, 0);
		recompile = false;
	}

	random_seed_disallow_use();

	return success;
}

void hs_compile_source_error(char const *file_name, char const *error_message, char const *error_source, char const *source)
{
	char *newline = NULL;

	if (error_source)
	{
		newline = (char *)strchr(error_source, '\n');

		if (newline)
		{
			*newline = '\0';
		}
		else
		{
			newline = (char *)error_source + strlen_debug(error_source);
		}
	}

	if (file_name && newline)
	{
		short line_number;

		for (line_number = 1; newline > source; newline--)
		{
			if (*newline == '\n')
			{
				line_number++;
			}
		}

		error(_error_category_design, _error_log, "[%s line %d] %s: %s", file_name, line_number, error_message, error_source ? error_source : "");

		if (g_error_output_buffer)
		{
			csnzappendf(g_error_output_buffer, g_error_buffer_length, "[%s line %d] %s: %s\n", file_name, line_number, error_message, error_source ? error_source : "");
		}
	}
	else
	{
		error(_error_category_design, _error_log, "%s: %s", error_message, error_source ? error_source : "");

		if (g_error_output_buffer)
		{
			csnzappendf(g_error_output_buffer, g_error_buffer_length, "%s: %s\n", error_message, error_source ? error_source : "");
		}
	}
}

void hs_rebuild_and_compile(char *error_buffer, long buffer_length)
{
	hs_runtime_dirty();
	g_error_output_buffer = error_buffer;
	g_error_buffer_length = buffer_length;
	hs_compile_source(false);
	g_error_output_buffer = NULL;
	g_error_buffer_length = 0;
	hs_dispose_from_old_map();
	hs_initialize_for_new_map();
	ai_handle_script_verification(false);
}

static bool hs_compile_source(bool fail_on_error)
{
	scenario *scenario = global_scenario_get();
	short source_index;
	bool success = true;

	progress_new("compiling scripts");
	hs_compile_initialize(true);

	if (g_error_output_buffer)
	{
		csstrnzcpy(g_error_output_buffer, "", g_error_buffer_length);
	}

	for (source_index = 0; source_index < scenario->hs_source_files.count; source_index++)
	{
		hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&scenario->hs_source_files, source_index, hs_source_file);
		char const *error_message;
		char const *error_source;
		char *script_source = (char *)tag_data_get_pointer(&source_file->source, 0, source_file->source.size);

		if (script_source)
		{
			csstrnlwr(script_source, source_file->source.size);
			hs_compile(source_file->source.size, script_source, &error_message, &error_source);

			if (error_message)
			{
				success = false;
				hs_compile_source_error(source_file->name, error_message, error_source, (char const *)tag_data_get_pointer(&source_file->source, 0, source_file->source.size));
			}
		}
	}

	hs_runtime_require_gc();

	if (success)
	{
		console_printf("scripts successfully compiled.");
	}
	else
	{
		console_printf("script compile errors");
	}

	hs_compile_dispose();
	progress_done();

	return success;
}

void hs_get_function_parameters_string(short function_index, char *buffer, long buffer_size)
{
	hs_function_definition const *function = hs_function_get(function_index);

	csnzprintf(buffer, buffer_size, "(<%s> %s", hs_type_names[function->return_type], function->name);

	if (string_is_not_empty(function->parameters))
	{
		csnzappendf(buffer, buffer_size, " %s", function->parameters);
	}
	else
	{
		for (short parameter_index = 0; parameter_index < function->formal_parameter_count; parameter_index++)
		{
			csstrnzcat(buffer, " <", buffer_size);
			csstrnzcat(buffer, hs_type_names[function->formal_parameters[parameter_index]], buffer_size);
			csstrnzcat(buffer, ">", buffer_size);
		}
	}

	csstrnzcat(buffer, ")", buffer_size);
}

static void hs_get_function_documentation_string(short function_index, char *buffer, long buffer_size)
{
	hs_function_definition const *function = hs_function_get(function_index);

	if (string_is_not_empty(function->documentation))
	{
		csstrnzcpy(buffer, function->documentation, buffer_size);
	}
	else
	{
		buffer[0] = '\0';
	}
}

void resize_scenario_syntax_data(long count)
{
}
