#ifndef __COMBINER_TO_PSH_H__
#define __COMBINER_TO_PSH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#include <stdio.h>

#include <string>
#include <vector>

/* ---------- constants */

enum
{
	k_texture_stages = 8,
	k_max_constants = 32,
	k_constants_per_combiner = 2,
	k_components_per_constant = 4,
	k_max_terms = 8,
	k_max_factors = 8,
	k_max_switch_variables = 8
};

/* what the token tables of combiner_to_psh.cpp give; only the names of the operators are in the original's strings, all others are ours */
enum e_operator
{
	_parse_operator_multiply = 0, // *
	_parse_operator_dot, // .
	_parse_operator_add, // +
	_parse_operator_subtract, // -
	_parse_operator_mux // mux
};

enum e_register
{
	_register_zero = 0, // 0
	_register_one, // 1
	_register_one_half, // 1/2
	_register_r0, // R0
	_register_r1,
	_register_r0_alpha, // R0a
	_register_r1_alpha,
	_register_r0_blue, // R0b
	_register_r1_blue,
	_register_t0, // T0
	_register_t1,
	_register_t2,
	_register_t3,
	_register_t0_alpha, // T0a
	_register_t1_alpha,
	_register_t2_alpha,
	_register_t3_alpha,
	_register_t0_blue, // T0b
	_register_t1_blue,
	_register_t2_blue,
	_register_t3_blue,
	_register_d0, // D0
	_register_d1,
	_register_d0_alpha, // D0a
	_register_d1_alpha,
	_register_d0_blue, // D0b
	_register_d1_blue,
	_register_c0, // C0
	_register_c1,
	_register_c0_alpha, // C0a
	_register_c1_alpha,
	_register_c0_blue, // C0b
	_register_c1_blue,
	_register_fog, // FOG
	_register_fog_alpha, // FOGa
	_register_fog_blue, // FOGb
	_register_e, // E
	_register_f, // F
	_register_ef, // EF
	_register_source_color, // SRCCOLOR
	_register_source_alpha, // SRCALPHA
	_register_r0_plus_d1, // [R0+D1]
	_register_inverted_r0_plus_d1 = 43, // [INVERT(R0)+D1]
	_register_r0_plus_inverted_d1, // [R0+INVERT(D1)]
	_register_inverted_r0_plus_inverted_d1, // [INVERT(R0)+INVERT(D1)]
	_register_r0_plus_d1_clamped, // [R0+D1:clamp]
	_register_inverted_r0_plus_d1_clamped, // [INVERT(R0)+D1:clamp]
	_register_r0_plus_inverted_d1_clamped, // [R0+INVERT(D1):clamp]
	_register_inverted_r0_plus_inverted_d1_clamped // [INVERT(R0)+INVERT(D1):clamp]
};

enum e_input_modifier
{
	_input_modifier_unsigned = 0,
	_input_modifier_signed,
	_input_modifier_invert,
	_input_modifier_negate,
	_input_modifier_expand,
	_input_modifier_expand_negate,
	_input_modifier_half_bias,
	_input_modifier_half_bias_negate
};

enum e_output_modifier
{
	_output_modifier_identity = 0,
	_output_modifier_scale_by_2,
	_output_modifier_scale_by_4,
	_output_modifier_scale_by_half,
	_output_modifier_expand,
	_output_modifier_signed_bias
};

/* the modes that the code of psh_code_generation.cpp tells apart */
enum e_texture_stage_mode
{
	_texture_stage_mode_2d = 0,
	_texture_stage_mode_3d,
	_texture_stage_mode_cube_map,
	_texture_stage_mode_passthrough,
	_texture_stage_mode_passthrough_projected,
	_texture_stage_mode_bump_environment = 7,
	_texture_stage_mode_dot_product = 10,
	_texture_stage_mode_dot_2d,
	_texture_stage_mode_dot_reflect_diffuse = 15,
	_texture_stage_mode_dot_reflect_specular,
	_texture_stage_mode_none = 18
};

/* ---------- classes */

/* turns a text file of register combiners (Xbox) into a pixel shader in HLSL */
class c_combiner_to_psh
{
public:
	struct s_texture_stage
	{
		s_texture_stage()
		{
			used = false;
			mode = 0;
			dot = 0;
			input = 0;
		}

		bool used;
		long mode;
		long dot;
		long input;
	};

	struct s_extern
	{
		s_extern()
		{
			type = 0;
			name = "";
			name_length = 0;
		}

		bool write(FILE *file);

		long type;
		char const *name;
		long name_length;
	};

	struct s_constant
	{
		s_constant()
		{
			used = false;
			color_extern_index = NONE;

			for (long component_index = 0; component_index < k_components_per_constant; component_index++)
			{
				values[component_index] = 0;
				extern_indices[component_index] = NONE;
				functions[component_index] = 0;
			}
		}

		bool operator==(s_constant const &other) const;

		bool used;
		byte values[k_components_per_constant];
		long extern_indices[k_components_per_constant];
		long functions[k_components_per_constant];
		long color_extern_index;
	};

	struct s_factor
	{
		s_factor()
		{
			modifier = _input_modifier_signed;
			source = _register_r0;
		}

		long modifier;
		long source;
	};

	struct s_term
	{
		s_term() :
			num_factors(0),
			num_components(0)
		{
		}

		void calculate_components(void);

		long num_factors;
		long num_components;
		s_factor factors[k_max_factors];
		long operators[k_max_factors];
	};

	struct s_expression
	{
		s_expression() :
			destination(_register_r0),
			modifier(_output_modifier_identity),
			num_terms(0),
			line(0),
			temporary_index(NONE),
			num_components(0)
		{
		}

		void calculate_components(void)
		{
			long term_index;

			for (term_index = 0; term_index < num_terms; term_index++)
			{
				terms[term_index].calculate_components();
			}

			num_components = terms[0].num_components;

			for (term_index = 1; term_index < num_terms; term_index++)
			{
				num_components = MAX(num_components, terms[term_index].num_components);
			}
		}

		long destination;
		long modifier;
		long num_terms;
		s_term terms[k_max_terms];
		long operators[k_max_terms];
		long line;
		long temporary_index;
		long num_components;
	};

	struct s_combiner
	{
		s_combiner()
		{
			written = false;

			for (long constant_index = 0; constant_index < k_constants_per_combiner; constant_index++)
			{
				constant_indices[constant_index] = NONE;
			}
		}

		long constant_indices[k_constants_per_combiner];
		s_constant constants[k_constants_per_combiner];
		std::vector<s_expression> expressions;
		std::vector<std::string> code;
		bool written;
	};

	struct s_permutation
	{
		s_permutation() :
			case_value(0),
			flags(0)
		{
		}

		long case_value;
		std::vector<s_combiner> combiners;
		unsigned long flags;
	};

	struct s_fragment
	{
		s_fragment() :
			extern_index(NONE)
		{
		}

		long extern_index;
		std::vector<s_permutation> permutations;
	};

	c_combiner_to_psh();
	~c_combiner_to_psh();

	/* combiner_to_psh.cpp */
	bool convert(char const *input_name, char const *output_name);

private:
	/* combiner_to_psh.cpp */
	void dispose(void);
	void __cdecl error(char const *format, ...);
	void __cdecl error(wchar_t const *format, ...);
	bool read_lines(FILE *file);
	bool parse_lines(void);
	bool parse_character(char const **text, char character);
	bool parse_value(char const **text, byte *value);
	bool parse_extern(char const **text, long *extern_index, long *function, long type);
	bool parse_directive(char const *text);
	bool parse_texture(char const *text);
	bool parse_switch(char const *text);
	bool parse_case(char const *text);
	bool parse_endswitch(void);
	bool parse_dcl(char const *text);
	bool parse_combiner(void);
	bool parse_constant(char const *text);
	bool parse_factor(char const **text, s_factor *factor);
	bool parse_term(char const **text, s_term *term);
	bool parse_expression(char const *text);
	s_fragment *get_current_fragment(void);
	s_permutation *get_current_permutation(void);
	s_combiner *get_current_combiner(void);
	void new_fragment(long extern_index);
	bool write_header(FILE *file);
	bool write_permutations(FILE *file);
	bool write_permutation(FILE *file, long const *switch_externs, long const *case_values, long num_externs);
	bool write_constants(FILE *file);
	bool write_code(FILE *file, s_permutation *permutation);
	bool write_function(FILE *file, long function);
	bool map_constants(void);

	long get_color_index(long source)
	{
		long color_index = NONE;

		switch (source)
		{
		case _register_d0:
		case _register_d0_alpha:
		case _register_d0_blue:
			color_index = 0;
			break;

		case _register_d1:
		case _register_d1_alpha:
		case _register_d1_blue:
			color_index = 1;
			break;
		}

		return color_index;
	}

	void declare_component(long first_component, long component)
	{
		long bit = first_component + component;

		m_declared_components |= FLAG(bit);
	}

	unsigned long is_component_declared(long first_component, long component)
	{
		long bit = first_component + component;

		return m_declared_components & FLAG(bit);
	}

	bool is_register_declared(long first_component)
	{
		return ((m_declared_components >> first_component) & 0xF) != 0;
	}

	/* psh_code_generation.cpp */
	bool generate_code(std::vector<s_permutation *> &permutations);
	bool generate_header(std::vector<s_permutation *> &permutations);
	bool generate_samplers(void);
	bool generate_constants(std::vector<s_permutation *> &permutations);
	bool generate_main(void);
	bool generate_texture_stages(void);
	bool generate_expression(s_combiner *combiner, s_expression *expression, std::vector<std::string> &code, std::string &result);
	bool generate_term(s_combiner *combiner, s_term *term, std::vector<std::string> &code, std::string &result);
	bool generate_factor(s_combiner *combiner, s_factor *factor, std::vector<std::string> &code, std::string &result);
	void generate_input_modifier(std::string const &source, std::string &result, long modifier, std::vector<std::string> &code);

	std::string get_texture_name(long texture_stage);
	std::string get_texture_coordinate_name(long texture_stage);
	std::string get_texture_coordinate_semantic(long texture_stage);
	std::string get_sampler_name(long texture_stage);
	std::string get_color_name(long source, bool append_swizzle);
	std::string get_color_semantic(long index);
	std::string get_swizzle(long first_component, long components);
	std::string get_type_name(long components);
	std::string get_temporary_name(long temporary_index);
	std::string get_constant_value(long source, long modifier);
	std::string get_register_name(s_combiner *combiner, long source);
	std::string get_constant_name(s_combiner *combiner, long source);

	void reset_temporaries(void);
	long new_temporary(void);

	bool is_literal(long source)
	{
		return source <= _register_one_half;
	}

	bool is_plain_register(long source)
	{
		return source >= _register_r0 && source <= _register_d1_blue;
	}

	bool is_constant(long source)
	{
		return source >= _register_c0 && source <= _register_c1_blue;
	}

	char *m_filename;
	char *m_text;
	char **m_lines;
	long m_num_lines;
	long m_line;
	s_texture_stage m_texture_stages[k_texture_stages];
	std::vector<s_fragment> m_fragments;
	std::vector<s_extern> m_externs;
	std::vector<std::string> m_header;
	unsigned long m_flags;
	long m_unused; // not touched by any function
	unsigned long m_declared_components;
	long m_num_temporaries;
	long m_num_constants;
	s_constant m_constants[k_max_constants];
};

/* ---------- prototypes */

/* psh_code_generation.cpp */
long get_register_components(long source);

#endif // __COMBINER_TO_PSH_H__
