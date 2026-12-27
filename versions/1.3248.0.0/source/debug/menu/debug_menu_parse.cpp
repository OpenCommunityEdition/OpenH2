#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\debug\\menu\\debug_menu_parse.cpp"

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

void debug_menu_store_string_property(int stack_size, int &stack_index, e_parse_state *parse_stack);
void debug_menu_store_number_property(int stack_size, int &stack_index, e_parse_state *parse_stack);
char const *debug_menu_build_item_hs_variable_global(c_debug_menu *menu, char *error_buffer, long error_buffer_length);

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

/* ---------- private code */

void debug_menu_store_string_property(int stack_size, int &stack_index, e_parse_state *parse_stack)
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

void debug_menu_store_number_property(int stack_size, int &stack_index, e_parse_state *parse_stack)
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

/* the original has no optimized code for this function, in no version */
#pragma optimize("", off)
char const *debug_menu_build_item_hs_variable_global(c_debug_menu *menu, char *error_buffer, long error_buffer_length)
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
