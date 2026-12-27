/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_script.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#ifndef _XBOX
#include "editor/editor_stubs.h"
#endif
#include "game/game.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "hs/hs_globals_external.h"
#include "hs/hs_library_internal.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/object_lists.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\hs\\hs_runtime.cpp"
#define HS_LIBRARY_INTERNAL_RUNTIME_H "..\\..\\source\\hs\\hs_library_internal_runtime.h"

enum
{
	MAXIMUM_NUMBER_OF_DEBUG_STRINGS = 32,
	HS_GLOBAL_DATUM_SALT = 0xACED
};

/* ---------- macros */

#define match_script_assert(file, line, thread_index, expression, message) \
	match_vassert(file, line, expression, csprintf(temporary, "a problem occurred while executing the script %s: %s (%s)", \
		hs_thread_format(thread_index), (message) ? (message) : "no reason given.", #expression))

#define hs_thread_get(thread_index) (DATUM_GET(hs_thread_data, (thread_index), hs_thread))
#define valid_thread(thread) ((byte *)(thread)>=(byte *)hs_thread_data->data && (byte *)(thread)<(byte *)hs_thread_data->data+hs_thread_data->size*hs_thread_data->count && (byte *)(thread)->stack>=(thread)->stack_data && (byte *)(thread)->stack<(thread)->stack_data+HS_THREAD_STACK_SIZE && (thread)->stack->data+(thread)->stack->size<=(thread)->stack_data+HS_THREAD_STACK_SIZE)
#define script_demand(thread_index, expression, message) ((expression) || script_error((thread_index), (message), #expression))
#define hs_runtime_index_from_global_designator(designator) (((designator) & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT)) ? HS_GLOBAL_INDEX(designator) : HS_GLOBAL_INDEX(designator) + hs_external_global_count)
#define hs_global_runtime_get(designator) (DATUM_GET(hs_global_data, hs_runtime_index_from_global_designator(designator), hs_global_runtime))

#define HS_GLOBAL_RECONCILE_READ(type, c_type, default_value) case type: *(c_type *)&runtime_global->value = external_global->pointer ? (c_type)(*(c_type *)external_global->pointer) : default_value; break
#define HS_GLOBAL_RECONCILE_WRITE(type, c_type) case type: if (external_global->pointer) *(c_type *)external_global->pointer = (c_type)(*(c_type *)&runtime_global->value); break

/* ---------- types */

struct hs_global_runtime
{
	short identifier;
	word pad;
	long value;
};

struct s_hs_runtime_globals
{
	bool initialized;
	short executing_thread_index;
};

/* ---------- prototypes */

static long hs_syntax_nth(long expression_index, short n);
static void hs_inspect_boolean(short type, long value, char *buffer);
static void hs_inspect_real(short type, long value, char *buffer);
static void hs_inspect_short_integer(short type, long value, char *buffer);
static void hs_inspect_long_integer(short type, long value, char *buffer);
static void hs_inspect_string(short type, long value, char *buffer);
static void hs_inspect_enum(short type, long value, char *buffer);
static char const *expression_get_function_name(long thread_index, long expression_index);
static long hs_thread_new(short type, long script_index);
static char const *hs_thread_format(long thread_index);
static void hs_thread_main(long thread_index);
static void hs_evaluate(long thread_index, long expression_index, long *destination);
static long hs_global_evaluate(short global_designator);
static void hs_script_evaluate(short script_index, long thread_index, bool initialize);
static void hs_stack_push(long thread_index);
static void hs_stack_pop(long thread_index);
static void *hs_stack_allocate(long thread_index, long size);
static void hs_wake(long thread_index);
static long *hs_arguments_evaluate(long thread_index, short formal_parameter_count, short const *formal_parameters, bool initialize);
static bool script_error(long thread_index, char const *message, char const *condition);
static long hs_find_thread_by_script(short script_index);
static long hs_find_thread_by_name(char const *name);
static long hs_long_to_boolean(long n);
static long hs_short_to_boolean(long s);
static long hs_string_to_boolean(long n);
static long hs_data_to_void(long n);
static long hs_short_to_real(long s);
static long hs_long_to_real(long l);
static long hs_enum_to_real(long e);
static long hs_real_to_short(long r);
static long hs_real_to_long(long r);
static long hs_long_to_short(long l);
static long hs_object_name_to_object_list(long object_name_index);
static long hs_object_to_object_list(long object_index);
static bool hs_object_type_can_cast(short actual_type, short desired_type);
static void hs_global_reconcile_read(short global_designator);
static void hs_global_reconcile_write(short global_designator);

/* ---------- globals */

bool debug_trigger_volumes = false;
bool debug_scripting = false;
hs_debug_data_definition hs_debug_data = { 0 };
s_data_array *hs_global_data = NULL;
s_data_array *hs_thread_data = NULL;

static s_hs_runtime_globals hs_runtime_globals = { 0 };

#ifndef _XBOX
bool i_am_special = false;
#endif

/* ---------- code */

void hs_evaluate_begin(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *parameters_result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 22, function_index==_hs_function_begin);

	if (initialize)
	{
		*parameters_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
		*parameters_result = 0;
	}

	if (*parameters_index != NONE)
	{
		hs_evaluate(thread_index, *parameters_index, parameters_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
	}
	else
	{
		hs_return(thread_index, *parameters_result);
	}
}

static long hs_syntax_nth(long expression_index, short n)
{
	while (n-- > 0)
	{
		expression_index = hs_syntax_get(expression_index)->next_node_index;
	}

	return expression_index;
}

void hs_evaluate_begin_random(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	short *argument_count = (short *)hs_stack_allocate(thread_index, sizeof(short));
	unsigned long *argument_evaluation_flags = (unsigned long *)hs_stack_allocate(thread_index, sizeof(unsigned long));
	long *result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short random_argument_index;
	short argument_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 70, function_index==_hs_function_begin_random);

	if (initialize)
	{
		long expression_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;

		for (*argument_count = 0; expression_index != NONE; (*argument_count)++)
		{
			expression_index = hs_syntax_get(expression_index)->next_node_index;
		}

		match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 81, *argument_count<LONG_BITS);
		csmemset(argument_evaluation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(*argument_count) * sizeof(unsigned long));
	}

	random_argument_index = _random_range(get_global_random_seed_address(), HS_LIBRARY_INTERNAL_RUNTIME_H, 86, 0, *argument_count);

	for (argument_index = 0; argument_index < *argument_count; argument_index++)
	{
		short actual_argument_index = (argument_index + random_argument_index) % *argument_count;

		if (!BIT_VECTOR_TEST_FLAG(argument_evaluation_flags, actual_argument_index))
		{
			hs_evaluate(thread_index, hs_syntax_nth(hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index, actual_argument_index), result);
			BIT_VECTOR_SET_FLAG(argument_evaluation_flags, actual_argument_index, true);
			break;
		}
	}

	if (argument_index == *argument_count)
	{
		hs_return(thread_index, *result);
	}
}

void hs_evaluate_if(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *condition_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *evaluate_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *evaluate_result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 120, function_index==_hs_function_if);

	if (initialize)
	{
		*condition_result = 0;
		*evaluate_index = NONE;
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index, condition_result);
	}
	else if (*evaluate_index == NONE)
	{
		if (*(bool *)condition_result)
		{
			*evaluate_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index)->next_node_index;
		}
		else
		{
			*evaluate_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index)->next_node_index)->next_node_index;

			if (*evaluate_index == NONE)
			{
				hs_return(thread_index, 0);
				return;
			}
		}

		hs_evaluate(thread_index, *evaluate_index, evaluate_result);
	}
	else
	{
		hs_return(thread_index, *evaluate_result);
	}
}

void hs_evaluate_set(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long variable_reference_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
	hs_syntax_node *variable_reference = hs_syntax_get(variable_reference_index);
	long *evaluate_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short type = hs_global_get_type((short)variable_reference->data);

	if (initialize)
	{
		if (type == _hs_type_object_list)
		{
			object_list_remove_reference(hs_global_evaluate((short)variable_reference->data));
		}

		hs_evaluate(thread_index, hs_syntax_get(variable_reference_index)->next_node_index, &hs_global_runtime_get(variable_reference->data)->value);
	}
	else
	{
		hs_global_reconcile_write((short)variable_reference->data);

		if (type == _hs_type_object_list)
		{
			object_list_add_reference(hs_global_evaluate((short)variable_reference->data));
		}

		hs_return(thread_index, hs_global_evaluate((short)variable_reference->data));
	}
}

void hs_evaluate_logical(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *parameter_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	bool *result = (bool *)hs_stack_allocate(thread_index, sizeof(bool));
	bool and = function_index == _hs_function_and;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 210, function_index==_hs_function_and || function_index==_hs_function_or);

	if (initialize)
	{
		*parameters_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
		*result = and;
	}
	else
	{
		bool parameter_result_boolean = *(bool *)parameter_result;

		if (and)
		{
			*result = *result && parameter_result_boolean;
		}
		else
		{
			*result = *result || parameter_result_boolean;
		}
	}

	if (*parameters_index != NONE && *result == and)
	{
		hs_evaluate(thread_index, *parameters_index, parameter_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
	}
	else
	{
		long result_long;

		*(bool *)&result_long = *result;
		hs_return(thread_index, result_long);
	}
}

void hs_evaluate_arithmetic(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	short *parameter_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *parameter_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	real *result = (real *)hs_stack_allocate(thread_index, sizeof(real));

	if (initialize)
	{
		*parameter_index = 0;
		*parameters_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
	}
	else
	{
		real parameter_result_real = *(real *)parameter_result;

		if (*parameter_index == 0)
		{
			*result = parameter_result_real;
		}
		else
		{
			switch (function_index)
			{
			case _hs_function_plus:
				*result += parameter_result_real;
				break;
			case _hs_function_minus:
				*result -= parameter_result_real;
				break;
			case _hs_function_times:
				*result *= parameter_result_real;
				break;
			case _hs_function_divide:
				*result /= parameter_result_real;
				break;
			case _hs_function_min:
				*result = MIN(*result, parameter_result_real);
				break;
			case _hs_function_max:
				*result = MAX(*result, parameter_result_real);
				break;
			default:
				match_halt(HS_LIBRARY_INTERNAL_RUNTIME_H, 276);
			}
		}

		(*parameter_index)++;
	}

	if (*parameters_index != NONE)
	{
		hs_evaluate(thread_index, *parameters_index, parameter_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
	}
	else
	{
		long result_long;

		*(real *)&result_long = *result;
		hs_return(thread_index, result_long);
	}
}

void hs_evaluate_equality(short function_index, long thread_index, bool initialize)
{
	short parameter_types[2];
	long *parameter_results;
	long result_long;
	bool result;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 308, function_index==_hs_function_equal || function_index==_hs_function_not_equal);
	parameter_types[1] = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_thread_get(thread_index)->stack->expression_index)->data)->next_node_index)->type;
	parameter_types[0] = parameter_types[1];
	parameter_results = hs_arguments_evaluate(thread_index, NUMBEROF(parameter_types), parameter_types, initialize);

	if (parameter_results)
	{
		result = csmemcmp(&parameter_results[0], &parameter_results[1], hs_type_sizes[parameter_types[0]]) == 0;

		if (function_index == _hs_function_not_equal)
		{
			result = !result;
		}

		*(bool *)&result_long = result;
		hs_return(thread_index, result_long);
	}
}

#define hs_inequality(file, line, operand0, operand1) \
{ \
	real arg0 = (operand0); \
	real arg1 = (operand1); \
	\
	switch (function_index) \
	{ \
	case _hs_function_gt: \
		result = arg0 > arg1; \
		break; \
	case _hs_function_lt: \
		result = arg0 < arg1; \
		break; \
	case _hs_function_gte: \
		result = arg0 >= arg1; \
		break; \
	case _hs_function_lte: \
		result = arg0 <= arg1; \
		break; \
	default: \
		result = false; \
		match_halt(file, line); \
	} \
}

void hs_evaluate_inequality(short function_index, long thread_index, bool initialize)
{
	static short parameter_types[2];
	long *parameter_results;
	bool result;
	long result_long;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 352, function_index>=_hs_function_gt && function_index<=_hs_function_lte);
	parameter_types[1] = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_thread_get(thread_index)->stack->expression_index)->data)->next_node_index)->type;
	parameter_types[0] = parameter_types[1];
	parameter_results = hs_arguments_evaluate(thread_index, NUMBEROF(parameter_types), parameter_types, initialize);

	if (parameter_results)
	{
		switch (parameter_types[0])
		{
		case _hs_type_real:
			hs_inequality(HS_LIBRARY_INTERNAL_RUNTIME_H, 366, *(real *)&parameter_results[0], *(real *)&parameter_results[1]);
			break;
		case _hs_type_long_integer:
			hs_inequality(HS_LIBRARY_INTERNAL_RUNTIME_H, 369, (real)parameter_results[0], (real)parameter_results[1]);
			break;
		default:
			match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 372, parameter_types[0]==_hs_type_short_integer || HS_TYPE_IS_ENUM(parameter_types[0]));
			hs_inequality(HS_LIBRARY_INTERNAL_RUNTIME_H, 373, (real)*(short *)&parameter_results[0], (real)*(short *)&parameter_results[1]);
			break;
		}

		*(bool *)&result_long = result;
		hs_return(thread_index, result_long);
	}
}

void hs_evaluate_sleep_forever(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long script_node_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
	long sleep_thread_index = thread_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 394, function_index==_hs_function_sleep_forever);

	if (script_node_index != NONE)
	{
		long script_index;
		short short_script_index;

		hs_evaluate(thread_index, script_node_index, &script_index);
		short_script_index = (short)script_index;
		sleep_thread_index = hs_find_thread_by_script(short_script_index);
	}

	if (sleep_thread_index != NONE)
	{
		hs_thread *sleep_thread = hs_thread_get(sleep_thread_index);
		sleep_thread->sleep_until = HS_SLEEP_INDEFINITE;
	}

	hs_return(thread_index, 0);
}

void hs_evaluate_sleep(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *time = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *script_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short *argument_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long sleep_thread_index = thread_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 432, function_index==_hs_function_sleep);

	if (initialize)
	{
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index, time);
		*argument_index = 0;
	}
	else
	{
		if (*argument_index == 0)
		{
			long script_node_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index)->next_node_index;

			(*argument_index)++;

			if (script_node_index != NONE)
			{
				hs_evaluate(thread_index, script_node_index, script_index);
				return;
			}

			*script_index = NONE;
		}

		if (*argument_index != 0)
		{
			short ticks = *(short *)time;

			if (ticks != 0)
			{
				short short_script_index = *(short *)script_index;

				if (short_script_index != NONE)
				{
					sleep_thread_index = hs_find_thread_by_script(short_script_index);
				}

				if (sleep_thread_index != NONE)
				{
					hs_thread *sleep_thread = hs_thread_get(sleep_thread_index);
					long sleep_until;

					if (ticks < 0)
					{
						error(_error_silent, "get a programmer to implement sleep_forever");
						sleep_until = 0;
					}
					else
					{
						sleep_until = game_time_get() + ticks;
					}

					if (sleep_thread->sleep_until != HS_SLEEP_FINISHED)
					{
						if (sleep_thread_index != thread_index && !TEST_FLAG(sleep_thread->flags, _hs_thread_latent_sleep_bit))
						{
							SET_FLAG(sleep_thread->flags, _hs_thread_latent_sleep_bit, true);
							sleep_thread->latent_sleep_until = sleep_thread->sleep_until;
						}

						hs_thread_get(sleep_thread_index)->sleep_until = sleep_until;
					}
				}
			}

			hs_return(thread_index, 0);
		}
	}
}

void hs_evaluate_sleep_until(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *condition = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *period = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *expiration = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *start_time = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short *optional_argument_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long optional_argument_expression_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 526, function_index==_hs_function_sleep_until);

	if (initialize)
	{
		*(bool *)condition = false;
		*start_time = game_time_get();
		*optional_argument_index = 0;
		*(short *)period = 30;
		*expiration = NONE;

		if (optional_argument_expression_index != NONE)
		{
			hs_evaluate(thread_index, optional_argument_expression_index, period);
			return;
		}
	}

	if (*optional_argument_index == 0)
	{
		(*optional_argument_index)++;

		if (optional_argument_expression_index != NONE)
		{
			optional_argument_expression_index = hs_syntax_get(optional_argument_expression_index)->next_node_index;

			if (optional_argument_expression_index != NONE)
			{
				hs_evaluate(thread_index, optional_argument_expression_index, expiration);
				return;
			}
		}
	}

	if (*optional_argument_index == 1)
	{
		if (*(bool *)condition || *expiration != NONE && game_time_get() >= *start_time + *expiration)
		{
			hs_return(thread_index, 0);
		}
		else
		{
			hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index, condition);
			thread->sleep_until = game_time_get() + FLOOR(*(short *)period, 1);

			if (*expiration != NONE)
			{
				thread->sleep_until = MIN(*start_time + *expiration, thread->sleep_until);
			}
		}
	}
}

void hs_evaluate_wake(short function_index, long thread_index, bool initialize)
{
	long script_thread_index_to_wake;
	hs_thread *thread = hs_thread_get(thread_index);
	long script_name_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
	hs_syntax_node *script_name_node = hs_syntax_get(script_name_index);

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 597, function_index==_hs_function_wake);
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 598, TEST_FLAG(script_name_node->flags, _hs_syntax_node_primitive_bit));
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 599, script_name_node->type==_hs_type_script);

	script_thread_index_to_wake = hs_find_thread_by_script((short)script_name_node->data);
	if (script_thread_index_to_wake != NONE)
	{
		hs_wake(script_thread_index_to_wake);
	}

	hs_return(thread_index, 0);
}

static void hs_inspect_boolean(short type, long value, char *buffer)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 618, type==_hs_type_boolean);
	sprintf(buffer, "%s", *(bool *)&value ? "true" : "false");
}

static void hs_inspect_real(short type, long value, char *buffer)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 629, type==_hs_type_real);
	sprintf(buffer, "%f", *(real *)&value);
}

static void hs_inspect_short_integer(short type, long value, char *buffer)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 640, type==_hs_type_short_integer);
	sprintf(buffer, "%d", *(short *)&value);
}

static void hs_inspect_long_integer(short type, long value, char *buffer)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 651, type==_hs_type_long_integer);
	sprintf(buffer, "%ld", value);
}

static void hs_inspect_string(short type, long value, char *buffer)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 662, type==_hs_type_string);
	sprintf(buffer, "%s", (char const *)value);
}

static void hs_inspect_enum(short type, long value, char *buffer)
{
	short enum_value = (short)value;
	hs_enum_definition const *enum_definition = &hs_enum_table[type - FIRST_HS_ENUM_TYPE];

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 676, HS_TYPE_IS_ENUM(type));
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 677, enum_value>=0 && enum_value<enum_definition->count);
	sprintf(buffer, "%s", enum_definition->identifiers[enum_value]);
}

static void (*hs_type_inspectors[NUMBER_OF_HS_NODE_TYPES])(short type, long value, char *buffer) =
{
	NULL,                     // _hs_unparsed
	NULL,                     // _hs_special_form
	NULL,                     // _hs_function_name
	NULL,                     // _hs_passthrough
	NULL,                     // _hs_type_void
	hs_inspect_boolean,       // _hs_type_boolean
	hs_inspect_real,          // _hs_type_real
	hs_inspect_short_integer, // _hs_type_short_integer
	hs_inspect_long_integer,  // _hs_type_long_integer
	hs_inspect_string,        // _hs_type_string
	NULL,                     // _hs_type_script
	NULL,                     // _hs_type_trigger_volume
	NULL,                     // _hs_type_cutscene_flag
	NULL,                     // _hs_type_cutscene_camera_point
	NULL,                     // _hs_type_cutscene_title
	NULL,                     // _hs_type_cutscene_recording
	NULL,                     // _hs_type_device_group
	NULL,                     // _hs_type_ai
	NULL,                     // _hs_type_ai_command_list
	NULL,                     // _hs_type_ai_command_script
	NULL,                     // _hs_type_ai_behavior
	NULL,                     // _hs_type_ai_orders
	NULL,                     // _hs_type_starting_profile
	NULL,                     // _hs_type_conversation
	NULL,                     // _hs_type_navpoint
	NULL,                     // _hs_type_point_ref
	NULL,                     // _hs_type_style
	NULL,                     // _hs_type_hud_message
	NULL,                     // _hs_type_object_list
	NULL,                     // _hs_type_sound
	NULL,                     // _hs_type_effect
	NULL,                     // _hs_type_damage
	NULL,                     // _hs_type_looping_sound
	NULL,                     // _hs_type_animation_graph
	NULL,                     // _hs_type_actor_variant
	NULL,                     // _hs_type_damage_effect
	NULL,                     // _hs_type_object_definition
	NULL,                     // _hs_type_bitmap
	hs_inspect_enum,          // _hs_type_enum_game_difficulty
	hs_inspect_enum,          // _hs_type_enum_team
	hs_inspect_enum,          // _hs_type_enum_actor_type
	hs_inspect_enum,          // _hs_type_enum_hud_corner
	hs_inspect_enum,          // _hs_type_enum_model_state
	NULL,                     // _hs_type_object
	NULL,                     // _hs_type_unit
	NULL,                     // _hs_type_vehicle
	NULL,                     // _hs_type_weapon
	NULL,                     // _hs_type_device
	NULL,                     // _hs_type_scenery
	NULL,                     // _hs_type_object_name
	NULL,                     // _hs_type_unit_name
	NULL,                     // _hs_type_vehicle_name
	NULL,                     // _hs_type_weapon_name
	NULL,                     // _hs_type_device_name
	NULL                      // _hs_type_scenery_name
};

void hs_evaluate_inspect(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 747, function_index==_hs_function_inspect);

	if (initialize)
	{
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index, result);
	}
	else
	{
		hs_syntax_node *expression_node = hs_syntax_get(hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index);

		if (TEST_BIT(thread->flags, _hs_thread_display_expression_bit) && hs_type_inspectors[expression_node->type])
		{
			char printbuffer[1024];

			hs_type_inspectors[expression_node->type](expression_node->type, *result, printbuffer);
			console_printf(printbuffer);
		}

		hs_return(thread_index, 0);
	}
}

void hs_evaluate_object_cast_up(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *result_index = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 780, function_index>=_hs_function_object_to_unit && function_index<=_hs_function_object_to_unit);

	if (initialize)
	{
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index, result_index);
	}
	else
	{
		if (*result_index != NONE)
		{
			object_datum *object = object_get(*result_index);
			short desired_type = function_index - (_hs_function_object_to_unit - 1);

			if (TEST_FLAG(hs_object_type_masks[desired_type], object->object.type))
			{
				hs_return(thread_index, *result_index);
			}
			else
			{
				error(_error_silent, "attempt to convert object %s to type %s", tag_get_name(object->definition_index), hs_type_names[desired_type + FIRST_HS_OBJECT_TYPE]);
				hs_return(thread_index, NONE);
			}
		}
		else
		{
			hs_return(thread_index, NONE);
		}
	}
}

void hs_evaluate_debug_string(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *string_count = (long *)hs_stack_allocate(thread_index, sizeof(long));
	char const **string_storage = (char const **)hs_stack_allocate(thread_index, MAXIMUM_NUMBER_OF_DEBUG_STRINGS * sizeof(char const *));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 820, (function_index>=_hs_function_debug_string__first) && (function_index<=_hs_function_debug_string__last));

	if (initialize)
	{
		*parameters_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
		*string_count = 0;
		csmemset(string_storage, 0, MAXIMUM_NUMBER_OF_DEBUG_STRINGS * sizeof(char const *));
	}

	if (*parameters_index != NONE && *string_count < MAXIMUM_NUMBER_OF_DEBUG_STRINGS)
	{
		long parameter_result;

		hs_evaluate(thread_index, *parameters_index, &parameter_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
		string_storage[*string_count] = (char const *)parameter_result;
		(*string_count)++;
	}
	else
	{
		void (*debug_function)(long name_count, char const **names) = NULL;

		switch (function_index)
		{
		case _hs_function_debug_string__ai_debug_communication_suppress:
			debug_function = ai_debug_communication_suppress;
			break;
		case _hs_function_debug_string__ai_debug_communication_ignore:
			debug_function = ai_debug_communication_ignore;
			break;
		case _hs_function_debug_string__ai_debug_communication_focus:
			debug_function = ai_debug_communication_focus;
			break;
		default:
			match_unreachable(HS_LIBRARY_INTERNAL_RUNTIME_H, 864);
		}

		if (debug_function)
		{
			debug_function(*string_count, string_storage);
		}

		hs_return(thread_index, NONE);
	}
}

void hs_runtime_initialize(void)
{
	hs_thread_data = game_state_data_new("hs thread", MAXIMUM_NUMBER_OF_HS_THREADS, sizeof(hs_thread));
	hs_global_data = game_state_data_new("hs globals", MAXIMUM_NUMBER_OF_HS_GLOBALS, sizeof(hs_global_runtime));

	if (hs_thread_data && hs_global_data)
	{
		short global_index;

		match_vassert(THIS_FILE, 119, hs_external_global_count + hs_external_global_count < MAXIMUM_NUMBER_OF_HS_GLOBALS, "raise MAXIMUM_NUMBER_OF_HS_GLOBALS.");
		data_make_valid(hs_global_data);

		for (global_index = 0; global_index < hs_external_global_count; global_index++)
		{
			long index = datum_new_at_index(hs_global_data, BUILD_DATUM_INDEX(HS_GLOBAL_DATUM_SALT, global_index));

			match_assert(THIS_FILE, 128, index!=NONE);
		}
	}
	else
	{
		error(_error_immediate, "couldn't allocate scripting globals.");
	}
}

void hs_runtime_initialize_for_new_map(void)
{
	long thread_index;
	short script_index;

	data_make_valid(hs_thread_data);
	hs_runtime_globals.initialized = true;
	hs_runtime_globals.executing_thread_index = NONE;
	thread_index = hs_thread_new(_hs_thread_type_global_initialize, NONE);

	if (global_scenario_index != NONE)
	{
		short global_index;
		scenario *scenario = global_scenario_get();
		hs_thread *internal_thread = hs_thread_get(thread_index);

		for (global_index = 0; global_index < scenario->hs_globals.count; global_index++)
		{
			hs_global_internal *internal_global = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, hs_global_internal);
			hs_global_runtime *runtime_global;

			datum_new_at_index(hs_global_data, BUILD_DATUM_INDEX(HS_GLOBAL_DATUM_SALT, hs_runtime_index_from_global_designator(global_index)));
			runtime_global = hs_global_runtime_get(global_index);
			internal_thread->script_index = NONE;
			internal_thread->stack->size = 0;
			hs_evaluate(thread_index, internal_global->initialization_expression_index, &runtime_global->value);

			if (TEST_FLAG(internal_thread->flags, _hs_thread_in_function_call_bit))
			{
				hs_thread_main(thread_index);

				if (internal_global->type == _hs_type_object_list)
				{
					object_list_add_reference(hs_global_evaluate(global_index));
				}

				match_script_assert(THIS_FILE, 182, thread_index, internal_thread->sleep_until==0, "a global initialization attempted to sleep.");
			}

			hs_global_reconcile_write(global_index);
		}

		hs_thread_delete(thread_index);

		for (script_index = 0; script_index < scenario->hs_scripts.count; script_index++)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, hs_script);

			if ((script->script_type == _hs_script_startup || script->script_type == _hs_script_dormant || script->script_type == _hs_script_continuous)
				&& hs_thread_new(_hs_thread_type_script, script_index) == NONE)
			{
				error(_error_immediate, "ran out of script threads.");
			}
		}
	}

	csmemset(hs_debug_data.activated_trigger_volumes, 0, sizeof(hs_debug_data.activated_trigger_volumes));
}

void hs_runtime_dispose_from_old_map(void)
{
	short global_index;

	data_make_invalid(hs_thread_data);

	for (global_index = hs_external_global_count; global_index < hs_global_data->count; global_index++)
	{
		if (datum_try_and_get(hs_global_data, global_index))
		{
			datum_delete(hs_global_data, global_index);
		}
	}

	hs_runtime_globals.initialized = false;
}

void hs_runtime_reset_time(long previous_time)
{
	if (hs_runtime_globals.initialized)
	{
		long thread_index;
		long delta = game_time_get() - previous_time;

		for (thread_index = data_next_index(hs_thread_data, NONE);
			hs_runtime_globals.initialized && thread_index != NONE;
			thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = hs_thread_get(thread_index);

			if (thread->sleep_until >= 0)
			{
				thread->sleep_until = thread->sleep_until + delta < 0 ? 0 : thread->sleep_until + delta;
			}

			if (TEST_BIT(thread->flags, _hs_thread_latent_sleep_bit) && thread->latent_sleep_until >= 0)
			{
				thread->latent_sleep_until = thread->latent_sleep_until + delta < 0 ? 0 : thread->latent_sleep_until + delta;
			}
		}
	}
}

void hs_runtime_dispose(void)
{
	data_make_invalid(hs_global_data);
}

void hs_runtime_update(void)
{
	if (hs_runtime_globals.initialized)
	{
		long thread_index;
		long time = game_time_get();
		bool internal_threads = false;

		for (thread_index = data_next_index(hs_thread_data, NONE);
			hs_runtime_globals.initialized && thread_index != NONE;
			thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = hs_thread_get(thread_index);

			if (thread->type == _hs_thread_type_command_script)
			{
				continue;
			}

			if (thread->type == _hs_thread_type_runtime_evaluate)
			{
				internal_threads = true;
			}
#ifndef _XBOX
			else if (!i_am_special && game_in_editor())
			{
				continue;
			}
#endif

			if (thread->sleep_until >= 0 && thread->sleep_until <= time)
			{
				hs_thread_main(thread_index);
			}
		}

		object_list_gc();

		if (!internal_threads && game_time_get() % 16 == 0)
		{
			hs_node_gc();
		}
	}
}

long hs_runtime_evaluate(long expression_index, bool display_expression_result)
{
	long result = NONE;

	if (expression_index != NONE)
	{
		bool temporary_initialization = false;

		if (!hs_runtime_globals.initialized)
		{
			hs_runtime_initialize_for_new_map();
			temporary_initialization = true;
		}

		if (hs_runtime_globals.initialized)
		{
			long thread_index = hs_thread_new(_hs_thread_type_runtime_evaluate, NONE);

			if (thread_index != NONE)
			{
				hs_thread *thread = hs_thread_get(thread_index);

				SET_BIT(thread->flags, _hs_thread_display_expression_bit, display_expression_result);
				hs_evaluate(thread_index, expression_index, &thread->result);

				if (TEST_BIT(thread->flags, _hs_thread_in_function_call_bit))
				{
					hs_thread_main(thread_index);
				}
				else
				{
					result = thread->result;
				}
			}
			else
			{
				error(_error_silent, "### ERROR hs_runtime_evaluate: could not allocate thread to execute a command!");
			}
		}
		else
		{
			error(_error_silent, "unable to initialize scripting system to execute that command.");
		}

		if (temporary_initialization)
		{
			hs_runtime_dispose_from_old_map();
		}
	}

	return result;
}

long hs_runtime_internal_evaluate(long expression_index)
{
	long result = NONE;

	if (hs_runtime_globals.initialized && expression_index != NONE)
	{
		long thread_index = hs_thread_new(_hs_thread_type_runtime_internal_evaluate, NONE);

		if (thread_index != NONE)
		{
			hs_thread *thread = hs_thread_get(thread_index);

			hs_evaluate(thread_index, expression_index, &thread->result);

			if (TEST_BIT(thread->flags, _hs_thread_in_function_call_bit))
			{
				hs_thread_main(thread_index);
			}

			result = thread->result;
			hs_thread_delete(thread_index);
		}
		else
		{
			error(_error_silent, "there are not enough threads to execute that command.");
		}
	}

	return result;
}

long hs_runtime_command_script_begin(short script_index)
{
	hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);
	long thread_index = NONE;

	if (script->script_type == _hs_script_command_script)
	{
		thread_index = hs_thread_new(_hs_thread_type_command_script, script_index);

		if (thread_index != NONE)
		{
			hs_thread *thread = hs_thread_get(thread_index);

			hs_evaluate(thread_index, script->root_expression_index, &thread->result);
		}
	}
	else
	{
		error(_error_silent, "Error: script is not of 'command-script' type");
	}

	return thread_index;
}

short hs_runtime_command_script_evaluate(long thread_index)
{
	short result = _hs_command_script_running;
	hs_thread *thread = hs_thread_get(thread_index);

	if (thread->sleep_until == HS_SLEEP_COMMAND_SCRIPT_ATOM)
	{
		thread->sleep_until = 0;
	}

	if (thread->sleep_until >= 0 && thread->sleep_until <= game_time_get())
	{
		hs_thread_main(thread_index);

		if (thread->sleep_until == HS_SLEEP_FINISHED)
		{
			result = _hs_command_script_finished;
		}
		else if (thread->sleep_until == HS_SLEEP_COMMAND_SCRIPT_ATOM)
		{
			result = _hs_command_script_atom;
		}
		else
		{
			result = _hs_command_script_running;
		}
	}

	return result;
}

#ifdef DEBUG
char const *hs_runtime_get_executing_thread_name(void)
{
	char const *thread_name = NULL;

	if (hs_runtime_globals.executing_thread_index != NONE)
	{
		thread_name = hs_thread_format(hs_runtime_globals.executing_thread_index);
	}

	if (!thread_name)
	{
		thread_name = "[unknown]";
	}

	return thread_name;
}
#endif

bool hs_wake_by_name(char const *script_name)
{
	long thread_index = hs_find_thread_by_name(script_name);
	bool success = false;

	if (thread_index != NONE)
	{
		hs_wake(thread_index);
		success = true;
	}

	return success;
}

void render_debug_scripting(void)
{
	if (debug_scripting)
	{
		char buffer[10240];
		long thread_index;
		short tab_stops[] = { 250, 350 };

		sprintf(buffer, "|n|n|nscript name|tsleep time|tfunction");

		for (thread_index = data_next_index(hs_thread_data, NONE);
			hs_runtime_globals.initialized && thread_index != NONE;
			thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = hs_thread_get(thread_index);

			if (thread->sleep_until >= 0)
			{
				sprintf(&buffer[strlen(buffer)], "|n%s|t", hs_thread_format(thread_index));
				sprintf(&buffer[strlen(buffer)], "%d", thread->sleep_until ? thread->sleep_until - game_time_get() : 0);
				strcat(buffer, "|t");

				if (thread->stack != (hs_stack_frame *)thread->stack_data && thread->sleep_until != HS_SLEEP_INDEFINITE)
				{
					strcat(buffer, expression_get_function_name(thread_index, thread->stack->expression_index));
				}
			}
		}

		buffer[1024] = '\0';
		draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
		OLD_render_debug_string(buffer);
		draw_string_set_tab_stops(tab_stops, 0);
	}
}

static char const *expression_get_function_name(long thread_index, long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	hs_thread *thread = hs_thread_get(thread_index);

	if (TEST_BIT(expression->flags, _hs_syntax_node_script_bit))
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, expression->script_index, hs_script)->name;
	}
	else if (expression->function_index == _hs_function_begin && expression_index == thread->stack->expression_index)
	{
		if (thread->stack->size > 0)
		{
			long next_expression_index = *(long *)thread->stack->data;

			if (next_expression_index != NONE)
			{
				return expression_get_function_name(thread_index, next_expression_index);
			}
			else
			{
				return "(end of script)";
			}
		}
		else
		{
			return "(invalid expression reference)";
		}
	}
	else
	{
		return hs_function_get(expression->function_index)->name;
	}
}

void render_debug_trigger_volumes(void)
{
	if (debug_trigger_volumes)
	{
		short trigger_index;
		scenario *scenario = global_scenario_get();
		scenario_trigger_volume *volume = NULL;

		for (trigger_index = 0; trigger_index < scenario->trigger_volumes.count; trigger_index++)
		{
			real_matrix4x3 matrix;
			real_vector3d local_extent;
			real_vector3d world_extent;
			short face;

			volume = TAG_BLOCK_GET_ELEMENT(&scenario->trigger_volumes, trigger_index, scenario_trigger_volume);

			switch (volume->type)
			{
			case _trigger_volume_type_world_aligned_bounding_box:
				matrix = *global_identity4x3;
				set_real_point3d(
					&matrix.position,
					volume->world_aligned_bounding_box.rectangle.x0,
					volume->world_aligned_bounding_box.rectangle.y0,
					volume->world_aligned_bounding_box.rectangle.z0);
				set_real_vector3d(
					&local_extent,
					volume->world_aligned_bounding_box.rectangle.x1 - volume->world_aligned_bounding_box.rectangle.x0,
					volume->world_aligned_bounding_box.rectangle.y1 - volume->world_aligned_bounding_box.rectangle.y0,
					volume->world_aligned_bounding_box.rectangle.z1 - volume->world_aligned_bounding_box.rectangle.z0);
				world_extent = local_extent;
				break;
			case _trigger_volume_type_bounding_box:
				local_extent = volume->bounding_box.extents;
				world_extent = volume->bounding_box.extents;
				matrix4x3_from_point_and_vectors(&matrix, &volume->bounding_box.position, &volume->bounding_box.forward, &volume->bounding_box.up);
				matrix4x3_transform_vector(&matrix, &local_extent, &world_extent);
				break;
			default:
				match_unreachable(THIS_FILE, 645);
			}

			for (face = 0; face < 6; face++)
			{
				real_point3d corner[4];
				real_vector3d sides[2] = { 0.0f };
				short side = face % 2;
				short axis = face / 2;

				if (side)
				{
					point_from_line3d(&matrix.position, &world_extent, 1.0f, &corner[0]);
					sides[0].n[(axis + 1) % 3] = -local_extent.n[(axis + 1) % 3];
					sides[1].n[(axis + 2) % 3] = -local_extent.n[(axis + 2) % 3];
					matrix4x3_transform_vector(&matrix, &sides[0], &sides[0]);
					matrix4x3_transform_vector(&matrix, &sides[1], &sides[1]);
					point_from_line3d(&corner[0], &sides[0], 1.0f, &corner[1]);
					point_from_line3d(&corner[1], &sides[1], 1.0f, &corner[2]);
					point_from_line3d(&corner[2], &sides[0], -1.0f, &corner[3]);
				}
				else
				{
					corner[0] = matrix.position;
					sides[0].n[(axis + 1) % 3] = local_extent.n[(axis + 1) % 3];
					sides[1].n[(axis + 2) % 3] = local_extent.n[(axis + 2) % 3];
					matrix4x3_transform_vector(&matrix, &sides[0], &sides[0]);
					matrix4x3_transform_vector(&matrix, &sides[1], &sides[1]);
					point_from_line3d(&corner[0], &sides[0], 1.0f, &corner[1]);
					point_from_line3d(&corner[1], &sides[1], 1.0f, &corner[2]);
					point_from_line3d(&corner[2], &sides[0], -1.0f, &corner[3]);
				}

				if (BIT_VECTOR_TEST_FLAG(hs_debug_data.activated_trigger_volumes, trigger_index))
				{
					OLD_render_debug_polygon_edges(corner, NUMBEROF(corner), global_real_argb_blue);
				}
				else
				{
					real_argb_color color = *global_real_argb_blue;

					color.alpha = 0.15f;
					OLD_render_debug_polygon_edges(corner, NUMBEROF(corner), global_real_argb_red);
					OLD_render_debug_polygon(corner, NUMBEROF(corner), &color);
				}
			}

			{
				collision_result result;
				real_point3d center;
				real_vector3d ray;

				point_from_line3d(&matrix.position, &world_extent, 0.5f, &center);
				vector_from_points3d(&render.camera.position, &center, &ray);
				scale_vector3d(&ray, 0.95f, &ray);

				if (!collision_test_vector(_collision_test_for_line_of_sight_flags, &render.camera.position, &ray, NONE, &result))
				{
					if (BIT_VECTOR_TEST_FLAG(hs_debug_data.activated_trigger_volumes, trigger_index))
					{
						OLD_render_debug_string_at_point(&center, volume->name, global_real_argb_yellow);
					}
					else
					{
						OLD_render_debug_string_at_point(&center, volume->name, global_real_argb_white);
					}
				}
			}
		}
	}
}

static long hs_thread_new(short type, long script_index)
{
	long thread_index = datum_new(hs_thread_data);

	match_assert(THIS_FILE, 737, type>=0 && type<NUMBER_OF_HS_THREAD_TYPES);
	match_assert(THIS_FILE, 738, type!=_hs_thread_type_script || script_index!=NONE);

	if (thread_index != NONE)
	{
		hs_thread *thread = hs_thread_get(thread_index);

		thread->stack = (hs_stack_frame *)thread->stack_data;
		thread->stack->parent = NULL;
		thread->stack->size = 0;
		thread->stack->expression_index = NONE;
		thread->type = type;
		thread->script_index = script_index;
		thread->flags = 0;

		if (script_index == NONE || TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script)->script_type != _hs_script_dormant)
		{
			thread->sleep_until = 0;
		}
		else
		{
			thread->sleep_until = HS_SLEEP_INDEFINITE;
		}
	}

	return thread_index;
}

void hs_thread_delete(long thread_index)
{
	match_assert(THIS_FILE, 770, hs_thread_get(thread_index)->type!=_hs_thread_type_script);
	datum_delete(hs_thread_data, thread_index);
}

static char const *hs_thread_format(long thread_index)
{
	char const *result = NULL;
	hs_thread *thread = hs_thread_get(thread_index);

	switch (thread->type)
	{
	case _hs_thread_type_script:
	case _hs_thread_type_runtime_internal_evaluate:
	case _hs_thread_type_command_script:
	{
		long script_index = hs_thread_get(thread_index)->script_index;

		if (script_index != NONE)
		{
			result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script)->name;
		}
		else
		{
			result = "[unknown thread type]";
		}
		break;
	}
	case _hs_thread_type_global_initialize:
		result = "[global initialize]";
		break;
	case _hs_thread_type_runtime_evaluate:
		result = "[console command]";
		break;
	default:
		result = "[unknown thread type]";
		break;
	}

	return result;
}

static void hs_thread_main(long thread_index)
{
	hs_thread *thread = hs_thread_get(thread_index);
	hs_script *script = NULL;

	hs_runtime_globals.executing_thread_index = thread_index;

	if (thread->type == _hs_thread_type_script || thread->type == _hs_thread_type_command_script)
	{
		script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, thread->script_index, hs_script);
		match_script_assert(THIS_FILE, 825, thread_index, script->script_type!=_hs_script_static && script->script_type!=_hs_script_stub, "found a static script at toplevel.");
	}

	match_script_assert(THIS_FILE, 828, thread_index, valid_thread(thread), "corrupted stack.");
	thread->sleep_until = 0;

	if (thread->stack == (hs_stack_frame *)thread->stack_data)
	{
		match_assert(THIS_FILE, 834, script);
		thread->stack->size = 0;
		hs_evaluate(thread_index, script->root_expression_index, (long *)hs_stack_allocate(thread_index, sizeof(long)));
	}

	while (thread->stack != (hs_stack_frame *)thread->stack_data
		&& thread->sleep_until >= 0
		&& (!game_in_progress() || thread->sleep_until <= game_time_get())
		&& hs_runtime_globals.initialized)
	{
		hs_syntax_node *expression = hs_syntax_get(thread->stack->expression_index);
		bool call = TEST_FLAG(thread->flags, _hs_thread_in_function_call_bit);

		thread->stack->size = 0;
		SET_BIT(thread->flags, _hs_thread_in_function_call_bit, false);

		if (!TEST_BIT(expression->flags, _hs_syntax_node_script_bit))
		{
			hs_function_definition const *function = hs_function_get(expression->function_index);

			match_assert(THIS_FILE, 855, function->evaluate);
			function->evaluate(expression->function_index, thread_index, call);
		}
		else
		{
			hs_script_evaluate(expression->script_index, thread_index, call);
		}
	}

	if (thread->stack == (hs_stack_frame *)thread->stack_data)
	{
		if (thread->type == _hs_thread_type_script)
		{
			if (script->script_type == _hs_script_startup || script->script_type == _hs_script_dormant)
			{
				thread->sleep_until = HS_SLEEP_FINISHED;
			}
		}
		else if (thread->type == _hs_thread_type_command_script)
		{
			thread->sleep_until = HS_SLEEP_FINISHED;
		}
		else if (thread->type == _hs_thread_type_runtime_evaluate)
		{
			hs_thread_delete(thread_index);
		}
	}

	hs_runtime_globals.executing_thread_index = NONE;
}

static void hs_evaluate(long thread_index, long expression_index, long *destination)
{
	hs_thread *thread = hs_thread_get(thread_index);
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_script_assert(THIS_FILE, 898, thread_index, valid_thread(thread), "corrupted stack.");
	match_assert(THIS_FILE, 899, destination);

	if (TEST_BIT(hs_syntax_get(expression_index)->flags, _hs_syntax_node_primitive_bit))
	{
		if (TEST_BIT(expression->flags, _hs_syntax_node_variable_bit))
		{
			*destination = hs_cast(thread_index, hs_global_get_type((short)expression->data), expression->type, hs_global_evaluate((short)expression->data));
		}
		else
		{
			*destination = hs_cast(thread_index, expression->constant_type, expression->type, expression->data);
		}
	}
	else
	{
		thread->stack->child_result = destination;
		hs_stack_push(thread_index);
		SET_BIT(thread->flags, _hs_thread_in_function_call_bit, true);
		thread->stack->expression_index = expression_index;
	}
}

void hs_return(long thread_index, long value)
{
	short return_type;
	hs_thread *thread = hs_thread_get(thread_index);
	hs_syntax_node *expression = hs_syntax_get(thread->stack->expression_index);

	match_script_assert(THIS_FILE, 936, thread_index, valid_thread(thread), "corrupted stack.");

	if (!TEST_BIT(expression->flags, _hs_syntax_node_script_bit))
	{
		return_type = hs_function_get(expression->function_index)->return_type;
	}
	else
	{
		return_type = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, expression->script_index, hs_script)->return_type;
	}

	*thread->stack->parent->child_result = hs_cast(thread_index, return_type, expression->type, value);
	hs_stack_pop(thread_index);
}

static long hs_global_evaluate(short global_designator)
{
	hs_global_reconcile_read(global_designator);
	return hs_global_runtime_get(global_designator)->value;
}

static void hs_script_evaluate(short script_index, long thread_index, bool initialize)
{
	hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);
	hs_thread *thread = hs_thread_get(thread_index);
	long *result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	if (initialize)
	{
		hs_evaluate(thread_index, script->root_expression_index, result);
	}
	else
	{
		hs_return(thread_index, *result);
	}
}

static void hs_stack_push(long thread_index)
{
	hs_thread *thread = hs_thread_get(thread_index);
	hs_stack_frame *new_frame = (hs_stack_frame *)((byte *)(thread->stack + 1) + thread->stack->size);

	match_script_assert(THIS_FILE, 995, thread_index, (byte *) (new_frame+1)<thread->stack_data+HS_THREAD_STACK_SIZE, "stack overflow.");
	new_frame->parent = thread->stack;
	thread->stack = new_frame;
	new_frame->size = 0;
}

static void hs_stack_pop(long thread_index)
{
	hs_thread *thread = hs_thread_get(thread_index);

	thread->stack = thread->stack->parent;
}

static void *hs_stack_allocate(long thread_index, long size)
{
	void *result;
	hs_thread *thread = hs_thread_get(thread_index);
	hs_stack_frame *frame = thread->stack;

	match_script_assert(THIS_FILE, 1026, thread_index, valid_thread(thread), "corrupted stack.");
	match_script_assert(THIS_FILE, 1027, thread_index, size, "attempt to allocate zero space from the stack.");
	match_script_assert(THIS_FILE, 1028, thread_index, frame->data+frame->size+size<=thread->stack_data+HS_THREAD_STACK_SIZE, "stack overflow.");
	result = frame->data + frame->size;
	frame->size += size;

	return result;
}

static void hs_wake(long thread_index)
{
	hs_thread *thread = hs_thread_get(thread_index);

	if (thread->sleep_until == HS_SLEEP_FINISHED)
	{
	}
	else
	{
		thread->sleep_until = 0;

		if (TEST_BIT(thread->flags, _hs_thread_latent_sleep_bit))
		{
			thread->sleep_until = thread->latent_sleep_until;
			SET_BIT(thread->flags, _hs_thread_latent_sleep_bit, false);
		}
		else if (thread->stack->expression_index != NONE
			&& hs_syntax_get(thread->stack->expression_index)->function_index == _hs_function_sleep_until)
		{
			hs_stack_pop(thread_index);
		}
		else if (thread->stack->parent
			&& thread->stack->parent->expression_index != NONE
			&& hs_syntax_get(thread->stack->parent->expression_index)->function_index == _hs_function_sleep_until)
		{
			hs_stack_pop(thread_index);
			hs_stack_pop(thread_index);
			SET_BIT(thread->flags, _hs_thread_in_function_call_bit, false);
		}
	}
}

static long *hs_arguments_evaluate(long thread_index, short formal_parameter_count, short const *formal_parameters, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *evaluation_results = (long *)hs_stack_allocate(thread_index, formal_parameter_count * sizeof(long));
	short *argument_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long *expression_index = (long *)hs_stack_allocate(thread_index, sizeof(long));

	if (initialize)
	{
		*argument_index = 0;
		*expression_index = hs_syntax_get(hs_syntax_get(thread->stack->expression_index)->data)->next_node_index;
	}

	if (*argument_index < formal_parameter_count)
	{
		match_script_assert(THIS_FILE, 1101, thread_index, *expression_index!=NONE, "corrupted syntax tree.");

		if (script_demand(thread_index, hs_syntax_get(*expression_index)->type==formal_parameters[*argument_index], "unexpected actual parameters."))
		{
			hs_evaluate(thread_index, *expression_index, &evaluation_results[*argument_index]);
			*expression_index = hs_syntax_get(*expression_index)->next_node_index;
			(*argument_index)++;
			evaluation_results = NULL;
		}
	}
	else
	{
		match_script_assert(THIS_FILE, 1114, thread_index, *expression_index==NONE, "corrupted syntax tree.");
	}

	return evaluation_results;
}

static bool script_error(long thread_index, char const *message, char const *condition)
{
	error(_error_silent, "script %s needs to be recompiled. (%s: %s)", hs_thread_format(thread_index), message ? message : "no reason given.", condition);

	return false;
}

static long hs_find_thread_by_script(short script_index)
{
	long thread_index;

	for (thread_index = data_next_index(hs_thread_data, NONE);
		thread_index != NONE;
		thread_index = data_next_index(hs_thread_data, thread_index))
	{
		hs_thread *thread = hs_thread_get(thread_index);

		if (thread->script_index == script_index)
		{
			return thread_index;
		}
	}

	return NONE;
}

static long hs_find_thread_by_name(char const *name)
{
	long thread_index;

	for (thread_index = data_next_index(hs_thread_data, NONE);
		thread_index != NONE;
		thread_index = data_next_index(hs_thread_data, thread_index))
	{
		hs_thread *thread = hs_thread_get(thread_index);

		if (thread->script_index != NONE)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, thread->script_index, hs_script);

			if (!csstricmp(script->name, name))
			{
				return thread_index;
			}
		}
	}

	return NONE;
}

static long hs_long_to_boolean(long n)
{
	long result;

	*(bool *)&result = !n;
	return result;
}

static long hs_short_to_boolean(long s)
{
	long result;

	*(bool *)&result = !(short)s;
	return result;
}

static long hs_string_to_boolean(long n)
{
	return hs_long_to_boolean(strlen((char const *)n));
}

static long hs_data_to_void(long n)
{
	return (long)NULL;
}

static long hs_short_to_real(long s)
{
	long result;

	*(real *)&result = (real)(short)s;
	return result;
}

static long hs_long_to_real(long l)
{
	long result;

	*(real *)&result = (real)l;
	return result;
}

static long hs_enum_to_real(long e)
{
	long result;

	*(real *)&result = (real)((short)e + 1);
	return result;
}

static long hs_real_to_short(long r)
{
	long result;

	*(short *)&result = (short)*(real *)&r;
	return result;
}

static long hs_real_to_long(long r)
{
	long result;

	result = (long)*(real *)&r;
	return result;
}

static long hs_long_to_short(long l)
{
	long result;

	*(short *)&result = (short)l;
	return result;
}

static long hs_object_name_to_object_list(long object_name_index)
{
	long object_list_index = NONE;
	long object_index = object_index_from_name_index((short)object_name_index);

	if (object_index != NONE)
	{
		object_list_index = object_list_new();
		object_list_add(object_list_index, object_index);
	}

	return object_list_index;
}

static long hs_object_to_object_list(long object_index)
{
	long object_list_index = NONE;

	if (object_index != NONE)
	{
		object_list_index = object_list_new();
		object_list_add(object_list_index, object_index);
	}

	return object_list_index;
}

long (*typecasting_procedures[NUMBER_OF_HS_NODE_TYPES][NUMBER_OF_HS_NODE_TYPES])(long value) =
{
	{ NULL }, // _hs_unparsed
	{ NULL }, // _hs_special_form
	{ NULL }, // _hs_function_name
	{ NULL }, // _hs_passthrough
	{ // _hs_type_void
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void,
		hs_data_to_void
	},
	{ // _hs_type_boolean
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_long_to_boolean,
		hs_short_to_boolean,
		hs_long_to_boolean,
		hs_string_to_boolean
	},
	{ // _hs_type_real
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_short_to_real,
		hs_long_to_real,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_enum_to_real,
		hs_enum_to_real,
		hs_enum_to_real,
		hs_enum_to_real,
		hs_enum_to_real
	},
	{ // _hs_type_short_integer
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_real_to_short,
		NULL,
		hs_long_to_short
	},
	{ // _hs_type_long_integer
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_real_to_long,
		NULL,
		hs_long_to_short
	},
	{ NULL }, // _hs_type_string
	{ NULL }, // _hs_type_script
	{ NULL }, // _hs_type_trigger_volume
	{ NULL }, // _hs_type_cutscene_flag
	{ NULL }, // _hs_type_cutscene_camera_point
	{ NULL }, // _hs_type_cutscene_title
	{ NULL }, // _hs_type_cutscene_recording
	{ NULL }, // _hs_type_device_group
	{ NULL }, // _hs_type_ai
	{ NULL }, // _hs_type_ai_command_list
	{ NULL }, // _hs_type_ai_command_script
	{ NULL }, // _hs_type_ai_behavior
	{ NULL }, // _hs_type_ai_orders
	{ NULL }, // _hs_type_starting_profile
	{ NULL }, // _hs_type_conversation
	{ NULL }, // _hs_type_navpoint
	{ NULL }, // _hs_type_point_ref
	{ NULL }, // _hs_type_style
	{ NULL }, // _hs_type_hud_message
	{ // _hs_type_object_list
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		object_list_from_ai_reference,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		hs_object_to_object_list,
		hs_object_to_object_list,
		hs_object_to_object_list,
		hs_object_to_object_list,
		hs_object_to_object_list,
		hs_object_to_object_list,
		hs_object_name_to_object_list,
		hs_object_name_to_object_list,
		hs_object_name_to_object_list,
		hs_object_name_to_object_list,
		hs_object_name_to_object_list,
		hs_object_name_to_object_list
	},
	{ NULL }, // _hs_type_sound
	{ NULL }, // _hs_type_effect
	{ NULL }, // _hs_type_damage
	{ NULL }, // _hs_type_looping_sound
	{ NULL }, // _hs_type_animation_graph
	{ NULL }, // _hs_type_actor_variant
	{ NULL }, // _hs_type_damage_effect
	{ NULL }, // _hs_type_object_definition
	{ NULL }, // _hs_type_bitmap
	{ NULL }, // _hs_type_enum_game_difficulty
	{ NULL }, // _hs_type_enum_team
	{ NULL }, // _hs_type_enum_actor_type
	{ NULL }, // _hs_type_enum_hud_corner
	{ NULL }, // _hs_type_enum_model_state
	{ NULL }, // _hs_type_object
	{ NULL }, // _hs_type_unit
	{ NULL }, // _hs_type_vehicle
	{ NULL }, // _hs_type_weapon
	{ NULL }, // _hs_type_device
	{ NULL }, // _hs_type_scenery
	{ NULL }, // _hs_type_object_name
	{ NULL }, // _hs_type_unit_name
	{ NULL }, // _hs_type_vehicle_name
	{ NULL }, // _hs_type_weapon_name
	{ NULL }, // _hs_type_device_name
	{ NULL } // _hs_type_scenery_name
};

bool hs_can_cast(short actual_type, short desired_type)
{
	match_assert(THIS_FILE, 1616, actual_type==_hs_passthrough || hs_type_valid(actual_type));
	match_assert(THIS_FILE, 1617, hs_type_valid(desired_type));

	if (actual_type == _hs_passthrough || actual_type == desired_type)
	{
		return true;
	}

	if (HS_TYPE_IS_OBJECT(desired_type))
	{
		short actual_object_type;
		short desired_object_type = desired_type - FIRST_HS_OBJECT_TYPE;

		if (HS_TYPE_IS_OBJECT(actual_type))
		{
			actual_object_type = actual_type - FIRST_HS_OBJECT_TYPE;
		}
		else if (HS_TYPE_IS_OBJECT_NAME(actual_type))
		{
			actual_object_type = actual_type - FIRST_HS_OBJECT_NAME_TYPE;
		}
		else
		{
			return false;
		}

		return hs_object_type_can_cast(actual_object_type, desired_object_type);
	}
	else if (HS_TYPE_IS_OBJECT_NAME(desired_type))
	{
		if (HS_TYPE_IS_OBJECT_NAME(actual_type))
		{
			return hs_object_type_can_cast(actual_type - FIRST_HS_OBJECT_NAME_TYPE, desired_type - FIRST_HS_OBJECT_NAME_TYPE);
		}
		else
		{
			return false;
		}
	}
	else
	{
		return typecasting_procedures[desired_type][actual_type] != NULL;
	}
}

static bool hs_object_type_can_cast(short actual_type, short desired_type)
{
	short actual_type_mask = hs_object_type_masks[actual_type];
	short desired_type_mask = hs_object_type_masks[desired_type];

	match_assert(THIS_FILE, 1605, actual_type>=0 && actual_type<NUMBER_OF_HS_OBJECT_TYPES);
	match_assert(THIS_FILE, 1606, desired_type>=0 && desired_type<NUMBER_OF_HS_OBJECT_TYPES);
	return (actual_type_mask & desired_type_mask) == actual_type_mask;
}

long hs_cast(long thread_index, short actual_type, short desired_type, long value)
{
	long result = 0;

	match_script_assert(THIS_FILE, 1668, thread_index, hs_can_cast(actual_type, desired_type), "bad typecast.");

	if (actual_type == desired_type || actual_type == _hs_passthrough)
	{
		result = value;
	}
	else if (HS_TYPE_IS_OBJECT_NAME(desired_type))
	{
		result = value;
	}
	else if (HS_TYPE_IS_OBJECT(desired_type))
	{
		if (HS_TYPE_IS_OBJECT_NAME(actual_type))
		{
			result = object_index_from_name_index((short)value);
		}
		else
		{
			result = value;
		}
	}
	else
	{
		result = typecasting_procedures[desired_type][actual_type](value);
	}

	return result;
}

long *hs_macro_function_evaluate(short function_index, long thread_index, bool initialize)
{
	hs_function_definition const *function_definition = hs_function_get(function_index);

	return hs_arguments_evaluate(thread_index, function_definition->formal_parameter_count, function_definition->formal_parameters, initialize);
}

static void hs_global_reconcile_read(short global_designator)
{
	if (global_designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		hs_global_runtime *runtime_global = hs_global_runtime_get(global_designator);
		hs_global_external *external_global = hs_global_external_get(HS_GLOBAL_INDEX(global_designator));

		switch (hs_global_get_type(global_designator))
		{
		HS_GLOBAL_RECONCILE_READ(_hs_type_boolean, bool, _hs_type_boolean_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_real, real, _hs_type_real_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_short_integer, short, _hs_type_short_integer_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_long_integer, long, _hs_type_long_integer_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_string, char const *, _hs_type_string_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_script, short, _hs_type_script_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_trigger_volume, short, _hs_type_trigger_volume_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_cutscene_flag, short, _hs_type_cutscene_flag_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_cutscene_camera_point, short, _hs_type_cutscene_camera_point_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_cutscene_title, short, _hs_type_cutscene_title_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_cutscene_recording, short, _hs_type_cutscene_recording_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_device_group, short, _hs_type_device_group_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_ai, long, _hs_type_ai_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_ai_command_list, short, _hs_type_ai_command_list_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_ai_command_script, short, _hs_type_ai_command_script_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_ai_behavior, short, _hs_type_ai_behavior_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_ai_orders, short, _hs_type_ai_orders_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_starting_profile, short, _hs_type_starting_profile_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_conversation, short, _hs_type_conversation_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_navpoint, short, _hs_type_navpoint_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_point_ref, long, _hs_type_point_ref_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_style, long, _hs_type_style_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_hud_message, short, _hs_type_hud_message_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_object_list, long, _hs_type_object_list_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_sound, long, _hs_type_sound_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_effect, long, _hs_type_effect_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_damage, long, _hs_type_damage_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_looping_sound, long, _hs_type_looping_sound_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_animation_graph, long, _hs_type_animation_graph_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_actor_variant, long, _hs_type_actor_variant_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_damage_effect, long, _hs_type_damage_effect_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_object_definition, long, _hs_type_object_definition_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_bitmap, long, _hs_type_bitmap_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_enum_game_difficulty, short, _hs_type_enum_game_difficulty_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_enum_team, short, _hs_type_enum_team_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_enum_actor_type, short, _hs_type_enum_actor_type_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_enum_hud_corner, short, _hs_type_enum_hud_corner_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_enum_model_state, short, _hs_type_enum_model_state_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_object, long, _hs_type_object_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_unit, long, _hs_type_unit_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_vehicle, long, _hs_type_vehicle_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_weapon, long, _hs_type_weapon_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_device, long, _hs_type_device_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_scenery, long, _hs_type_scenery_default);
		HS_GLOBAL_RECONCILE_READ(_hs_type_object_name, short, _hs_type_object_name_default);
		default:
			match_halt(THIS_FILE, 1770);
		}
	}
}

static void hs_global_reconcile_write(short global_designator)
{
	if (global_designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		hs_global_runtime *runtime_global = hs_global_runtime_get(global_designator);
		hs_global_external *external_global = hs_global_external_get(HS_GLOBAL_INDEX(global_designator));

		switch (hs_global_get_type(global_designator))
		{
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_boolean, bool);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_real, real);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_short_integer, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_long_integer, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_string, char const *);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_script, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_trigger_volume, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_cutscene_flag, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_cutscene_camera_point, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_cutscene_title, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_cutscene_recording, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_device_group, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_ai, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_ai_command_list, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_ai_command_script, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_ai_behavior, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_ai_orders, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_starting_profile, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_conversation, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_navpoint, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_point_ref, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_style, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_hud_message, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_object_list, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_sound, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_effect, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_damage, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_looping_sound, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_animation_graph, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_actor_variant, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_damage_effect, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_object_definition, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_bitmap, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_enum_game_difficulty, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_enum_team, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_enum_actor_type, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_enum_hud_corner, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_enum_model_state, short);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_object, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_unit, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_vehicle, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_weapon, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_device, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_scenery, long);
		HS_GLOBAL_RECONCILE_WRITE(_hs_type_object_name, short);
		default:
			match_halt(THIS_FILE, 1833);
		}
	}
}
