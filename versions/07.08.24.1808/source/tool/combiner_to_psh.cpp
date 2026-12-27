/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "tag_files/files.h"
#include "tool/combiner_to_psh.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\combiner_to_psh.cpp"

enum
{
	/* a register that no token gives */
	_register_unknown42 = 42
};

enum
{
	_directive_switch = 0,
	_directive_case,
	_directive_endswitch,
	_directive_texture,
	_directive_dcl
};

enum
{
	_extern_type_component = 0,
	_extern_type_color,
	_extern_type_switch
};

enum
{
	k_maximum_combiner_case_values = 32,
	k_color_components = 3,
	_alpha_component = 3
};

/* what a permutation uses; the names are ours */
enum
{
	_permutation_reads_color0_bit = 0,
	_permutation_writes_color0_bit,
	_permutation_reads_color1_bit,
	_permutation_writes_color1_bit
};

/* ---------- types */

/* Only the name of the table ms_function_tokens and its member `name` are in the original. */
struct s_token
{
	char const *name;
	long value;
};

/* ---------- prototypes */

void combiner_to_psh_directory(void);
static long find_token(char const *text, s_token const *tokens, char const **after);
static char const *skip_white_space(char const *text);
static bool combiner_to_psh(char const *input_name, char const *output_name);
static char const *skip_identifier(char const *text);
static long get_first_case_value(unsigned long case_values);
static long get_next_case_value(unsigned long case_values, long case_value);

/* ---------- globals */

static char const *combiner_directory = "source\\rasterizer\\dx9\\pixel_shaders_dx9";

static s_token ms_directive_tokens[] =
{
	{ "switch", _directive_switch },
	{ "case", _directive_case },
	{ "endswitch", _directive_endswitch },
	{ "texture", _directive_texture },
	{ "dcl", _directive_dcl },
	{ NULL, NONE }
};

static s_token ms_register_tokens[] =
{
	{ "0", _register_zero },
	{ "1", _register_one },
	{ "1/2", _register_one_half },
	{ "R0", _register_r0 },
	{ "R1", _register_r1 },
	{ "R0a", _register_r0_alpha },
	{ "R1a", _register_r1_alpha },
	{ "R0b", _register_r0_blue },
	{ "R1b", _register_r1_blue },
	{ "T0", _register_t0 },
	{ "T1", _register_t1 },
	{ "T2", _register_t2 },
	{ "T3", _register_t3 },
	{ "T0a", _register_t0_alpha },
	{ "T1a", _register_t1_alpha },
	{ "T2a", _register_t2_alpha },
	{ "T3a", _register_t3_alpha },
	{ "T0b", _register_t0_blue },
	{ "T1b", _register_t1_blue },
	{ "T2b", _register_t2_blue },
	{ "T3b", _register_t3_blue },
	{ "D0", _register_d0 },
	{ "D1", _register_d1 },
	{ "D0a", _register_d0_alpha },
	{ "D1a", _register_d1_alpha },
	{ "D0b", _register_d0_blue },
	{ "D1b", _register_d1_blue },
	{ "C0", _register_c0 },
	{ "C1", _register_c1 },
	{ "C0a", _register_c0_alpha },
	{ "C1a", _register_c1_alpha },
	{ "C0b", _register_c0_blue },
	{ "C1b", _register_c1_blue },
	{ "FOG", _register_fog },
	{ "FOGa", _register_fog_alpha },
	{ "FOGb", _register_fog_blue },
	{ "E", _register_e },
	{ "F", _register_f },
	{ "EF", _register_ef },
	{ "SRCCOLOR", _register_source_color },
	{ "SRCALPHA", _register_source_alpha },
	{ "[R0+D1]", _register_r0_plus_d1 },
	{ "[INVERT(R0)+D1]", _register_inverted_r0_plus_d1 },
	{ "[R0+INVERT(D1)]", _register_r0_plus_inverted_d1 },
	{ "[INVERT(R0)+INVERT(D1)]", _register_inverted_r0_plus_inverted_d1 },
	{ "[R0+D1:clamp]", _register_r0_plus_d1_clamped },
	{ "[INVERT(R0)+D1:clamp]", _register_inverted_r0_plus_d1_clamped },
	{ "[R0+INVERT(D1):clamp]", _register_r0_plus_inverted_d1_clamped },
	{ "[INVERT(R0)+INVERT(D1):clamp]", _register_inverted_r0_plus_inverted_d1_clamped },
	{ NULL, NONE }
};

static s_token ms_output_modifier_tokens[] =
{
	{ "OUT_IDENTITY", _output_modifier_identity },
	{ "OUT_SCALE_BY_2", _output_modifier_scale_by_2 },
	{ "OUT_SCALE_BY_4", _output_modifier_scale_by_4 },
	{ "OUT_SCALE_BY_1/2", _output_modifier_scale_by_half },
	{ "OUT_EXPAND", _output_modifier_expand },
	{ "OUT_SIGNED_BIAS", _output_modifier_signed_bias },
	{ NULL, NONE }
};

static s_token ms_input_modifier_tokens[] =
{
	{ "UNSIGNED", _input_modifier_unsigned },
	{ "SIGNED", _input_modifier_signed },
	{ "INVERT", _input_modifier_invert },
	{ "NEGATE", _input_modifier_negate },
	{ "EXPAND", _input_modifier_expand },
	{ "EXPAND_NEGATE", _input_modifier_expand_negate },
	{ "HALF_BIAS", _input_modifier_half_bias },
	{ "HALF_BIAS_NEGATE", _input_modifier_half_bias_negate },
	{ NULL, NONE }
};

static s_token ms_operator_tokens[] =
{
	{ "*", _parse_operator_multiply },
	{ ".", _parse_operator_dot },
	{ "+", _parse_operator_add },
	{ "-", _parse_operator_subtract },
	{ "mux", _parse_operator_mux },
	{ NULL, NONE }
};

static s_token ms_function_tokens[] =
{
	{ "IDENTITY", 0 },
	{ "INVERT", 1 },
	{ "COS", 2 },
	{ "COSINV", 3 },
	{ "SIN", 4 },
	{ "SININV", 5 },
	{ NULL, NONE }
};

/* the number of the first component */
static s_token ms_declaration_tokens[] =
{
	{ "oD0", 0 },
	{ "oD1", 4 },
	{ "oT0", 8 },
	{ "oT1", 12 },
	{ "oT2", 16 },
	{ "oT3", 20 },
	{ NULL, NONE }
};

/* ---------- code */

/* Converts all combiners of the directory; nobody calls it, and its name is ours. */
void combiner_to_psh_directory(void)
{
	s_file_reference directory;
	s_find_file_data find_data;
	s_file_reference file;
	long failed_count = 0;
	char full_name_buffer[256];
	char psh_name_buffer[256];
	s_file_reference psh_file;

	file_reference_create_from_path(&directory, combiner_directory, true);
	find_files_start_with_search_spec(&find_data, 0, &directory, "*.txt");

	while (find_files_next(&find_data, &file, NULL))
	{
		file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), full_name_buffer);
		file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), psh_name_buffer);
		strcat_s(psh_name_buffer, sizeof(psh_name_buffer), ".psh");
		file_reference_create_from_path(&psh_file, psh_name_buffer, false);

		if (file_exists(&psh_file) && file_read_only(&psh_file))
		{
			wprintf(c_string_resource(2824).c_str(), c_string_converter(psh_name_buffer).get_wide());
			continue;
		}

		if (!combiner_to_psh(full_name_buffer, psh_name_buffer))
		{
			fprintf(stderr, "%s: failed\n", full_name_buffer);
			failed_count++;
		}
	}

	find_files_end(&find_data);
	wprintf(c_string_resource(2825).c_str(), failed_count);
}

/* ---------- private code */

/* The value of the longest token that the text begins with, or NONE. */
static long find_token(char const *text, s_token const *tokens, char const **after)
{
	long value = NONE;
	long token_index;
	unsigned int longest_length = 0;
	unsigned int text_length;

	text = skip_white_space(text);
	text_length = strlen(text);

	for (token_index = 0; tokens[token_index].name; token_index++)
	{
		unsigned int length = strlen(tokens[token_index].name);

		if (length >= longest_length && length <= text_length && csmemcmp(text, tokens[token_index].name, length) == 0)
		{
			longest_length = length;
			value = tokens[token_index].value;
		}
	}

	if (value != NONE && after)
	{
		text += longest_length;
		while (isspace(*text))
		{
			text++;
		}
		*after = text;
	}

	return value;
}

static char const *skip_white_space(char const *text)
{
	while (isspace(*text))
	{
		text++;
	}

	return text;
}

static bool combiner_to_psh(char const *input_name, char const *output_name)
{
	c_combiner_to_psh converter;

	return converter.convert(input_name, output_name);
}

c_combiner_to_psh::c_combiner_to_psh() :
	m_filename(NULL),
	m_text(NULL),
	m_lines(NULL),
	m_num_lines(0),
	m_line(NONE),
	m_declared_components(0)
{
}

c_combiner_to_psh::~c_combiner_to_psh()
{
	dispose();
}

bool c_combiner_to_psh::convert(char const *input_name, char const *output_name)
{
	bool success = true;
	long size;
	FILE *infile;
	FILE *outfile;

	dispose();

	size = strlen(input_name) + 1;
	m_filename = new char[size];
	strcpy_s(m_filename, size, input_name);

	infile = NULL;
	outfile = NULL;
	fopen_s(&infile, input_name, "rb");
	success = infile != NULL;
	if (!success)
	{
		error(c_string_resource(2826).c_str());
	}

	success = success && read_lines(infile);
	success = success && parse_lines();

	if (success)
	{
		fopen_s(&outfile, output_name, "w");
		success = outfile != NULL;
		if (!success)
		{
			error(c_string_resource(2827).c_str());
		}
	}

	success = success && map_constants();
	success = success && write_header(outfile);
	success = success && write_permutations(outfile);

	if (infile)
	{
		fclose(infile);
	}

	if (outfile)
	{
		fclose(outfile);
	}

	return success;
}

void c_combiner_to_psh::dispose(void)
{
	for (long texture_stage = 0; texture_stage < k_texture_stages; texture_stage++)
	{
		m_texture_stages[texture_stage].used = false;
	}

	delete[] m_filename;
	m_filename = NULL;
	delete[] m_text;
	m_text = NULL;
	delete[] m_lines;
	m_lines = NULL;
	m_num_lines = 0;
	m_line = NONE;
	m_declared_components = 0;
}

void __cdecl c_combiner_to_psh::error(char const *format, ...)
{
	char text[1024];
	va_list arguments;

	va_start(arguments, format);
	_vsnprintf_s(text, NUMBEROF(text), _TRUNCATE, format, arguments);
	va_end(arguments);

	fprintf(stderr, "%s(%d): %s\n", m_filename ? m_filename : "<unknown>", m_line + 1, text);
}

void __cdecl c_combiner_to_psh::error(wchar_t const *format, ...)
{
	wchar_t text[1024];
	va_list arguments;

	va_start(arguments, format);
	_vsnwprintf_s(text, NUMBEROF(text), _TRUNCATE, format, arguments);
	va_end(arguments);

	fwprintf(stderr, L"%s(%d): %s\n", m_filename ? c_string_converter(m_filename).get_wide() : L"<unknown>", m_line + 1, text);
}

bool c_combiner_to_psh::read_lines(FILE *file)
{
	long size;
	long lines;
	long line_index;
	char *p;
	char *next;
	bool last_line;

	if (fseek(file, 0, SEEK_END) != 0)
	{
		error(c_string_resource(5186).c_str());
		return false;
	}

	size = ftell(file);
	if (fseek(file, 0, SEEK_SET) != 0)
	{
		error(c_string_resource(5186).c_str());
		return false;
	}

	m_text = new char[size + 1];
	m_text[size] = 0;
	if (fread(m_text, 1, size, file) != size)
	{
		error(c_string_resource(2828).c_str());
		return false;
	}

	for (p = m_text; *p; p++)
	{
		if (*p == '\n')
		{
			m_num_lines++;
		}
	}
	m_num_lines++;

	m_lines = new char *[m_num_lines];
	for (line_index = 0; line_index < m_num_lines; line_index++)
	{
		m_lines[line_index] = NULL;
	}

	lines = 0;
	last_line = false;
	p = m_text;

	for (;;)
	{
		while (isspace(*p) && *p != '\n')
		{
			p++;
		}

		if (*p == 0)
		{
			break;
		}

		m_lines[lines++] = p;

		next = strchr(p, '\n');
		if (!next)
		{
			last_line = true;
		}
		else
		{
			*next = 0;
			next++;
		}

		p = strstr(m_lines[lines - 1], "//");
		if (p)
		{
			*p = 0;
		}

		/* white space at the end */
		p = m_lines[lines - 1];
		p += strlen(p) - 1;
		while (p >= m_lines[lines - 1] && isspace(*p))
		{
			p--;
		}
		p++;
		*p = 0;

		if (last_line)
		{
			break;
		}

		p = next;
	}

	match_assert(THIS_FILE, 557, lines <= m_num_lines);
	m_num_lines = lines;

	return true;
}

bool c_combiner_to_psh::parse_lines(void)
{
	bool success = true;

	new_fragment(NONE);

	for (m_line = 0; m_line < m_num_lines; m_line++)
	{
		char const *line = m_lines[m_line];

		if (*line == 0)
		{
			continue;
		}

		if (*line == '#')
		{
			if (!parse_directive(line + 1))
			{
				success = false;
			}
		}
		else if (strncmp(line, "---", 3) == 0)
		{
			success = parse_combiner();
		}
		else if (*line == 'C')
		{
			success = parse_constant(line);
		}
		else
		{
			success = parse_expression(line);
		}
	}

	return success;
}

bool c_combiner_to_psh::parse_character(char const **text, char character)
{
	char const *p = skip_white_space(*text);

	if (*p != character)
	{
		error(c_string_resource(2829).c_str(), character);
		return false;
	}

	*text = p + 1;

	return true;
}

bool c_combiner_to_psh::parse_value(char const **text, byte *value)
{
	long digit_index;
	unsigned long number;
	char const *p = *text;

	*value = 0;

	if (!isdigit(*p))
	{
		error(c_string_resource(2830).c_str());
		return false;
	}

	for (digit_index = 0, number = 0; digit_index < 3 && isdigit(p[digit_index]); digit_index++)
	{
		number = number * 10 + p[digit_index] - '0';
	}

	if (number > UNSIGNED_CHAR_MAX || digit_index == 3 && isdigit(p[3]))
	{
		error(c_string_resource(2831).c_str());
		return false;
	}

	*text = p + digit_index;
	*value = (byte)number;

	return true;
}

/* $name or $FUNCTION:name */
bool c_combiner_to_psh::parse_extern(char const **text, long *extern_index, long *function, long type)
{
	char const *p = *text;
	char const *q;
	bool success = parse_character(&p, '$');
	long function_value = 0;
	long index = NONE;

	if (success)
	{
		q = skip_identifier(p);
		if (q == p)
		{
			error(c_string_resource(2832).c_str());
			success = false;
		}
		else if (*q == ':')
		{
			if (!function)
			{
				error(c_string_resource(2833).c_str());
				success = false;
			}
			else
			{
				function_value = find_token(p, ms_function_tokens, &p);
				if (function_value == NONE || *p != ':')
				{
					/* an original bug: this is no failure */
					error(c_string_resource(2834).c_str());
				}
				else
				{
					p++;
					q = skip_identifier(p);
					if (q == p)
					{
						error(c_string_resource(2832).c_str());
						success = false;
					}
				}
			}
		}
	}

	if (success)
	{
		long length = q - p;

		for (index = 0; index < (long)m_externs.size(); index++)
		{
			s_extern *existing_extern = &m_externs[index];

			if (existing_extern->name_length == length && csmemcmp(existing_extern->name, p, length) == 0)
			{
				break;
			}
		}

		if (index == m_externs.size())
		{
			s_extern new_extern;

			new_extern.name = p;
			new_extern.name_length = length;
			new_extern.type = type;
			m_externs.push_back(new_extern);
		}
		else if (m_externs[index].type != type)
		{
			error(c_string_resource(2835).c_str());
			success = false;
		}
	}

	if (success)
	{
		if (function)
		{
			*function = function_value;
		}
		*extern_index = index;
		*text = q;
	}

	return success;
}

static char const *skip_identifier(char const *text)
{
	if (isalpha(*text) || *text == '_')
	{
		while (isalpha(*text) || isdigit(*text) || *text == '_')
		{
			text++;
		}
	}

	return text;
}

bool c_combiner_to_psh::parse_directive(char const *text)
{
	bool success = true;
	char const *after;

	switch (find_token(text, ms_directive_tokens, &after))
	{
	case _directive_texture:
		success = parse_texture(after);
		break;

	case _directive_switch:
		success = parse_switch(after);
		break;

	case _directive_case:
		success = parse_case(after);
		break;

	case _directive_endswitch:
		success = parse_endswitch();
		break;

	case _directive_dcl:
		success = parse_dcl(after);
		break;

	case NONE:
		error(c_string_resource(2836).c_str());
		success = false;
		break;
	}

	return success;
}

bool c_combiner_to_psh::parse_texture(char const *text)
{
	bool success = true;
	long stage;
	long mode;
	long dot;
	long input;

	if (sscanf_s(text, "%d mode=%d dot=%d input=%d", &stage, &mode, &dot, &input) != 4)
	{
		success = false;
		error(c_string_resource(2837).c_str());
	}

	if (success && stage > 3)
	{
		error(c_string_resource(2838).c_str());
		success = false;
	}

	if (success && m_texture_stages[stage].used)
	{
		error(c_string_resource(2839).c_str());
		success = false;
	}

	match_assert(THIS_FILE, 819, stage >= 0 && stage < 4);

	m_texture_stages[stage].used = true;
	m_texture_stages[stage].mode = mode;
	m_texture_stages[stage].dot = dot;
	m_texture_stages[stage].input = input;

	return success;
}

bool c_combiner_to_psh::parse_switch(char const *text)
{
	bool success = true;
	long extern_id;

	success = success && parse_extern(&text, &extern_id, NULL, _extern_type_switch);
	if (success)
	{
		new_fragment(extern_id);
	}

	return success;
}

bool c_combiner_to_psh::parse_case(char const *text)
{
	bool success = true;
	long case_value;

	if (sscanf_s(text, "%d", &case_value) != 1)
	{
		error(c_string_resource(2840).c_str());
		success = false;
	}

	if (success)
	{
		s_permutation permutation;

		permutation.case_value = case_value;
		get_current_fragment()->permutations.push_back(permutation);
	}

	return success;
}

c_combiner_to_psh::s_fragment *c_combiner_to_psh::get_current_fragment(void)
{
	match_assert(THIS_FILE, 88, m_fragments.size());

	return &m_fragments[m_fragments.size() - 1];
}

bool c_combiner_to_psh::parse_endswitch(void)
{
	bool success = true;

	if (get_current_fragment()->extern_index == NONE)
	{
		error(c_string_resource(2841).c_str());
		success = false;
	}

	if (success)
	{
		new_fragment(NONE);
	}

	return success;
}

bool c_combiner_to_psh::parse_dcl(char const *text)
{
	bool success = true;
	long first_component;

	text = skip_white_space(text);
	first_component = find_token(text, ms_declaration_tokens, &text);
	if (first_component == NONE)
	{
		error(c_string_resource(2842).c_str());
		success = false;
	}

	if (success)
	{
		long declaration = first_component;

		if (*text++ != '.')
		{
			error(c_string_resource(2843).c_str());
			success = false;
		}

		while (success && *text)
		{
			long component = 0;

			switch (*text++)
			{
			case 'r':
				component = 0;
				break;

			case 'g':
				component = 1;
				break;

			case 'b':
				component = 2;
				break;

			case 'a':
				component = 3;
				break;

			default:
				error(c_string_resource(2844).c_str());
				success = false;
				break;
			}

			declare_component(declaration, component);
		}
	}

	return success;
}

bool c_combiner_to_psh::parse_combiner(void)
{
	bool success = true;

	if (!get_current_permutation())
	{
		error(c_string_resource(2845).c_str());
		success = false;
	}

	if (success)
	{
		s_combiner new_combiner;

		get_current_permutation()->combiners.push_back(new_combiner);
	}

	return success;
}

c_combiner_to_psh::s_permutation *c_combiner_to_psh::get_current_permutation(void)
{
	s_fragment *fragment = get_current_fragment();

	if (fragment->permutations.size() == 0)
	{
		return NULL;
	}

	return &fragment->permutations[fragment->permutations.size() - 1];
}

/* C0=$color, C0={255,$red,$INVERT:blue} or C0a=128 */
bool c_combiner_to_psh::parse_constant(char const *text)
{
	bool success = true;
	long constant_index;
	bool color = true;
	s_constant *constant = NULL;

	if (!get_current_combiner())
	{
		error(c_string_resource(2846).c_str());
		success = false;
	}

	if (success)
	{
		text++;
		constant_index = *text - '0';
		text++;

		if (constant_index != 0 && constant_index != 1)
		{
			error(c_string_resource(2847).c_str());
			success = false;
		}
		else
		{
			constant = &get_current_combiner()->constants[constant_index];
			if (!constant->used)
			{
				constant->used = true;
			}
		}
	}

	if (success && *text == 'a')
	{
		color = false;
		text++;
	}

	if (success && *text++ != '=')
	{
		error(c_string_resource(2848).c_str());
		success = false;
	}
	else
	{
		text = skip_white_space(text);
	}

	if (success)
	{
		if (color)
		{
			if (*text == '{')
			{
				text++;

				for (long component = 0; success && component < k_color_components; component++)
				{
					if (component > 0)
					{
						success = parse_character(&text, ',');
					}

					text = skip_white_space(text);
					if (*text == '$')
					{
						success = parse_extern(&text, &constant->extern_indices[component], &constant->functions[component], _extern_type_component);
					}
					else
					{
						success = parse_value(&text, &constant->values[component]);
					}
				}

				success = parse_character(&text, '}');
			}
			else
			{
				success = parse_extern(&text, &constant->color_extern_index, NULL, _extern_type_color);
			}
		}
		else
		{
			if (*text == '$')
			{
				success = parse_extern(&text, &constant->extern_indices[_alpha_component], &constant->functions[_alpha_component], _extern_type_component);
			}
			else
			{
				success = parse_value(&text, &constant->values[_alpha_component]);
			}
		}
	}

	/* an original bug: success is lost here */
	return true;
}

c_combiner_to_psh::s_combiner *c_combiner_to_psh::get_current_combiner(void)
{
	s_permutation *permutation = get_current_permutation();

	if (!permutation || permutation->combiners.size() == 0)
	{
		return NULL;
	}

	return &permutation->combiners[permutation->combiners.size() - 1];
}

bool c_combiner_to_psh::parse_factor(char const **text, s_factor *factor)
{
	bool success = true;
	char const *after;
	long modifier;

	modifier = find_token(*text, ms_input_modifier_tokens, &after);
	if (modifier != NONE)
	{
		factor->modifier = modifier;
		*text = after;
		success = parse_character(text, '(');
	}

	if (success)
	{
		factor->source = find_token(*text, ms_register_tokens, text);
		if (factor->source == NONE)
		{
			error(c_string_resource(2849).c_str());
			success = false;
		}
		else
		{
			long color_index = get_color_index(factor->source);

			if (color_index != NONE)
			{
				get_current_permutation()->flags |= color_index ? FLAG(_permutation_reads_color1_bit) : FLAG(_permutation_reads_color0_bit);
			}

			if (factor->source >= _register_unknown42 && factor->source <= _register_unknown42)
			{
				get_current_permutation()->flags |= FLAG(_permutation_reads_color1_bit);
			}
		}
	}

	if (success && modifier != NONE)
	{
		success = parse_character(text, ')');
	}

	return success;
}

bool c_combiner_to_psh::parse_term(char const **text, s_term *term)
{
	bool success = true;
	char const *after;

	while (success)
	{
		long op;

		success = parse_factor(text, &term->factors[term->num_factors]);
		op = find_token(*text, ms_operator_tokens, &after);

		if (op == _parse_operator_multiply || op == _parse_operator_dot)
		{
			*text = after;
			term->operators[term->num_factors] = op;
		}
		else
		{
			term->num_factors++;
			break;
		}

		term->num_factors++;
		if (term->num_factors >= k_max_factors)
		{
			error(c_string_resource(2850).c_str());
			success = false;
		}
	}

	return success;
}

bool c_combiner_to_psh::parse_expression(char const *text)
{
	s_expression exp;
	bool success = true;

	if (!get_current_permutation())
	{
		error(c_string_resource(2851).c_str());
		success = false;
	}

	if (success)
	{
		long destination = find_token(text, ms_register_tokens, &text);

		if (destination == NONE)
		{
			error(c_string_resource(2852).c_str());
			success = false;
		}
		else
		{
			long color_index;

			exp.destination = destination;
			color_index = get_color_index(exp.destination);
			if (color_index != NONE)
			{
				get_current_permutation()->flags |= color_index ? FLAG(_permutation_writes_color1_bit) : FLAG(_permutation_writes_color0_bit);
			}
		}
	}

	if (success)
	{
		success = parse_character(&text, '=');
	}

	if (success)
	{
		char const *after;
		long modifier = find_token(text, ms_output_modifier_tokens, &after);

		if (modifier != NONE)
		{
			exp.modifier = modifier;
			text = after;
			success = parse_character(&text, '(');
		}

		while (success)
		{
			success = parse_term(&text, &exp.terms[exp.num_terms]);

			if (success)
			{
				long op;

				text = skip_white_space(text);
				if (*text == 0)
				{
					exp.num_terms++;
					break;
				}

				op = find_token(text, ms_operator_tokens, &text);
				if (op == NONE)
				{
					if (modifier == NONE)
					{
						error(c_string_resource(2853).c_str());
						success = false;
					}
					exp.num_terms++;
					break;
				}
				else
				{
					match_assert(THIS_FILE, 1241, ((e_operator)op) == _parse_operator_add || ((e_operator)op) == _parse_operator_subtract || ((e_operator)op) == _parse_operator_mux);
					exp.operators[exp.num_terms] = op;
				}
			}

			if (success)
			{
				exp.num_terms++;
				if (exp.num_terms >= k_max_terms)
				{
					error(c_string_resource(2854).c_str());
					success = false;
				}
			}
		}

		if (success && modifier != NONE)
		{
			success = parse_character(&text, ')');
		}
	}

	if (success)
	{
		exp.line = m_line + 1;
		get_current_combiner()->expressions.push_back(exp);
	}

	return success;
}

void c_combiner_to_psh::new_fragment(long extern_index)
{
	s_fragment fragment;
	s_permutation permutation;

	if (extern_index == NONE)
	{
		fragment.permutations.push_back(permutation);
	}

	fragment.extern_index = extern_index;
	m_fragments.push_back(fragment);
}

bool c_combiner_to_psh::write_header(FILE *file)
{
	bool success = true;

	fprintf(file, "; compiled from %s\n", m_filename);
	fprintf(file, ";\n");
	success = write_constants(file);

	return success;
}

/* Writes a shader for every combination of the values of the #case lines. */
bool c_combiner_to_psh::write_permutations(FILE *file)
{
	bool success = true;
	long const k_max_switch_variables = 8;
	long i;
	long switch_externs[k_max_switch_variables];
	unsigned long case_values[k_max_switch_variables];
	long walk_values[k_max_switch_variables];
	long num_externs = 0;
	unsigned long fragment_index;
	unsigned long permutation_index;

	for (i = 0; i < k_max_switch_variables; i++)
	{
		switch_externs[i] = NONE;
		case_values[i] = 0;
		walk_values[i] = 0;
	}

	for (fragment_index = 0; fragment_index < m_fragments.size(); fragment_index++)
	{
		s_fragment *fragment = &m_fragments[fragment_index];

		if (fragment->extern_index != NONE)
		{
			for (i = 0; i < num_externs; i++)
			{
				if (switch_externs[i] == fragment->extern_index)
				{
					break;
				}
			}

			if (i == num_externs)
			{
				match_assert(THIS_FILE, 1393, i < k_max_switch_variables);
				switch_externs[num_externs] = fragment->extern_index;
				num_externs++;
			}

			for (permutation_index = 0; permutation_index < fragment->permutations.size(); permutation_index++)
			{
				s_permutation *permutation = &fragment->permutations[permutation_index];

				match_assert(THIS_FILE, 1403, permutation->case_value >= 0 && permutation->case_value < 32);
				case_values[i] |= FLAG(permutation->case_value);
			}
		}
	}

	for (i = 0; i < num_externs; i++)
	{
		walk_values[i] = get_first_case_value(case_values[i]);
	}

	while (success)
	{
		success = write_permutation(file, switch_externs, walk_values, num_externs);
		if (!success)
		{
			break;
		}

		/* the next combination */
		i = 0;
		for (;;)
		{
			walk_values[i] = get_next_case_value(case_values[i], walk_values[i]);
			if (walk_values[i] >= 0)
			{
				break;
			}

			walk_values[i] = get_first_case_value(case_values[i]);
			i++;
			if (i >= num_externs)
			{
				break;
			}
		}

		if (i >= num_externs)
		{
			break;
		}
	}

	return success;
}

static long get_first_case_value(unsigned long case_values)
{
	long case_value;

	if (case_values == 0)
	{
		case_value = NONE;
	}
	else
	{
		/* an original bug: && in place of &, so this is always 0 */
		for (case_value = 0; ; case_value++)
		{
			if (case_values && FLAG(case_value))
			{
				break;
			}
		}
	}

	return case_value;
}

static long get_next_case_value(unsigned long case_values, long case_value)
{
	for (case_value++; case_value < k_maximum_combiner_case_values; case_value++)
	{
		unsigned long flag = FLAG(case_value);

		if (case_values & flag)
		{
			break;
		}
	}

	return case_value == k_maximum_combiner_case_values ? NONE : case_value;
}

bool c_combiner_to_psh::write_permutation(FILE *file, long const *switch_externs, long const *case_values, long num_externs)
{
	bool success = true;
	long i;
	unsigned long fragment_index;
	unsigned long permutation_index;
	unsigned long line_index;
	std::vector<s_permutation *> permutations;

	if (num_externs)
	{
		std::string header("#case");
		char temp[80];

		for (i = 0; i < num_externs; i++)
		{
			sprintf_s(temp, sizeof(temp), "%d", case_values[i]);
			header += std::string(" $") + m_externs[switch_externs[i]].name + std::string("=") + temp;
		}

		fprintf(file, "%s\n", header.c_str());
	}

	std::string str;

	for (fragment_index = 0; success && fragment_index < m_fragments.size(); fragment_index++)
	{
		s_fragment *fragment = &m_fragments[fragment_index];

		if (fragment->extern_index == NONE)
		{
			match_assert(THIS_FILE, 1477, fragment->permutations.size() == 1);
			permutations.push_back(&fragment->permutations[0]);
		}
		else
		{
			for (i = 0; i < num_externs; i++)
			{
				if (fragment->extern_index == switch_externs[i])
				{
					break;
				}
			}

			match_assert(THIS_FILE, 1489, i < num_externs);

			for (permutation_index = 0; permutation_index < fragment->permutations.size(); permutation_index++)
			{
				if (fragment->permutations[permutation_index].case_value == case_values[i])
				{
					break;
				}
			}

			match_assert(THIS_FILE, 1498, permutation_index < fragment->permutations.size());
			permutations.push_back(&fragment->permutations[permutation_index]);
		}
	}

	m_flags = 0;
	for (permutation_index = 0; success && permutation_index < permutations.size(); permutation_index++)
	{
		s_permutation *permutation = permutations[permutation_index];

		m_flags |= permutation->flags;
	}

	success = success && generate_code(permutations);

	for (line_index = 0; line_index < m_header.size(); line_index++)
	{
		fprintf(file, "%s\n", m_header[line_index].c_str());
	}

	for (permutation_index = 0; success && permutation_index < permutations.size(); permutation_index++)
	{
		success = write_code(file, permutations[permutation_index]);
	}

	return success;
}

bool c_combiner_to_psh::write_constants(FILE *file)
{
	bool success = true;

	/* number 0 is not used */
	for (long constant_index = 1; constant_index < m_num_constants; constant_index++)
	{
		s_constant *const_mapping = &m_constants[constant_index];

		match_assert(THIS_FILE, 1545, const_mapping->used);

		if (const_mapping->color_extern_index != NONE)
		{
			fprintf(file, "#const C%d.rgb= $", constant_index);
			success = success && m_externs[const_mapping->color_extern_index].write(file);
			fprintf(file, "\n");
		}
		else
		{
			for (long component = 0; component < k_color_components; component++)
			{
				if (const_mapping->extern_indices[component] != NONE)
				{
					fprintf(file, "#const C%d.%c= $", constant_index, "rgb"[component]);
					success = success && write_function(file, const_mapping->functions[component]);
					success = success && m_externs[const_mapping->extern_indices[component]].write(file);
					fprintf(file, "\n");
				}
			}
		}

		if (const_mapping->extern_indices[_alpha_component] != NONE)
		{
			fprintf(file, "#const C%d.a= $", constant_index);
			success = success && write_function(file, const_mapping->functions[_alpha_component]);
			m_externs[const_mapping->extern_indices[_alpha_component]].write(file);
			fprintf(file, "\n");
		}
	}

	return success;
}

bool c_combiner_to_psh::s_extern::write(FILE *file)
{
	return fwrite(name, 1, name_length, file) == name_length;
}

bool c_combiner_to_psh::write_code(FILE *file, s_permutation *permutation)
{
	bool success = true;

	for (unsigned long combiner_index = 0; success && combiner_index < permutation->combiners.size(); combiner_index++)
	{
		unsigned long line_index;
		s_combiner *combiner = &permutation->combiners[combiner_index];

		for (line_index = 0; success && line_index < combiner->code.size(); line_index++)
		{
			std::string *line = &combiner->code[line_index];

			fprintf(file, "%s\n", line->c_str());
		}
	}

	return success;
}

bool c_combiner_to_psh::write_function(FILE *file, long function)
{
	long i;
	bool success = true;

	if (function != 0)
	{
		for (i = 0; ms_function_tokens[i].name; i++)
		{
			if (ms_function_tokens[i].value == function)
			{
				fprintf(file, "%s:", ms_function_tokens[i].name);
				break;
			}
		}

		match_assert(THIS_FILE, 1623, ms_function_tokens[i].name);
	}

	return success;
}

/* Gives equal constants of all combiners the same number. */
bool c_combiner_to_psh::map_constants(void)
{
	bool success = true;
	unsigned long fragment_index;
	unsigned long permutation_index;
	unsigned long combiner_index;

	m_num_constants = 1;

	for (fragment_index = 0; fragment_index < m_fragments.size(); fragment_index++)
	{
		s_fragment *fragment = &m_fragments[fragment_index];

		for (permutation_index = 0; permutation_index < fragment->permutations.size(); permutation_index++)
		{
			s_permutation *permutation = &fragment->permutations[permutation_index];

			for (combiner_index = 0; combiner_index < permutation->combiners.size(); combiner_index++)
			{
				s_combiner *combiner = &permutation->combiners[combiner_index];

				for (long constant_index = 0; constant_index < k_constants_per_combiner; constant_index++)
				{
					s_constant *constant = &combiner->constants[constant_index];

					if (!constant->used)
					{
						continue;
					}

					for (long mapping_index = 1; mapping_index < m_num_constants; mapping_index++)
					{
						if (*constant == m_constants[mapping_index])
						{
							combiner->constant_indices[constant_index] = mapping_index;
						}
					}

					if (combiner->constant_indices[constant_index] == NONE)
					{
						if (m_num_constants == k_max_constants)
						{
							error(c_string_resource(2855).c_str());
							success = false;
							goto done;
						}

						m_constants[m_num_constants] = *constant;
						m_num_constants++;
						combiner->constant_indices[constant_index] = m_num_constants - 1;
					}
				}
			}
		}
	}

done:

	return success;
}

bool c_combiner_to_psh::s_constant::operator==(s_constant const &other) const
{
	if (used != other.used)
	{
		return false;
	}

	for (long component = 0; component < k_components_per_constant; component++)
	{
		if (values[component] != other.values[component] || extern_indices[component] != other.extern_indices[component] || functions[component] != other.functions[component])
		{
			return false;
		}
	}

	return color_extern_index == other.color_extern_index;
}
