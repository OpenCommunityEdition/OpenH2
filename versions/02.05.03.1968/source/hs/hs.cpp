/* ---------- headers */

#include <stddef.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>

#include "cseries/cseries.h"
#include "ai/actor_types.h"
#include "ai/ai.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/behavior.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "cutscene/recorded_animation_definitions.h"
#include "game/game.h"
#include "game/game_allegiance.h"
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
#include "models/model_definitions.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\hs\\hs.cpp"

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

/* ---------- prototypes */

static void hs_compile_source_error(char const *file_name, char const *error_message, char const *error_source, char const *source);
static bool hs_compile_source(bool fail_on_error);

static void hs_tokens_enumerate_add_string(char const *string);
static void hs_enumerate_from_string_list(char const **strings, short start_index, short count);
static void hs_enumerate_scenario_data(short block_offset, short element_offset, long size);
static void hs_enumerate_block_data(tag_block *block, short element_offset, long size);
static void hs_enumerate_special_form_names(void);
static void hs_enumerate_script_type_names(void);
static void hs_enumerate_type_names(void);
static void hs_enumerate_function_names(void);
static void hs_enumerate_script_names(void);
static void hs_enumerate_variable_names(void);
static void hs_enumerate_ai_names(void);
static void hs_enumerate_ai_command_list_names(void);
static void hs_enumerate_ai_command_script_names(void);
static void hs_enumerate_ai_behavior_names(void);
static void hs_enumerate_starting_profile_names(void);
static void hs_enumerate_conversation_names(void);
static void hs_enumerate_object_names(void);
static void hs_enumerate_trigger_volume_names(void);
static void hs_enumerate_cutscene_flag_names(void);
static void hs_enumerate_cutscene_camera_point_names(void);
static void hs_enumerate_cutscene_title_names(void);
static void hs_enumerate_cutscene_recording_names(void);
static void hs_enumerate_navpoints(void);
static void hs_enumerate_hud_messages(void);
static bool alphabetize(long string1_address, long string2_address, void const *compare_data);
static void hs_get_function_parameters_string(short function_index, char *buffer);
static void hs_get_function_documentation_string(short function_index, char *buffer);

/* ---------- globals */

short const hs_object_type_masks[NUMBER_OF_HS_OBJECT_TYPES] =
{
	NONE,                                                      // _hs_type_object
	FLAG(_object_type_biped) | FLAG(_object_type_vehicle),     // _hs_type_unit
	FLAG(_object_type_vehicle),                                // _hs_type_vehicle
	FLAG(_object_type_weapon),                                 // _hs_type_weapon
	FLAG(_object_type_machine) | FLAG(_object_type_control) | FLAG(_object_type_light_fixture), // _hs_type_device
	FLAG(_object_type_scenery)                                 // _hs_type_scenery
};

long const hs_tag_reference_type_group_tags[NUMBER_OF_HS_TAG_REFERENCE_TYPES] =
{
	SOUND_DEFINITION_TAG,
	EFFECT_DEFINITION_TAG,
	DAMAGE_EFFECT_DEFINITION_TAG,
	LOOPING_SOUND_DEFINITION_TAG,
	MODEL_ANIMATION_GRAPH_TAG,
	ACTOR_VARIANT_DEFINITION_TAG,
	DAMAGE_EFFECT_DEFINITION_TAG,
	OBJECT_DEFINITION_TAG,
	BITMAP_GROUP_TAG
};

short const hs_type_sizes[NUMBER_OF_HS_NODE_TYPES] =
{
	0,                    // _hs_unparsed
	0,                    // _hs_special_form
	0,                    // _hs_function_name
	0,                    // _hs_passthrough
	0,                    // _hs_type_void
	sizeof(bool),         // _hs_type_boolean
	sizeof(real),         // _hs_type_real
	sizeof(short),        // _hs_type_short_integer
	sizeof(long),         // _hs_type_long_integer
	sizeof(char const *), // _hs_type_string
	sizeof(long),         // _hs_type_script
	sizeof(short),        // _hs_type_trigger_volume
	sizeof(short),        // _hs_type_cutscene_flag
	sizeof(short),        // _hs_type_cutscene_camera_point
	sizeof(short),        // _hs_type_cutscene_title
	sizeof(short),        // _hs_type_cutscene_recording
	sizeof(short),        // _hs_type_device_group
	sizeof(long),         // _hs_type_ai
	sizeof(short),        // _hs_type_ai_command_list
	sizeof(short),        // _hs_type_ai_command_script
	sizeof(short),        // _hs_type_ai_behavior
	sizeof(short),        // _hs_type_ai_orders
	sizeof(short),        // _hs_type_starting_profile
	sizeof(short),        // _hs_type_conversation
	sizeof(short),        // _hs_type_navpoint
	sizeof(long),         // _hs_type_point_ref
	sizeof(long),         // _hs_type_style
	sizeof(short),        // _hs_type_hud_message
	sizeof(long),         // _hs_type_object_list
	sizeof(long),         // _hs_type_sound
	sizeof(long),         // _hs_type_effect
	sizeof(long),         // _hs_type_damage
	sizeof(long),         // _hs_type_looping_sound
	sizeof(long),         // _hs_type_animation_graph
	sizeof(long),         // _hs_type_actor_variant
	sizeof(long),         // _hs_type_damage_effect
	sizeof(long),         // _hs_type_object_definition
	sizeof(long),         // _hs_type_bitmap
	sizeof(short),        // _hs_type_enum_game_difficulty
	sizeof(short),        // _hs_type_enum_team
	sizeof(short),        // _hs_type_enum_actor_type
	sizeof(short),        // _hs_type_enum_hud_corner
	sizeof(short),        // _hs_type_enum_model_state
	sizeof(long),         // _hs_type_object
	sizeof(long),         // _hs_type_unit
	sizeof(long),         // _hs_type_vehicle
	sizeof(long),         // _hs_type_weapon
	sizeof(long),         // _hs_type_device
	sizeof(long),         // _hs_type_scenery
	sizeof(short),        // _hs_type_object_name
	sizeof(short),        // _hs_type_unit_name
	sizeof(short),        // _hs_type_vehicle_name
	sizeof(short),        // _hs_type_weapon_name
	sizeof(short),        // _hs_type_device_name
	sizeof(short)         // _hs_type_scenery_name
};

bool const _hs_type_boolean_default = false;
real const _hs_type_real_default = 0.0f;
short const _hs_type_short_integer_default = 0;
long const _hs_type_long_integer_default = 0;
short const _hs_type_script_default = NONE;
short const _hs_type_trigger_volume_default = NONE;
short const _hs_type_cutscene_flag_default = NONE;
short const _hs_type_cutscene_camera_point_default = NONE;
short const _hs_type_cutscene_title_default = NONE;
short const _hs_type_cutscene_recording_default = NONE;
short const _hs_type_device_group_default = NONE;
long const _hs_type_ai_default = NONE;
short const _hs_type_ai_command_list_default = NONE;
short const _hs_type_ai_command_script_default = NONE;
short const _hs_type_ai_behavior_default = NONE;
short const _hs_type_ai_orders_default = NONE;
short const _hs_type_starting_profile_default = NONE;
short const _hs_type_conversation_default = NONE;
short const _hs_type_navpoint_default = NONE;
long const _hs_type_point_ref_default = NONE;
long const _hs_type_style_default = NONE;
short const _hs_type_hud_message_default = NONE;
long const _hs_type_object_list_default = NONE;
long const _hs_type_sound_default = NONE;
long const _hs_type_looping_sound_default = NONE;
long const _hs_type_effect_default = NONE;
long const _hs_type_damage_default = NONE;
long const _hs_type_animation_graph_default = NONE;
long const _hs_type_actor_variant_default = NONE;
long const _hs_type_damage_effect_default = NONE;
long const _hs_type_object_definition_default = NONE;
long const _hs_type_bitmap_default = NONE;
short const _hs_type_enum_game_difficulty_default = NONE;
short const _hs_type_enum_team_default = NONE;
short const _hs_type_enum_actor_type_default = NONE;
short const _hs_type_enum_hud_corner_default = NONE;
short const _hs_type_enum_model_state_default = NONE;
short const _hs_type_object_name_default = NONE;
long const _hs_type_object_default = NONE;
long const _hs_type_unit_default = NONE;
long const _hs_type_vehicle_default = NONE;
long const _hs_type_weapon_default = NONE;
long const _hs_type_device_default = NONE;
long const _hs_type_scenery_default = NONE;

hs_enum_definition const hs_enum_table[NUMBER_OF_HS_ENUM_TYPES] =
{
	{ k_campaign_difficulty_levels_count, global_campaign_difficulty_level_names }, // _hs_type_enum_game_difficulty
	{ k_campaign_team_count, global_campaign_team_names },                          // _hs_type_enum_team
	{ NUMBER_OF_ACTOR_TYPES, global_actor_type_names },                                // _hs_type_enum_actor_type
	{ NUMBER_OF_HUD_ANCHORS, global_hud_anchor_names },                             // _hs_type_enum_hud_corner
	{ k_number_of_model_states, global_model_state_names }                          // _hs_type_enum_model_state
};

char const *hs_type_names[NUMBER_OF_HS_NODE_TYPES] =
{
	"unparsed",
	"special form",
	"function name",
	"passthrough",
	"void",
	"boolean",
	"real",
	"short",
	"long",
	"string",
	"script",
	"trigger_volume",
	"cutscene_flag",
	"cutscene_camera_point",
	"cutscene_title",
	"cutscene_recording",
	"device_group",
	"ai",
	"ai_command_list",
	"ai_command_script",
	"ai_behavior",
	"ai_orders",
	"starting_profile",
	"conversation",
	"navpoint",
	"point reference",
	"style",
	"hud_message",
	"object_list",
	"sound",
	"effect",
	"damage",
	"looping_sound",
	"animation_graph",
	"actor_variant",
	"damage_effect",
	"object_definition",
	"bitmap",
	"game_difficulty",
	"team",
	"actor_type",
	"hud_corner",
	"model_state",
	"object",
	"unit",
	"vehicle",
	"weapon",
	"device",
	"scenery",
	"object_name",
	"unit_name",
	"vehicle_name",
	"weapon_name",
	"device_name",
	"scenery_name"
};

char const *hs_script_type_names[NUMBER_OF_HS_SCRIPT_TYPES] =
{
	"startup",
	"dormant",
	"continuous",
	"static",
	"stub",
	"command_script"
};

char const *_hs_type_string_default = "";

s_data_array *g_hs_syntax_data;

static void (*hs_token_enumerators[NUMBER_OF_HS_TOKEN_TYPES])(void) =
{
	hs_enumerate_special_form_names,          // _hs_token_type_form
	hs_enumerate_script_type_names,           // _hs_token_type_script_type
	hs_enumerate_type_names,                  // _hs_token_type_type
	hs_enumerate_function_names,              // _hs_token_type_function
	hs_enumerate_script_names,                // _hs_token_type_script
	hs_enumerate_variable_names,              // _hs_token_type_variable
	hs_enumerate_ai_names,                    // _hs_token_type_ai
	hs_enumerate_ai_command_list_names,       // _hs_token_type_ai_command_list
	hs_enumerate_ai_command_script_names,     // _hs_token_type_ai_command_script
	hs_enumerate_ai_behavior_names,           // _hs_token_type_ai_behavior
	hs_enumerate_starting_profile_names,      // _hs_token_type_starting_profile
	hs_enumerate_conversation_names,          // _hs_token_type_conversation
	hs_enumerate_object_names,                // _hs_token_type_object
	hs_enumerate_trigger_volume_names,        // _hs_token_type_trigger_volume
	hs_enumerate_cutscene_flag_names,         // _hs_token_type_cutscene_flag
	hs_enumerate_cutscene_camera_point_names, // _hs_token_type_cutscene_camera_point
	hs_enumerate_cutscene_title_names,        // _hs_token_type_cutscene_title
	hs_enumerate_cutscene_recording_names,    // _hs_token_type_cutscene_recording
	hs_enumerate_navpoints,                   // _hs_token_type_navpoint
	hs_enumerate_hud_messages                 // _hs_token_type_hud_message
};

static short enumeration_count;
static short enumeration_maximum_count;
static char const **enumeration_results;
static char const *enumeration_substring;
static bool recompile;

/* ---------- code */

void hs_initialize(void)
{
	match_vassert(THIS_FILE, 279, hs_object_type_masks[NUMBER_OF_HS_OBJECT_TYPES - 1], "you can't add an hs object type without defining its mask");
	match_vassert(THIS_FILE, 280, hs_type_names[NUMBER_OF_HS_NODE_TYPES - 1], "you can't add an hs type without defining its name.");

	g_hs_syntax_data = data_new_disconnected("script node", k_maximum_hs_syntax_nodes_per_scenario, sizeof(hs_syntax_node));
	object_lists_initialize();
	hs_runtime_initialize();
	hs_initialize_for_new_map();
}

bool hs_scenario_postprocess(bool hack)
{
	char const *error_message;
	char const *error_source;
	bool scenarios_merged;
	bool success = true;
	scenario *scenario = global_scenario_get();
	s_data_array *old_syntax_data = g_hs_syntax_data;

	if (scenario->hs_syntax_datums.count == 0)
	{
		resize_scenario_syntax_data(k_maximum_hs_syntax_nodes_free_space);
	}

	data_connect(g_hs_syntax_data, scenario->hs_syntax_datums.count, scenario->hs_syntax_datums.address);
	scenarios_merged = scenario->hs_scripts.count == 0 && scenario->hs_source_files.count > 0;

	if (scenarios_merged || !hs_compile_postprocess(&error_message, &error_source))
	{
		error_priority priority = _error_silent;

		if (scenarios_merged)
		{
			error(priority, "recompiling scripts after scenarios were merged.");
		}
		else if (!error_message)
		{
			error(priority, "an unspecified error occurred loading scripts");
		}
		else if (!error_source)
		{
			error(priority, "%s", error_message);
		}
		else
		{
			error(priority, "%s: %s", error_source, error_message);
		}

		success = false;
#ifdef TAG_BUILD
		if (hs_compile_source(hack) && hs_compile_postprocess(&error_message, &error_source))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "purging scripts due to an error");
			data_delete_all(g_hs_syntax_data);

			if (!tag_block_resize(&scenario->hs_globals, 0) ||
				!tag_block_resize(&scenario->hs_scripts, 0) ||
				!tag_data_resize(&global_scenario_get()->hs_string_constants, HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES))
			{
				error(_error_immediate, "couldn't reset scripts.");
			}
		}
#else
		match_vassert(THIS_FILE, 405, false, "scripts have an error and are not available");
#endif
	}
#ifdef TAG_BUILD
	else if (scenario->hs_string_constants.size<HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES)
	{
		success = tag_data_resize(&scenario->hs_string_constants, scenario->hs_string_constants.size + HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES);
	}
#endif

	if (scenario->hs_scripts.count)
	{
	}

	if (hack)
	{
		g_hs_syntax_data = old_syntax_data;
	}

	if (success)
	{
		success = ai_handle_script_verification();
	}

	return success;
}

#ifdef TAG_BUILD
bool hs_scenario_merge(scenario *master, scenario const *slave)
{
	short slave_source_file_index;
	bool success = true;

	for (slave_source_file_index = 0; slave_source_file_index < slave->hs_source_files.count; slave_source_file_index++)
	{
		short master_source_file_index;
		hs_source_file *slave_source_file = TAG_BLOCK_GET_ELEMENT(&slave->hs_source_files, slave_source_file_index, hs_source_file);

		for (master_source_file_index = 0; master_source_file_index < master->hs_source_files.count; master_source_file_index++)
		{
			if (!csstricmp(slave_source_file->name, TAG_BLOCK_GET_ELEMENT(&master->hs_source_files, master_source_file_index, hs_source_file)->name))
			{
				break;
			}
		}

		if (master_source_file_index == master->hs_source_files.count)
		{
			short new_source_file_index = tag_block_add_element(&master->hs_source_files);

			if (new_source_file_index != NONE)
			{
				hs_source_file *master_source_file = TAG_BLOCK_GET_ELEMENT(&master->hs_source_files, new_source_file_index, hs_source_file);

				strcpy(master_source_file->name, slave_source_file->name);

				if (tag_data_resize(&master_source_file->source, slave_source_file->source.size))
				{
					csmemcpy(master_source_file->source.address, slave_source_file->source.address, slave_source_file->source.size);
				}
				else
				{
					success = false;
				}
			}
			else
			{
				success = false;
			}
		}
	}

	hs_scenario_clean(master);

	return success;
}

bool hs_scenario_clean(scenario *scenario)
{
	tag_block_delete_all_elements(&scenario->hs_scripts);

	return true;
}
#endif

void hs_initialize_for_new_map(void)
{
	scenario *scenario = global_scenario_index != NONE ? global_scenario_get() : NULL;

	match_assert(THIS_FILE, 469, TEST_FLAG(g_hs_syntax_data->flags, _data_array_disconnected_bit));

	if (scenario)
	{
		hs_scenario_postprocess(false);
	}

	object_lists_initialize_for_new_map();
	hs_runtime_initialize_for_new_map();
}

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

void hs_reset_time(long previous_time)
{
	hs_runtime_reset_time(previous_time);
}

void hs_dispose(void)
{
	data_dispose(g_hs_syntax_data);
	hs_runtime_dispose();
	object_lists_dispose();
}

void hs_recompile(void)
{
	recompile = true;
}

void hs_update(void)
{
	static profile_section profile_section_hs_update = { "hs_update", NONE, true };

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_script);
	profile_enter(profile_section_hs_update);
	hs_runtime_update();
	profile_exit(profile_section_hs_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_script);
}

void hs_node_gc(void)
{
	for (long node_index = data_next_index(g_hs_syntax_data, NONE); node_index != NONE; node_index = data_next_index(g_hs_syntax_data, node_index))
	{
		if (!TEST_BIT(hs_syntax_get(node_index)->flags, _hs_syntax_node_permanent_bit))
		{
			datum_delete(g_hs_syntax_data, node_index);
		}
	}
}

#ifdef DEBUG
hs_function_definition const *hs_function_get(short function_index)
{
	match_assert(THIS_FILE, 564, function_index>=0 && function_index<hs_function_table_count);

	return hs_function_table[function_index];
}
#endif

short hs_find_script_by_name(char const *name)
{
	if (global_scenario_index != NONE)
	{
		short script_index;
		scenario *scenario = global_scenario_get();

		for (script_index = 0; script_index < scenario->hs_scripts.count; script_index++)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, hs_script);

			if (!strcmp(name, script->name))
			{
				return script_index;
			}
		}
	}

	return NONE;
}

short hs_find_tag_reference_by_index(long tag_index)
{
	if (global_scenario_index != NONE)
	{
		short reference_index;
		scenario *scenario = global_scenario_get();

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

#ifdef DEBUG
hs_global_external *hs_global_external_get(short global_index)
{
	match_assert(THIS_FILE, 618, global_index>=0 && global_index<hs_external_global_count);

	return hs_external_globals[global_index];
}
#endif

short hs_global_get_type(short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return hs_global_external_get(HS_GLOBAL_INDEX(designator))->type;
	}
	else
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, HS_GLOBAL_INDEX(designator), hs_global_internal)->type;
	}
}

char const *hs_global_get_name(short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return hs_global_external_get(HS_GLOBAL_INDEX(designator))->name;
	}
	else
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, HS_GLOBAL_INDEX(designator), hs_global_internal)->name;
	}
}

short hs_find_global_by_name(char const *name)
{
	short global_index;

	for (global_index = 0; global_index < hs_external_global_count; global_index++)
	{
		if (!csstricmp(name, hs_global_external_get(global_index)->name))
		{
			return HS_GLOBAL_INDEX(global_index) | FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT);
		}
	}

	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		for (global_index = 0; global_index < scenario->hs_globals.count; global_index++)
		{
			if (!csstricmp(name, TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, hs_global_internal)->name))
			{
				return HS_GLOBAL_INDEX(global_index);
			}
		}
	}

	return NONE;
}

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

static void hs_enumerate_special_form_names(void)
{
	hs_tokens_enumerate_add_string("script");
	hs_tokens_enumerate_add_string("global");
}

static void hs_tokens_enumerate_add_string(char const *string)
{
	match_assert(THIS_FILE, 720, enumeration_results);

	if (enumeration_count < enumeration_maximum_count && !csstrnicmp(string, enumeration_substring, strlen(enumeration_substring)))
	{
		enumeration_results[enumeration_count++] = string;
	}
}

static void hs_enumerate_script_type_names(void)
{
	hs_enumerate_from_string_list(hs_script_type_names, 0, NUMBER_OF_HS_SCRIPT_TYPES);
}

static void hs_enumerate_from_string_list(char const **strings, short start_index, short count)
{
	for (short index = start_index; index < count; index++)
	{
		hs_tokens_enumerate_add_string(strings[index]);
	}
}

static void hs_enumerate_type_names(void)
{
	hs_enumerate_from_string_list(hs_type_names, FIRST_HS_TYPE, NUMBER_OF_HS_NODE_TYPES);
}

static void hs_enumerate_function_names(void)
{
	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_tokens_enumerate_add_string(hs_function_get(function_index)->name);
	}
}

static void hs_enumerate_script_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, hs_scripts), offsetof(hs_script, name), sizeof(hs_script));
}

static void hs_enumerate_scenario_data(short block_offset, short element_offset, long size)
{
	if (global_scenario_index != NONE)
	{
		tag_block *block = (tag_block *)((byte *)global_scenario_get() + block_offset);

		hs_enumerate_block_data(block, element_offset, size);
	}
}

static void hs_enumerate_block_data(tag_block *block, short element_offset, long size)
{
	for (short block_index = 0; block_index < block->count; block_index++)
	{
		char *element = (char *)tag_block_get_element_with_size(block, block_index, size);

		hs_tokens_enumerate_add_string(element + element_offset);
	}
}

static void hs_enumerate_variable_names(void)
{
	for (short global_index = 0; global_index < hs_external_global_count; global_index++)
	{
		hs_tokens_enumerate_add_string(hs_global_external_get(global_index)->name);
	}

	hs_enumerate_scenario_data(offsetof(scenario, hs_globals), offsetof(hs_global_internal, name), sizeof(hs_global_internal));
}

static void hs_enumerate_ai_names(void)
{
}

static void hs_enumerate_ai_command_list_names(void)
{
}

static void hs_enumerate_ai_command_script_names(void)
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

static void hs_enumerate_ai_behavior_names(void)
{
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		hs_tokens_enumerate_add_string(behavior_names[c]);
	}
}

static void hs_enumerate_starting_profile_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, starting_profiles), offsetof(scenario_starting_profile, name), sizeof(scenario_starting_profile));
}

static void hs_enumerate_conversation_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, ai_conversations), offsetof(ai_conversation, name), sizeof(ai_conversation));
}

static void hs_enumerate_object_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, object_names), offsetof(scenario_object_name, name), sizeof(scenario_object_name));
}

static void hs_enumerate_trigger_volume_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, trigger_volumes), offsetof(scenario_trigger_volume, name), sizeof(scenario_trigger_volume));
}

static void hs_enumerate_cutscene_flag_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, cutscene_flags), offsetof(scenario_cutscene_flag, name), sizeof(scenario_cutscene_flag));
}

static void hs_enumerate_cutscene_camera_point_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, cutscene_camera_points), offsetof(scenario_cutscene_camera_point, name), sizeof(scenario_cutscene_camera_point));
}

static void hs_enumerate_cutscene_title_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, cutscene_chapter_titles), offsetof(scenario_cutscene_title, name), sizeof(scenario_cutscene_title));
}

static void hs_enumerate_cutscene_recording_names(void)
{
	hs_enumerate_scenario_data(offsetof(scenario, recorded_animations), offsetof(recorded_animation_definition, name), sizeof(recorded_animation_definition));
}

static void hs_enumerate_navpoints(void)
{
	if (global_scenario_index != NONE && interface_get_tag_index(_interface_hud_globals) != NONE)
	{
		hud_globals_definition *hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));

		hs_enumerate_block_data(&hud_globals->waypoint.arrows, offsetof(hud_waypoint_arrow, name), sizeof(hud_waypoint_arrow));
	}
}

static void hs_enumerate_hud_messages(void)
{
	if (global_scenario_index != NONE)
	{
		long hud_messages_index = global_scenario_get()->hud_messages.index;

		if (hud_messages_index != NONE)
		{
			hud_state_messages *hud_messages = (hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, hud_messages_index);

			hs_enumerate_block_data(&hud_messages->messages, offsetof(hud_state_message_definition, name), sizeof(hud_state_message_definition));
		}
	}
}

short hs_tokens_enumerate(char const *substring, long type_flags, char const **results, short maximum_count)
{
	short type_index;

	match_assert(THIS_FILE, 1014, !enumeration_results);

	enumeration_count = 0;
	enumeration_maximum_count = maximum_count;
	enumeration_results = results;
	enumeration_substring = substring ? substring : "";

	for (type_index = 0; type_index < NUMBER_OF_HS_TOKEN_TYPES && type_index < LONG_BITS; type_index++)
	{
		match_assert(THIS_FILE, 1026, hs_token_enumerators[type_index]);

		if (TEST_BIT(type_flags, type_index))
		{
			hs_token_enumerators[type_index]();
		}
	}

	qsort_4byte(results, enumeration_count, alphabetize, NULL);
	enumeration_results = NULL;

	return enumeration_count;
}

static bool alphabetize(long string1_address, long string2_address, void const *compare_data)
{
	char const *string1 = (char const *)string1_address;
	char const *string2 = (char const *)string2_address;
	bool result = csstricmp(string1, string2) > 0;

	return result;
}

#ifdef TAG_BUILD

bool hs_initialize_source_file(hs_source_file *source_file, file_reference *file)
{
	bool success = false;

	if (file_exists(file))
	{
		unsigned long source_bytes;
		void *source = file_read_into_memory(file, &source_bytes);

		if (source)
		{
			if (tag_data_resize(&source_file->source, source_bytes + 1))
			{
				char name[256];
				char *destination = (char *)tag_data_get_pointer(&source_file->source, 0, source_bytes + 1);

				file_reference_get_name(file, FLAG(_name_filename_bit), name);
				csstrnzcpy(source_file->name, name, sizeof(source_file->name));
				csmemcpy(destination, source, source_bytes);
				destination[source_bytes] = '\0';
				success = true;
			}
			else
			{
				error(_error_silent, "maximum source file size exceeded.");
			}

			match_free(THIS_FILE, 1078, source);
		}
		else
		{
			error(_error_silent, "couldn't read source file into memory.");
		}
	}

	return success;
}

bool hs_rebuild_source_file(hs_source_file *source_file, file_reference const *directory)
{
	bool success = false;
	file_reference script_file;
	char script_file_name[256];

	file_reference_copy(&script_file, directory);
	strcpy(script_file_name, source_file->name);
	strcat(script_file_name, ".hsc");
	file_reference_set_name(&script_file, script_file_name);

	if (file_exists(&script_file))
	{
		unsigned long source_bytes;
		void *source = file_read_into_memory(&script_file, &source_bytes);

		if (source)
		{
			if (tag_data_resize(&source_file->source, source_bytes + 1))
			{
				char *destination = (char *)tag_data_get_pointer(&source_file->source, 0, source_bytes + 1);

				csmemcpy(destination, source, source_bytes);
				destination[source_bytes] = '\0';
				success = true;
			}
			else
			{
				error(_error_silent, "maximum source file size exceeded.");
			}

			match_free(THIS_FILE, 1124, source);
		}
		else
		{
			error(_error_silent, "couldn't read source file into memory.");
		}
	}

	return success;
}

#endif

void hs_help(char const *function_name)
{
	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		if (!csstricmp(hs_function_table[function_index]->name, function_name))
		{
			char printbuffer[2048];

			hs_get_function_parameters_string((short)function_index, printbuffer);
			console_printf(printbuffer);
			hs_get_function_documentation_string((short)function_index, printbuffer);
			console_printf(printbuffer);
		}
	}
}

void hs_doc(void)
{
	FILE *file = fopen("hs_doc.txt", "w");

	if (file)
	{
		for (long function_index = 0; function_index < hs_function_table_count; function_index++)
		{
			char printbuffer[2048];

			hs_get_function_parameters_string((short)function_index, printbuffer);
			fprintf(file, "%s\r\n", printbuffer);
			hs_get_function_documentation_string((short)function_index, printbuffer);
			fprintf(file, "%s\r\n\r\n", printbuffer);
		}

		fclose(file);
	}
}

static void hs_get_function_parameters_string(short function_index, char *buffer)
{
	hs_function_definition const *function = hs_function_get(function_index);

	sprintf(buffer, "(%s", function->name);

	if (function->parameters)
	{
		sprintf(buffer + strlen(buffer), " %s", function->parameters);
	}
	else
	{
		for (short parameter_index = 0; parameter_index < function->formal_parameter_count; parameter_index++)
		{
			strcat(buffer, " <");
			strcat(buffer, hs_type_names[function->formal_parameters[parameter_index]]);
			strcat(buffer, ">");
		}
	}

	strcat(buffer, ")");
}

static void hs_get_function_documentation_string(short function_index, char *buffer)
{
	hs_function_definition const *function = hs_function_get(function_index);

	strcpy(buffer, function->documentation);
}

bool hs_compile_and_evaluate(char const *expression, bool interactive)
{
	char expressionbuf[HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES];
	bool success = false;
	bool empty;
	char *source;
	long expression_index;

	global_random_seed_allow_use();
	strncpy(expressionbuf, expression, sizeof(expressionbuf));
	expressionbuf[sizeof(expressionbuf) - 1] = '\0';
	source = strchr(expressionbuf, ';');

	if (source)
	{
		expressionbuf[0] = '\0';
	}

	empty = true;

	for (source = expressionbuf; *source; source++)
	{
		if (!isspace(*source))
		{
			empty = false;
			break;
		}
	}

	if (!empty)
	{
		char const *error_message;
		char const *error_source;
		char fakery_buffer[HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES];
		short fakery_type = _hs_fakery_none;
		hs_syntax_node temporary_nodes[MAXIMUM_TEMPORARY_HS_SYNTAX_NODES];
		bool use_temporary_syntax_data;

		hs_compile_initialize(false);

		use_temporary_syntax_data = false;
		use_temporary_syntax_data |= TEST_BIT(g_hs_syntax_data->flags, _data_array_disconnected_bit);

		if (use_temporary_syntax_data)
		{
			csmemset(temporary_nodes, 0, sizeof(temporary_nodes));
			data_connect(g_hs_syntax_data, NUMBEROF(temporary_nodes), temporary_nodes);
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
			sprintf(fakery_buffer, "(%s)", expressionbuf);
			expression = fakery_buffer;
			break;
		case _hs_fakery_set:
			sprintf(fakery_buffer, "(set %s)", expressionbuf);
			expression = fakery_buffer;
			break;
		case _hs_fakery_none:
			break;
		default:
			match_vassert(THIS_FILE, 1423, false, NULL);
		}

		expression_index = hs_compile_expression(strlen(expression), expression, &error_message, &error_source);

		if (expression_index != NONE)
		{
			success = true;
			hs_runtime_evaluate(expression_index, interactive);
		}
		else if (error_message)
		{
			hs_compile_source_error(NULL, error_message, error_source, expression);
		}

		if (g_hs_syntax_data->data == temporary_nodes)
		{
			data_disconnect(g_hs_syntax_data);
		}

		hs_compile_dispose();
	}

	if (recompile)
	{
		hs_hack();
		recompile = false;
	}

	global_random_seed_disallow_use();

	return success;
}

static void hs_compile_source_error(char const *file_name, char const *error_message, char const *error_source, char const *source)
{
	char *newline = NULL;

	if (error_source)
	{
		newline = strchr(error_source, '\n');

		if (newline)
		{
			*newline = '\0';
		}
		else
		{
			newline = (char *)error_source + strlen(error_source);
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

		error(_error_silent, "[%s line %d] %s: %s", file_name, line_number, error_message, error_source ? error_source : "");
	}
	else
	{
		error(_error_silent, "%s: %s", error_message, error_source ? error_source : "");
	}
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

void hs_hack(void)
{
	hs_compile_source(false);
	hs_dispose_from_old_map();
	hs_initialize_for_new_map();
	ai_handle_script_verification();
}

static bool hs_compile_source(bool fail_on_error)
{
	short source_index;
	scenario *scenario = global_scenario_get();
	bool success = true;

	hs_compile_initialize(true);

	for (source_index = 0; source_index < scenario->hs_source_files.count; source_index++)
	{
		char const *error_message;
		char const *error_source;
		hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&scenario->hs_source_files, source_index, hs_source_file);

		hs_compile(source_file->source.size, (char const *)tag_data_get_pointer(&source_file->source, 0, source_file->source.size), &error_message, &error_source);

		if (error_message)
		{
			hs_compile_source_error(source_file->name, error_message, error_source, (char const *)tag_data_get_pointer(&source_file->source, 0, source_file->source.size));

			if (fail_on_error)
			{
				success = false;
			}
		}
	}

	if (success)
	{
		console_printf("scripts successfully compiled.");
	}

	hs_compile_dispose();

	return success;
}

void resize_scenario_syntax_data(long count)
{
#ifdef TAG_BUILD
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		bool connected = !TEST_FLAG(g_hs_syntax_data->flags, _data_array_disconnected_bit);

		if (connected)
		{
			data_disconnect(g_hs_syntax_data);
		}

		tag_block_resize(&scenario->hs_syntax_datums, count);

		if (connected)
		{
			data_connect(g_hs_syntax_data, scenario->hs_syntax_datums.count, scenario->hs_syntax_datums.address);
		}
	}
#endif
}
