#ifndef __PIXEL_SHADER_PARSER_H__
#define __PIXEL_SHADER_PARSER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_maximum_parse_combiners = 9,
	k_maximum_parse_equation_products = 8,
	k_maximum_parse_equation_variables_per_product = 8,
	k_maximum_parse_variable_name_length = 127
};

enum e_parse_register
{
	_parse_register_none = 0,
	_parse_register_zero,
	_parse_register_one,
	_parse_register_one_half,
	_parse_register_R0,
	_parse_register_R1,
	_parse_register_R0_alpha,
	_parse_register_R1_alpha,
	_parse_register_R0_blue,
	_parse_register_R1_blue,
	_parse_register_T0,
	_parse_register_T1,
	_parse_register_T2,
	_parse_register_T3,
	_parse_register_T0_alpha,
	_parse_register_T1_alpha,
	_parse_register_T2_alpha,
	_parse_register_T3_alpha,
	_parse_register_T0_blue,
	_parse_register_T1_blue,
	_parse_register_T2_blue,
	_parse_register_T3_blue,
	_parse_register_D0,
	_parse_register_D1,
	_parse_register_D0_alpha,
	_parse_register_D1_alpha,
	_parse_register_D0_blue,
	_parse_register_D1_blue,
	_parse_register_C0,
	_parse_register_C1,
	_parse_register_C0_alpha,
	_parse_register_C1_alpha,
	_parse_register_C0_blue,
	_parse_register_C1_blue,
	_parse_register_fog,
	_parse_register_fog_alpha,
	_parse_register_fog_blue,
	_parse_register_E,
	_parse_register_F,
	_parse_register_EF,
	_parse_register_source_color,
	_parse_register_source_alpha,

	/* the sum of the final combiner, with its settings */
	_parse_register_R0_plus_D1,
	_parse_register_invert_R0_plus_D1,
	_parse_register_R0_plus_invert_D1,
	_parse_register_invert_R0_plus_invert_D1,
	_parse_register_R0_plus_D1_clamp,
	_parse_register_invert_R0_plus_D1_clamp,
	_parse_register_R0_plus_invert_D1_clamp,
	_parse_register_invert_R0_plus_invert_D1_clamp,

	/* registers that the shader pass gives a name */
	_parse_register_user_defined0,
	_parse_register_user_defined1,
	_parse_register_user_defined2,
	_parse_register_user_defined3,
	_parse_register_user_defined4,
	_parse_register_user_defined5,
	_parse_register_user_defined6,
	_parse_register_user_defined7,
	k_parse_register_count,

	/* the last one is not counted in the original either */
	_parse_register_maximum_user_defined_count = _parse_register_user_defined7 - _parse_register_user_defined0
};

enum e_parse_register_mapping
{
	_parse_register_mapping_none = 0,
	_parse_register_mapping_unsigned,
	_parse_register_mapping_signed,
	_parse_register_mapping_invert,
	_parse_register_mapping_negate,
	_parse_register_mapping_expand,
	_parse_register_mapping_expand_negate,
	_parse_register_mapping_half_bias,
	_parse_register_mapping_half_bias_negate,
	k_parse_register_mapping_count
};

enum e_parse_output_mapping
{
	_parse_output_mapping_none = 0,
	_parse_output_mapping_identity,
	_parse_output_mapping_scale_by_2,
	_parse_output_mapping_scale_by_4,
	_parse_output_mapping_scale_by_one_half,
	_parse_output_mapping_expand,
	_parse_output_mapping_signed_bias,
	k_parse_output_mapping_count
};

/* what a constant does with the value of its variable: $COS:name */
enum e_parse_constant_function
{
	_parse_constant_function_identity = 0,
	_parse_constant_function_invert,
	_parse_constant_function_cosine,
	_parse_constant_function_cosine_inverse,
	_parse_constant_function_sine,
	_parse_constant_function_sine_inverse,
	k_parse_constant_function_count
};

enum e_parse_channel
{
	_parse_channel_color = 0,
	_parse_channel_alpha,
	k_parse_channel_count
};

/* ---------- types */

struct s_parse_register_ptr
{
	char name[k_maximum_parse_variable_name_length];
};

/* One stage of a pixel shader: a general combiner, or the final combiner. */
struct s_parse_combiner
{
	/* general combiner, by channel */
	e_parse_register A_register[k_parse_channel_count];
	e_parse_register_mapping A_mapping[k_parse_channel_count];
	e_parse_register B_register[k_parse_channel_count];
	e_parse_register_mapping B_mapping[k_parse_channel_count];
	e_parse_register C_register[k_parse_channel_count];
	e_parse_register_mapping C_mapping[k_parse_channel_count];
	e_parse_register D_register[k_parse_channel_count];
	e_parse_register_mapping D_mapping[k_parse_channel_count];
	e_parse_output_mapping output_mapping[k_parse_channel_count];
	e_parse_register AB_destination[k_parse_channel_count];
	e_parse_register CD_destination[k_parse_channel_count];
	e_parse_register sum_destination[k_parse_channel_count];
	bool AB_dot_product;
	bool CD_dot_product;
	bool mux[k_parse_channel_count];

	bool C0_color_set;
	byte C0_color[3];
	bool C0_alpha_set;
	byte C0_alpha;
	bool C1_color_set;
	byte C1_color[3];
	bool C1_alpha_set;
	byte C1_alpha;

	/* constants with the names of variables: each component, or the whole color */
	char C0_color_component_names[3][k_maximum_parse_variable_name_length + 1];
	char C0_alpha_name[k_maximum_parse_variable_name_length + 1];
	char C1_color_component_names[3][k_maximum_parse_variable_name_length + 1];
	char C1_alpha_name[k_maximum_parse_variable_name_length + 1];
	char C0_color_name[k_maximum_parse_variable_name_length + 1];
	char C1_color_name[k_maximum_parse_variable_name_length + 1];
	e_parse_constant_function C0_color_component_functions[3];
	e_parse_constant_function C0_alpha_function;
	e_parse_constant_function C1_color_component_functions[3];
	e_parse_constant_function C1_alpha_function;
	e_parse_constant_function C0_color_function;
	e_parse_constant_function C1_color_function;

	bool general_combiner_flag;
	bool final_combiner_flag;

	/* final combiner: A*B + INVERT(A)*C + D */
	e_parse_register final_A_register;
	e_parse_register_mapping final_A_mapping;
	e_parse_register final_B_register;
	e_parse_register_mapping final_B_mapping;
	e_parse_register final_C_register;
	e_parse_register_mapping final_C_mapping;
	e_parse_register final_D_register;
	e_parse_register_mapping final_D_mapping;
	e_parse_register final_E_register;
	e_parse_register_mapping final_E_mapping;
	e_parse_register final_F_register;
	e_parse_register_mapping final_F_mapping;
	e_parse_register final_alpha_register;
	e_parse_register_mapping final_alpha_mapping;
	bool unknownac;
	bool invert_R0;
	bool invert_D1;
	bool clamp_sum;
};

/* ---------- prototypes */

char *load_pixel_shader_code(char const *file_name);
bool parse_pixel_shader(char const *pixel_shader_name, char const *pixel_shader_code, s_parse_register_ptr const *register_ptrs, long register_ptr_count, long first_line_number, s_parse_combiner *combiners, long *combiner_count, bool verbose);
bool parse_pixel_shader_register(char const *pixel_shader_name, char const *pixel_shader_code, long first_line_number, e_parse_register *register_index, e_parse_register_mapping *register_mapping);

#endif // __PIXEL_SHADER_PARSER_H__
