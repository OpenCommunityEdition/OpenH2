#ifndef __HS_RUNTIME_H__
#define __HS_RUNTIME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "scenario/scenario_constants.h"

/* ---------- constants */

/* what hs_runtime_command_script_evaluate returns; cs_advance_script also has none, without a thread */
enum
{
	_hs_command_script_finished = 0,
	_hs_command_script_atom,
	_hs_command_script_running,
	_hs_command_script_none
};

/* ---------- macros */

#ifndef DEBUG
#define hs_runtime_get_executing_thread_name() ""
#endif

/* ---------- forward declarations */

struct hs_syntax_node;
struct s_data_array;

/* ---------- types */

struct hs_debug_data_definition
{
	unsigned long activated_trigger_volumes[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO)];
	byte unknown20[0x4]; // 0x20
};

/* ---------- prototypes */

void hs_handle_deleted_object(long object_index);
void render_debug_scripting(void);
void render_debug_trigger_volumes(void);
long hs_runtime_evaluate(long expression_index, bool display_expression_result);
long hs_runtime_internal_evaluate(long expression_index);
long hs_runtime_command_script_begin(short script_index);
short hs_runtime_command_script_evaluate(long thread_index);
void hs_thread_delete(long thread_index);
bool hs_wake_by_name(char const *script_name);
void hs_runtime_initialize(void);
void hs_runtime_initialize_for_new_map(void);
void hs_runtime_dispose_from_old_map(void);
void hs_runtime_dispose(void);
void hs_runtime_reset_time(long previous_time);
void hs_runtime_update(void);
bool hs_runtime_initialized(void);
bool hs_runtime_safe_to_gc(void);
void hs_runtime_dirty(void);
bool hs_can_cast(short actual_type, short desired_type);
void hs_runtime_require_gc(void);
void hs_evaluate_begin(short function_index, long thread_index, bool initialize);
void hs_evaluate_begin_random(short function_index, long thread_index, bool initialize);
void hs_evaluate_if(short function_index, long thread_index, bool initialize);
void hs_evaluate_set(short function_index, long thread_index, bool initialize);
void hs_evaluate_logical(short function_index, long thread_index, bool initialize);
void hs_evaluate_arithmetic(short function_index, long thread_index, bool initialize);
void hs_evaluate_equality(short function_index, long thread_index, bool initialize);
void hs_evaluate_inequality(short function_index, long thread_index, bool initialize);
void hs_evaluate_sleep(short function_index, long thread_index, bool initialize);
void hs_evaluate_sleep_forever(short function_index, long thread_index, bool initialize);
void hs_evaluate_sleep_until(short function_index, long thread_index, bool initialize);
void hs_evaluate_wake(short function_index, long thread_index, bool initialize);
void hs_evaluate_inspect(short function_index, long thread_index, bool initialize);
void hs_evaluate_object_cast_up(short function_index, long thread_index, bool initialize);
long *hs_macro_function_evaluate(short function_index, long thread_index, bool initialize);
void hs_return(long thread_index, long value);

#ifdef DEBUG
char const *hs_runtime_get_executing_thread_name(void);
#endif

/* ---------- globals */

extern s_data_array *hs_thread_data;
#ifdef DEBUG
extern hs_debug_data_definition hs_debug_data;
#endif
extern bool debug_scripting;
extern bool debug_trigger_volumes;
extern bool g_run_game_scripts;

/* ---------- inline functions */

inline hs_syntax_node *hs_syntax_get(long index)
{
	hs_syntax_node *result = DATUM_GET(g_hs_syntax_data, index, hs_syntax_node);
	return result;
}

#endif // __HS_RUNTIME_H__
