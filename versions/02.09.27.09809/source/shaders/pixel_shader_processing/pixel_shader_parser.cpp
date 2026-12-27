/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "memory/static_arrays.h"
#include "shaders/pixel_shader_processing/pixel_shader_parser.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shaders\\pixel_shader_processing\\pixel_shader_parser.cpp"

enum
{
	k_maximum_pixel_shader_code_length = 0x4000
};

enum e_parse_operand
{
	_parse_operand_none = 0,
	_parse_operand_multiply,
	_parse_operand_dot_product,
	_parse_operand_add,
	_parse_operand_subtract,
	_parse_operand_mux,
	k_parse_operand_count
};

enum e_parse_destination
{
	_parse_destination_none = 0,
	_parse_destination_general_combiner_color,
	_parse_destination_general_combiner_alpha,
	_parse_destination_final_combiner_E,
	_parse_destination_final_combiner_F,
	_parse_destination_final_combiner_color,
	_parse_destination_final_combiner_alpha,
	k_parse_destination_count
};

/* ---------- types */

struct s_parse_string_token
{
	char const *string;
	long value;
};

/* Variables that are multiplied: A*B or A.B */
struct s_parse_equation_product
{
	e_parse_register registers[k_maximum_parse_equation_variables_per_product];
	e_parse_register_mapping mappings[k_maximum_parse_equation_variables_per_product];
	e_parse_operand inner_operands[k_maximum_parse_equation_variables_per_product - 1];
	long count;

	/* between this product and the next one */
	e_parse_operand outer_operand;
};

struct s_parse_globals
{
	char const *pixel_shader_name;
	long first_line_number;

	/* NONE when no line is being parsed */
	long line_index;

	char line[512];
	s_parse_combiner combiners[k_maximum_parse_combiners];
	long combiner_count;
	s_parse_string_token register_ptr_tokens[_parse_register_maximum_user_defined_count];
	long register_ptr_count;
	bool short_errors;
	bool error;
};

/* ---------- prototypes */

static void parse_error(char const *error_message, char const *error_position);
static char const *parse_token(char const *s, s_parse_string_token const *tokens, long token_count, long *result);
static char const *parse_expected_char(char const *s, char c);
static bool parse_test_char(char const **s_, char c, bool advance);
static char const *parse_byte(char const *s, byte *result, char *result_variable_name, e_parse_constant_function *result_function_type);
static char const *parse_operand(char const *s, e_parse_operand *operand);
static char const *parse_register(char const *s, bool allow_register_ptrs, e_parse_register *register_index, e_parse_register_mapping *register_mapping);
static e_parse_register_mapping parse_resolve_simple_constant(e_parse_register register_index, e_parse_register_mapping register_mapping, bool general_combiner);
static char const *parse_equation(char const *s, bool general_combiner, s_parse_equation_product *products, long *product_count, e_parse_output_mapping *output_mapping);
static e_parse_destination parse_destination_from_destination_register(e_parse_register destination_register);
static e_parse_channel parse_channel_from_destination(e_parse_destination destination);
static bool parse_source_register_is_valid(e_parse_register source_register, e_parse_register_mapping source_mapping, e_parse_register destination_register);
static bool parse_negate_register_mapping(e_parse_register_mapping *register_mapping);
static bool parse_check_equation(s_parse_equation_product const *products, long product_count, e_parse_register destination_register, long maximum_product_count, long maximum_variable_count, bool allow_dot_product, bool allow_mux, bool allow_subtract);
static bool parse_append_to_general_combiner(e_parse_register destination_register, s_parse_equation_product const *products, long product_count, e_parse_output_mapping output_mapping, s_parse_combiner *combiner);
static bool parse_append_to_final_combiner_single_variable(e_parse_register destination_register, s_parse_equation_product const *products, long product_count, s_parse_combiner *combiner);
static bool parse_append_to_final_combiner_multi_variable(e_parse_register destination_register, s_parse_equation_product const *products, long product_count, s_parse_combiner *combiner);
static bool parse_fixup_R0_plus_D1(s_parse_equation_product *products, long product_count, s_parse_combiner *combiner);
static char const *parse_append_constant_to_combiner(char const *s, long constant_register, s_parse_combiner *combiner);
static bool parse_line(char const *s, s_parse_combiner *combiner);

/* ---------- globals */

static s_parse_string_token const parse_register_tokens[] =
{
	{ "0", _parse_register_zero },
	{ "1", _parse_register_one },
	{ "1/2", _parse_register_one_half },
	{ "R0", _parse_register_R0 },
	{ "R1", _parse_register_R1 },
	{ "R0a", _parse_register_R0_alpha },
	{ "R1a", _parse_register_R1_alpha },
	{ "R0b", _parse_register_R0_blue },
	{ "R1b", _parse_register_R1_blue },
	{ "T0", _parse_register_T0 },
	{ "T1", _parse_register_T1 },
	{ "T2", _parse_register_T2 },
	{ "T3", _parse_register_T3 },
	{ "T0a", _parse_register_T0_alpha },
	{ "T1a", _parse_register_T1_alpha },
	{ "T2a", _parse_register_T2_alpha },
	{ "T3a", _parse_register_T3_alpha },
	{ "T0b", _parse_register_T0_blue },
	{ "T1b", _parse_register_T1_blue },
	{ "T2b", _parse_register_T2_blue },
	{ "T3b", _parse_register_T3_blue },
	{ "D0", _parse_register_D0 },
	{ "D1", _parse_register_D1 },
	{ "D0a", _parse_register_D0_alpha },
	{ "D1a", _parse_register_D1_alpha },
	{ "D0b", _parse_register_D0_blue },
	{ "D1b", _parse_register_D1_blue },
	{ "C0", _parse_register_C0 },
	{ "C1", _parse_register_C1 },
	{ "C0a", _parse_register_C0_alpha },
	{ "C1a", _parse_register_C1_alpha },
	{ "C0b", _parse_register_C0_blue },
	{ "C1b", _parse_register_C1_blue },
	{ "FOG", _parse_register_fog },
	{ "FOGa", _parse_register_fog_alpha },
	{ "FOGb", _parse_register_fog_blue },
	{ "E", _parse_register_E },
	{ "F", _parse_register_F },
	{ "EF", _parse_register_EF },
	{ "SRCCOLOR", _parse_register_source_color },
	{ "SRCALPHA", _parse_register_source_alpha },
	{ "[R0+D1]", _parse_register_R0_plus_D1 },
	{ "[INVERT(R0)+D1]", _parse_register_invert_R0_plus_D1 },
	{ "[R0+INVERT(D1)]", _parse_register_R0_plus_invert_D1 },
	{ "[INVERT(R0)+INVERT(D1)]", _parse_register_invert_R0_plus_invert_D1 },
	{ "[R0+D1:clamp]", _parse_register_R0_plus_D1_clamp },
	{ "[INVERT(R0)+D1:clamp]", _parse_register_invert_R0_plus_D1_clamp },
	{ "[R0+INVERT(D1):clamp]", _parse_register_R0_plus_invert_D1_clamp },
	{ "[INVERT(R0)+INVERT(D1):clamp]", _parse_register_invert_R0_plus_invert_D1_clamp },
	{ "DEF0", _parse_register_user_defined0 },
	{ "DEF1", _parse_register_user_defined1 },
	{ "DEF2", _parse_register_user_defined2 },
	{ "DEF3", _parse_register_user_defined3 },
	{ "DEF4", _parse_register_user_defined4 },
	{ "DEF5", _parse_register_user_defined5 },
	{ "DEF6", _parse_register_user_defined6 },
	{ "DEF7", _parse_register_user_defined7 }
};

static s_parse_string_token const parse_register_mapping_tokens[] =
{
	{ "UNSIGNED", _parse_register_mapping_unsigned },
	{ "SIGNED", _parse_register_mapping_signed },
	{ "INVERT", _parse_register_mapping_invert },
	{ "NEGATE", _parse_register_mapping_negate },
	{ "EXPAND", _parse_register_mapping_expand },
	{ "EXPAND_NEGATE", _parse_register_mapping_expand_negate },
	{ "HALF_BIAS", _parse_register_mapping_half_bias },
	{ "HALF_BIAS_NEGATE", _parse_register_mapping_half_bias_negate }
};

static s_parse_string_token const parse_output_mapping_tokens[] =
{
	{ "OUT_IDENTITY", _parse_output_mapping_identity },
	{ "OUT_SCALE_BY_2", _parse_output_mapping_scale_by_2 },
	{ "OUT_SCALE_BY_4", _parse_output_mapping_scale_by_4 },
	{ "OUT_SCALE_BY_1/2", _parse_output_mapping_scale_by_one_half },
	{ "OUT_EXPAND", _parse_output_mapping_expand },
	{ "OUT_SIGNED_BIAS", _parse_output_mapping_signed_bias }
};

static s_parse_string_token const parse_operand_tokens[] =
{
	{ "*", _parse_operand_multiply },
	{ ".", _parse_operand_dot_product },
	{ "+", _parse_operand_add },
	{ "-", _parse_operand_subtract },
	{ "mux", _parse_operand_mux }
};

static s_parse_string_token const parse_constant_function_tokens[] =
{
	{ "IDENTITY", _parse_constant_function_identity },
	{ "INVERT", _parse_constant_function_invert },
	{ "COS", _parse_constant_function_cosine },
	{ "COSINV", _parse_constant_function_cosine_inverse },
	{ "SIN", _parse_constant_function_sine },
	{ "SININV", _parse_constant_function_sine_inverse }
};

static s_parse_globals parse_globals;

/* ---------- public code */

char *load_pixel_shader_code(char const *file_name)
{
	FILE *file = fopen(file_name, "r");
	char *result = NULL;

	if (file)
	{
		char *s = (char *)match_malloc(THIS_FILE, 143, k_maximum_pixel_shader_code_length);
		result = s;
		match_assert(THIS_FILE, 144, result);

		do
		{
			if (!fgets(s, 512, file))
			{
				break;
			}
			s += strlen(s);
		} while (s - result + 1 < k_maximum_pixel_shader_code_length);

		fclose(file);
	}

	return result;
}

bool parse_pixel_shader(char const *pixel_shader_name, char const *pixel_shader_code, s_parse_register_ptr const *register_ptrs, long register_ptr_count, long first_line_number, s_parse_combiner *combiners, long *combiner_count, bool verbose)
{
	char const *code_end = pixel_shader_code + strlen(pixel_shader_code);
	long final_combiner_index = NONE;
	long register_ptr_index;
	long combiner_index;

	match_assert(THIS_FILE, 170, pixel_shader_code);
	match_assert(THIS_FILE, 171, register_ptrs);
	match_assert(THIS_FILE, 172, register_ptr_count>=0 && register_ptr_count<_parse_register_maximum_user_defined_count);
	match_assert(THIS_FILE, 173, combiners);
	match_assert(THIS_FILE, 174, combiner_count);

	csmemset(&parse_globals, 0, sizeof(parse_globals));
	parse_globals.pixel_shader_name = pixel_shader_name;
	parse_globals.first_line_number = first_line_number;
	parse_globals.short_errors = false;

	for (register_ptr_index = 0; register_ptr_index < register_ptr_count; register_ptr_index++)
	{
		match_assert(THIS_FILE, 188, register_ptrs[register_ptr_index].name[NUMBEROF(register_ptrs[register_ptr_index].name) - 1]=='\0');
		parse_globals.register_ptr_tokens[register_ptr_index].string = register_ptrs[register_ptr_index].name;
		parse_globals.register_ptr_tokens[register_ptr_index].value = register_ptr_index;
	}
	parse_globals.register_ptr_count = register_ptr_count;

	while (!parse_globals.error && pixel_shader_code < code_end)
	{
		char const *line_end = strchr(pixel_shader_code, '\n');
		char const *s;
		char *comment;

		if (!line_end)
		{
			line_end = pixel_shader_code + strlen(pixel_shader_code);
		}

		csmemset(parse_globals.line, 0, sizeof(parse_globals.line));
		csmemcpy(parse_globals.line, pixel_shader_code, MIN(sizeof(parse_globals.line) - 1, line_end - pixel_shader_code));
		pixel_shader_code = line_end + 1;

		comment = strstr(parse_globals.line, "//");
		if (comment)
		{
			*comment = '\0';
		}

		s = parse_globals.line;
		while (isspace(*s))
		{
			s++;
		}

		if (*s)
		{
			if (verbose)
			{
				error(_error_silent, "parsing combiner #%d...%s\n", parse_globals.combiner_count, s);
			}

			if (strstr(s, "---"))
			{
				if (parse_globals.combiner_count < k_maximum_parse_combiners)
				{
					parse_globals.combiner_count++;
				}
				else
				{
					parse_error("too many combiners", NULL);
				}
			}
			else if (final_combiner_index != NONE && final_combiner_index < parse_globals.combiner_count - 1)
			{
				parse_error("pixel shader didn't end with final combiner", NULL);
			}
			else if (parse_globals.combiner_count > 0)
			{
				if (parse_line(s, &parse_globals.combiners[parse_globals.combiner_count - 1]) && parse_globals.combiners[parse_globals.combiner_count - 1].final_combiner_flag)
				{
					final_combiner_index = parse_globals.combiner_count - 1;
				}
			}
			else
			{
				parse_error("combiners must be separated by \"---\"", NULL);
			}
		}

		parse_globals.line_index++;
	}

	parse_globals.line_index = NONE;

	for (combiner_index = 0; combiner_index < parse_globals.combiner_count; combiner_index++)
	{
		s_parse_combiner *combiner = &parse_globals.combiners[combiner_index];

		if (!combiner->general_combiner_flag && !combiner->final_combiner_flag)
		{
			combiner->general_combiner_flag = true;
		}
	}

	csmemcpy(combiners, parse_globals.combiners, parse_globals.combiner_count * sizeof(s_parse_combiner));
	*combiner_count = parse_globals.combiner_count;

	return !parse_globals.error;
}

bool parse_pixel_shader_register(char const *pixel_shader_name, char const *pixel_shader_code, long first_line_number, e_parse_register *register_index, e_parse_register_mapping *register_mapping)
{
	char const *s;

	match_assert(THIS_FILE, 331, pixel_shader_code);
	match_assert(THIS_FILE, 332, register_index);
	match_assert(THIS_FILE, 333, register_mapping);

	csmemset(&parse_globals, 0, sizeof(parse_globals));
	parse_globals.pixel_shader_name = pixel_shader_name;
	parse_globals.first_line_number = first_line_number;
	parse_globals.short_errors = true;

	s = parse_register(pixel_shader_code, true, register_index, register_mapping);
	if (s)
	{
		if (*register_index == _parse_register_zero || *register_index == _parse_register_one || *register_index == _parse_register_one_half)
		{
			*register_mapping = parse_resolve_simple_constant(*register_index, *register_mapping, false);
			*register_index = _parse_register_zero;
		}
	}

	return !parse_globals.error && s;
}

/* ---------- private code */

static void parse_error(char const *error_message, char const *error_position)
{
	char buffer[512];

	match_assert(THIS_FILE, 491, error_message);

	csnzprintf(buffer, sizeof(buffer), "### ERROR '%s' pixel shader (line #%d): %s", parse_globals.pixel_shader_name ? parse_globals.pixel_shader_name : "UNKNOWN", parse_globals.line_index + parse_globals.first_line_number, error_message);
	error(_error_silent, buffer);

	if (!parse_globals.short_errors)
	{
		if (parse_globals.line_index != NONE)
		{
			csnzprintf(buffer, sizeof(buffer), ">   %s", parse_globals.line);
			error(_error_silent, buffer);
		}

		if (error_position)
		{
			unsigned long i;
			long position;

			csstrnzcpy(buffer, ">   ", sizeof(buffer));
			i = strlen(buffer);

			for (position = 0; position < error_position - parse_globals.line; position++)
			{
				match_assert(THIS_FILE, 516, i<sizeof(buffer));
				buffer[i++] = ' ';
			}

			match_assert(THIS_FILE, 520, i<sizeof(buffer));
			buffer[i++] = '^';
			match_assert(THIS_FILE, 522, i<sizeof(buffer));
			buffer[i] = '\0';

			error(_error_silent, buffer);
		}
	}

	parse_globals.error = true;
}

/* Finds the longest token that s starts with. */
static char const *parse_token(char const *s, s_parse_string_token const *tokens, long token_count, long *result)
{
	long token_index;

	match_assert(THIS_FILE, 542, s);
	match_assert(THIS_FILE, 543, tokens);
	match_assert(THIS_FILE, 544, result);

	*result = NONE;

	while (isspace(*s))
	{
		s++;
	}

	for (token_index = 0; token_index < token_count; token_index++)
	{
		char const *string = tokens[token_index].string;
		long length = strlen(string);

		if (!csmemcmp(s, string, length))
		{
			if (*result == NONE || length > (long)strlen(tokens[*result].string))
			{
				*result = token_index;
			}
		}
	}

	if (*result != NONE)
	{
		s += strlen(tokens[*result].string);
		*result = tokens[*result].value;
	}

	return s;
}

static char const *parse_expected_char(char const *s, char c)
{
	match_assert(THIS_FILE, 578, s);

	while (isspace(*s))
	{
		s++;
	}

	if (*s != c)
	{
		char buffer[512];

		csnzprintf(buffer, sizeof(buffer), "expected '%c', got \"%s\"", c, s);
		parse_error(buffer, s);
		return NULL;
	}

	return s + 1;
}

/* Is c the next character? */
static bool parse_test_char(char const **s_, char c, bool advance)
{
	bool result = false;
	char const *s = s_ ? *s_ : NULL;

	match_assert(THIS_FILE, 605, s && s_);

	while (isspace(*s))
	{
		s++;
	}

	if (*s == c)
	{
		result = true;
		if (advance)
		{
			*s_ = s + 1;
		}
	}

	return result;
}

/* A number, or the name of a variable: $name or $FUNCTION:name */
static char const *parse_byte(char const *s, byte *result, char *result_variable_name, e_parse_constant_function *result_function_type)
{
	char const *start;

	match_assert(THIS_FILE, 632, s);
	match_assert(THIS_FILE, 633, result);
	match_assert(THIS_FILE, 634, result_variable_name);
	match_assert(THIS_FILE, 635, result_function_type);

	*result = 0;
	*result_variable_name = '\0';

	while (isspace(*s))
	{
		s++;
	}

	start = s;

	if (*s == '$')
	{
		long length = 0;
		bool valid = false;
		long function_type = NONE;
		char const *name;

		s++;
		name = s;
		s = parse_token(s, parse_constant_function_tokens, NUMBEROF(parse_constant_function_tokens), &function_type);
		if (function_type != NONE)
		{
			s = parse_expected_char(s, ':');
			if (!s)
			{
				s = name;
				function_type = _parse_constant_function_identity;
			}
		}
		else
		{
			function_type = _parse_constant_function_identity;
		}

		*result_function_type = (e_parse_constant_function)function_type;

		while (isalpha(*s) || isdigit(*s) || *s == '_')
		{
			valid = true;
			if (length >= k_maximum_parse_variable_name_length)
			{
				valid = false;
				break;
			}

			result_variable_name[length++] = *s;
			result_variable_name[length] = '\0';
			s++;
		}

		if (valid)
		{
			return s;
		}
	}
	else if (isdigit(*s))
	{
		long length;

		while (isdigit(*s))
		{
			s++;
		}

		length = s - start;
		if (length <= 3)
		{
			char buffer[4];
			long value;

			csmemcpy(buffer, start, length);
			buffer[length] = '\0';
			value = atoi(buffer);

			if (value >= 0 && value <= UNSIGNED_CHAR_MAX)
			{
				*result = (byte)value;
				return s;
			}
		}
	}

	{
		char buffer[512];

		csnzprintf(buffer, sizeof(buffer), "expected valid variable name or integer in range [0,255], got \"%s\"", start);
		parse_error(buffer, start);
	}

	return NULL;
}

static char const *parse_operand(char const *s, e_parse_operand *operand)
{
	long token = NONE;

	match_assert(THIS_FILE, 743, s);
	match_assert(THIS_FILE, 744, operand);

	s = parse_token(s, parse_operand_tokens, NUMBEROF(parse_operand_tokens), &token);

	if (token != NONE)
	{
		*operand = (e_parse_operand)token;
	}
	else
	{
		char buffer[512];

		csnzprintf(buffer, sizeof(buffer), "expected operand (*), (.), (+), (-) or (mux), got \"%s\"", s);
		parse_error(buffer, s);
		s = NULL;
	}

	return s;
}

static char const *parse_register(char const *s, bool allow_register_ptrs, e_parse_register *register_index, e_parse_register_mapping *register_mapping)
{
	bool has_mapping = false;
	long token = NONE;
	bool valid = false;

	match_assert(THIS_FILE, 773, s);
	match_assert(THIS_FILE, 774, register_index);

	if (register_mapping)
	{
		char const *mapping_end = parse_token(s, parse_register_mapping_tokens, NUMBEROF(parse_register_mapping_tokens), &token);

		if (token != NONE)
		{
			*register_mapping = (e_parse_register_mapping)token;
			has_mapping = true;
			s = parse_expected_char(mapping_end, '(');
			if (!s)
			{
				return NULL;
			}
		}
		else
		{
			*register_mapping = _parse_register_mapping_unsigned;
		}
	}

	s = parse_token(s, parse_register_tokens, NUMBEROF(parse_register_tokens), &token);

	if (token != NONE)
	{
		*register_index = (e_parse_register)token;

		if (has_mapping)
		{
			s = parse_expected_char(s, ')');
			if (s)
			{
				valid = true;
			}
		}
		else
		{
			valid = true;
		}
	}
	else if (parse_test_char(&s, '$', true))
	{
		long register_ptr_index = NONE;

		s = parse_token(s, parse_globals.register_ptr_tokens, parse_globals.register_ptr_count, &register_ptr_index);

		if (register_ptr_index != NONE)
		{
			match_assert(THIS_FILE, 812, register_ptr_index>=0 && register_ptr_index<_parse_register_maximum_user_defined_count);

			if (allow_register_ptrs)
			{
				if (!has_mapping)
				{
					*register_index = (e_parse_register)(_parse_register_user_defined0 + register_ptr_index);
					valid = true;
				}
				else
				{
					parse_error("register-ptrs cannot be used with input mappings", s);
				}
			}
			else
			{
				parse_error("register-ptrs cannot be used for output registers", s);
			}
		}
		else
		{
			parse_error("undeclared register-ptr", s);
		}
	}
	else
	{
		char buffer[512];

		csnzprintf(buffer, sizeof(buffer), "expected register name, got \"%s\"", s);
		parse_error(buffer, s);
	}

	if (!valid)
	{
		return NULL;
	}

	return s;
}

/* The mapping that makes 0, 1 or 1/2 (after its own mapping) out of the zero register. */
static e_parse_register_mapping parse_resolve_simple_constant(e_parse_register register_index, e_parse_register_mapping register_mapping, bool general_combiner)
{
	e_parse_register_mapping mapping_to_zero;
	e_parse_register_mapping mapping_to_one;
	e_parse_register_mapping zero;
	e_parse_register_mapping one;
	e_parse_register_mapping one_half;
	e_parse_register_mapping result;

	mapping_to_zero = _parse_register_mapping_signed;
	mapping_to_one = _parse_register_mapping_expand_negate;

	if (!general_combiner)
	{
		mapping_to_zero = _parse_register_mapping_unsigned;
		mapping_to_one = _parse_register_mapping_invert;
	}

	switch (register_mapping)
	{
	case _parse_register_mapping_unsigned:
	case _parse_register_mapping_signed:
		zero = mapping_to_zero;
		one = mapping_to_one;
		one_half = _parse_register_mapping_half_bias_negate;
		break;
	case _parse_register_mapping_invert:
		zero = mapping_to_one;
		one = mapping_to_zero;
		one_half = _parse_register_mapping_half_bias_negate;
		break;
	case _parse_register_mapping_negate:
		zero = mapping_to_zero;
		one = _parse_register_mapping_expand;
		one_half = _parse_register_mapping_half_bias;
		break;
	case _parse_register_mapping_expand:
		zero = _parse_register_mapping_expand;
		one = mapping_to_one;
		one_half = mapping_to_zero;
		break;
	case _parse_register_mapping_expand_negate:
		zero = mapping_to_one;
		one = _parse_register_mapping_expand;
		one_half = mapping_to_zero;
		break;
	case _parse_register_mapping_half_bias:
		zero = _parse_register_mapping_half_bias;
		one = _parse_register_mapping_half_bias_negate;
		one_half = mapping_to_zero;
		break;
	case _parse_register_mapping_half_bias_negate:
		zero = _parse_register_mapping_half_bias_negate;
		one = _parse_register_mapping_half_bias;
		one_half = mapping_to_zero;
		break;
	default:
		match_unreachable(THIS_FILE, 919);
	}

	switch (register_index)
	{
	case _parse_register_zero:
		result = zero;
		break;
	case _parse_register_one:
		result = one;
		break;
	case _parse_register_one_half:
		result = one_half;
		break;
	default:
		match_unreachable(THIS_FILE, 934);
	}

	return result;
}

static char const *parse_equation(char const *s, bool general_combiner, s_parse_equation_product *products, long *product_count, e_parse_output_mapping *output_mapping)
{
	s_parse_equation_product *product = NULL;
	bool has_output_mapping = false;
	char const *output_mapping_end;
	long token;

	match_assert(THIS_FILE, 950, s);
	match_assert(THIS_FILE, 951, products);
	match_assert(THIS_FILE, 952, product_count);
	match_assert(THIS_FILE, 953, output_mapping);

	*product_count = 0;

	while (isspace(*s))
	{
		s++;
	}

	token = NONE;
	output_mapping_end = parse_token(s, parse_output_mapping_tokens, NUMBEROF(parse_output_mapping_tokens), &token);

	if (token != NONE)
	{
		*output_mapping = (e_parse_output_mapping)token;
		has_output_mapping = true;
		s = parse_expected_char(output_mapping_end, '(');
		if (!s)
		{
			return NULL;
		}
	}
	else
	{
		*output_mapping = _parse_output_mapping_none;
	}

	while (*s && !(has_output_mapping && *s == ')'))
	{
		e_parse_register register_index;
		e_parse_register_mapping register_mapping;

		if (product)
		{
			e_parse_operand operand;

			s = parse_operand(s, &operand);
			if (!s)
			{
				return NULL;
			}

			if (operand == _parse_operand_multiply || operand == _parse_operand_dot_product)
			{
				if (product->count >= k_maximum_parse_equation_variables_per_product)
				{
					parse_error("failed to parse equation - too many variables", s);
					return NULL;
				}

				match_assert(THIS_FILE, 997, product->count>0);
				product->inner_operands[product->count - 1] = operand;
			}
			else
			{
				if (*product_count >= k_maximum_parse_equation_products)
				{
					parse_error("failed to parse equation - too many products", s);
					return NULL;
				}

				product->outer_operand = operand;
				product = &products[(*product_count)++];
				product->count = 0;
			}
		}
		else
		{
			product = &products[(*product_count)++];
			product->count = 0;
		}

		s = parse_register(s, true, &register_index, &register_mapping);
		if (!s)
		{
			return NULL;
		}

		if (register_index == _parse_register_zero || register_index == _parse_register_one || register_index == _parse_register_one_half)
		{
			register_mapping = parse_resolve_simple_constant(register_index, register_mapping, general_combiner);
			register_index = _parse_register_zero;
		}

		match_assert(THIS_FILE, 1040, product->count<k_maximum_parse_equation_variables_per_product);
		product->registers[product->count] = register_index;
		product->mappings[product->count] = register_mapping;
		product->count++;

		while (isspace(*s))
		{
			s++;
		}
	}

	if (has_output_mapping)
	{
		s = parse_expected_char(s, ')');
		if (!s)
		{
			return NULL;
		}
	}

	return s;
}

static e_parse_destination parse_destination_from_destination_register(e_parse_register destination_register)
{
	e_parse_destination destination = _parse_destination_none;

	switch (destination_register)
	{
	case _parse_register_R0:
	case _parse_register_R1:
	case _parse_register_T0:
	case _parse_register_T1:
	case _parse_register_T2:
	case _parse_register_T3:
	case _parse_register_D0:
	case _parse_register_D1:
		destination = _parse_destination_general_combiner_color;
		break;
	case _parse_register_R0_alpha:
	case _parse_register_R1_alpha:
	case _parse_register_T0_alpha:
	case _parse_register_T1_alpha:
	case _parse_register_T2_alpha:
	case _parse_register_T3_alpha:
	case _parse_register_D0_alpha:
	case _parse_register_D1_alpha:
		destination = _parse_destination_general_combiner_alpha;
		break;
	case _parse_register_E:
		destination = _parse_destination_final_combiner_E;
		break;
	case _parse_register_F:
		destination = _parse_destination_final_combiner_F;
		break;
	case _parse_register_source_color:
		destination = _parse_destination_final_combiner_color;
		break;
	case _parse_register_source_alpha:
		destination = _parse_destination_final_combiner_alpha;
		break;
	}

	return destination;
}

static e_parse_channel parse_channel_from_destination(e_parse_destination destination)
{
	e_parse_channel channel;

	switch (destination)
	{
	case _parse_destination_general_combiner_color:
	case _parse_destination_final_combiner_E:
	case _parse_destination_final_combiner_F:
	case _parse_destination_final_combiner_color:
		channel = _parse_channel_color;
		break;
	case _parse_destination_general_combiner_alpha:
	case _parse_destination_final_combiner_alpha:
		channel = _parse_channel_alpha;
		break;
	default:
		match_unreachable(THIS_FILE, 1123);
	}

	return channel;
}

static bool parse_source_register_is_valid(e_parse_register source_register, e_parse_register_mapping source_mapping, e_parse_register destination_register)
{
	bool valid = false;
	e_parse_destination destination = parse_destination_from_destination_register(destination_register);

	if (source_register >= _parse_register_user_defined0 && source_register < _parse_register_user_defined0 + _parse_register_maximum_user_defined_count)
	{
		valid = true;
	}
	else
	{
		switch (source_register)
		{
		case _parse_register_R0:
		case _parse_register_R1:
		case _parse_register_T0:
		case _parse_register_T1:
		case _parse_register_T2:
		case _parse_register_T3:
		case _parse_register_D0:
		case _parse_register_D1:
		case _parse_register_C0:
		case _parse_register_C1:
		case _parse_register_fog:
			valid = destination == _parse_destination_general_combiner_color || destination == _parse_destination_final_combiner_E || destination == _parse_destination_final_combiner_F || destination == _parse_destination_final_combiner_color;
			break;
		case _parse_register_zero:
		case _parse_register_R0_alpha:
		case _parse_register_R1_alpha:
		case _parse_register_T0_alpha:
		case _parse_register_T1_alpha:
		case _parse_register_T2_alpha:
		case _parse_register_T3_alpha:
		case _parse_register_D0_alpha:
		case _parse_register_D1_alpha:
		case _parse_register_C0_alpha:
		case _parse_register_C1_alpha:
			valid = true;
			break;
		case _parse_register_R0_blue:
		case _parse_register_R1_blue:
		case _parse_register_T0_blue:
		case _parse_register_T1_blue:
		case _parse_register_T2_blue:
		case _parse_register_T3_blue:
		case _parse_register_D0_blue:
		case _parse_register_D1_blue:
		case _parse_register_C0_blue:
		case _parse_register_C1_blue:
		case _parse_register_fog_blue:
			valid = destination == _parse_destination_general_combiner_alpha || destination == _parse_destination_final_combiner_alpha;
			break;
		case _parse_register_fog_alpha:
			valid = destination == _parse_destination_final_combiner_color || destination == _parse_destination_final_combiner_alpha || destination == _parse_destination_final_combiner_E || destination == _parse_destination_final_combiner_F;
			break;
		case _parse_register_E:
		case _parse_register_F:
		case _parse_register_source_color:
		case _parse_register_source_alpha:
			valid = false;
			break;
		case _parse_register_EF:
		case _parse_register_R0_plus_D1:
		case _parse_register_invert_R0_plus_D1:
		case _parse_register_R0_plus_invert_D1:
		case _parse_register_invert_R0_plus_invert_D1:
		case _parse_register_R0_plus_D1_clamp:
		case _parse_register_invert_R0_plus_D1_clamp:
		case _parse_register_R0_plus_invert_D1_clamp:
		case _parse_register_invert_R0_plus_invert_D1_clamp:
			valid = destination == _parse_destination_final_combiner_color;
			break;
		default:
			match_unreachable(THIS_FILE, 1235);
		}
	}

	if (destination == _parse_destination_final_combiner_E || destination == _parse_destination_final_combiner_F || destination == _parse_destination_final_combiner_color || destination == _parse_destination_final_combiner_alpha)
	{
		if (source_mapping != _parse_register_mapping_unsigned && source_mapping != _parse_register_mapping_invert)
		{
			valid = false;
		}
	}

	return valid;
}

static bool parse_negate_register_mapping(e_parse_register_mapping *register_mapping)
{
	match_assert(THIS_FILE, 1256, register_mapping);

	switch (*register_mapping)
	{
	case _parse_register_mapping_unsigned:
	case _parse_register_mapping_signed:
		*register_mapping = _parse_register_mapping_negate;
		break;
	case _parse_register_mapping_invert:
		return false;
	case _parse_register_mapping_negate:
		*register_mapping = _parse_register_mapping_signed;
		break;
	case _parse_register_mapping_expand:
		*register_mapping = _parse_register_mapping_expand_negate;
		break;
	case _parse_register_mapping_expand_negate:
		*register_mapping = _parse_register_mapping_expand;
		break;
	case _parse_register_mapping_half_bias:
		*register_mapping = _parse_register_mapping_half_bias_negate;
		break;
	case _parse_register_mapping_half_bias_negate:
		*register_mapping = _parse_register_mapping_half_bias;
		break;
	default:
		match_unreachable(THIS_FILE, 1286);
	}

	return true;
}

static bool parse_check_equation(s_parse_equation_product const *products, long product_count, e_parse_register destination_register, long maximum_product_count, long maximum_variable_count, bool allow_dot_product, bool allow_mux, bool allow_subtract)
{
	long product_index;

	match_assert(THIS_FILE, 1305, products);

	if (product_count < 1)
	{
		parse_error("no source", NULL);
		return false;
	}

	if (product_count > maximum_product_count)
	{
		parse_error("too many variables", NULL);
		return false;
	}

	for (product_index = 0; product_index < product_count; product_index++)
	{
		s_parse_equation_product const *product = &products[product_index];
		long variable_index;

		match_assert(THIS_FILE, 1323, product->count>0);

		if (product->count > maximum_variable_count)
		{
			parse_error("too many variables", NULL);
			return false;
		}

		if (product_index < product_count - 1)
		{
			if (product->outer_operand == _parse_operand_mux && !allow_mux)
			{
				parse_error("mux not supported in this configuration", NULL);
				return false;
			}

			if (product->outer_operand == _parse_operand_subtract && !allow_subtract)
			{
				parse_error("subtract not supported in this configuration", NULL);
				return false;
			}
		}

		for (variable_index = 0; variable_index < product->count; variable_index++)
		{
			if (!parse_source_register_is_valid(product->registers[variable_index], product->mappings[variable_index], destination_register))
			{
				parse_error("source register or mapping not supported in this configuration", NULL);
				return false;
			}

			if (variable_index < product->count - 1 && product->inner_operands[0] == _parse_operand_dot_product)
			{
				if (!allow_dot_product)
				{
					parse_error("dot product not supported in this configuration", NULL);
					return false;
				}

				if (product_count > 1)
				{
					parse_error("dot product not supported in mux/sum", NULL);
					return false;
				}
			}
		}
	}

	return true;
}

static bool parse_append_to_general_combiner(e_parse_register destination_register, s_parse_equation_product const *products, long product_count, e_parse_output_mapping output_mapping, s_parse_combiner *combiner)
{
	e_parse_destination destination = parse_destination_from_destination_register(destination_register);
	e_parse_channel channel = parse_channel_from_destination(destination);

	if (!parse_check_equation(products, product_count, destination_register, 2, 2, destination == _parse_destination_general_combiner_color, true, true))
	{
		return false;
	}

	if (combiner->final_combiner_flag)
	{
		parse_error("attempted to build general combiner and final combiner together", NULL);
		return false;
	}

	if (output_mapping != _parse_output_mapping_none)
	{
		if (combiner->output_mapping[channel] != _parse_output_mapping_none && combiner->output_mapping[channel] != output_mapping)
		{
			parse_error("multiple output mappings per channel not supported", NULL);
			return false;
		}

		combiner->output_mapping[channel] = output_mapping;
	}

	if (product_count == 1)
	{
		e_parse_register *product_destination;
		e_parse_register *first_register;
		e_parse_register_mapping *first_mapping;
		e_parse_register *second_register;
		e_parse_register_mapping *second_mapping;
		bool *dot_product;

		match_assert(THIS_FILE, 1432, products[0].count>0);

		if (combiner->AB_destination[channel] == _parse_register_none && combiner->sum_destination[channel] == _parse_register_none)
		{
			product_destination = &combiner->AB_destination[channel];
			first_register = &combiner->A_register[channel];
			first_mapping = &combiner->A_mapping[channel];
			second_register = &combiner->B_register[channel];
			second_mapping = &combiner->B_mapping[channel];
			dot_product = &combiner->AB_dot_product;
		}
		else if (combiner->CD_destination[channel] == _parse_register_none && combiner->sum_destination[channel] == _parse_register_none)
		{
			product_destination = &combiner->CD_destination[channel];
			first_register = &combiner->C_register[channel];
			first_mapping = &combiner->C_mapping[channel];
			second_register = &combiner->D_register[channel];
			second_mapping = &combiner->D_mapping[channel];
			dot_product = &combiner->CD_dot_product;

			if (combiner->AB_destination[channel] == destination_register)
			{
				parse_error("attempted to write two results to the same register", NULL);
				return false;
			}
		}
		else
		{
			parse_error("failed to append equation to combiner", NULL);
			return false;
		}

		*product_destination = destination_register;
		*first_register = products[0].registers[0];
		*first_mapping = products[0].mappings[0];

		if (products[0].count == 1)
		{
			*second_register = _parse_register_zero;
			*second_mapping = _parse_register_mapping_invert;
		}
		else
		{
			match_assert(THIS_FILE, 1478, products[0].count==2);

			*second_register = products[0].registers[1];
			*second_mapping = products[0].mappings[1];

			if (products[0].inner_operands[0] == _parse_operand_dot_product)
			{
				match_assert(THIS_FILE, 1484, destination==_parse_destination_general_combiner_color);
				*dot_product = true;
			}
			else
			{
				match_assert(THIS_FILE, 1489, products[0].inner_operands[0]==_parse_operand_multiply);
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1495, product_count==2);
		match_assert(THIS_FILE, 1496, products[0].count>0);
		match_assert(THIS_FILE, 1497, products[1].count>0);

		if (combiner->AB_destination[channel] != _parse_register_none || combiner->CD_destination[channel] != _parse_register_none || combiner->sum_destination[channel] != _parse_register_none)
		{
			parse_error("failed to append equation to combiner", NULL);
			return false;
		}

		combiner->sum_destination[channel] = destination_register;

		combiner->A_register[channel] = products[0].registers[0];
		combiner->A_mapping[channel] = products[0].mappings[0];

		if (products[0].count == 1)
		{
			combiner->B_register[channel] = _parse_register_zero;
			combiner->B_mapping[channel] = _parse_register_mapping_invert;
		}
		else
		{
			combiner->B_register[channel] = products[0].registers[1];
			combiner->B_mapping[channel] = products[0].mappings[1];
		}

		combiner->C_register[channel] = products[1].registers[0];
		combiner->C_mapping[channel] = products[1].mappings[0];

		if (products[1].count == 1)
		{
			combiner->D_register[channel] = _parse_register_zero;
			combiner->D_mapping[channel] = _parse_register_mapping_invert;
		}
		else
		{
			combiner->D_register[channel] = products[1].registers[1];
			combiner->D_mapping[channel] = products[1].mappings[1];
		}

		if (products[0].outer_operand == _parse_operand_subtract)
		{
			if (!parse_negate_register_mapping(&combiner->C_mapping[channel]) && !parse_negate_register_mapping(&combiner->D_mapping[channel]))
			{
				parse_error("failed to negate CD product for '-' operator", NULL);
				return false;
			}
		}
		else if (products[0].outer_operand == _parse_operand_mux)
		{
			combiner->mux[channel] = true;
		}
	}

	combiner->general_combiner_flag = true;

	return true;
}

static bool parse_append_to_final_combiner_single_variable(e_parse_register destination_register, s_parse_equation_product const *products, long product_count, s_parse_combiner *combiner)
{
	if (!parse_check_equation(products, product_count, destination_register, 1, 1, false, false, false))
	{
		return false;
	}

	if (combiner->general_combiner_flag)
	{
		parse_error("attempted to build general combiner and final combiner together", NULL);
		return false;
	}

	e_parse_register *final_register = NULL;
	e_parse_register_mapping *final_mapping = NULL;

	switch (destination_register)
	{
	case _parse_register_E:
		final_register = &combiner->final_E_register;
		final_mapping = &combiner->final_E_mapping;
		break;
	case _parse_register_F:
		final_register = &combiner->final_F_register;
		final_mapping = &combiner->final_F_mapping;
		break;
	case _parse_register_source_alpha:
		final_register = &combiner->final_alpha_register;
		final_mapping = &combiner->final_alpha_mapping;
		break;
	default:
		match_unreachable(THIS_FILE, 1607);
	}

	if (*final_register == _parse_register_none)
	{
		*final_register = products[0].registers[0];
		*final_mapping = products[0].mappings[0];
		combiner->final_combiner_flag = true;
	}
	else
	{
		parse_error("attempted to write two results to the same register", NULL);
		return false;
	}

	return true;
}

/* A*B + INVERT(A)*C + D */
static bool parse_append_to_final_combiner_multi_variable(e_parse_register destination_register, s_parse_equation_product const *products, long product_count, s_parse_combiner *combiner)
{
	if (!parse_check_equation(products, product_count, destination_register, 3, 2, false, false, false))
	{
		return false;
	}

	if (combiner->general_combiner_flag)
	{
		parse_error("attempted to build general combiner and final combiner together", NULL);
		return false;
	}

	if (combiner->final_A_register == _parse_register_none)
	{
		if (product_count == 1 && products[0].count == 1)
		{
			combiner->final_A_register = _parse_register_zero;
			combiner->final_A_mapping = _parse_register_mapping_unsigned;
			combiner->final_B_register = _parse_register_zero;
			combiner->final_B_mapping = _parse_register_mapping_unsigned;
			combiner->final_C_register = _parse_register_zero;
			combiner->final_C_mapping = _parse_register_mapping_unsigned;
			combiner->final_D_register = products[0].registers[0];
			combiner->final_D_mapping = products[0].mappings[0];
		}
		else if (products[0].registers[0] != _parse_register_R0_plus_D1)
		{
			combiner->final_A_register = products[0].registers[0];
			combiner->final_A_mapping = products[0].mappings[0];

			if (products[0].count == 1)
			{
				combiner->final_B_register = _parse_register_zero;
				combiner->final_B_mapping = _parse_register_mapping_invert;
			}
			else
			{
				match_assert(THIS_FILE, 1686, products[0].count==2);
				combiner->final_B_register = products[0].registers[1];
				combiner->final_B_mapping = products[0].mappings[1];
			}

			if (product_count == 1)
			{
				combiner->final_C_register = _parse_register_zero;
				combiner->final_C_mapping = _parse_register_mapping_unsigned;
				combiner->final_D_register = _parse_register_zero;
				combiner->final_D_mapping = _parse_register_mapping_unsigned;
			}
			else if (product_count == 2 && products[1].count == 1)
			{
				combiner->final_C_register = _parse_register_zero;
				combiner->final_C_mapping = _parse_register_mapping_unsigned;
				combiner->final_D_register = products[1].registers[0];
				combiner->final_D_mapping = products[1].mappings[0];
			}
			else if (products[1].registers[0] == products[0].registers[0] && products[1].mappings[0] != products[0].mappings[0])
			{
				if (products[1].count == 1)
				{
					combiner->final_C_register = _parse_register_zero;
					combiner->final_C_mapping = _parse_register_mapping_invert;
				}
				else
				{
					match_assert(THIS_FILE, 1723, products[1].count==2);
					combiner->final_C_register = products[1].registers[1];
					combiner->final_C_mapping = products[1].mappings[1];
				}

				if (product_count == 2)
				{
					combiner->final_D_register = _parse_register_zero;
					combiner->final_D_mapping = _parse_register_mapping_unsigned;
				}
				else
				{
					match_assert(THIS_FILE, 1735, product_count==3);

					if (products[2].count == 1)
					{
						combiner->final_D_register = products[2].registers[0];
						combiner->final_D_mapping = products[2].mappings[0];
					}
					else
					{
						parse_error("failed to build final combiner - A*B + INVERT(A)*C + D", NULL);
						return false;
					}
				}
			}
			else
			{
				parse_error("failed to build final combiner - A*B + INVERT(A)*C + D", NULL);
				return false;
			}
		}
		else
		{
			parse_error("failed to build final combiner - [R0+D1] isn't supported in input A", NULL);
			return false;
		}
	}
	else
	{
		parse_error("attempted to write two results to the same register", NULL);
		return false;
	}

	combiner->final_combiner_flag = true;

	return true;
}

/* All variants of [R0+D1] are one register, their settings belong to the combiner. */
static bool parse_fixup_R0_plus_D1(s_parse_equation_product *products, long product_count, s_parse_combiner *combiner)
{
	bool found = false;
	long product_index;

	match_assert(THIS_FILE, 1771, products);
	match_assert(THIS_FILE, 1772, combiner);

	for (product_index = 0; product_index < product_count; product_index++)
	{
		s_parse_equation_product *product = &products[product_index];
		long variable_index;

		for (variable_index = 0; variable_index < product->count; variable_index++)
		{
			bool valid = true;
			bool invert_R0 = false;
			bool invert_D1 = false;
			bool clamp_sum = false;

			switch (product->registers[variable_index])
			{
			case _parse_register_R0_plus_D1:
				break;
			case _parse_register_invert_R0_plus_D1:
				invert_R0 = true;
				break;
			case _parse_register_R0_plus_invert_D1:
				invert_D1 = true;
				break;
			case _parse_register_invert_R0_plus_invert_D1:
				invert_R0 = true;
				invert_D1 = true;
				break;
			case _parse_register_R0_plus_D1_clamp:
				clamp_sum = true;
				break;
			case _parse_register_invert_R0_plus_D1_clamp:
				invert_R0 = true;
				clamp_sum = true;
				break;
			case _parse_register_R0_plus_invert_D1_clamp:
				invert_D1 = true;
				clamp_sum = true;
				break;
			case _parse_register_invert_R0_plus_invert_D1_clamp:
				invert_R0 = true;
				invert_D1 = true;
				clamp_sum = true;
				break;
			default:
				valid = false;
				break;
			}

			if (valid && found)
			{
				if (invert_R0 != combiner->invert_R0 || invert_D1 != combiner->invert_D1 || clamp_sum != combiner->clamp_sum)
				{
					parse_error("[R0+D1] specified in multiple configurations", NULL);
					return false;
				}

				combiner->invert_R0 = invert_R0;
				combiner->invert_D1 = invert_D1;
				combiner->clamp_sum = clamp_sum;
				found = true;
				product->registers[variable_index] = _parse_register_R0_plus_D1;
			}
		}
	}

	return true;
}

static char const *parse_append_constant_to_combiner(char const *s, long constant_register, s_parse_combiner *combiner)
{
	byte *components = NULL;
	char *constant_variable_name_ptr[3] = { NULL, NULL, NULL };
	char *color_variable_name = NULL;
	e_parse_constant_function *constant_function_type_ptr[3] = { NULL, NULL, NULL };
	e_parse_constant_function *color_function_type = NULL;
	bool *constant_set = NULL;
	long component_count = 0;
	long component_index;

	match_assert(THIS_FILE, 1868, s);
	match_assert(THIS_FILE, 1869, combiner);

	switch (constant_register)
	{
	case _parse_register_C0:
		components = combiner->C0_color;
		constant_variable_name_ptr[0] = combiner->C0_color_component_names[0];
		constant_variable_name_ptr[1] = combiner->C0_color_component_names[1];
		constant_variable_name_ptr[2] = combiner->C0_color_component_names[2];
		constant_function_type_ptr[0] = &combiner->C0_color_component_functions[0];
		constant_function_type_ptr[1] = &combiner->C0_color_component_functions[1];
		constant_function_type_ptr[2] = &combiner->C0_color_component_functions[2];
		color_variable_name = combiner->C0_color_name;
		color_function_type = &combiner->C0_color_function;
		constant_set = &combiner->C0_color_set;
		component_count = 3;
		break;
	case _parse_register_C0_alpha:
		components = &combiner->C0_alpha;
		constant_variable_name_ptr[0] = combiner->C0_alpha_name;
		constant_function_type_ptr[0] = &combiner->C0_alpha_function;
		constant_set = &combiner->C0_alpha_set;
		component_count = 1;
		break;
	case _parse_register_C1:
		components = combiner->C1_color;
		constant_variable_name_ptr[0] = combiner->C1_color_component_names[0];
		constant_variable_name_ptr[1] = combiner->C1_color_component_names[1];
		constant_variable_name_ptr[2] = combiner->C1_color_component_names[2];
		constant_function_type_ptr[0] = &combiner->C1_color_component_functions[0];
		constant_function_type_ptr[1] = &combiner->C1_color_component_functions[1];
		constant_function_type_ptr[2] = &combiner->C1_color_component_functions[2];
		color_variable_name = combiner->C1_color_name;
		color_function_type = &combiner->C1_color_function;
		constant_set = &combiner->C1_color_set;
		component_count = 3;
		break;
	case _parse_register_C1_alpha:
		components = &combiner->C1_alpha;
		constant_variable_name_ptr[0] = combiner->C1_alpha_name;
		constant_function_type_ptr[0] = &combiner->C1_alpha_function;
		constant_set = &combiner->C1_alpha_set;
		component_count = 1;
		break;
	default:
		match_unreachable(THIS_FILE, 1914);
	}

	match_assert(THIS_FILE, 1917, component_count>0);

	if (*constant_set)
	{
		parse_error("attempted to write two constants to the same register", s);
		return NULL;
	}

	*constant_set = true;

	if (component_count > 1 && parse_test_char(&s, '$', false))
	{
		byte unused;

		s = parse_byte(s, &unused, color_variable_name, color_function_type);
	}
	else
	{
		if (component_count > 1)
		{
			s = parse_expected_char(s, '{');
			if (!s)
			{
				return NULL;
			}
		}

		for (component_index = 0; s && component_index < component_count; component_index++)
		{
			if (component_index > 0)
			{
				s = parse_expected_char(s, ',');
				if (!s)
				{
					return NULL;
				}
			}

			match_assert(THIS_FILE, 1958, component_index<NUMBEROF(constant_variable_name_ptr));
			s = parse_byte(s, &components[component_index], constant_variable_name_ptr[component_index], constant_function_type_ptr[component_index]);
		}

		if (component_count > 1)
		{
			s = parse_expected_char(s, '}');
			if (!s)
			{
				return NULL;
			}
		}
	}

	return s;
}

static bool parse_line(char const *s, s_parse_combiner *combiner)
{
	e_parse_register destination_register;

	match_assert(THIS_FILE, 1982, s);
	match_assert(THIS_FILE, 1983, combiner);

	s = parse_register(s, false, &destination_register, NULL);
	if (!s)
	{
		return false;
	}

	s = parse_expected_char(s, '=');
	if (!s)
	{
		return false;
	}

	if (destination_register == _parse_register_C0 || destination_register == _parse_register_C0_alpha || destination_register == _parse_register_C1 || destination_register == _parse_register_C1_alpha)
	{
		s = parse_append_constant_to_combiner(s, destination_register, combiner);
		if (!s)
		{
			return false;
		}

		while (isspace(*s))
		{
			s++;
		}

		if (*s)
		{
			parse_error("unexpected code following constant declaration", s);
			return false;
		}
	}
	else
	{
		e_parse_destination destination = parse_destination_from_destination_register(destination_register);
		s_parse_equation_product products[k_maximum_parse_equation_products];
		e_parse_output_mapping output_mapping = _parse_output_mapping_none;
		long product_count = 0;
		bool general_combiner = destination == _parse_destination_general_combiner_color || destination == _parse_destination_general_combiner_alpha;

		if (!parse_equation(s, general_combiner, products, &product_count, &output_mapping))
		{
			return false;
		}

		if (output_mapping != _parse_output_mapping_none && !general_combiner)
		{
			parse_error("output mappings only supported in general combiner", NULL);
			return false;
		}

		bool success = true;

		switch (destination)
		{
		case _parse_destination_general_combiner_color:
		case _parse_destination_general_combiner_alpha:
			if (!(parse_append_to_general_combiner(destination_register, products, product_count, output_mapping, combiner)))
			{
				success = false;
			}
			break;
		case _parse_destination_final_combiner_E:
		case _parse_destination_final_combiner_F:
		case _parse_destination_final_combiner_alpha:
			if (!(parse_append_to_final_combiner_single_variable(destination_register, products, product_count, combiner)))
			{
				success = false;
			}
			break;
		case _parse_destination_final_combiner_color:
			if (!(parse_fixup_R0_plus_D1(products, product_count, combiner) && parse_append_to_final_combiner_multi_variable(destination_register, products, product_count, combiner)))
			{
				success = false;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 2074);
		}

		if (!success)
		{
			return false;
		}
	}

	return true;
}
