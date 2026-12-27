/* ---------- headers */

// before cseries.h: the original's string functions call memset and memcmp, not csmemset and csmemcmp
#include "stdafx.h"
#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "tool/combiner_to_psh.h"

#include <atlbase.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\psh_code_generation.cpp"

/* ---------- globals */

static std::string g_indent("    ");

/* where the components of the coordinates of each texture stage begin in m_declared_components */
static long g_texture_stage_first_components[k_texture_stages] = { 8, 12, 16, 20 };

/* ---------- code */

inline std::string c_combiner_to_psh::get_texture_name(long texture_stage)
{
	char t[10];

	match_assert(THIS_FILE, 43, texture_stage >=0 && texture_stage < k_texture_stages);

	sprintf_s(t, sizeof(t), "tex%d", texture_stage);

	return std::string(t);
}

std::string c_combiner_to_psh::get_texture_coordinate_name(long texture_stage)
{
	char t[10];

	match_assert(THIS_FILE, 54, texture_stage >=0 && texture_stage < k_texture_stages);

	sprintf_s(t, sizeof(t), "tc%d", texture_stage);

	return std::string(t);
}

std::string c_combiner_to_psh::get_texture_coordinate_semantic(long texture_stage)
{
	char t[10];

	match_assert(THIS_FILE, 65, texture_stage >=0 && texture_stage < k_texture_stages);

	sprintf_s(t, sizeof(t), "TEXCOORD%d", texture_stage);

	return std::string(t);
}

std::string c_combiner_to_psh::get_sampler_name(long texture_stage)
{
	char t[10];

	match_assert(THIS_FILE, 76, texture_stage >=0 && texture_stage < k_texture_stages);

	sprintf_s(t, sizeof(t), "s%d", texture_stage);

	return std::string(t);
}

std::string c_combiner_to_psh::get_color_name(long source, bool append_swizzle)
{
	long which_register = get_color_index(source);

	match_assert(THIS_FILE, 86, which_register != NONE);

	std::string result("");

	result = which_register == 0 ? "color0" : "color1";

	if (append_swizzle)
	{
		switch (source)
		{
		case _register_d0:
		case _register_d1:
			result += ".rgb";
			break;

		case _register_d0_alpha:
		case _register_d1_alpha:
			result += ".a";
			break;

		case _register_d0_blue:
		case _register_d1_blue:
			result += ".b";
			break;
		}
	}

	return result;
}

std::string c_combiner_to_psh::get_color_semantic(long index)
{
	char t[10];

	match_assert(THIS_FILE, 121, index == 0 || index == 1);

	sprintf_s(t, sizeof(t), "COLOR%d", index);

	return std::string(t);
}

/* components: 0 to 3 for r, g, b, a; 4 for rgb, 5 for rgba */
std::string c_combiner_to_psh::get_swizzle(long first_component, long components)
{
	std::string swizzle_string(".");

	if ((components == 0 || components == 4 || components == 5) && is_component_declared(first_component, 0))
	{
		swizzle_string += 'r';
	}

	if ((components == 1 || components == 4 || components == 5) && is_component_declared(first_component, 1))
	{
		swizzle_string += 'g';
	}

	if ((components == 2 || components == 4 || components == 5) && is_component_declared(first_component, 2))
	{
		swizzle_string += 'b';
	}

	if ((components == 3 || components == 5) && is_component_declared(first_component, 3))
	{
		swizzle_string += 'a';
	}

	return swizzle_string;
}

std::string c_combiner_to_psh::get_type_name(long components)
{
	char t[20];

	match_assert(THIS_FILE, 167, components >= 1 && components <= 4);

	if (components == 1)
	{
		strcpy_s(t, sizeof(t), "float ");
	}
	else
	{
		sprintf_s(t, sizeof(t), "float%d ", components);
	}

	return std::string(t);
}

void c_combiner_to_psh::reset_temporaries(void)
{
	m_num_temporaries = 0;
}

long c_combiner_to_psh::new_temporary(void)
{
	return m_num_temporaries++;
}

std::string c_combiner_to_psh::get_temporary_name(long temporary_index)
{
	char t[30];

	sprintf_s(t, sizeof(t), "temp%d", temporary_index);

	return std::string(t);
}

bool c_combiner_to_psh::generate_header(std::vector<s_permutation *> &permutations)
{
	bool success = true;

	m_header.clear();
	success = success && generate_samplers();
	success = success && generate_constants(permutations);
	success = success && generate_main();
	success = success && generate_texture_stages();

	return success;
}

bool c_combiner_to_psh::generate_samplers(void)
{
	bool success = true;
	long stage_index;
	std::string sampler_decl("sampler ");

	for (stage_index = 0; stage_index < k_texture_stages; stage_index++)
	{
		char t[30];
		s_texture_stage *stage = &m_texture_stages[stage_index];

		if (!stage->used)
		{
			continue;
		}

		if (stage->mode == _texture_stage_mode_none)
		{
			continue;
		}

		if (!is_register_declared(g_texture_stage_first_components[stage_index]))
		{
			continue;
		}

		switch (stage->mode)
		{
		case _texture_stage_mode_2d:
		case _texture_stage_mode_bump_environment:
		case _texture_stage_mode_dot_2d:
			sampler_decl = "sampler2D ";
			break;

		case _texture_stage_mode_3d:
			sampler_decl = "sampler3D ";
			break;

		case _texture_stage_mode_cube_map:
		case _texture_stage_mode_dot_reflect_diffuse:
		case _texture_stage_mode_dot_reflect_specular:
			sampler_decl = "samplerCUBE ";
			break;

		case _texture_stage_mode_passthrough:
		case _texture_stage_mode_passthrough_projected:
		case _texture_stage_mode_dot_product:
			sampler_decl = "sampler2D ";
			break;

		default:
			match_assert(THIS_FILE, 285, false);
			break;
		}

		sprintf_s(t, sizeof(t), "S%d", stage_index);
		m_header.push_back(sampler_decl + get_sampler_name(stage_index) + " : register(" + t + ");");
	}

	m_header.push_back("float4 bumpenv : register(C0);    // .r=m00 .g=m01 .b=m10 .a=m11");

	return true;
}

bool c_combiner_to_psh::generate_constants(std::vector<s_permutation *> &permutations)
{
	bool success = true;
	long constant_index;

	// C0 is the matrix of the bump environment map
	for (constant_index = 1; constant_index < m_num_constants; constant_index++)
	{
		char c[256];

		sprintf_s(c, sizeof(c), "c%d : register(C%d);", constant_index, constant_index);
		m_header.push_back(get_type_name(4) + std::string(c));
	}

	return success;
}

bool c_combiner_to_psh::generate_main(void)
{
	bool success = true;
	std::vector<std::string> parms;
	long stage_index;

	m_header.push_back("float4 main(");

	for (stage_index = 0; stage_index < k_texture_stages; stage_index++)
	{
		s_texture_stage *stage = &m_texture_stages[stage_index];

		if (!stage->used)
		{
			continue;
		}

		if (stage->mode == _texture_stage_mode_none)
		{
			continue;
		}

		if (!is_register_declared(g_texture_stage_first_components[stage_index]))
		{
			continue;
		}

		std::string type;

		switch (stage->mode)
		{
		case _texture_stage_mode_2d:
		case _texture_stage_mode_bump_environment:
		case _texture_stage_mode_dot_2d:
			type = "float2";
			break;

		case _texture_stage_mode_3d:
		case _texture_stage_mode_cube_map:
			type = "float3";
			break;

		case _texture_stage_mode_passthrough:
		case _texture_stage_mode_passthrough_projected:
		case _texture_stage_mode_dot_product:
		case _texture_stage_mode_dot_reflect_diffuse:
		case _texture_stage_mode_dot_reflect_specular:
			type = "float4";
			break;

		default:
			match_assert(THIS_FILE, 375, false);
			break;
		}

		parms.push_back(g_indent + type + " " + get_texture_coordinate_name(stage_index) + std::string(" : ") + get_texture_coordinate_semantic(stage_index));
	}

	parms.push_back(g_indent + "float4 " + get_color_name(_register_d0, false) + std::string(" : ") + get_color_semantic(0));
	parms.push_back(g_indent + "float4 " + get_color_name(_register_d1, false) + std::string(" : ") + get_color_semantic(1));

	unsigned long parm_index;

	for (parm_index = 0; parm_index < parms.size(); parm_index++)
	{
		if (parm_index < parms.size() - 1)
		{
			m_header.push_back(parms[parm_index] + std::string(","));
		}
		else
		{
			m_header.push_back(parms[parm_index]);
		}
	}

	m_header.push_back(") : COLOR");
	m_header.push_back("{");
	m_header.push_back(g_indent + "float4 r0, r1;");
	m_header.push_back(g_indent + "float3 e, f;");
	m_header.push_back(g_indent + "r0.r= r0.g= r0.b= 0;");
	m_header.push_back(g_indent + "r0.a= 1;");

	long unused_stage_index;

	for (unused_stage_index = 0; unused_stage_index < k_texture_stages; unused_stage_index++)
	{
		s_texture_stage *stage = &m_texture_stages[unused_stage_index];

		if (!stage->used || stage->mode == _texture_stage_mode_none || !is_register_declared(g_texture_stage_first_components[unused_stage_index]))
		{
			m_header.push_back(g_indent + "float4 " + get_texture_name(unused_stage_index) + ";");
		}
	}

	return success;
}

bool c_combiner_to_psh::generate_texture_stages(void)
{
	bool success = true;
	long stage_index;

	for (stage_index = 0; stage_index < k_texture_stages; stage_index++)
	{
		s_texture_stage *stage = &m_texture_stages[stage_index];

		if (!stage->used)
		{
			continue;
		}

		if (stage->mode == _texture_stage_mode_none)
		{
			continue;
		}

		if (!is_register_declared(g_texture_stage_first_components[stage_index]))
		{
			continue;
		}

		char temp[80];

		sprintf_s(temp, sizeof(temp), "// texture stage %d mode %d dot %d input-stage %d", stage_index, stage->mode, stage->dot, stage->input);
		m_header.push_back(std::string(temp));

		switch (stage->mode)
		{
		case _texture_stage_mode_2d:
			m_header.push_back(std::string("    float4 ") + get_texture_name(stage_index) + std::string("= tex2D(") + get_sampler_name(stage_index) + std::string(", ") + get_texture_coordinate_name(stage_index) + std::string(");"));
			break;

		case _texture_stage_mode_3d:
			m_header.push_back(std::string("    float4 ") + get_texture_name(stage_index) + std::string("= tex3D(") + get_sampler_name(stage_index) + std::string(", ") + get_texture_coordinate_name(stage_index) + std::string(");"));
			break;

		case _texture_stage_mode_cube_map:
			m_header.push_back(std::string("    float4 ") + get_texture_name(stage_index) + std::string("= texCUBE(") + get_sampler_name(stage_index) + std::string(", ") + get_texture_coordinate_name(stage_index) + std::string(");"));
			break;

		case _texture_stage_mode_bump_environment:
		{
			char t[30];

			sprintf_s(t, sizeof(t), "tc_2d_bumpenv%d", stage_index);
			m_header.push_back(g_indent + "float2 " + std::string(t) + ";");
			m_header.push_back(g_indent + std::string(t) + ".r= bumpenv.r * " + get_texture_coordinate_name(stage_index) + ".r + bumpenv.b * " + get_texture_coordinate_name(stage_index) + ".g;");
			m_header.push_back(g_indent + std::string(t) + ".g= bumpenv.g * " + get_texture_coordinate_name(stage_index) + ".r + bumpenv.a * " + get_texture_coordinate_name(stage_index) + ".g;");
			m_header.push_back(g_indent + "float4 " + get_texture_name(stage_index) + "= tex2D(" + get_sampler_name(stage_index) + ", " + std::string(t) + ");");
			break;
		}

		case _texture_stage_mode_dot_product:
		case _texture_stage_mode_dot_reflect_diffuse:
			m_header.push_back(std::string("    float4 ") + get_texture_name(stage_index) + std::string(";"));
			break;

		case _texture_stage_mode_dot_2d:
			if (stage_index < 2 ||
				m_texture_stages[stage_index - 1].mode != _texture_stage_mode_dot_product ||
				m_texture_stages[stage_index - 1].input != stage_index - 2 ||
				m_texture_stages[stage_index].input != stage_index - 2)
			{
				error(c_string_resource(3192).c_str());
			}
			else
			{
				m_header.push_back(g_indent + "float2 tc_2d;");
				m_header.push_back(g_indent + "tc_2d.r= dot(" + get_texture_name(stage_index - 2) + ", " + get_texture_coordinate_name(stage_index - 1) + ");");
				m_header.push_back(g_indent + "tc_2d.g= dot(" + get_texture_name(stage_index - 2) + ", " + get_texture_coordinate_name(stage_index) + ");");
				m_header.push_back(g_indent + "float4 " + get_texture_name(stage_index) + "= tex2D(" + get_sampler_name(stage_index) + ", tc_2d);");
				break;
			}
			// the original falls into the next case after the error

		case _texture_stage_mode_dot_reflect_specular:
			// the original looks at the input of stage 2 twice and never at that of stage 1
			if (stage_index != 3 ||
				m_texture_stages[3].input != 0 ||
				(m_texture_stages[2].mode != _texture_stage_mode_dot_reflect_diffuse && m_texture_stages[2].mode != _texture_stage_mode_dot_product) ||
				m_texture_stages[2].input != 0 ||
				m_texture_stages[1].mode != _texture_stage_mode_dot_product ||
				m_texture_stages[2].input != 0)
			{
				error(c_string_resource(3193).c_str());
			}
			else
			{
				m_header.push_back(g_indent + "float3 tc_normal;");
				m_header.push_back(g_indent + "tc_normal.r= dot(" + get_texture_coordinate_name(1) + ".rgb, " + get_texture_name(0) + ".rgb);");
				m_header.push_back(g_indent + "tc_normal.g= dot(" + get_texture_coordinate_name(2) + ".rgb, " + get_texture_name(0) + ".rgb);");
				m_header.push_back(g_indent + "tc_normal.b= dot(" + get_texture_coordinate_name(3) + ".rgb, " + get_texture_name(0) + ".rgb);");
				m_header.push_back(g_indent + "float3 tc_eye;");
				m_header.push_back(g_indent + "tc_eye.r= " + get_texture_coordinate_name(1) + ".a;");
				m_header.push_back(g_indent + "tc_eye.g= " + get_texture_coordinate_name(2) + ".a;");
				m_header.push_back(g_indent + "tc_eye.b= " + get_texture_coordinate_name(3) + ".a;");
				m_header.push_back(g_indent + "float3 tc_eye_reflected;");
				m_header.push_back(g_indent + "tc_eye_reflected= 2 * (dot(tc_eye, tc_normal) / dot(tc_normal, tc_normal)) * tc_normal - tc_eye;");

				if (m_texture_stages[2].mode == _texture_stage_mode_dot_reflect_diffuse)
				{
					m_header.push_back(g_indent + get_texture_name(2) + "= texCUBE(" + get_sampler_name(2) + ", tc_eye_reflected);");
				}

				m_header.push_back(g_indent + "float4 " + get_texture_name(3) + "= texCUBE(" + get_sampler_name(3) + ", tc_eye_reflected);");
			}
			break;

		case _texture_stage_mode_passthrough:
		{
			std::string swizzle = get_swizzle(g_texture_stage_first_components[stage_index], 5);

			m_header.push_back(g_indent + "float4 " + get_texture_name(stage_index) + "= 0;");
			m_header.push_back(g_indent + get_texture_name(stage_index) + swizzle + "= " + get_texture_coordinate_name(stage_index) + swizzle + ";");
			break;
		}

		case _texture_stage_mode_passthrough_projected:
		{
			std::string swizzle = get_swizzle(g_texture_stage_first_components[stage_index], 5);

			m_header.push_back(g_indent + "float4 " + get_texture_name(stage_index) + "= 0;");
			m_header.push_back(g_indent + get_texture_name(stage_index) + swizzle + "= " + get_texture_coordinate_name(stage_index) + swizzle + "/" + get_texture_coordinate_name(stage_index) + ".w;");
			break;
		}

		default:
			match_assert(THIS_FILE, 598, false);
			break;
		}
	}

	return success;
}

bool c_combiner_to_psh::generate_code(std::vector<s_permutation *> &permutations)
{
	bool success = true;
	unsigned long permutation_index;
	unsigned long combiner_index;
	unsigned long expression_index;
	char temp[80];
	std::string str;
	long temporary_index = NONE;

	reset_temporaries();
	success = generate_header(permutations);

	for (permutation_index = 0; success && permutation_index < permutations.size(); permutation_index++)
	{
		bool last_permutation = permutation_index == permutations.size() - 1;
		s_permutation *permutation = permutations[permutation_index];

		for (combiner_index = 0; success && combiner_index < permutation->combiners.size(); combiner_index++)
		{
			bool last_combiner = combiner_index == permutation->combiners.size() - 1;
			s_combiner *combiner = &permutation->combiners[combiner_index];

			combiner->code.clear();

			for (expression_index = 0; success && expression_index < combiner->expressions.size(); expression_index++)
			{
				s_expression *expression = &combiner->expressions[expression_index];

				expression->calculate_components();

				sprintf_s(temp, sizeof(temp), "%u", expression->line);

				std::string debug_info = std::string("    // line ") + temp + ": " + m_lines[expression->line - 1];

				{
					char t[10];

					sprintf_s(t, sizeof(t), "%d", expression->num_components);

					std::string foo = g_indent + "// exp.components=" + t;

					for (long term_index = 0; term_index < expression->num_terms; term_index++)
					{
						sprintf_s(t, sizeof(t), "%d", expression->terms[term_index].num_components);
						foo += std::string(" term=") + t;
					}

					combiner->code.push_back(foo);
				}

				combiner->code.push_back(debug_info);

				std::string out_register;

				if (expression->destination == _register_e || expression->destination == _register_f)
				{
					expression->temporary_index = NONE;
					out_register = get_register_name(combiner, expression->destination);
					success = generate_expression(combiner, expression, combiner->code, out_register);
				}
				else
				{
					expression->temporary_index = new_temporary();
					combiner->code.push_back(g_indent + get_type_name(expression->num_components) + get_temporary_name(expression->temporary_index) + ";");
					out_register = get_temporary_name(expression->temporary_index);
					success = generate_expression(combiner, expression, combiner->code, out_register);
				}
			}

			// all expressions of a combiner read the registers before any of them writes one
			for (expression_index = 0; success && expression_index < combiner->expressions.size(); expression_index++)
			{
				s_expression *expression = &combiner->expressions[expression_index];

				if (expression->temporary_index != NONE)
				{
					combiner->code.push_back(g_indent + get_register_name(combiner, expression->destination) + "= " + get_temporary_name(expression->temporary_index) + ";");
				}
			}

			if (last_permutation && last_combiner)
			{
				combiner->code.push_back(g_indent + "return r0;");
				combiner->code.push_back("}");
			}
		}
	}

	return success;
}

bool c_combiner_to_psh::generate_expression(s_combiner *combiner, s_expression *expression, std::vector<std::string> &code, std::string &result)
{
	bool success = true;

	match_assert(THIS_FILE, 717, expression->num_terms <= 2);

	if (expression->num_terms == 2 && expression->operators[0] == _parse_operator_mux)
	{
		combiner->code.push_back(g_indent + "if (r0.a <= 0.5) {");
		success = generate_term(combiner, &expression->terms[0], code, result);

		if (success)
		{
			combiner->code.push_back(g_indent + "} else {");
			success = generate_term(combiner, &expression->terms[1], code, result);
		}

		if (success)
		{
			combiner->code.push_back(g_indent + "}");
		}
	}
	else if (expression->num_terms == 1)
	{
		success = generate_term(combiner, &expression->terms[0], combiner->code, result);
	}
	else
	{
		long temporary1 = new_temporary();
		long temporary2 = new_temporary();
		std::string tv1 = get_temporary_name(temporary1);
		std::string tv2 = get_temporary_name(temporary2);

		combiner->code.push_back(g_indent + get_type_name(expression->terms[0].num_components) + tv1 + ";");
		combiner->code.push_back(g_indent + get_type_name(expression->terms[1].num_components) + tv2 + ";");
		success = generate_term(combiner, &expression->terms[0], combiner->code, tv1);
		success = generate_term(combiner, &expression->terms[1], combiner->code, tv2);

		switch (expression->operators[0])
		{
		case _parse_operator_add:
			combiner->code.push_back(g_indent + result + "= " + tv1 + " + " + tv2 + ";");
			break;

		case _parse_operator_subtract:
			combiner->code.push_back(g_indent + result + "= " + tv1 + " - " + tv2 + ";");
			break;

		default:
			match_assert(THIS_FILE, 766, false);
			break;
		}
	}

	switch (expression->modifier)
	{
	case _output_modifier_identity:
		break;

	case _output_modifier_scale_by_2:
		combiner->code.push_back(g_indent + result + "= 2 * " + result + ";");
		break;

	case _output_modifier_scale_by_4:
		combiner->code.push_back(g_indent + result + "= 4 * " + result + ";");
		break;

	case _output_modifier_scale_by_half:
		combiner->code.push_back(g_indent + result + "= 0.5 * " + result + ";");
		break;

	case _output_modifier_expand:
		combiner->code.push_back(g_indent + result + "= 2 * (" + result + " - 0.5);");
		break;

	case _output_modifier_signed_bias:
		combiner->code.push_back(g_indent + result + "= " + result + " - 0.5;");
		break;

	default:
		match_assert(THIS_FILE, 797, false);
		break;
	}

	return success;
}

bool c_combiner_to_psh::generate_term(s_combiner *combiner, s_term *term, std::vector<std::string> &code, std::string &result)
{
	bool success = true;
	long prev_components;
	long curr_components;
	long next_components;
	long prev_temporary;
	long curr_temporary;
	long next_temporary;
	std::string prev_result;
	std::string curr_result;
	std::string next_result;
	long factor_index;

	prev_temporary = new_temporary();
	prev_result = get_temporary_name(prev_temporary);
	prev_components = get_register_components(term->factors[0].source);
	code.push_back(g_indent + get_type_name(prev_components) + prev_result + ";");
	success = generate_factor(combiner, &term->factors[0], code, prev_result);

	for (factor_index = 1; success && factor_index < term->num_factors; factor_index++)
	{
		curr_temporary = new_temporary();
		curr_result = get_temporary_name(curr_temporary);
		curr_components = get_register_components(term->factors[factor_index].source);
		code.push_back(g_indent + get_type_name(curr_components) + curr_result + ";");
		success = generate_factor(combiner, &term->factors[factor_index], code, curr_result);

		next_temporary = new_temporary();
		next_result = get_temporary_name(next_temporary);

		switch (term->operators[factor_index - 1])
		{
		case _parse_operator_multiply:
			next_components = MAX(prev_components, curr_components);
			code.push_back(g_indent + get_type_name(next_components) + next_result + ";");
			combiner->code.push_back(g_indent + next_result + "= " + prev_result + " * " + curr_result + ";");
			break;

		case _parse_operator_dot:
			next_components = 1;
			code.push_back(g_indent + get_type_name(next_components) + next_result + ";");
			combiner->code.push_back(g_indent + next_result + "= dot(" + prev_result + ", " + curr_result + ");");
			break;

		default:
			match_assert(THIS_FILE, 849, false);
			break;
		}

		prev_result = next_result;
		prev_components = next_components;
	}

	code.push_back(g_indent + result + "= " + prev_result + ";");

	return success;
}

bool c_combiner_to_psh::generate_factor(s_combiner *combiner, s_factor *factor, std::vector<std::string> &code, std::string &result)
{
	bool success = true;

	if (is_literal(factor->source))
	{
		code.push_back(g_indent + result + "= " + get_constant_value(factor->source, factor->modifier) + ";");
	}
	else if (is_plain_register(factor->source) || is_constant(factor->source) || factor->source == _register_e || factor->source == _register_f)
	{
		generate_input_modifier(get_register_name(combiner, factor->source), result, factor->modifier, code);
	}

	long temporary_index = new_temporary();
	std::string fc_temp = get_temporary_name(temporary_index);

	code.push_back(g_indent + "float3 " + get_temporary_name(temporary_index) + ";");

	switch (factor->source)
	{
	case _register_fog:
	case _register_fog_alpha:
	case _register_fog_blue:
		error(c_string_resource(3194).c_str());
		success = false;
		break;

	case _register_source_color:
	case _register_source_alpha:
		error(c_string_resource(3195).c_str());
		break;

	case _register_ef:
		code.push_back(g_indent + fc_temp + "= e.rgb*f.rgb;");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_r0_plus_d1:
		code.push_back(g_indent + fc_temp + "= r0.rgb+color1.rgb;");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_inverted_r0_plus_d1:
		code.push_back(g_indent + fc_temp + "= (1-r0.rgb)+color1.rgb;");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_r0_plus_inverted_d1:
		code.push_back(g_indent + fc_temp + "= r0.rgb+(1-color1.rgb);");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_inverted_r0_plus_inverted_d1:
		code.push_back(g_indent + fc_temp + "= 2-r0.rgb-color1.rgb);");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_r0_plus_d1_clamped:
		code.push_back(g_indent + fc_temp + "= min(1,max(0,r0.rgb+color1.rgb));");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_inverted_r0_plus_d1_clamped:
		code.push_back(g_indent + fc_temp + "= min(1,max(0,(1-r0.rgb)+color1.rgb));");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_r0_plus_inverted_d1_clamped:
		code.push_back(g_indent + fc_temp + "= min(1,max(0,r0.rgb+(1-color1.rgb)));");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;

	case _register_inverted_r0_plus_inverted_d1_clamped:
		code.push_back(g_indent + fc_temp + "= min(1,max(0,2-r0.rgb-color1.rgb)));");
		generate_input_modifier(fc_temp, result, factor->modifier, code);
		break;
	}

	return success;
}

void c_combiner_to_psh::generate_input_modifier(std::string const &source, std::string &result, long modifier, std::vector<std::string> &code)
{
	bool is_constant = source[0] == 'c';

	switch (modifier)
	{
	case _input_modifier_unsigned:
		code.push_back(g_indent + result + "= abs(" + source + ");");
		break;

	case _input_modifier_signed:
		if (source != result)
		{
			code.push_back(g_indent + result + "= " + source + ";");
		}
		break;

	case _input_modifier_invert:
		code.push_back(g_indent + result + "= 1-" + source + ";");
		break;

	case _input_modifier_negate:
		code.push_back(g_indent + result + "= -" + source + ";");
		break;

	case _input_modifier_expand:
		code.push_back(g_indent + result + "= 2 * max(0, " + source + ") - 1;");
		break;

	case _input_modifier_expand_negate:
		code.push_back(g_indent + result + "= 1 - 2 * max(0, " + source + ");");
		break;

	case _input_modifier_half_bias:
		code.push_back(g_indent + result + "= max(0, " + source + ") - 0.5;");
		break;

	case _input_modifier_half_bias_negate:
		code.push_back(g_indent + result + "= 0.5 - max(0, " + source + ");");
		break;

	default:
		match_assert(THIS_FILE, 1032, false);
		break;
	}
}

std::string c_combiner_to_psh::get_constant_value(long source, long modifier)
{
	char const *zero;
	char const *one_half;
	char const *one;
	char const *value;

	switch (modifier)
	{
	case _input_modifier_unsigned:
	case _input_modifier_signed:
		zero = "0";
		one_half = "0.5";
		one = "1";
		break;

	case _input_modifier_invert:
		zero = "-1";
		one_half = "0.5";
		one = "0";
		break;

	case _input_modifier_negate:
		zero = "0";
		one_half = "-0.5";
		one = "-1";
		break;

	case _input_modifier_expand:
		zero = "-1";
		one_half = "0";
		one = "1";
		break;

	case _input_modifier_expand_negate:
		zero = "1";
		one_half = "0";
		one = "-1";
		break;

	case _input_modifier_half_bias:
		zero = "-0.5";
		one_half = "0";
		one = "0.5";
		break;

	case _input_modifier_half_bias_negate:
		zero = "0.5";
		one_half = "0";
		one = "-0.5";
		break;

	default:
		match_assert(THIS_FILE, 1095, false);
		return std::string("");
	}

	switch (source)
	{
	case _register_zero:
		value = zero;
		break;

	case _register_one:
		value = one;
		break;

	case _register_one_half:
		value = one_half;
		break;

	default:
		match_assert(THIS_FILE, 1114, false);
		value = "";
		break;
	}

	return std::string(value);
}

std::string c_combiner_to_psh::get_register_name(s_combiner *combiner, long source)
{
	std::string register_name("");

	switch (source)
	{
	case _register_zero:
	case _register_one:
	case _register_one_half:
		match_assert(THIS_FILE, 1135, false);
		break;

	case _register_r0: register_name = "r0.rgb"; break;
	case _register_r1: register_name = "r1.rgb"; break;
	case _register_r0_alpha: register_name = "r0.a"; break;
	case _register_r1_alpha: register_name = "r1.a"; break;
	case _register_r0_blue: register_name = "r0.b"; break;
	case _register_r1_blue: register_name = "r1.b"; break;
	case _register_t0: register_name = "tex0.rgb"; break;
	case _register_t1: register_name = "tex1.rgb"; break;
	case _register_t2: register_name = "tex2.rgb"; break;
	case _register_t3: register_name = "tex3.rgb"; break;
	case _register_t0_alpha: register_name = "tex0.a"; break;
	case _register_t1_alpha: register_name = "tex1.a"; break;
	case _register_t2_alpha: register_name = "tex2.a"; break;
	case _register_t3_alpha: register_name = "tex3.a"; break;
	case _register_t0_blue: register_name = "tex0.b"; break;
	case _register_t1_blue: register_name = "tex1.b"; break;
	case _register_t2_blue: register_name = "tex2.b"; break;
	case _register_t3_blue: register_name = "tex3.b"; break;

	case _register_d0:
	case _register_d1:
	case _register_d0_alpha:
	case _register_d1_alpha:
	case _register_d0_blue:
	case _register_d1_blue:
		register_name = get_color_name(source, true);
		break;

	case _register_c0:
	case _register_c1:
	case _register_c0_alpha:
	case _register_c1_alpha:
	case _register_c0_blue:
	case _register_c1_blue:
		register_name = get_constant_name(combiner, source);
		break;

	case _register_source_color: register_name = "r0.rgb"; break;
	case _register_source_alpha: register_name = "r0.a"; break;
	case _register_e: register_name = "e"; break;
	case _register_f: register_name = "f"; break;

	case _register_fog:
	case _register_fog_alpha:
	case _register_fog_blue:
	case _register_ef:
	case _register_r0_plus_d1:
	case _register_inverted_r0_plus_d1:
	case _register_r0_plus_inverted_d1:
	case _register_inverted_r0_plus_inverted_d1:
	case _register_r0_plus_d1_clamped:
	case _register_inverted_r0_plus_d1_clamped:
	case _register_r0_plus_inverted_d1_clamped:
	case _register_inverted_r0_plus_inverted_d1_clamped:
		match_assert(THIS_FILE, 1205, false);
		break;
	}

	return register_name;
}

std::string c_combiner_to_psh::get_constant_name(s_combiner *combiner, long source)
{
	enum
	{
		_component_color = 0,
		_component_alpha,
		_component_blue,
		_component_none
	};

	char temp[80];
	std::string register_name;
	long index = 0;
	std::string swizzle;
	long component_index;
	long component = _component_none;
	s_constant *const_mapping;

	switch (source)
	{
	case _register_c0:
		index = 0;
		component = _component_color;
		swizzle = ".rgb";
		break;

	case _register_c0_alpha:
		index = 0;
		component = _component_alpha;
		swizzle = ".a";
		break;

	case _register_c0_blue:
		index = 0;
		component = _component_blue;
		swizzle = ".b";
		break;

	case _register_c1:
		index = 1;
		component = _component_color;
		swizzle = ".rgb";
		break;

	case _register_c1_alpha:
		index = 1;
		component = _component_alpha;
		swizzle = ".a";
		break;

	case _register_c1_blue:
		index = 1;
		component = _component_blue;
		swizzle = ".b";
		break;

	default:
		match_assert(THIS_FILE, 1240, false);
		break;
	}

	if (!combiner->constants[index].used)
	{
		error(c_string_resource(3196).c_str(), index);
		register_name = "0";
	}
	else
	{
		index = combiner->constant_indices[index];
		const_mapping = &m_constants[index];

		switch (component)
		{
		case _component_alpha:
			if (const_mapping->extern_indices[3] == NONE)
			{
				sprintf_s(temp, sizeof(temp), "%f", const_mapping->values[3] / 255.0f);
			}
			else
			{
				sprintf_s(temp, sizeof(temp), "c%u.a", index);
			}
			register_name = std::string(temp);
			break;

		case _component_blue:
			if (const_mapping->extern_indices[2] == NONE)
			{
				sprintf_s(temp, sizeof(temp), "%f", const_mapping->values[2] / 255.0f);
			}
			else
			{
				sprintf_s(temp, sizeof(temp), "c%u.b", index);
			}
			register_name = std::string(temp);
			break;

		case _component_color:
			if (const_mapping->color_extern_index != NONE)
			{
				sprintf_s(temp, sizeof(temp), "c%u.rgb", index);
				register_name = std::string(temp);
			}
			else
			{
				register_name = std::string("float3(");

				for (component_index = 0; component_index < 3; component_index++)
				{
					if (const_mapping->extern_indices[component_index] == NONE)
					{
						sprintf_s(temp, sizeof(temp), "%f", const_mapping->values[component_index] / 255.0f);
					}
					else
					{
						sprintf_s(temp, sizeof(temp), "c%u.%c", index, "rgb"[component_index]);
					}

					register_name += temp;
					register_name += std::string(component_index < 2 ? "," : ")");
				}
			}
			break;
		}
	}

	return register_name;
}

long get_register_components(long source)
{
	long components = 0;

	switch (source)
	{
	case _register_zero:
	case _register_one:
	case _register_one_half:
		components = 1;
		break;

	case _register_r0:
	case _register_r1:
		components = 3;
		break;

	case _register_r0_alpha:
	case _register_r1_alpha:
	case _register_r0_blue:
	case _register_r1_blue:
		components = 1;
		break;

	case _register_t0:
	case _register_t1:
	case _register_t2:
	case _register_t3:
		components = 3;
		break;

	case _register_t0_alpha:
	case _register_t1_alpha:
	case _register_t2_alpha:
	case _register_t3_alpha:
	case _register_t0_blue:
	case _register_t1_blue:
	case _register_t2_blue:
	case _register_t3_blue:
		components = 1;
		break;

	case _register_d0:
	case _register_d1:
		components = 3;
		break;

	case _register_d0_alpha:
	case _register_d1_alpha:
	case _register_d0_blue:
	case _register_d1_blue:
		components = 1;
		break;

	case _register_c0:
	case _register_c1:
		components = 3;
		break;

	case _register_c0_alpha:
	case _register_c1_alpha:
	case _register_c0_blue:
	case _register_c1_blue:
		components = 1;
		break;

	case _register_source_color:
		components = 3;
		break;

	case _register_source_alpha:
		components = 1;
		break;

	case _register_e:
	case _register_f:
		components = 3;
		break;

	case _register_ef:
	case _register_r0_plus_d1:
	case _register_inverted_r0_plus_d1:
	case _register_r0_plus_inverted_d1:
	case _register_inverted_r0_plus_inverted_d1:
	case _register_r0_plus_d1_clamped:
	case _register_inverted_r0_plus_d1_clamped:
	case _register_r0_plus_inverted_d1_clamped:
	case _register_inverted_r0_plus_inverted_d1_clamped:
		components = 3;
		break;
	}

	return components;
}

void c_combiner_to_psh::s_term::calculate_components(void)
{
	long factor_index;

	num_components = get_register_components(factors[0].source);

	for (factor_index = 1; factor_index < num_factors; factor_index++)
	{
		switch (operators[factor_index - 1])
		{
		case _parse_operator_dot:
			num_components = 1;
			break;

		case _parse_operator_multiply:
			num_components = MAX(num_components, get_register_components(factors[factor_index].source));
			break;

		default:
			match_assert(THIS_FILE, 1428, false);
			break;
		}
	}
}
