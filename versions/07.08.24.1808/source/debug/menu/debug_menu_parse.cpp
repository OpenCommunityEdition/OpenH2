/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "debug/menu/debug_menu_item_hs_command.h"
#include "debug/menu/debug_menu_item_type.h"
#include "debug/menu/debug_menu_parse.h"
#include "debug/menu/debug_menu_scroll.h"
#include "debug/menu/debug_menu_value_hs_global_external.h"
#include "hs/hs.h"
#include "math/real_math.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\debug\\menu\\debug_menu_parse.cpp"

enum
{
	k_menu_visible_item_count = 12
};

enum e_parse_state
{
	_parse_state_none = 0,
	_parse_state_reading_tag,
	_parse_state_reading_open_tag,
	_parse_state_reading_close_tag,
	_parse_state_reading_property,
	_parse_state_reading_property_found_eqauls,
	_parse_state_reading_menu_items,
	_parse_state_reading_string,
	_parse_state_reading_escape_character,
	_parse_state_reading_number
};

enum e_parse_action
{
	_parse_action_none = 0,
	_parse_action_advance,
	_parse_action_built_menu
};

/* The two slashes are swapped, in the error messages as well. */
enum e_symbols
{
	_symbol_random_whitespace = (char)0xCD, /* uninitialized memory */
	_symbol_tab = '\t',
	_symbol_white_space = ' ',
	_symbol_quote = '"',
	_symbol_minus = '-',
	_symbol_period = '.',
	_symbol_back_slash = '/',
	_symbol_less_than = '<',
	_symbol_equals = '=',
	_symbol_greater_than = '>',
	_symbol_forward_slash = '\\'
};

enum e_tokens
{
	_token_none = 0,
	_token_min,
	_token_max,
	_token_inc,
	_token_menu,
	_token_item,
	_token_caption,
	_token_name,
	_token_variable,
	_token_color,
	_token_type,
	_token_global,
	_token_command,
	_token_eol_0,
	_token_eol_1,
	_token_eol_2,
	_token_eol_3,
	k_num_tokens
};

enum e_property_owners
{
	_property_owner_none = 0,
	_property_owner_item,
	_property_owner_menu
};

enum e_property_types
{
	_property_type_none = 0,
	_property_type_type,
	_property_type_color,
	_property_type_caption,
	_property_type_name,
	_property_type_variable,
	_property_type_min,
	_property_type_max,
	_property_type_inc
};

enum e_item_types
{
	_item_type_none = 0,
	_item_type_hs_variable_global,
	_item_type_command
};

/* ---------- macros */

#define GET_STATE parse_stack[stack_index]

#define PUSH_STATE(line, state) \
	{ \
		match_assert(THIS_FILE, line, stack_index < stack_size - 1); \
		stack_index++; \
		GET_STATE = state; \
	}

#define POP_STATE(line) \
	{ \
		match_assert(THIS_FILE, line, stack_index > 0); \
		stack_index--; \
	}

#define PARSE_ERROR(message) \
	{ \
		error_sub_string = message; \
		goto parse_error; \
	}

#define PARSE_VERIFY(expression) \
	if (!(expression)) \
	{ \
		PARSE_ERROR(#expression); \
	}

#define TO_LOWER(character) (IN_RANGE(character, 'A', 'Z') ? (character) + ('a' - 'A') : (character))

/* ---------- structures */

struct s_parser_state
{
	enum
	{
		k_string_length = 128
	};

	void reset()
	{
		m_has_name = false;
		m_has_color = false;
		m_has_variable = false;
		m_has_caption = false;
		m_has_min = false;
		m_has_max = false;
		m_has_inc = false;
		m_has_item_type = false;
		m_current_property_type = _property_type_none;
		m_current_property_owner = _property_owner_none;
	}

	short m_current_property_type;
	e_property_owners m_current_property_owner;
	char m_string_buffer[k_string_length];
	short m_string_buffer_index;
	char m_number_buffer[k_string_length];
	short m_number_buffer_index;
	bool m_has_name;
	char m_name[k_string_length];
	bool m_has_color;
	char m_color[k_string_length];
	bool m_has_variable;
	char m_variable[k_string_length];
	bool m_has_caption;
	char m_caption[k_string_length];
	bool m_has_min;
	real m_min;
	bool m_has_max;
	real m_max;
	bool m_has_inc;
	real m_inc;
	bool m_has_item_type;
	e_item_types m_item_type;
};

/* ---------- prototypes */

static char const *debug_menu_build_recursive(char const *&file, c_debug_menu *menu, long *line_count, char *error_buffer, long error_buffer_length);
static void debug_menu_display_error(char const *input_error, bool fatal);
static void debug_menu_store_string_property(int stack_size, int &stack_index, e_parse_state *parse_stack);
static void debug_menu_store_number_property(int stack_size, int &stack_index, e_parse_state *parse_stack);
static e_item_types token_to_item_type(e_tokens token);
static char const *debug_menu_build_item(c_debug_menu *menu, char *error_buffer, long error_buffer_length);
static char const *debug_menu_build_item_hs_variable_global(c_debug_menu *menu, char *error_buffer, long error_buffer_length);
static char const *debug_menu_build_item_command(c_debug_menu *menu, char *error_buffer, long error_buffer_length);
static c_debug_menu *debug_menu_build_menu(c_debug_menu *menu, char *error_buffer, long error_buffer_length);
static bool string_in_string_case_insensitive(char const *source, char const *find);

/* ---------- globals */

char const *g_token_names[k_num_tokens] =
{
	"none",
	"min",
	"max",
	"inc",
	"menu",
	"item",
	"caption",
	"name",
	"variable",
	"color",
	"type",
	"global",
	"command",
	"\r\n",
	"\n\r",
	"\r",
	"\n"
};

static s_parser_state g_parser_state;

/* ---------- public code */

void debug_menu_parse(c_debug_menu *root_menu, char const *file_name)
{
	FILE *file;
	char error_message[1024];

	match_assert(THIS_FILE, 900, file_name != NULL);
	match_assert(THIS_FILE, 901, root_menu != NULL);

	file = NULL;
	if (fopen_s(&file, file_name, "rt") == 0)
	{
		long size;
		char *buffer;
		char *file_data;
		long line_count;
		long read_size;

		fseek(file, 0, SEEK_END);
		size = ftell(file);
		fseek(file, 0, SEEK_SET);

		buffer = (char *)match_malloc(THIS_FILE, 914, size + 1);
		file_data = buffer;
		line_count = 1;

		read_size = fread(file_data, 1, size, file);
		match_assert(THIS_FILE, 920, read_size <= size);
		file_data[read_size] = '\0';
		fclose(file);

		debug_menu_build_recursive((char const *&)file_data, root_menu, &line_count, error_message, sizeof(error_message));

		match_free(THIS_FILE, 926, buffer);
	}
}

/* ---------- private code */

static char const *debug_menu_build_recursive(char const *&file, c_debug_menu *menu, long *line_count, char *error_buffer, long error_buffer_length)
{
	char const *error_result = NULL;
	char const *error_sub_string = NULL;
	char subroutine_error_buffer[1024];
	int const stack_size = 10;
	int stack_index = 0;
	e_parse_state parse_stack[stack_size];

	GET_STATE = _parse_state_none;
	g_parser_state.reset();

	match_assert(THIS_FILE, 223, file != NULL);
	match_assert(THIS_FILE, 224, menu != NULL);
	match_assert(THIS_FILE, 225, line_count != NULL);
	match_assert(THIS_FILE, 226, error_buffer != NULL);

	while (*file != '\0' && error_result == NULL)
	{
		long advance_distance = 0;
		e_parse_action parse_action = _parse_action_none;

		if (GET_STATE == _parse_state_reading_number)
		{
			if (IN_RANGE(*file, '0', '9') || *file == _symbol_period)
			{
				g_parser_state.m_number_buffer[g_parser_state.m_number_buffer_index] = *file;
				g_parser_state.m_number_buffer_index++;
				parse_action = _parse_action_advance;
				advance_distance = 1;
			}
			else
			{
				debug_menu_store_number_property(stack_size, stack_index, parse_stack);
				if (*file != '\0')
				{
					file++;
				}
			}
		}

		if (GET_STATE == _parse_state_reading_number)
		{
		}
		else if (GET_STATE == _parse_state_reading_escape_character)
		{
			POP_STATE(260);
			PARSE_VERIFY(GET_STATE==_parse_state_reading_string);
			PARSE_VERIFY(IN_RANGE(g_parser_state.m_string_buffer_index, 0, (s_parser_state::k_string_length-1)));

			g_parser_state.m_string_buffer[g_parser_state.m_string_buffer_index] = *file;
			g_parser_state.m_string_buffer_index++;
			parse_action = _parse_action_advance;
			advance_distance = 1;
		}
		else if (GET_STATE == _parse_state_reading_string && *file != _symbol_quote)
		{
			if (*file == _symbol_forward_slash)
			{
				if (GET_STATE != _parse_state_reading_string)
				{
					PARSE_ERROR("can not use escape sequences outside of string declaration");
				}
				else
				{
					PUSH_STATE(279, _parse_state_reading_escape_character);
				}
			}
			else
			{
				PARSE_VERIFY(IN_RANGE(g_parser_state.m_string_buffer_index, 0, (s_parser_state::k_string_length-1)));

				g_parser_state.m_string_buffer[g_parser_state.m_string_buffer_index] = *file;
				g_parser_state.m_string_buffer_index++;
			}
			parse_action = _parse_action_advance;
			advance_distance = 1;
		}
		else if (IN_RANGE(*file, '0', '9'))
		{
			if (GET_STATE == _parse_state_reading_property_found_eqauls)
			{
				PUSH_STATE(296, _parse_state_reading_number);
				g_parser_state.m_number_buffer_index = 0;
				g_parser_state.m_number_buffer[g_parser_state.m_number_buffer_index] = *file;
				g_parser_state.m_number_buffer_index++;
				parse_action = _parse_action_advance;
				advance_distance = 1;
			}
			else
			{
				PARSE_ERROR("losse number not assigned to property");
			}
		}
		else
		{
			switch (*file)
			{
			case _symbol_white_space:
			case _symbol_tab:
			case _symbol_random_whitespace:
				parse_action = _parse_action_advance;
				advance_distance = 1;
				break;

			case _symbol_less_than:
				parse_action = _parse_action_advance;
				advance_distance = 1;
				if (GET_STATE != _parse_state_none)
				{
					PARSE_ERROR("unexpected symbol less than");
				}
				else
				{
					PUSH_STATE(329, _parse_state_reading_tag);
					g_parser_state.reset();
				}
				break;

			case _symbol_greater_than:
				parse_action = _parse_action_advance;
				advance_distance = 1;
				if (GET_STATE == _parse_state_reading_open_tag)
				{
					POP_STATE(338);
					PARSE_VERIFY(GET_STATE == _parse_state_reading_tag);
					POP_STATE(340);

					if (g_parser_state.m_current_property_owner == _property_owner_menu)
					{
						c_debug_menu *new_menu;

						csstrnzcpy(subroutine_error_buffer, "", sizeof(subroutine_error_buffer));
						new_menu = debug_menu_build_menu(menu, subroutine_error_buffer, sizeof(subroutine_error_buffer));
						if (new_menu != NULL)
						{
							char const *result;

							parse_action = _parse_action_built_menu;
							file++;
							result = debug_menu_build_recursive(file, new_menu, line_count, error_buffer, error_buffer_length);
							if (result != NULL)
							{
								return result;
							}
						}
						else
						{
							PARSE_ERROR(subroutine_error_buffer);
						}
					}
					else
					{
						if (debug_menu_build_item(menu, subroutine_error_buffer, sizeof(subroutine_error_buffer)) != NULL)
						{
							PARSE_ERROR(subroutine_error_buffer);
						}
					}
				}
				else if (GET_STATE == _parse_state_reading_close_tag)
				{
					POP_STATE(377);
					PARSE_VERIFY(GET_STATE == _parse_state_reading_tag);
					POP_STATE(379);
					file++;
					return error_result;
				}
				else
				{
					PARSE_ERROR("unexpected symbol greater than");
				}
				break;

			case _symbol_back_slash:
				parse_action = _parse_action_advance;
				advance_distance = 1;
				if (GET_STATE != _parse_state_reading_tag)
				{
					PARSE_ERROR("unexpected symbol back slash");
				}
				else
				{
					PUSH_STATE(399, _parse_state_reading_close_tag);
				}
				break;

			case _symbol_forward_slash:
				PARSE_ERROR("can not use escape sequences outside of string declaration");
				break;

			case _symbol_equals:
				parse_action = _parse_action_advance;
				advance_distance = 1;
				if (GET_STATE != _parse_state_reading_property)
				{
					PARSE_ERROR("= sign expected");
				}
				else
				{
					PARSE_VERIFY(GET_STATE == _parse_state_reading_property);
					PUSH_STATE(417, _parse_state_reading_property_found_eqauls);
				}
				break;

			case _symbol_quote:
				switch (GET_STATE)
				{
				case _parse_state_reading_string:
					parse_action = _parse_action_advance;
					advance_distance = 1;
					debug_menu_store_string_property(stack_size, stack_index, parse_stack);
					break;

				case _parse_state_reading_property_found_eqauls:
					parse_action = _parse_action_advance;
					advance_distance = 1;
					g_parser_state.m_string_buffer_index = 0;
					PUSH_STATE(433, _parse_state_reading_string);
					break;

				default:
					PARSE_ERROR("unexpected symbol \"");
				}
				break;

			case _symbol_minus:
			case _symbol_period:
				if (GET_STATE == _parse_state_reading_property_found_eqauls)
				{
					PUSH_STATE(448, _parse_state_reading_number);
					g_parser_state.m_number_buffer_index = 0;
					g_parser_state.m_number_buffer[g_parser_state.m_number_buffer_index] = *file;
					g_parser_state.m_number_buffer_index++;
					parse_action = _parse_action_advance;
					advance_distance = 1;
				}
				else
				{
					PARSE_ERROR("losse number not assigned to property");
				}
				break;
			}
		}

		if (parse_action == _parse_action_none)
		{
			e_tokens token = _token_none;

			for (short token_index = 0; token_index < k_num_tokens; token_index++)
			{
				if (string_in_string_case_insensitive(file, g_token_names[token_index]))
				{
					token = (e_tokens)token_index;
					advance_distance = strlen(g_token_names[token_index]);
					parse_action = _parse_action_advance;
					break;
				}
			}

			switch (token)
			{
			case _token_menu:
				if (GET_STATE != _parse_state_reading_close_tag)
				{
					g_parser_state.m_current_property_owner = _property_owner_menu;
					PARSE_VERIFY(GET_STATE == _parse_state_reading_tag);
					PUSH_STATE(486, _parse_state_reading_open_tag);
				}
				break;

			case _token_item:
				g_parser_state.m_current_property_owner = _property_owner_item;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_tag);
				PUSH_STATE(493, _parse_state_reading_open_tag);
				break;

			case _token_caption:
				g_parser_state.m_current_property_type = _property_type_caption;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(499, _parse_state_reading_property);
				break;

			case _token_name:
				g_parser_state.m_current_property_type = _property_type_name;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(505, _parse_state_reading_property);
				break;

			case _token_type:
				g_parser_state.m_current_property_type = _property_type_type;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(511, _parse_state_reading_property);
				break;

			case _token_global:
			case _token_command:
				if (GET_STATE == _parse_state_reading_property_found_eqauls)
				{
					g_parser_state.m_has_item_type = true;
					g_parser_state.m_item_type = token_to_item_type(token);
					PARSE_VERIFY(GET_STATE == _parse_state_reading_property_found_eqauls);
					POP_STATE(522);
					PARSE_VERIFY(GET_STATE == _parse_state_reading_property);
					POP_STATE(524);
					PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				}
				else
				{
					PARSE_ERROR("unexpected token \"global\"");
				}
				break;

			case _token_variable:
				g_parser_state.m_current_property_type = _property_type_variable;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(539, _parse_state_reading_property);
				break;

			case _token_color:
				g_parser_state.m_current_property_type = _property_type_color;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(545, _parse_state_reading_property);
				break;

			case _token_min:
				g_parser_state.m_current_property_type = _property_type_min;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(551, _parse_state_reading_property);
				break;

			case _token_max:
				g_parser_state.m_current_property_type = _property_type_max;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(557, _parse_state_reading_property);
				break;

			case _token_inc:
				g_parser_state.m_current_property_type = _property_type_inc;
				PARSE_VERIFY(GET_STATE == _parse_state_reading_open_tag);
				PUSH_STATE(563, _parse_state_reading_property);
				break;

			case _token_eol_0:
			case _token_eol_1:
			case _token_eol_2:
			case _token_eol_3:
				(*line_count)++;
				break;
			}
		}

		switch (parse_action)
		{
		case _parse_action_advance:
			match_assert(THIS_FILE, 578, advance_distance != 0);
			file += advance_distance;
			break;

		case _parse_action_none:
			PARSE_ERROR("unexpected token");
			break;

		case _parse_action_built_menu:
			break;

		default:
			match_unreachable(THIS_FILE, 589);
		}

parse_error:
		if (error_sub_string != NULL)
		{
			csnzprintf(error_buffer, error_buffer_length, "ln %d: %s", *line_count, error_sub_string);
			error_result = error_buffer;
			debug_menu_display_error(error_buffer, true);
		}
	}

	return error_result;
}

static void debug_menu_display_error(char const *input_error, bool fatal)
{
	char error_buffer[1024];

	csnzprintf(error_buffer, sizeof(error_buffer), "%s: %s", fatal ? "DEBUG_MENU_ERROR" : "DEBUG_MENU_WARNING", input_error);
	error(_error_delayed, error_buffer);
}

static void debug_menu_store_string_property(int stack_size, int &stack_index, e_parse_state *parse_stack)
{
	match_assert(THIS_FILE, 622, IN_RANGE(g_parser_state.m_string_buffer_index, 0, (s_parser_state::k_string_length-1)));
	match_assert(THIS_FILE, 623, GET_STATE == _parse_state_reading_string);
	POP_STATE(625);
	match_assert(THIS_FILE, 626, GET_STATE == _parse_state_reading_property_found_eqauls);
	POP_STATE(627);
	match_assert(THIS_FILE, 628, GET_STATE == _parse_state_reading_property);
	POP_STATE(629);
	match_assert(THIS_FILE, 630, GET_STATE == _parse_state_reading_open_tag);

	g_parser_state.m_string_buffer[g_parser_state.m_string_buffer_index] = '\0';

	switch (g_parser_state.m_current_property_type)
	{
	case _property_type_color:
		g_parser_state.m_has_color = true;
		csstrnzcpy(g_parser_state.m_color, g_parser_state.m_string_buffer, sizeof(g_parser_state.m_color));
		break;

	case _property_type_caption:
		g_parser_state.m_has_caption = true;
		csstrnzcpy(g_parser_state.m_caption, g_parser_state.m_string_buffer, sizeof(g_parser_state.m_caption));
		break;

	case _property_type_name:
		g_parser_state.m_has_name = true;
		csstrnzcpy(g_parser_state.m_name, g_parser_state.m_string_buffer, sizeof(g_parser_state.m_name));
		break;

	case _property_type_variable:
		g_parser_state.m_has_variable = true;
		csstrnzcpy(g_parser_state.m_variable, g_parser_state.m_string_buffer, sizeof(g_parser_state.m_variable));
		break;
	}

	g_parser_state.m_current_property_type = _property_type_none;
}

static void debug_menu_store_number_property(int stack_size, int &stack_index, e_parse_state *parse_stack)
{
	match_assert(THIS_FILE, 662, IN_RANGE(g_parser_state.m_number_buffer_index, 0, (s_parser_state::k_string_length-1)));
	match_assert(THIS_FILE, 663, GET_STATE == _parse_state_reading_number);
	POP_STATE(665);
	match_assert(THIS_FILE, 666, GET_STATE == _parse_state_reading_property_found_eqauls);
	POP_STATE(667);
	match_assert(THIS_FILE, 668, GET_STATE == _parse_state_reading_property);
	POP_STATE(669);
	match_assert(THIS_FILE, 670, GET_STATE == _parse_state_reading_open_tag);

	g_parser_state.m_number_buffer[g_parser_state.m_number_buffer_index] = '\0';

	switch (g_parser_state.m_current_property_type)
	{
	case _property_type_inc:
		g_parser_state.m_has_inc = true;
		g_parser_state.m_inc = (real)atof(g_parser_state.m_number_buffer);
		break;

	case _property_type_min:
		g_parser_state.m_has_min = true;
		g_parser_state.m_min = (real)atof(g_parser_state.m_number_buffer);
		break;

	case _property_type_max:
		g_parser_state.m_has_max = true;
		g_parser_state.m_max = (real)atof(g_parser_state.m_number_buffer);
		break;
	}

	g_parser_state.m_current_property_type = _property_type_none;
}

static e_item_types token_to_item_type(e_tokens token)
{
	e_item_types item_type = _item_type_none;

	switch (token)
	{
	case _token_global:
		item_type = _item_type_hs_variable_global;
		break;

	case _token_command:
		item_type = _item_type_command;
		break;

	default:
		match_unreachable(THIS_FILE, 709);
	}

	return item_type;
}

static char const *debug_menu_build_item(c_debug_menu *menu, char *error_buffer, long error_buffer_length)
{
	char const *error = NULL;

	if (g_parser_state.m_has_item_type)
	{
		switch (g_parser_state.m_item_type)
		{
		case _item_type_hs_variable_global:
			error = debug_menu_build_item_hs_variable_global(menu, error_buffer, error_buffer_length);
			break;

		case _item_type_command:
			error = debug_menu_build_item_command(menu, error_buffer, error_buffer_length);
			break;

		default:
			match_unreachable(THIS_FILE, 833);
		}
	}
	else
	{
		csnzprintf(error_buffer, error_buffer_length, "menu items must supply a type");
		error = error_buffer;
	}

	return error;
}

/* the original has no optimized code for this function, in no version */
#pragma optimize("", off)
static char const *debug_menu_build_item_hs_variable_global(c_debug_menu *menu, char *error_buffer, long error_buffer_length)
{
	char const *error = NULL;

	if (g_parser_state.m_has_variable)
	{
		char const *variable = g_parser_state.m_variable;
		char const *name = g_parser_state.m_has_name ? g_parser_state.m_name : variable;
		c_debug_menu_value_hs_global_external *value = new c_debug_menu_value_hs_global_external(variable);
		c_debug_menu_item *item = NULL;
		short integer_inc = (short)(g_parser_state.m_has_inc ? g_parser_state.m_inc : 1.0f);

		match_assert(THIS_FILE, 737, value != NULL);

		switch (value->get_hs_type())
		{
		case _hs_type_boolean:
			item = new c_debug_menu_item_type_bool(menu, name, false, value);
			break;

		case _hs_type_real:
			item = new c_debug_menu_item_type_real(menu, name, false, value,
				g_parser_state.m_has_min ? g_parser_state.m_min : k_real_min,
				g_parser_state.m_has_max ? g_parser_state.m_max : k_real_max,
				(real)(g_parser_state.m_has_inc ? g_parser_state.m_inc : 0.1));
			break;

		case _hs_type_short_integer:
			item = new c_debug_menu_item_type_short(menu, name, false, value,
				(short)(g_parser_state.m_has_min ? g_parser_state.m_min : SHORT_MIN + 1),
				(short)(g_parser_state.m_has_max ? g_parser_state.m_max : SHORT_MAX - 1),
				integer_inc);
			break;

		case _hs_type_long_integer:
			item = new c_debug_menu_item_type_long(menu, name, false, value,
				(long)(g_parser_state.m_has_min ? g_parser_state.m_min : LONG_MIN + 1),
				(long)(g_parser_state.m_has_max ? g_parser_state.m_max : LONG_MAX - 1),
				integer_inc);
			break;
		}

		if (item == NULL)
		{
			char buffer[1024];

			delete value;
			csnzprintf(buffer, sizeof(buffer), "UNDEFINED: %s", variable);
			item = new c_debug_menu_item(menu, buffer, NULL, false);
		}

		match_assert(THIS_FILE, 773, item != NULL);
		menu->add_item(item);
	}
	else
	{
		csnzprintf(error_buffer, error_buffer_length, "global variable debug menu items must define a variable");
		error = error_buffer;
	}

	return error;
}
#pragma optimize("", on)

static char const *debug_menu_build_item_command(c_debug_menu *menu, char *error_buffer, long error_buffer_length)
{
	char const *error = NULL;

	if (g_parser_state.m_has_variable)
	{
		char const *command = g_parser_state.m_variable;
		char const *name = g_parser_state.m_has_name ? g_parser_state.m_name : command;
		c_debug_menu_item *item = new c_debug_menu_item_hs_command(menu, name, command);

		menu->add_item(item);
	}
	else
	{
		csnzprintf(error_buffer, error_buffer_length, "command menu items must define a variable");
		error = error_buffer;
	}

	return error;
}

static c_debug_menu *debug_menu_build_menu(c_debug_menu *menu, char *error_buffer, long error_buffer_length)
{
	char const *name = g_parser_state.m_has_name ? g_parser_state.m_name : "untitled menu";
	char const *caption = g_parser_state.m_has_caption ? g_parser_state.m_caption : "";
	c_debug_menu *new_menu = new c_debug_menu_scroll(menu, k_menu_visible_item_count, name);
	c_debug_menu_item *new_item = new c_debug_menu_item_numbered(menu, name, new_menu);

	new_menu->set_caption(caption);
	menu->add_item(new_item);

	return new_menu;
}

static bool string_in_string_case_insensitive(char const *source, char const *find)
{
	char source_char;
	char find_char;

	match_assert(THIS_FILE, 869, source && find);

	source_char = TO_LOWER(*source);
	find_char = TO_LOWER(*find);

	while (source_char == find_char || find_char == '\0')
	{
		if (find_char == '\0')
		{
			return true;
		}
		if (source_char == '\0')
		{
			return false;
		}

		source++;
		find++;

		source_char = TO_LOWER(*source);
		find_char = TO_LOWER(*find);
	}

	return false;
}
