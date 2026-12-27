#ifndef __HS_H__
#define __HS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs_function.h"
#include "hs/hs_globals_external.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES = 1024,

	MAXIMUM_NUMBER_OF_HS_THREADS = 320,
	MAXIMUM_NUMBER_OF_HS_GLOBALS = 3072,
	HS_THREAD_STACK_SIZE = 1024,

	HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT = 15
};

enum e_hs_type
{
	_hs_unparsed = 0,
	_hs_special_form,
	_hs_function_name,
	_hs_passthrough,

	FIRST_HS_TYPE,
	_hs_type_void = FIRST_HS_TYPE,
	_hs_type_boolean,
	_hs_type_real,
	_hs_type_short_integer,
	_hs_type_long_integer,
	_hs_type_string,
	_hs_type_script,
	_hs_type_string_id,
	_hs_type_unit_seat_mapping,
	_hs_type_trigger_volume,
	_hs_type_cutscene_flag,
	_hs_type_cutscene_camera_point,
	_hs_type_cutscene_title,
	_hs_type_cutscene_recording,
	_hs_type_device_group,
	_hs_type_ai,
	_hs_type_ai_command_list,
	_hs_type_ai_command_script,
	_hs_type_ai_behavior,
	_hs_type_ai_orders,
	_hs_type_starting_profile,
	_hs_type_conversation,
	_hs_type_structure_bsp,
	_hs_type_navpoint,
	_hs_type_point_ref,
	_hs_type_style,
	_hs_type_hud_message,
	_hs_type_object_list,

	FIRST_HS_TAG_REFERENCE_TYPE,
	_hs_type_sound = FIRST_HS_TAG_REFERENCE_TYPE,
	_hs_type_effect,
	_hs_type_damage,
	_hs_type_looping_sound,
	_hs_type_animation_graph,
	_hs_type_damage_effect,
	_hs_type_object_definition,
	_hs_type_bitmap,
	_hs_type_shader,
	_hs_type_render_model_definition,
	_hs_type_structure_bsp_definition,
	_hs_type_structure_lightmap_definition,
	NOT_LAST_HS_TAG_REFERENCE_TYPE,
	NUMBER_OF_HS_TAG_REFERENCE_TYPES = NOT_LAST_HS_TAG_REFERENCE_TYPE - FIRST_HS_TAG_REFERENCE_TYPE,
	LAST_HS_TAG_REFERENCE_TYPE = NOT_LAST_HS_TAG_REFERENCE_TYPE - 1,

	FIRST_HS_ENUM_TYPE = NOT_LAST_HS_TAG_REFERENCE_TYPE,
	_hs_type_enum_game_difficulty = FIRST_HS_ENUM_TYPE,
	_hs_type_enum_team,
	_hs_type_enum_actor_type,
	_hs_type_enum_hud_corner,
	_hs_type_enum_model_state,
	_hs_type_enum_network_event,
	NOT_LAST_HS_ENUM_TYPE,
	NUMBER_OF_HS_ENUM_TYPES = NOT_LAST_HS_ENUM_TYPE - FIRST_HS_ENUM_TYPE,
	LAST_HS_ENUM_TYPE = NOT_LAST_HS_ENUM_TYPE - 1,

	FIRST_HS_OBJECT_TYPE = NOT_LAST_HS_ENUM_TYPE,
	_hs_type_object = FIRST_HS_OBJECT_TYPE,
	_hs_type_unit,
	_hs_type_vehicle,
	_hs_type_weapon,
	_hs_type_device,
	_hs_type_scenery,
	FIRST_HS_OBJECT_NAME_TYPE,
	NUMBER_OF_HS_OBJECT_TYPES = FIRST_HS_OBJECT_NAME_TYPE - FIRST_HS_OBJECT_TYPE,
	LAST_HS_OBJECT_TYPE = FIRST_HS_OBJECT_NAME_TYPE - 1,

	_hs_type_object_name = FIRST_HS_OBJECT_NAME_TYPE,
	_hs_type_unit_name,
	_hs_type_vehicle_name,
	_hs_type_weapon_name,
	_hs_type_device_name,
	_hs_type_scenery_name,

	NUMBER_OF_HS_NODE_TYPES,
	LAST_HS_OBJECT_NAME_TYPE = NUMBER_OF_HS_NODE_TYPES - 1
};

enum e_hs_script_type
{
	_hs_script_startup = 0,
	_hs_script_dormant,
	_hs_script_continuous,
	_hs_script_static,
	_hs_script_stub,
	_hs_script_command_script,
	NUMBER_OF_HS_SCRIPT_TYPES
};

enum
{
	_hs_syntax_node_primitive_bit = 0,
	_hs_syntax_node_script_bit,
	_hs_syntax_node_variable_bit,
	_hs_syntax_node_permanent_bit,
	NUMBER_OF_HS_SYNTAX_NODE_FLAGS
};

enum
{
	_hs_function_flag_command_script_atom = 0,
	_hs_function_flag_internal,
	NUMBER_OF_HS_FUNCTION_FLAGS
};

enum
{
	_hs_token_type_form = 0,
	_hs_token_type_script_type,
	_hs_token_type_type,
	_hs_token_type_function,
	_hs_token_type_script,
	_hs_token_type_variable,
	_hs_token_type_ai,
	_hs_token_type_ai_command_list,
	_hs_token_type_ai_command_script,
	_hs_token_type_ai_behavior,
	_hs_token_type_starting_profile,
	_hs_token_type_conversation,
	_hs_token_type_object,
	_hs_token_type_trigger_volume,
	_hs_token_type_cutscene_flag,
	_hs_token_type_cutscene_camera_point,
	_hs_token_type_cutscene_title,
	_hs_token_type_cutscene_recording,
	_hs_token_type_navpoint,
	_hs_token_type_hud_message,
	NUMBER_OF_HS_TOKEN_TYPES
};

enum e_hs_thread_type
{
	_hs_thread_type_script = 0,
	_hs_thread_type_global_initialize,
	_hs_thread_type_runtime_evaluate,
	_hs_thread_type_runtime_internal_evaluate,
	_hs_thread_type_command_script,
	NUMBER_OF_HS_THREAD_TYPES
};

enum
{
	_hs_thread_in_function_call_bit = 0,
	_hs_thread_latent_sleep_bit,
	_hs_thread_display_expression_bit,
	NUMBER_OF_HS_THREAD_FLAGS
};

/* special values of hs_thread::sleep_until */
enum
{
	HS_SLEEP_FINISHED = NONE,
	HS_SLEEP_INDEFINITE = -2,
	HS_SLEEP_COMMAND_SCRIPT_ATOM = -3
};

/* ---------- macros */

#ifndef DEBUG
#define hs_function_get(function_index) (hs_function_table[function_index])
#define hs_global_external_get(global_index) (hs_external_globals[global_index])
#endif

#define hs_type_valid(type) ((type)>=FIRST_HS_TYPE && (type)<NUMBER_OF_HS_NODE_TYPES)
#define HS_TYPE_IS_NUMBER(type) ((type)>=_hs_type_real && (type)<=_hs_type_long_integer)
#define HS_TYPE_IS_TAG_REFERENCE(type) ((type)>=FIRST_HS_TAG_REFERENCE_TYPE && (type)<=LAST_HS_TAG_REFERENCE_TYPE)
#define HS_TYPE_IS_ENUM(type) ((type)>=FIRST_HS_ENUM_TYPE && (type)<=LAST_HS_ENUM_TYPE)
#define HS_TYPE_IS_OBJECT(type) ((type)>=FIRST_HS_OBJECT_TYPE && (type)<=LAST_HS_OBJECT_TYPE)
#define HS_TYPE_IS_OBJECT_NAME(type) ((type)>=FIRST_HS_OBJECT_NAME_TYPE && (type)<=LAST_HS_OBJECT_NAME_TYPE)

#define HS_FUNCTION_GET(function_index) hs_function_get(function_index)
#define HS_GLOBAL_EXTERNAL_GET(global_index) hs_global_external_get(global_index)
#define HS_GLOBAL_INTERNAL_GET(global_index) TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, hs_global_internal)

#define HS_GLOBAL_INDEX(designator) ((designator) & MASK(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))

/* ---------- types */

enum string_id;

struct hs_syntax_node
{
	short identifier;
	union
	{
		short script_index;
		short function_index;
		short constant_type;
	};
	short type;
	word flags;
	long next_node_index;
	long source_offset;
	unsigned long data;
};

struct hs_function_definition
{
	short return_type;
	char const *name;
	byte flags;
	bool (*parse)(short function_index, long expression_index);
	void (*evaluate)(short function_index, long thread_index, bool initialize);
	char const *documentation;
	char const *parameters;
	short formal_parameter_count;
	short formal_parameters[];
};

struct hs_enum_definition
{
	short count;
	char const **identifiers;
};

struct hs_global_internal
{
	char name[32];
	short type;
	word pad;
	long initialization_expression_index;
};

struct hs_global_external
{
	char const *name;
	e_hs_type type;
	void *pointer;
};

struct hs_stack_frame
{
	hs_stack_frame *parent;
	long expression_index;
	long *child_result;
	short size;
	byte data[];
};

struct hs_thread
{
	short identifier;
	byte type;
	byte flags;
	long script_index;
	long sleep_until;
	long latent_sleep_until;
	hs_stack_frame *stack;
	long result;
	byte stack_data[HS_THREAD_STACK_SIZE];
};

/* ---------- prototypes */

#ifdef TAG_BUILD
struct scenario;

bool hs_scenario_merge(struct scenario *master, struct scenario const *slave);
#endif
bool hs_compile_and_evaluate(char const *expression, bool interactive);
long hs_seconds_to_ticks(real seconds);
real hs_ticks_to_seconds(long hs_ticks);
bool hs_running_game_scripts(void);
short hs_tokens_enumerate(char const *substring, long type_flags, char const **results, short maximum_count);
short hs_find_script_by_name(char const *name);
void hs_initialize(void);
void hs_dispose(void);
void hs_initialize_for_new_map(void);
void hs_dispose_from_old_map(void);
void hs_update(void);
void hs_recompile(void);
void hs_node_gc(void);
short hs_global_get_type(short designator);
char const *hs_global_get_name(short designator);
short hs_find_global_by_name(char const *name);
short hs_find_function_by_name(char const *name, short num_arguments);
void hs_help(char const *function_name);
void hs_doc(void);
void resize_scenario_syntax_data(long count);

#ifdef DEBUG
hs_function_definition const *hs_function_get(short function_index);
hs_global_external *hs_global_external_get(short global_index);
#endif

/* ---------- globals */

extern s_data_array *g_hs_syntax_data;
extern char const *hs_type_names[NUMBER_OF_HS_NODE_TYPES];
extern char const *hs_script_type_names[NUMBER_OF_HS_SCRIPT_TYPES];
extern short const hs_type_sizes[NUMBER_OF_HS_NODE_TYPES];
extern short const hs_object_type_masks[NUMBER_OF_HS_OBJECT_TYPES];
extern long const hs_tag_reference_type_group_tags[NUMBER_OF_HS_TAG_REFERENCE_TYPES];
extern hs_enum_definition const hs_enum_table[NUMBER_OF_HS_ENUM_TYPES];
extern bool const _hs_type_boolean_default;
extern real const _hs_type_real_default;
extern short const _hs_type_short_integer_default;
extern long const _hs_type_long_integer_default;
extern short const _hs_type_script_default;
extern string_id const _hs_type_string_id_default;
extern long const _hs_type_unit_seat_mapping_default;
extern short const _hs_type_trigger_volume_default;
extern short const _hs_type_cutscene_flag_default;
extern short const _hs_type_cutscene_camera_point_default;
extern short const _hs_type_cutscene_title_default;
extern short const _hs_type_cutscene_recording_default;
extern long const _hs_type_device_group_default;
extern long const _hs_type_ai_default;
extern short const _hs_type_ai_command_list_default;
extern short const _hs_type_ai_command_script_default;
extern short const _hs_type_ai_behavior_default;
extern short const _hs_type_ai_orders_default;
extern short const _hs_type_starting_profile_default;
extern short const _hs_type_conversation_default;
extern short const _hs_type_structure_bsp_default;
extern short const _hs_type_navpoint_default;
extern long const _hs_type_point_ref_default;
extern long const _hs_type_style_default;
extern short const _hs_type_hud_message_default;
extern long const _hs_type_object_list_default;
extern long const _hs_type_sound_default;
extern long const _hs_type_looping_sound_default;
extern long const _hs_type_effect_default;
extern long const _hs_type_damage_default;
extern long const _hs_type_animation_graph_default;
extern long const _hs_type_damage_effect_default;
extern long const _hs_type_object_definition_default;
extern long const _hs_type_bitmap_default;
extern long const _hs_type_shader_default;
extern long const _hs_type_render_model_definition_default;
extern long const _hs_type_structure_bsp_definition_default;
extern long const _hs_type_structure_lightmap_definition_default;
extern short const _hs_type_enum_game_difficulty_default;
extern short const _hs_type_enum_team_default;
extern short const _hs_type_enum_actor_type_default;
extern short const _hs_type_enum_hud_corner_default;
extern short const _hs_type_enum_model_state_default;
extern short const _hs_type_enum_network_event_default;
extern short const _hs_type_object_name_default;
extern long const _hs_type_object_default;
extern long const _hs_type_unit_default;
extern long const _hs_type_vehicle_default;
extern long const _hs_type_weapon_default;
extern long const _hs_type_device_default;
extern long const _hs_type_scenery_default;
extern char const *_hs_type_string_default;

#endif // __HS_H__
