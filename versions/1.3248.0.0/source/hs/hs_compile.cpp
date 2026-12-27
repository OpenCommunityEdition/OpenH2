#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "ai/ai.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "cseries/debug_memory.h"
#include "cutscene/recorded_animation_definitions.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_library_internal.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/hs_unit_seats.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "tag_files/tag_groups_list.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_compile.cpp"
#define HS_LIBRARY_INTERNAL_COMPILE_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_library_internal_compile.h"

enum
{
	HS_MAXIMUM_NAME_SIZE = 32,
	k_tag_string_length = 32
};

enum
{
	_begin_delimiter = '(',
	_end_delimiter = ')',
	_string_delimiter = '"',
	_comment_delimiter = ';',
	_block_comment_delimiter = '*'
};

enum
{
	_skip_whitespace_state_no_comment = 0,
	_skip_whitespace_state_comment,
	_skip_whitespace_state_block_comment,
	_skip_whitespace_state_done,
	NUMBER_OF_SKIP_WHITESPACE_STATES
};

/* ---------- types */

struct hs_tokenizer
{
	char *cursor;
};

struct s_hs_compile_state
{
	long script_count;
	long global_count;
	long reference_count;
	long unit_seat_count;
	long script_root_expression_indices[k_maximum_hs_scripts_per_scenario];
	unsigned long allocated_syntax_nodes[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_hs_syntax_nodes_per_scenario)];
};

/* ---------- prototypes */

long hs_parse_cond_recursive(long root_expression_index, long expression_index);
bool hs_get_parameter_indices(char const *function_name, unsigned short count, long result_indices[], long expression_index);

bool hs_verify_source_offset(long source_offset);
bool hs_parse(long expression_index, short expected_type);

bool hs_parse_variable(long expression_index);
short hs_count_children(long expression_index);
bool hs_add_global(long expression_index);
bool hs_parse_ai_behavior(long expression_index);
bool hs_parse_ai_orders(long expression_index);
__declspec(noinline) short string_list_find(char const *string, short list_count, char const *string_list[]);

/* ---------- globals */

static struct
{
	bool initialized;
	long compiled_source_size;
	char *compiled_source;
	char *string_constant_buffer;
	long string_constant_buffer_offset;
	long string_constant_buffer_size;
	bool error_since_initialize;
	char const *error_message;
	long error_offset;
	char error_buffer[1024];
	bool malloced;
	bool permanent;
	bool disallow_blocks;
	bool disallow_sets;
	bool variables_predetermined;
	long indent;
} hs_compile_globals;

/* ---------- code */

bool hs_parse_begin(short function_index, long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 21, function_index==_hs_function_begin || function_index==_hs_function_begin_random);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		long next_parameter_index = hs_syntax_get(parameters_index)->next_node_index;

		if (function_index==_hs_function_begin)
		{
			short expected_type = next_parameter_index==NONE ? expression->type : _hs_type_void;

			success = hs_parse(parameters_index, expected_type);

			if (next_parameter_index==NONE && !expression->type && success)
			{
				expression->type = hs_syntax_get(parameters_index)->type;
			}
		}
		else
		{
			success = hs_parse(parameters_index, expression->type);

			if (!expression->type && success)
			{
				expression->type = hs_syntax_get(parameters_index)->type;
			}
		}

		parameters_index = next_parameter_index;
	}

	if (success)
	{
		if (actual_parameter_count<1)
		{
			hs_compile_globals.error_message = csnzprintf(
				hs_compile_globals.error_buffer,
				sizeof(hs_compile_globals.error_buffer),
				"a statement block must contain at least one argument.",
				hs_function_get(function_index)->name);
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
			success = false;
		}
		else if (actual_parameter_count>LONG_BITS && function_index==_hs_function_begin_random)
		{
			hs_compile_globals.error_message = "begin_random can take a maximum of 32 arguments (matt can increase this.)";
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
			success = false;
		}
	}

	return success;
}

bool hs_parse_if(short function_index, long expression_index)
{
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long condition_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	long then_index;
	long else_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 91, function_index==_hs_function_if);

	if (condition_index!=NONE &&
		(then_index = hs_syntax_get(condition_index)->next_node_index)!=NONE &&
		((else_index = hs_syntax_get(then_index)->next_node_index)==NONE || hs_syntax_get(else_index)->next_node_index==NONE))
	{
		if (hs_parse(condition_index, _hs_type_boolean))
		{
			if (hs_parse(then_index, expression->type))
			{
				if (!expression->type)
				{
					expression->type = hs_syntax_get(then_index)->type;
				}

				success = else_index==NONE || hs_parse(else_index, expression->type);
			}
			else if (!hs_compile_globals.error_message &&
				!expression->type &&
				else_index!=NONE &&
				hs_parse(else_index, expression->type))
			{
				expression->type = hs_syntax_get(else_index)->type;
				success = hs_parse(then_index, expression->type);
			}
		}
	}
	else
	{
		hs_compile_globals.error_message = "i expected (if <condition> <then> [<else>]).";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_cond(short function_index, long expression_index)
{
	bool success = false;
	long reformatted_expression_index = hs_parse_cond_recursive(
		expression_index,
		hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index);

	if (reformatted_expression_index!=NONE)
	{
		hs_syntax_node *cond_node = hs_syntax_get(expression_index);
		hs_syntax_node *reformatted_node = hs_syntax_get(reformatted_expression_index);
		short identifier = cond_node->identifier;
		short type = cond_node->type;

		reformatted_node->next_node_index = cond_node->next_node_index;
		*cond_node = *reformatted_node;
		cond_node->identifier = identifier;
		success = hs_parse(expression_index, type);
	}

	return success;
}

long hs_parse_cond_recursive(long root_expression_index, long expression_index)
{
	long result_index = datum_new(g_hs_syntax_data);

	if (result_index!=NONE)
	{
		hs_syntax_node *result_node = hs_syntax_get(result_index);

		result_node->source_offset = hs_syntax_get(root_expression_index)->source_offset;
		result_node->flags = 0;
		result_node->next_node_index = NONE;

		if (expression_index==NONE)
		{
			SET_FLAG(result_node->flags, _hs_syntax_node_primitive_bit, true);
			result_node->constant_type = hs_syntax_get(root_expression_index)->type;
			result_node->type = result_node->constant_type;
			result_node->data = 0;
		}
		else
		{
			long condition_result_pair_index = expression_index;

			if (!TEST_BIT(hs_syntax_get(condition_result_pair_index)->flags, _hs_syntax_node_primitive_bit))
			{
				long link_index = hs_syntax_get(condition_result_pair_index)->data;
				hs_syntax_node *link_node = hs_syntax_get(link_index);

				if (link_node->next_node_index!=NONE)
				{
					long implicit_begin_index = datum_new(g_hs_syntax_data);
					long implicit_begin_name_index = datum_new(g_hs_syntax_data);

					if (implicit_begin_index!=NONE && implicit_begin_name_index!=NONE)
					{
						hs_syntax_node *implicit_begin_node = hs_syntax_get(implicit_begin_index);
						hs_syntax_node *implicit_begin_name_node = hs_syntax_get(implicit_begin_name_index);
						hs_syntax_node *condition_result_pair_node = hs_syntax_get(condition_result_pair_index);

						implicit_begin_node->next_node_index = hs_parse_cond_recursive(
							root_expression_index,
							hs_syntax_get(expression_index)->next_node_index);

						if (implicit_begin_node->next_node_index!=NONE)
						{
							result_node->function_index = _hs_function_if;
							result_node->data = condition_result_pair_index;
							condition_result_pair_node->data = 0;
							condition_result_pair_node->function_index = _hs_function_if;
							condition_result_pair_node->flags = FLAG(_hs_syntax_node_primitive_bit);
							condition_result_pair_node->next_node_index = link_index;
							condition_result_pair_node->source_offset = NONE;
							condition_result_pair_node->type = _hs_function_name;
							implicit_begin_node->data = implicit_begin_name_index;
							implicit_begin_node->flags = 0;
							implicit_begin_node->source_offset = result_node->source_offset;
							implicit_begin_name_node->data = 0;
							implicit_begin_name_node->function_index = _hs_function_begin;
							implicit_begin_name_node->flags = FLAG(_hs_syntax_node_primitive_bit);
							implicit_begin_name_node->next_node_index = hs_syntax_get(link_index)->next_node_index;
							implicit_begin_name_node->source_offset = NONE;
							implicit_begin_name_node->type = _hs_function_name;
							link_node->next_node_index = implicit_begin_index;
						}
						else
						{
							result_index = NONE;
						}
					}
					else
					{
						hs_compile_globals.error_message = "i couldn't allocate a syntax node.";
						hs_compile_globals.error_offset = hs_syntax_get(root_expression_index)->source_offset;
						result_index = NONE;
					}
				}
				else
				{
					hs_compile_globals.error_message = "this argument to cond needs a result.";
					hs_compile_globals.error_offset = hs_syntax_get(link_index)->source_offset;
					result_index = NONE;
				}
			}
			else
			{
				hs_compile_globals.error_message = "this argument to cond should be a condition/result pair";
				hs_compile_globals.error_offset = hs_syntax_get(condition_result_pair_index)->source_offset;
				result_index = NONE;
			}
		}
	}
	else
	{
		hs_compile_globals.error_message = "i couldn't allocate a syntax node.";
		hs_compile_globals.error_offset = hs_syntax_get(root_expression_index)->source_offset;
	}

	return result_index;
}

bool hs_parse_set(short function_index, long expression_index)
{
	bool success = false;
	long variable_reference_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	if (variable_reference_index!=NONE)
	{
		long value_expression_index = hs_syntax_get(variable_reference_index)->next_node_index;

		if (value_expression_index!=NONE)
		{
			if (hs_syntax_get(value_expression_index)->next_node_index==NONE)
			{
				hs_syntax_node *variable_reference = hs_syntax_get(variable_reference_index);
				short global_index = hs_find_global_by_name(hs_compile_globals.compiled_source + variable_reference->source_offset);

				if (global_index!=NONE)
				{
					variable_reference->type = hs_global_get_type(global_index);

					if (!expression->type || hs_can_cast(variable_reference->type, expression->type))
					{
						bool asserted = hs_parse_variable(variable_reference_index);

						match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 294, asserted);

						if (!expression->type)
						{
							expression->type = variable_reference->type;
						}

						if (hs_parse(value_expression_index, variable_reference->type))
						{
							success = true;
						}
					}
					else
					{
						hs_compile_globals.error_message = csnzprintf(
							hs_compile_globals.error_buffer,
							sizeof(hs_compile_globals.error_buffer),
							"you cannot pass the result of this set (type %s) to a function that expects type %s.",
							hs_type_names[variable_reference->type],
							hs_type_names[hs_syntax_get(expression_index)->type]);
						hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
					}
				}
				else
				{
					hs_compile_globals.error_message = "this is not a valid global variable.";
					hs_compile_globals.error_offset = variable_reference->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error_message = "i didn't expect this argument.";
				hs_compile_globals.error_offset = hs_syntax_get(hs_syntax_get(value_expression_index)->next_node_index)->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error_message = "i expected an assignment value.";
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error_message = "i expected a variable to set and a value.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_logical(short function_index, long expression_index)
{
	bool success = true;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 354, function_index==_hs_function_and || function_index==_hs_function_or);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_boolean);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (success && actual_parameter_count<2)
	{
		hs_compile_globals.error_message = csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the %s call requires at least 2 arguments.",
			hs_function_get(function_index)->name);
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_arithmetic(short function_index, long expression_index)
{
	bool success = true;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 386, function_index>=_hs_function_plus && function_index<=_hs_function_max);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_real);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (success && actual_parameter_count<2 || function_index==_hs_function_divide && actual_parameter_count>2)
	{
		hs_compile_globals.error_message = csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the %s call requires %s2 arguments.",
			hs_function_get(function_index)->name,
			function_index==_hs_function_divide ? "" : "at least ");
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_equality(short function_index, long expression_index)
{
	bool success = false;
	long parameter_indices[2];

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 449, function_index==_hs_function_equal || function_index==_hs_function_not_equal);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, NUMBEROF(parameter_indices), parameter_indices, expression_index))
	{
		if (hs_parse(parameter_indices[0], _hs_unparsed))
		{
			if (hs_parse(parameter_indices[1], hs_syntax_get(parameter_indices[0])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message && hs_parse(parameter_indices[1], _hs_unparsed))
		{
			if (hs_parse(parameter_indices[0], hs_syntax_get(parameter_indices[1])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message &&
			hs_parse(parameter_indices[0], _hs_type_real) &&
			hs_parse(parameter_indices[1], _hs_type_real))
		{
			success = true;
		}
	}

	return success;
}

bool hs_get_parameter_indices(char const *function_name, unsigned short count, long result_indices[], long expression_index)
{
	bool success = true;
	short parameter_index;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	for (parameter_index = 0; parameters_index!=NONE && parameter_index<count; parameter_index++)
	{
		result_indices[parameter_index] = parameters_index;
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (parameter_index!=count || parameters_index!=NONE)
	{
		hs_compile_globals.error_message = csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the %s call requires %d arguments.",
			function_name,
			count);
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_inequality(short function_index, long expression_index)
{
	bool success = false;
	long parameter_indices[2];

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 488, function_index>=_hs_function_gt && function_index<=_hs_function_lte);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, NUMBEROF(parameter_indices), parameter_indices, expression_index))
	{
		if (hs_parse(parameter_indices[0], _hs_unparsed) &&
			(HS_TYPE_IS_ENUM(hs_syntax_get(parameter_indices[0])->type) || HS_TYPE_IS_NUMBER(hs_syntax_get(parameter_indices[0])->type)))
		{
			if (hs_parse(parameter_indices[1], hs_syntax_get(parameter_indices[0])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message &&
			hs_parse(parameter_indices[1], _hs_unparsed) &&
			(HS_TYPE_IS_ENUM(hs_syntax_get(parameter_indices[1])->type) || HS_TYPE_IS_NUMBER(hs_syntax_get(parameter_indices[1])->type)))
		{
			if (hs_parse(parameter_indices[0], hs_syntax_get(parameter_indices[1])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message &&
			hs_parse(parameter_indices[0], _hs_type_real) &&
			hs_parse(parameter_indices[1], _hs_type_real))
		{
			success = true;
		}
	}

	return success;
}

bool hs_parse_sleep_forever(short function_index, long expression_index)
{
	bool success = false;
	long script_name_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	if (script_name_index!=NONE)
	{
		if (hs_parse(script_name_index, _hs_type_script))
		{
			success = true;
		}
	}
	else
	{
		success = true;
	}

	return success;
}

bool hs_parse_sleep(short function_index, long expression_index)
{
	bool success = false;
	long time_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 554, function_index==_hs_function_sleep);

	if (time_index!=NONE)
	{
		if (hs_parse(time_index, _hs_type_short_integer))
		{
			long script_name_index = hs_syntax_get(time_index)->next_node_index;

			if (script_name_index!=NONE)
			{
				if (hs_parse(script_name_index, _hs_type_script))
				{
					success = true;
				}
			}
			else
			{
				success = true;
			}
		}
	}
	else
	{
		hs_compile_globals.error_message = "the sleep call requires a time and, optionally, a script name.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_sleep_until(short function_index, long expression_index)
{
	bool success = false;
	long condition_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 593, function_index==_hs_function_sleep_until);

	condition_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	if (condition_index!=NONE)
	{
		long period_index = hs_syntax_get(condition_index)->next_node_index;

		success = hs_parse(condition_index, _hs_type_boolean);

		if (success && period_index!=NONE)
		{
			long expiration_index = hs_syntax_get(period_index)->next_node_index;

			success = hs_parse(period_index, _hs_type_short_integer);

			if (success && expiration_index!=NONE)
			{
				success = hs_parse(expiration_index, _hs_type_long_integer);
			}
		}
	}
	else
	{
		hs_compile_globals.error_message = "the sleep_until call requires a condition and, optionally, a period.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_inspect(short function_index, long expression_index)
{
	bool success = false;
	long argument_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 669, function_index==_hs_function_inspect);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &argument_index, expression_index))
	{
		hs_syntax_node *argument = hs_syntax_get(argument_index);

		if (hs_parse(argument_index, _hs_unparsed))
		{
			success = true;
		}
		else if (!hs_compile_globals.error_message)
		{
			hs_compile_globals.error_message = "this is not a global variable reference, function call, or script call.";
			hs_compile_globals.error_offset = argument->source_offset;
		}
	}

	return success;
}

bool hs_parse_object_cast_up(short function_index, long expression_index)
{
	bool success = false;
	long object_reference_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 696, function_index>=_hs_function_object_to_unit && function_index<=_hs_function_object_to_unit);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &object_reference_index, expression_index))
	{
		success = hs_parse(object_reference_index, _hs_type_object);
	}

	return success;
}

bool hs_verify_source_offset(long source_offset)
{
	bool success = true;

	if (source_offset<0 || source_offset>=hs_compile_globals.compiled_source_size)
	{
		hs_compile_globals.error_message = "bad source offset (you need to recompile.)";
		success = false;
	}

	return success;
}

bool hs_add_global(long expression_index)
{
	bool success = false;
	long type_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	long name_index;
	long initialization_index;

	if (type_index!=NONE &&
		(name_index = hs_syntax_get(type_index)->next_node_index)!=NONE &&
		(initialization_index = hs_syntax_get(name_index)->next_node_index)!=NONE &&
		hs_syntax_get(initialization_index)->next_node_index==NONE)
	{
		hs_syntax_node *type_node = hs_syntax_get(type_index);
		short type = string_list_find(
			hs_compile_globals.compiled_source + type_node->source_offset,
			NUMBER_OF_HS_NODE_TYPES,
			hs_type_names);

		if (hs_type_valid(type))
		{
			hs_syntax_node *name_node = hs_syntax_get(name_index);
			char const *global_name = hs_compile_globals.compiled_source + name_node->source_offset;

			if (strlen(global_name)>0 && strlen(global_name)<HS_MAXIMUM_NAME_SIZE)
			{
				if (hs_find_global_by_name(global_name)==NONE)
				{
					hs_compile_globals.disallow_blocks = true;
					hs_compile_globals.disallow_sets = true;

					if (hs_parse(initialization_index, type))
					{
						/* tag block elements can only be added in editor builds */
#ifdef TAG_BUILD
						scenario *scenario = global_scenario_get();
						short global_index = (short)tag_block_add_element(&scenario->hs_globals);

						if (global_index!=NONE)
						{
							hs_global_internal *global = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, hs_global_internal);

							csstrnzcpy(global->name, global_name, sizeof(global->name));
							global->type = type;
							global->initialization_expression_index = initialization_index;
							success = true;
						}
						else
						{
							hs_compile_globals.error_message = "i couldn't allocate space for this global.";
							hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
						}
#endif
					}

					hs_compile_globals.disallow_blocks = false;
					hs_compile_globals.disallow_sets = false;
				}
				else
				{
					hs_compile_globals.error_message = "there is already a variable by this name.";
					hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error_message = "i expected a global variable name less than 32 characters.";
				hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error_message = "this is not a valid type.";
			hs_compile_globals.error_offset = hs_syntax_get(type_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error_message = "i expected (global<type> <name> <initial value>)";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

short hs_count_children(long expression_index)
{
	hs_syntax_node *child;
	short result = 0;
	long child_index;

	child_index = hs_syntax_get(expression_index)->data;

	while (child_index!=NONE)
	{
		result++;
		child = hs_syntax_get(child_index);
		child_index = child->next_node_index;
	}

	return result;
}

bool hs_parse_ai_behavior(long expression_index)
{
#ifdef TAG_BUILD
	return true;
#else
	bool result = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	short bindex = behavior_index_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (bindex!=NONE)
	{
		expression->data = bindex;
		result = true;
	}
	else
	{
		hs_compile_globals.error_message = "not a valid behavior";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return result;
#endif
}

bool hs_parse_ai_orders(long expression_index)
{
#ifdef TAG_BUILD
	return true;
#else
	bool result = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *string = hs_compile_globals.compiled_source + expression->source_offset;
	short orders_index = orders_get_by_name(string);

	if (orders_index!=NONE)
	{
		expression->data = orders_index;
		result = true;
	}
	else
	{
		hs_compile_globals.error_message = "not a valid order";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return result;
#endif
}

__declspec(noinline) short string_list_find(char const *string, short list_count, char const *string_list[])
{
	short list_index;

	for (list_index = 0; list_index<list_count; list_index++)
	{
		if (!strcmp(string, string_list[list_index]))
		{
			return list_index;
		}
	}

	return NONE;
}


#include "hs_scenario_section.h"

bool hs_parse_wake(short function_index, long expression_index)
{
	bool success = false;
	long script_name_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 633, function_index==_hs_function_wake);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &script_name_index, expression_index))
	{
		hs_syntax_node *script_name_node = hs_syntax_get(script_name_index);

		if (hs_parse(script_name_index, _hs_type_script))
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(
				&reinterpret_cast<s_hs_scenario_section *>(global_scenario_get())->hs_scripts,
				*(short *)&script_name_node->data,
				hs_script);

			match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 643, script);

			if (script->script_type!=_hs_script_static &&
				script->script_type!=_hs_script_stub &&
				script->script_type!=_hs_script_command_script)
			{
				success = true;
			}
			else
			{
				hs_compile_globals.error_message = "this static script cannot be awakened.";
				hs_compile_globals.error_offset = script_name_node->source_offset;
			}
		}
	}

	return success;
}

bool hs_macro_function_parse(short function_index, long expression_index)
{
	bool success = true;
	short parameter_index;
	hs_function_definition const *definition = hs_function_get(function_index);
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(THIS_FILE, 2960, hs_type_valid(definition->return_type));

	for (parameter_index = 0;
		success && parameter_index<definition->formal_parameter_count && parameters_index!=NONE;
		parameter_index++)
	{
		hs_syntax_node const *parameter = hs_syntax_get(parameters_index);

		if (hs_parse(parameters_index, definition->formal_parameters[parameter_index]))
		{
			parameters_index = parameter->next_node_index;
		}
		else
		{
			if (parameter->type==_hs_type_string_id && TEST_BIT(hs_syntax_get(parameters_index)->flags, _hs_syntax_node_primitive_bit))
			{
				csnzprintf(
					hs_compile_globals.error_buffer,
					sizeof(hs_compile_globals.error_buffer),
					"this is not a valid string for '%s'",
					definition->name);
				hs_compile_globals.error_message = hs_compile_globals.error_buffer;
				hs_compile_globals.error_offset = parameter->source_offset;
			}

			success = false;
		}
	}

	if (success && (parameter_index!=definition->formal_parameter_count || parameters_index!=NONE))
	{
		csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the \"%s\" call requires exactly %d arguments.",
			definition->name,
			definition->formal_parameter_count);
		hs_compile_globals.error_message = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

// HS string slots are offsets into the source currently being compiled,
// or into the script string data stored immediately before the script block.
__declspec(noinline) void *tag_data_get_address(tag_data const *data);

char const *hs_string_argument(long const *value)
{
	char const *base = hs_compile_globals.compiled_source;
	if (!base)
	{
		s_hs_scenario_section const *scenario_data = reinterpret_cast<s_hs_scenario_section const *>(global_scenario_get());
		base = static_cast<char const *>(tag_data_get_address(&scenario_data->hs_string_data));
	}
	return base + *value;
}

string_id string_id_exists_exact(char const *string);
extern bool (*hs_type_primitive_parsers[NUMBER_OF_HS_NODE_TYPES])(long expression_index);
bool hs_add_script(long expression_index);
__declspec(noinline) bool hs_parse_primitive(long expression_index);
bool hs_parse_nonprimitive(long expression_index);
bool hs_parse_tag_block_element(long expression_index, char const *name_offset, long tag_index, tag_block *block, long element_size);
bool hs_parse_tag_block_element_string_id(long expression_index, string_id const *string_id_offset, long tag_index, tag_block *block, long element_size);
bool hs_parse_object_name(long expression_index);

bool hs_parse_debug_string(short function_index, long expression_index)
{
	bool success = true;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 716, (function_index>=_hs_function_debug_string__first) && (function_index<=_hs_function_debug_string__last));

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_string);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	return success;
}

bool hs_parse(long expression_index, short expected_type)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1396, !hs_compile_globals.error_message);
	match_assert(THIS_FILE, 1399, hs_type_valid(expected_type) || expected_type==_hs_special_form || expected_type==_hs_unparsed);

	if (expression->type==_hs_unparsed)
	{
		expression->type = expected_type;

		if (TEST_BIT(hs_syntax_get(expression_index)->flags, _hs_syntax_node_primitive_bit))
		{
			expression->constant_type = expected_type;
			success = hs_parse_primitive(expression_index);
		}
		else
		{
			success = hs_parse_nonprimitive(expression_index);
		}
	}

	return success;
}

bool hs_parse_primitive(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	bool success = false;

	match_assert(THIS_FILE, 1431, hs_type_valid(expression->type) || expression->type==_hs_special_form || expression->type==_hs_unparsed);

	if (expression->type==_hs_special_form)
	{
		hs_compile_globals.error_message = "i expected a script or variable definition.";
		hs_compile_globals.error_offset = expression->source_offset;
	}
	else if (expression->type==_hs_type_void)
	{
		hs_compile_globals.error_message = "the value of this expression (in a <void> slot) can never be used.";
		hs_compile_globals.error_offset = expression->source_offset;
	}
	else
	{
		if (!hs_compile_globals.variables_predetermined || TEST_BIT(expression->flags, _hs_syntax_node_variable_bit))
		{
			success = hs_parse_variable(expression_index);
		}

		if (!success
			&& expression->type
			&& !hs_compile_globals.error_message
			&& (!hs_compile_globals.variables_predetermined || !TEST_BIT(expression->flags, _hs_syntax_node_variable_bit)))
		{
			if (hs_type_primitive_parsers[expression->type])
			{
				success = hs_type_primitive_parsers[expression->type](expression_index);
			}
			else
			{
				csnzprintf(
					hs_compile_globals.error_buffer,
					sizeof(hs_compile_globals.error_buffer),
					"expressions of type %s are currently unsupported.",
					hs_type_names[expression->type]);
				hs_compile_globals.error_message = hs_compile_globals.error_buffer;
				hs_compile_globals.error_offset = expression->source_offset;
				success = false;
			}
		}
	}

	return success;
}

bool hs_parse_variable(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	bool success = false;

	match_assert(THIS_FILE, 1485, hs_type_valid(expression->type) || expression->type==_hs_unparsed);

	expression->data = hs_find_global_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (expression->data!=NONE)
	{
		short type = hs_global_get_type((short)expression->data);

		if (!expression->type || hs_can_cast(type, expression->type))
		{
			if (!expression->type)
			{
				expression->type = type;
			}

			SET_FLAG(expression->flags, _hs_syntax_node_variable_bit, true);
			success = true;
		}
		else
		{
			csnzprintf(
				hs_compile_globals.error_buffer,
				sizeof(hs_compile_globals.error_buffer),
				"i expected a value of type %s, but the variable %s has type %s",
				hs_type_names[expression->type],
				hs_global_get_name((short)expression->data),
				hs_type_names[type]);
			hs_compile_globals.error_message = hs_compile_globals.error_buffer;
			hs_compile_globals.error_offset = expression->source_offset;
		}
	}
	else if (hs_compile_globals.variables_predetermined)
	{
		hs_compile_globals.error_message = "this is not a valid variable name.";
		hs_compile_globals.error_offset = expression->source_offset;
		success = false;
	}

	return success;
}

static void hs_parse_call_predicate(long expression_index, bool *function_exists)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long predicate_index = hs_syntax_get(expression_index)->data;
	hs_syntax_node *predicate = hs_syntax_get(predicate_index);

	if (predicate->type!=_hs_function_name)
	{
		short num_arguments = hs_count_children(expression_index) - 1;

		expression->function_index = hs_find_function_by_name(
			hs_compile_globals.compiled_source + predicate->source_offset,
			num_arguments);
		predicate->type = _hs_function_name;

		if (expression->function_index==NONE)
		{
			expression->script_index = hs_find_script_by_name(hs_compile_globals.compiled_source + predicate->source_offset);

			if (expression->script_index!=NONE)
			{
				SET_FLAG(expression->flags, _hs_syntax_node_script_bit, true);
			}
			else if (function_exists)
			{
				if (hs_find_function_by_name(hs_compile_globals.compiled_source + predicate->source_offset, NONE)!=NONE)
				{
					*function_exists = true;
				}
				else
				{
					*function_exists = false;
				}
			}
		}
		else if (function_exists)
		{
			*function_exists = true;
		}

		predicate->function_index = expression->function_index;
	}
	else
	{
		match_assert(THIS_FILE, 1585, predicate->function_index!=NONE);
		expression->function_index = predicate->function_index;
	}
}

bool hs_parse_nonprimitive(long expression_index)
{
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long predicate_index = hs_syntax_get(expression_index)->data;
	hs_syntax_node *predicate = hs_syntax_get(predicate_index);

	match_assert(THIS_FILE, 1605, hs_type_valid(expression->type) || expression->type==_hs_special_form || expression->type==_hs_unparsed);

	hs_compile_globals.indent++;

	if (TEST_BIT(hs_syntax_get(predicate_index)->flags, _hs_syntax_node_primitive_bit))
	{
		if (expression->type==_hs_special_form)
		{
			if (!strcmp(hs_compile_globals.compiled_source + predicate->source_offset, "global"))
			{
				success = hs_add_global(expression_index);
			}
			else if (!strcmp(hs_compile_globals.compiled_source + predicate->source_offset, "script"))
			{
				success = hs_add_script(expression_index);
			}
			else
			{
				hs_compile_globals.error_message = "i expected \"script\" or \"global\".";
				hs_compile_globals.error_offset = predicate->source_offset;
			}
		}
		else
		{
			bool function_exists = false;

			hs_parse_call_predicate(expression_index, &function_exists);

			if (expression->function_index!=NONE)
			{
				if (TEST_BIT(expression->flags, _hs_syntax_node_script_bit))
				{
					hs_script *script = TAG_BLOCK_GET_ELEMENT(
						&global_scenario_get()->hs_scripts,
						expression->script_index,
						hs_script);

					match_assert(THIS_FILE, 1647, script);

					if (script->script_type==_hs_script_static || script->script_type==_hs_script_stub)
					{
						if (!expression->type || hs_can_cast(script->return_type, expression->type))
						{
							if (!expression->type)
							{
								expression->type = script->return_type;
							}

							success = true;
						}
						else
						{
							csnzprintf(
								hs_compile_globals.error_buffer,
								sizeof(hs_compile_globals.error_buffer),
								"i expected a %s, but this script returns a %s.",
								hs_type_names[expression->type],
								hs_type_names[script->return_type]);
							hs_compile_globals.error_message = hs_compile_globals.error_buffer;
							hs_compile_globals.error_offset = expression->source_offset;
						}
					}
					else
					{
						hs_compile_globals.error_message = "this is not a static script.";
						hs_compile_globals.error_offset = expression->source_offset;
					}
				}
				else
				{
					hs_function_definition const *function = hs_function_get(expression->function_index);

					if (!expression->type || hs_can_cast(function->return_type, expression->type))
					{
						if (hs_compile_globals.disallow_blocks
							&& (expression->function_index==_hs_function_sleep || expression->function_index==_hs_function_sleep_until))
						{
							hs_compile_globals.error_message = "it is illegal to block in this context.";
							hs_compile_globals.error_offset = expression->source_offset;
						}
						else if (hs_compile_globals.disallow_sets && expression->function_index==_hs_function_set)
						{
							hs_compile_globals.error_message = "it is illegal to set the value of variables in this context.";
							hs_compile_globals.error_offset = expression->source_offset;
						}
						else
						{
							if (!expression->type && function->return_type!=_hs_passthrough)
							{
								expression->type = function->return_type;
							}

							match_assert(THIS_FILE, 1715, function->parse);
							success = function->parse(expression->function_index, expression_index);
						}
					}
					else
					{
						csnzprintf(
							hs_compile_globals.error_buffer,
							sizeof(hs_compile_globals.error_buffer),
							"i expected a %s, but this function returns a %s.",
							hs_type_names[expression->type],
							hs_type_names[function->return_type]);
						hs_compile_globals.error_message = hs_compile_globals.error_buffer;
						hs_compile_globals.error_offset = expression->source_offset;
					}
				}
			}
			else
			{
				if (function_exists)
				{
					hs_compile_globals.error_message = "wrong number of arguments for function";
					hs_compile_globals.error_offset = predicate->source_offset;
				}
				else
				{
					hs_compile_globals.error_message = "this is not a valid function or script name.";
					hs_compile_globals.error_offset = predicate->source_offset;
				}
			}
		}
	}
	else
	{
		csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"i expected %s, but i got an expression.",
			expression->type==_hs_special_form ? "\"script\" or \"global\"" : "a function name");
		hs_compile_globals.error_message = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = predicate->source_offset;
	}

	hs_compile_globals.indent--;

	return success;
}

bool hs_parse_boolean(long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *source = hs_compile_globals.compiled_source + expression->source_offset;
	bool result;

	match_assert(THIS_FILE, 1763, expression->type==_hs_type_boolean);
	match_assert(THIS_FILE, 1764, expression->constant_type==expression->type);

	if (!strcmp(source, "true") || !strcmp(source, "on") || !strcmp(source, "1"))
	{
		result = true;
	}
	else if (!strcmp(source, "false") || !strcmp(source, "off") || !strcmp(source, "0"))
	{
		result = false;
	}
	else
	{
		result = false;
		hs_compile_globals.error_message = "i expected \"true\" or \"false\".";
		hs_compile_globals.error_offset = expression->source_offset;
		success = false;
	}

	*(bool *)&expression->data = result;

	return success;
}

bool hs_parse_string(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1872, expression->type==_hs_type_string);
	match_assert(THIS_FILE, 1873, expression->constant_type==expression->type);

	expression->data = expression->source_offset;

	return true;
}

bool hs_parse_script(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	short script_index;
	bool success = false;

	match_assert(THIS_FILE, 1887, expression->type==_hs_type_script);
	match_assert(THIS_FILE, 1888, expression->constant_type==expression->type);

	script_index = hs_find_script_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (script_index!=NONE)
	{
		*(short *)&expression->data = script_index;
		success = true;
	}
	else
	{
		hs_compile_globals.error_message = "this is not a valid script name.";
		hs_compile_globals.error_offset = expression->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_string_id(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	bool success;
	string_id parsed_string_id;

	match_assert(THIS_FILE, 1912, expression->type==_hs_type_string_id);
	match_assert(THIS_FILE, 1913, expression->constant_type==expression->type);

	success = false;
	parsed_string_id = string_id_exists(hs_compile_globals.compiled_source + expression->source_offset);

	if (parsed_string_id!=NONE)
	{
		expression->data = parsed_string_id;
		success = true;
	}
	else
	{
		hs_compile_globals.error_message = "this is not a valid string parameter.";
		hs_compile_globals.error_offset = expression->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_tag_reference(long expression_index)
{
	unsigned long group_tag;
	short reference_index;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	scenario *scenario = global_scenario_get();
	char const *name = hs_compile_globals.compiled_source + expression->source_offset;

	match_assert(THIS_FILE, 2215, HS_TYPE_IS_TAG_REFERENCE(expression->type));

	group_tag = hs_tag_reference_type_group_tags[expression->type - FIRST_HS_TAG_REFERENCE_TYPE];

	for (reference_index = 0; reference_index<scenario->hs_references.count; reference_index++)
	{
		hs_tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->hs_references, reference_index, hs_tag_reference);

		if (reference->reference.index!=NONE &&
			!strcmp(tag_get_name(reference->reference.index), name) &&
			reference->reference.group_tag==group_tag)
		{
			expression->data = reference->reference.index;
			break;
		}
	}

	if (expression->data==NONE && !hs_compile_globals.permanent)
	{
		expression->data = tag_loaded(group_tag, name);
	}

	return true;
}

bool hs_parse_enum(long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	if (HS_TYPE_IS_ENUM(expression->type) && expression->constant_type==expression->type)
	{
		hs_enum_definition const *enum_definition = &hs_enum_table[expression->type - FIRST_HS_ENUM_TYPE];
		short enum_index;

		match_assert(THIS_FILE, 2258, enum_definition->count);

		for (enum_index = 0; enum_index<enum_definition->count; enum_index++)
		{
			if (!stricmp(hs_compile_globals.compiled_source + expression->source_offset, enum_definition->identifiers[enum_index]))
			{
				break;
			}
		}

		if (enum_index==enum_definition->count)
		{
			csnzprintf(hs_compile_globals.error_buffer, sizeof(hs_compile_globals.error_buffer), "%s must be ", hs_type_names[expression->type]);

			for (enum_index = 0; enum_index<enum_definition->count - 1; enum_index++)
			{
				csstrnzcat(hs_compile_globals.error_buffer, "\"", sizeof(hs_compile_globals.error_buffer));
				csstrnzcat(hs_compile_globals.error_buffer, enum_definition->identifiers[enum_index], sizeof(hs_compile_globals.error_buffer));
				csstrnzcat(hs_compile_globals.error_buffer, "\", ", sizeof(hs_compile_globals.error_buffer));
			}

			if (enum_definition->count>1)
			{
				csstrnzcat(hs_compile_globals.error_buffer, "or ", sizeof(hs_compile_globals.error_buffer));
			}

			csstrnzcat(hs_compile_globals.error_buffer, "\"", sizeof(hs_compile_globals.error_buffer));
			csstrnzcat(hs_compile_globals.error_buffer, enum_definition->identifiers[enum_index], sizeof(hs_compile_globals.error_buffer));
			csstrnzcat(hs_compile_globals.error_buffer, "\".", sizeof(hs_compile_globals.error_buffer));
			hs_compile_globals.error_message = hs_compile_globals.error_buffer;
			hs_compile_globals.error_offset = expression->source_offset;
			success = false;
		}

		*(short *)&expression->data = enum_index;
	}
	else
	{
		csnzprintf(hs_compile_globals.error_buffer, sizeof(hs_compile_globals.error_buffer), "corrupt enum expression (type %d constant-type %d)", expression->type, expression->constant_type);
		hs_compile_globals.error_message = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = expression->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_tag_block_element(long expression_index, char const *name_offset, long tag_index, tag_block *block, long element_size)
{
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long offset = static_cast<long>(reinterpret_cast<ptrdiff_t>(name_offset));

	match_assert(THIS_FILE, 2320, element_size<=SHORT_MAX);
	match_assert(THIS_FILE, 2321, offset+(k_tag_string_length-1)<element_size);

	{
		long block_index;

		for (block_index = 0; block_index<block->count; block_index++)
		{
			char *element = (char *)tag_block_get_element_with_size(block, block_index, element_size);

			if (!stricmp(element + offset, hs_compile_globals.compiled_source + expression->source_offset))
			{
				expression->data = block_index;
				success = true;
				break;
			}
		}
	}

	if (success)
	{
		if (hs_compile_globals.permanent)
		{
			if (tag_index!=global_scenario_index)
			{
				tag_group_dependencies_register_dependency(global_scenario_index, tag_index);
			}
			else
			{
				editor_register_script_referenced_block(block);
			}
		}
	}
	else
	{
		csnzprintf(hs_compile_globals.error_buffer, sizeof(hs_compile_globals.error_buffer), "this is not a valid %s name", hs_type_names[expression->type]);
		hs_compile_globals.error_message = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

bool hs_parse_tag_block_element_string_id(long expression_index, string_id const *string_id_offset, long tag_index, tag_block *block, long element_size)
{
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long offset = static_cast<long>(reinterpret_cast<ptrdiff_t>(string_id_offset));

	match_assert(THIS_FILE, 2373, element_size<=SHORT_MAX);
	match_assert(THIS_FILE, 2374, offset+(k_tag_string_length-1)<element_size);

	{
		long block_index;

		for (block_index = 0; block_index<block->count; block_index++)
		{
			char *element = (char *)tag_block_get_element_with_size(block, block_index, element_size);
			string_id name_id = *(string_id *)(element + offset);

			if (name_id==string_id_exists_exact(hs_compile_globals.compiled_source + expression->source_offset))
			{
				expression->data = block_index;
				success = true;
				break;
			}
		}
	}

	if (success)
	{
		if (hs_compile_globals.permanent)
		{
			if (tag_index!=global_scenario_index)
			{
				tag_group_dependencies_register_dependency(global_scenario_index, tag_index);
			}
			else
			{
				editor_register_script_referenced_block(block);
			}
		}
	}
	else
	{
		csnzprintf(hs_compile_globals.error_buffer, sizeof(hs_compile_globals.error_buffer), "this is not a valid %s name", hs_type_names[expression->type]);
		hs_compile_globals.error_message = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

bool hs_parse_trigger_volume(long expression_index)
{
	match_assert(THIS_FILE, 2437, hs_syntax_get(expression_index)->type==_hs_type_trigger_volume);

	return hs_parse_tag_block_element_string_id(
		expression_index,
		&((scenario_trigger_volume *)NULL)->name,
		global_scenario_index,
		&global_scenario_get()->trigger_volumes,
		sizeof(scenario_trigger_volume));
}

bool hs_parse_cutscene_flag(long expression_index)
{
	match_assert(THIS_FILE, 2445, hs_syntax_get(expression_index)->type==_hs_type_cutscene_flag);

	return hs_parse_tag_block_element(
		expression_index,
		&((scenario_cutscene_flag *)NULL)->name[0],
		global_scenario_index,
		&global_scenario_get()->cutscene_flags,
		sizeof(scenario_cutscene_flag));
}

bool hs_parse_cutscene_camera_point(long expression_index)
{
	match_assert(THIS_FILE, 2453, hs_syntax_get(expression_index)->type==_hs_type_cutscene_camera_point);

	return hs_parse_tag_block_element(
		expression_index,
		&((scenario_cutscene_camera_point *)NULL)->name[0],
		global_scenario_index,
		&global_scenario_get()->cutscene_camera_points,
		sizeof(scenario_cutscene_camera_point));
}

bool hs_parse_cutscene_title(long expression_index)
{
	match_assert(THIS_FILE, 2461, hs_syntax_get(expression_index)->type==_hs_type_cutscene_title);

	return hs_parse_tag_block_element_string_id(
		expression_index,
		&((s_scenario_cutscene_title *)NULL)->name,
		global_scenario_index,
		&global_scenario_get()->cutscene_chapter_titles,
		sizeof(s_scenario_cutscene_title));
}

bool hs_parse_cutscene_recording(long expression_index)
{
	match_assert(THIS_FILE, 2469, hs_syntax_get(expression_index)->type==_hs_type_cutscene_recording);

	return hs_parse_tag_block_element(
		expression_index,
		((recorded_animation_definition *)NULL)->name,
		global_scenario_index,
		&global_scenario_get()->recorded_animations,
		sizeof(recorded_animation_definition));
}

bool hs_parse_device_group(long expression_index)
{
	bool success;

	match_assert(THIS_FILE, 2477, hs_syntax_get(expression_index)->type==_hs_type_device_group);

	success = hs_parse_tag_block_element(
		expression_index,
		((scenario_device_group *)NULL)->name,
		global_scenario_index,
		&global_scenario_get()->device_groups,
		sizeof(scenario_device_group));

	if (success)
	{
		hs_syntax_node *expression = hs_syntax_get(expression_index);

		expression->data = device_group_get_from_scenario_index((short)expression->data);
	}

	return success;
}

bool hs_parse_ai(long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 2497, hs_syntax_get(expression_index)->type==_hs_type_ai);
	match_assert(THIS_FILE, 2498, expression->constant_type==expression->type);

#ifndef TAG_BUILD
	success = ai_index_from_string(
		global_scenario_get(),
		hs_compile_globals.compiled_source + expression->source_offset,
		(long *)&expression->data);
#endif

	if (!success)
	{
		hs_compile_globals.error_message = "this is not a valid ai squad or squad group";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

bool hs_parse_ai_command_list(long expression_index)
{
	match_assert(THIS_FILE, 2514, hs_syntax_get(expression_index)->type==_hs_type_ai_command_list);

	return false;
}

bool hs_parse_starting_profile(long expression_index)
{
	match_assert(THIS_FILE, 2632, hs_syntax_get(expression_index)->type==_hs_type_starting_profile);

	return hs_parse_tag_block_element(
		expression_index,
		((scenario_starting_profile *)NULL)->name,
		global_scenario_index,
		&global_scenario_get()->starting_profiles,
		sizeof(scenario_starting_profile));
}

bool hs_parse_conversation(long expression_index)
{
#ifdef TAG_BUILD
	return true;
#else
	match_assert(THIS_FILE, 2640, hs_syntax_get(expression_index)->type==_hs_type_conversation);

	return hs_parse_tag_block_element(
		expression_index,
		((ai_conversation *)NULL)->name,
		global_scenario_index,
		&global_scenario_get()->ai_conversations,
		sizeof(ai_conversation));
#endif
}

bool hs_parse_structure_bsp(long expression_index)
{
	match_assert(THIS_FILE, 2648, hs_syntax_get(expression_index)->type==_hs_type_structure_bsp);

	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *structure_bsp_name = hs_compile_globals.compiled_source + expression->source_offset;
	bool name_is_full_path = tag_name_strip_path(structure_bsp_name)!=structure_bsp_name;
	short structure_bsp_index = scenario_get_structure_bsp_reference_index_by_name(global_scenario_get(), structure_bsp_name, !name_is_full_path);

	if (structure_bsp_index!=NONE)
	{
		expression->data = structure_bsp_index;
		success = true;
	}
	else
	{
		hs_compile_globals.error_message = "this is not a valid structure bsp name.";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

bool hs_parse_object_name(long expression_index)
{
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	short name_index;

	match_assert(THIS_FILE, 2677, HS_TYPE_IS_OBJECT_NAME(expression->type));

	name_index = scenario_object_name_index_from_string(
		global_scenario_get(),
		hs_compile_globals.compiled_source + expression->source_offset);

	if (name_index!=NONE)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2684, global_scenario_get())->object_names, name_index, scenario_object_name);

		if (object_name->runtime_object_type!=NONE)
		{
			if (object_name->runtime_scenario_datum_index!=NONE)
			{
				if (FLAG(object_name->runtime_object_type) & hs_object_type_masks[expression->type - FIRST_HS_OBJECT_NAME_TYPE])
				{
					*(short *)&expression->data = name_index;
					success = true;
				}
				else
				{
					csnzprintf(
						hs_compile_globals.error_buffer,
						sizeof(hs_compile_globals.error_buffer),
						"this is not an object of type %s.",
						hs_type_names[expression->type]);
					hs_compile_globals.error_message = hs_compile_globals.error_buffer;
					hs_compile_globals.error_offset = expression->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error_message = "this object no longer exists in the scenario.";
				hs_compile_globals.error_offset = expression->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error_message = "no object exists with this name.";
			hs_compile_globals.error_offset = expression->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error_message = "this is not a valid object name.";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

bool hs_parse_object(long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 2733, HS_TYPE_IS_OBJECT(expression->type));

	if (!strcmp(hs_compile_globals.compiled_source + expression->source_offset, "none"))
	{
		expression->data = NONE;
	}
	else
	{
		expression->type += NUMBER_OF_HS_OBJECT_TYPES;
		expression->constant_type = expression->type;
		success = hs_parse_object_name(expression_index);
		expression->type -= NUMBER_OF_HS_OBJECT_TYPES;
	}

	return success;
}

bool hs_parse_navpoint(long expression_index)
{
#ifdef TAG_BUILD
	bool success = false;

	return success;
#else
	bool success = false;

	match_assert(THIS_FILE, 2757, hs_syntax_get(expression_index)->type==_hs_type_navpoint);

	if (interface_get_tag_index(_interface_hud_globals)!=NONE)
	{
		long hud_globals_index = interface_get_tag_index(_interface_hud_globals);
		hud_globals_definition *hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, hud_globals_index);

		match_assert(THIS_FILE, 2762, hud_globals);

		success = hs_parse_tag_block_element(
			expression_index,
			((hud_waypoint_arrow *)NULL)->name,
			hud_globals_index,
			&hud_globals->waypoint.arrows,
			sizeof(hud_waypoint_arrow));
	}

	return success;
#endif
}

bool hs_parse_style(long expression_index)
{
#ifdef TAG_BUILD
	bool success = false;

	return success;
#else
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 2831, hs_syntax_get(expression_index)->type==_hs_type_style);
	match_assert(THIS_FILE, 2832, expression->constant_type==expression->type);

	char *style_name = hs_compile_globals.compiled_source + expression->source_offset;
	long style_index = style_get_by_name(style_name);

	if (style_index!=NONE)
	{
		expression->data = style_index;
		success = true;
	}
	else
	{
		hs_compile_globals.error_message = "invalid style";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
#endif
}

bool hs_parse_hud_message(long expression_index)
{
#ifdef TAG_BUILD
	bool success = false;

	return success;
#else
	bool success = false;

	match_assert(THIS_FILE, 2855, hs_syntax_get(expression_index)->type==_hs_type_hud_message);

	if (global_scenario_get()->hud_messages.index!=NONE)
	{
		hud_state_messages *hud_messages = (hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, global_scenario_get()->hud_messages.index);

		success = hs_parse_tag_block_element(
			expression_index,
			((hud_state_message_definition *)NULL)->name,
			global_scenario_get()->hud_messages.index,
			&hud_messages->messages,
			sizeof(hud_state_message_definition));
	}

	return success;
#endif
}

bool hs_parse_object_list(long expression_index)
{
	bool success;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 2872, expression->type==_hs_type_object_list);

	expression->constant_type = _hs_type_object_name;
	expression->type = _hs_type_object_name;
	success = hs_parse_object_name(expression_index);
	expression->type = _hs_type_object_list;

	return success;
}

bool hs_parse_real(long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *c = hs_compile_globals.compiled_source + expression->source_offset;
	bool decimal = false;

	match_assert(THIS_FILE, 1800, expression->type==_hs_type_real);
	match_assert(THIS_FILE, 1801, expression->constant_type==expression->type);

	if (*c=='-')
	{
		c++;
	}

	for (; *c; c++)
	{
		if (!isdigit((byte)*c))
		{
			/* the first decimal point is accepted by setting the flag inside the test */
			if (decimal || *c!='.' || !(decimal = true))
			{
				hs_compile_globals.error_message = "this is not a valid real number.";
				hs_compile_globals.error_offset = expression->source_offset;
				success = false;
				break;
			}
		}
	}

	*(real *)&expression->data = (real)atof(hs_compile_globals.compiled_source + expression->source_offset);

	return success;
}

bool hs_parse_integer(long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long result;
	char const *c = hs_compile_globals.compiled_source + expression->source_offset;

	match_assert(THIS_FILE, 1833, expression->type==_hs_type_short_integer || expression->type==_hs_type_long_integer);
	match_assert(THIS_FILE, 1834, expression->constant_type==expression->type);

	if (*c=='-')
	{
		c++;
	}

	for (; *c; c++)
	{
		if (!isdigit((byte)*c))
		{
			hs_compile_globals.error_message = "this is not a valid integer.";
			hs_compile_globals.error_offset = expression->source_offset;
			success = false;
			break;
		}
	}

	result = atoi(hs_compile_globals.compiled_source + expression->source_offset);

	if (success && expression->type!=_hs_type_long_integer && (result>SHORT_MAX || result<SHORT_MIN))
	{
		hs_compile_globals.error_message = "shorts must be in the range [-32767, 32768].";
		hs_compile_globals.error_offset = expression->source_offset;
		success = false;
	}

	if (expression->type==_hs_type_long_integer)
	{
		expression->data = result;
	}
	else
	{
		*(short *)&expression->data = (short)result;
	}

	return success;
}

bool hs_parse_ai_command_script(long expression_index)
{
	bool result = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long script_index = hs_find_script_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (script_index!=NONE)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);

		if (script->script_type==_hs_script_command_script)
		{
			expression->data = script_index;
			result = true;
		}
		else
		{
			hs_compile_globals.error_message = "script is not a command-script";
			hs_compile_globals.error_offset = expression->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error_message = "this is not a valid command list script";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return result;
}

bool hs_parse_point_ref(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	bool success = false;

	match_assert(THIS_FILE, 2779, hs_syntax_get(expression_index)->type==_hs_type_point_ref);
	match_assert(THIS_FILE, 2780, expression->constant_type==expression->type);

	char *point_ref = hs_compile_globals.compiled_source + expression->source_offset;
	char *separator = strrchr(point_ref, '/');

	if (!separator)
	{
		short set_index = cs_point_set_index_by_name(point_ref);

		if (set_index!=NONE)
		{
			expression->data = ((set_index & 0xffff) << 16) | (NONE & 0xffff);
			success = true;
		}
	}
	else if (separator - point_ref < HS_MAXIMUM_NAME_SIZE)
	{
		char namebuf[HS_MAXIMUM_NAME_SIZE];

		strncpy_s(namebuf, sizeof(namebuf), point_ref, separator - point_ref);
		namebuf[separator - point_ref] = 0;

		short set_index = cs_point_set_index_by_name(namebuf);
		short point_index = NONE;

		if (set_index!=NONE)
		{
			point_index = cs_point_index_by_name(cs_get_point_set(set_index), separator + 1);

			if (point_index>=0)
			{
				expression->data = ((set_index & 0xffff) << 16) | (point_index & 0xffff);
				success = true;
			}
		}
	}

	if (!success)
	{
		hs_compile_globals.error_message = "this is not a valid point reference";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

#undef memcmp
static __declspec(noinline) bool hs_unit_seat_mappings_match(s_hs_unit_seat_mapping const &lhs, s_hs_unit_seat_mapping const &rhs)
{
	return memcmp(&lhs, &rhs, sizeof(s_hs_unit_seat_mapping)) == 0;
}

// Search the existing seat mappings for a contiguous match.
template<typename T, typename Predicate>
inline T hs_seat_search(T begin, T end, T pattern, T pattern_end, Predicate equal)
{
	ptrdiff_t count = pattern_end - pattern;
	if (end - begin >= count)
	{
		T last = end - count;
		for (;; ++begin)
		{
			T left = begin;
			T right = pattern;
			while (right != pattern_end && equal(*left, *right))
			{
				++left;
				++right;
			}

			if (right == pattern_end)
			{
				return begin;
			}

			if (begin == last)
			{
				break;
			}
		}
	}
	return end;
}

bool hs_parse_unit_seat_mapping(long expression_index)
{
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	bool success;
	char const *seat_substring;

	match_assert(THIS_FILE, 1945, expression->type==_hs_type_unit_seat_mapping);
	match_assert(THIS_FILE, 1946, expression->constant_type==expression->type);

	success = false;
	seat_substring = hs_compile_globals.compiled_source + expression->source_offset;

	if (!*seat_substring)
	{
		expression->data = NONE;
		success = true;
	}
	else
	{
		bool valid_mappings = true;
		c_static_stack<s_hs_unit_seat_mapping, 256> unit_seat_mapping_stack;
		tag_iterator unit_iterator;
		long tag_index;

		tag_iterator_new(&unit_iterator, UNIT_DEFINITION_TAG);
		while ((tag_index = tag_iterator_next(&unit_iterator))!=NONE)
		{
			s_hs_unit_seat_mapping potential_mapping;

			potential_mapping.unit_definition_index = tag_index;
			if (hs_get_unit_seats_from_substring(tag_index, seat_substring, &potential_mapping.unit_seats))
			{
				if (!unit_seat_mapping_stack.full())
				{
					unit_seat_mapping_stack.push_back(potential_mapping);
				}
				else
				{
					hs_compile_globals.error_message = "too many units match this seat substring";
					valid_mappings = false;
					break;
				}
			}
		}

		if (valid_mappings)
		{
			if (unit_seat_mapping_stack.count() > 0)
			{
				scenario *scenario = global_scenario_get();
				long seat_mapping_start_index = NONE;
				long seat_mapping_count = unit_seat_mapping_stack.count();

				if (scenario->hs_unit_seats.count > 0)
				{
					s_hs_unit_seat_mapping const *current_seat_mapping_start = TAG_BLOCK_GET_RANGE(&scenario->hs_unit_seats, 0, scenario->hs_unit_seats.count, s_hs_unit_seat_mapping const);
					s_hs_unit_seat_mapping const *current_seat_mapping_end = &current_seat_mapping_start[scenario->hs_unit_seats.count];
					s_hs_unit_seat_mapping const *new_seat_mapping_start = unit_seat_mapping_stack.get_elements();
					s_hs_unit_seat_mapping const *new_seat_mapping_end = &new_seat_mapping_start[seat_mapping_count];
					s_hs_unit_seat_mapping const *seat_match_start = hs_seat_search(current_seat_mapping_start, current_seat_mapping_end, new_seat_mapping_start, new_seat_mapping_end, hs_unit_seat_mappings_match);

					if (seat_match_start!=current_seat_mapping_end)
					{
						seat_mapping_start_index = seat_match_start - current_seat_mapping_start;
					}
				}

				if (seat_mapping_start_index!=NONE)
				{
					expression->data = hs_encode_unit_seat_mapping(seat_mapping_start_index, seat_mapping_count);
					success = true;
				}
			}
			else
			{
				hs_compile_globals.error_message = "no units match this seat substring";
			}
		}
	}

	return success;
}
