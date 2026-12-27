/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#include "shaders/pixel_shader_processing/pixel_shader_parser.h"
#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shaders\\pixel_shader_processing\\pixel_shader_builder.cpp"

/* ---------- macros */

#define ARGB_CONSTANT(alpha, color) (((alpha) << 24) | ((color)[0] << 16) | ((color)[1] << 8) | (color)[2])

/* ---------- prototypes */

static long get_hardware_register(e_parse_register register_index, e_parse_register_mapping register_mapping);
static long get_hardware_output_mapping(e_parse_output_mapping output_mapping);

/* ---------- public code */

#ifndef _XBOX

char const *debug_pixel_shader_register_mapping(long input)
{
	switch (input & 0xe0)
	{
	case PS_INPUTMAPPING_UNSIGNED_IDENTITY:
		return "";
	case PS_INPUTMAPPING_UNSIGNED_INVERT:
		return "INVERT(";
	case PS_INPUTMAPPING_EXPAND_NORMAL:
		return "EXPAND(";
	case PS_INPUTMAPPING_EXPAND_NEGATE:
		return "EXPAND_NEGATE(";
	case PS_INPUTMAPPING_HALFBIAS_NORMAL:
		return "HALF_BIAS(";
	case PS_INPUTMAPPING_HALFBIAS_NEGATE:
		return "HALF_BIAS_NEGATE(";
	case PS_INPUTMAPPING_SIGNED_IDENTITY:
		return "SIGNED(";
	case PS_INPUTMAPPING_SIGNED_NEGATE:
		return "NEGATE(";
	default:
		match_unreachable(THIS_FILE, 39);
	}

	return "";
}

char const *debug_pixel_shader_register(long input)
{
	switch (input & 0xf)
	{
	case PS_REGISTER_ZERO:
		return "0";
	case PS_REGISTER_C0:
		return "C0";
	case PS_REGISTER_C1:
		return "C1";
	case PS_REGISTER_FOG:
		return "FOG";
	case PS_REGISTER_V0:
		return "D0";
	case PS_REGISTER_V1:
		return "D1";
	case PS_REGISTER_T0:
		return "T0";
	case PS_REGISTER_T1:
		return "T1";
	case PS_REGISTER_T2:
		return "T2";
	case PS_REGISTER_T3:
		return "T3";
	case PS_REGISTER_R0:
		return "R0";
	case PS_REGISTER_R1:
		return "R1";
	case PS_REGISTER_V1R0_SUM:
		return "[R0+V1]";
	case PS_REGISTER_EF_PROD:
		return "EF";
	default:
		match_unreachable(THIS_FILE, 65);
	}

	return "";
}

char const *debug_pixel_shader_register_channel(long input, bool alpha)
{
	switch (input & PS_CHANNEL_ALPHA)
	{
	case PS_CHANNEL_RGB:
		return alpha && (input & 0xf) != PS_REGISTER_ZERO ? "b" : "";
	case PS_CHANNEL_ALPHA:
		return "a";
	default:
		match_unreachable(THIS_FILE, 80);
	}

	return "";
}

#endif // _XBOX

void build_pixel_shader_texture_stages(long const *texture_modes, long const *texture_dot_mappings, long const *texture_input_stages, XBOX_D3DPixelShaderDef *result)
{
	long hardware_texture_modes[k_pixel_shader_texture_stage_count] = { PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE };
	long hardware_dot_mappings[k_pixel_shader_texture_stage_count] = { PS_DOTMAPPING_ZERO_TO_ONE, PS_DOTMAPPING_ZERO_TO_ONE, PS_DOTMAPPING_ZERO_TO_ONE, PS_DOTMAPPING_ZERO_TO_ONE };

	match_assert(THIS_FILE, 197, texture_modes);
	match_assert(THIS_FILE, 198, texture_dot_mappings);
	match_assert(THIS_FILE, 199, texture_input_stages);
	match_assert(THIS_FILE, 200, result);

	for (long stage_index = 0; stage_index < k_pixel_shader_texture_stage_count; stage_index++)
	{
		switch (texture_modes[stage_index])
		{
		case NONE:
		case _pixel_shader_texture_mode_none:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_NONE;
			break;
		case _pixel_shader_texture_mode_2d:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_PROJECT2D;
			break;
		case _pixel_shader_texture_mode_3d:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_PROJECT3D;
			break;
		case _pixel_shader_texture_mode_cube_map:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_CUBEMAP;
			break;
		case _pixel_shader_texture_mode_passthrough:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_PASSTHRU;
			break;
		case _pixel_shader_texture_mode_texkill:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_CLIPPLANE;
			break;
		case _pixel_shader_texture_mode_2d_dependent_ar:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DPNDNT_AR;
			break;
		case _pixel_shader_texture_mode_2d_dependent_gb:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DPNDNT_GB;
			break;
		case _pixel_shader_texture_mode_2d_bumpenv:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_BUMPENVMAP;
			break;
		case _pixel_shader_texture_mode_2d_bumpenv_luminance:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_BUMPENVMAP_LUM;
			break;
		case _pixel_shader_texture_mode_3d_brdf:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_BRDF;
			break;
		case _pixel_shader_texture_mode_dot_product:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOTPRODUCT;
			break;
		case _pixel_shader_texture_mode_dot_product_2d:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_ST;
			break;
		case _pixel_shader_texture_mode_dot_product_3d:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_STR_3D;
			break;
		case _pixel_shader_texture_mode_dot_product_cube_map:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_STR_CUBE;
			break;
		case _pixel_shader_texture_mode_dot_product_zw:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_ZW;
			break;
		case _pixel_shader_texture_mode_dot_reflect_diffuse:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_RFLCT_DIFF;
			break;
		case _pixel_shader_texture_mode_dot_reflect_specular:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_RFLCT_SPEC;
			break;
		case _pixel_shader_texture_mode_dot_reflect_specular_const:
			hardware_texture_modes[stage_index] = PS_TEXTUREMODES_DOT_RFLCT_SPEC_CONST;
			break;
		default:
			match_unreachable(THIS_FILE, 265);
		}

		switch (texture_dot_mappings[stage_index])
		{
		case _pixel_shader_dot_mapping_zero_to_one:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_ZERO_TO_ONE;
			break;
		case _pixel_shader_dot_mapping_signed_d3d:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_MINUS1_TO_1_D3D;
			break;
		case _pixel_shader_dot_mapping_signed_gl:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_MINUS1_TO_1_GL;
			break;
		case _pixel_shader_dot_mapping_signed_nv:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_MINUS1_TO_1;
			break;
		case _pixel_shader_dot_mapping_hilo_zero_to_one:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_HILO_1;
			break;
		case _pixel_shader_dot_mapping_hilo_signed_hemisphere_d3d:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_HILO_HEMISPHERE_D3D;
			break;
		case _pixel_shader_dot_mapping_hilo_signed_hemisphere_gl:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_HILO_HEMISPHERE_GL;
			break;
		case _pixel_shader_dot_mapping_hilo_signed_hemisphere_nv:
			hardware_dot_mappings[stage_index] = PS_DOTMAPPING_HILO_HEMISPHERE;
			break;
		default:
			match_unreachable(THIS_FILE, 295);
		}
	}

	result->PSTextureModes = PS_TEXTUREMODES(hardware_texture_modes[0], hardware_texture_modes[1], hardware_texture_modes[2], hardware_texture_modes[3]);
	result->PSDotMapping = PS_DOTMAPPING(hardware_dot_mappings[0], hardware_dot_mappings[1], hardware_dot_mappings[2], hardware_dot_mappings[3]);
	result->PSInputTexture = PS_INPUTTEXTURE(texture_input_stages[0], texture_input_stages[1], texture_input_stages[2], texture_input_stages[3]);
}

void build_pixel_shader(s_parse_combiner const *combiners, long combiner_count, XBOX_D3DPixelShaderDef *result)
{
	long general_combiner_count = 0;
	bool final_combiner_written = false;
	long combiner_index;

	match_assert(THIS_FILE, 327, combiners);
	match_assert(THIS_FILE, 328, result);

	for (combiner_index = 0; combiner_index < combiner_count; combiner_index++)
	{
		s_parse_combiner const *combiner = &combiners[combiner_index];

		if (combiner->general_combiner_flag)
		{
			{
				long a_input = get_hardware_register(combiner->A_register[_parse_channel_color], combiner->A_mapping[_parse_channel_color]);
				long b_input = get_hardware_register(combiner->B_register[_parse_channel_color], combiner->B_mapping[_parse_channel_color]);
				long c_input = get_hardware_register(combiner->C_register[_parse_channel_color], combiner->C_mapping[_parse_channel_color]);
				long d_input = get_hardware_register(combiner->D_register[_parse_channel_color], combiner->D_mapping[_parse_channel_color]);
				long ab_output = get_hardware_register(combiner->AB_destination[_parse_channel_color], _parse_register_mapping_none);
				long cd_output = get_hardware_register(combiner->CD_destination[_parse_channel_color], _parse_register_mapping_none);
				long sum_output = get_hardware_register(combiner->sum_destination[_parse_channel_color], _parse_register_mapping_none);
				long flags = (combiner->CD_dot_product ? PS_COMBINEROUTPUT_CD_DOT_PRODUCT : PS_COMBINEROUTPUT_CD_MULTIPLY) | (combiner->AB_dot_product ? PS_COMBINEROUTPUT_AB_DOT_PRODUCT : PS_COMBINEROUTPUT_AB_MULTIPLY) | (combiner->mux[_parse_channel_color] ? PS_COMBINEROUTPUT_AB_CD_MUX : PS_COMBINEROUTPUT_AB_CD_SUM);

				flags |= get_hardware_output_mapping(combiner->output_mapping[_parse_channel_color]);

				result->PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(a_input, b_input, c_input, d_input);
				result->PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(ab_output, cd_output, sum_output, flags);
			}

			{
				long a_input = get_hardware_register(combiner->A_register[_parse_channel_alpha], combiner->A_mapping[_parse_channel_alpha]);
				long b_input = get_hardware_register(combiner->B_register[_parse_channel_alpha], combiner->B_mapping[_parse_channel_alpha]);
				long c_input = get_hardware_register(combiner->C_register[_parse_channel_alpha], combiner->C_mapping[_parse_channel_alpha]);
				long d_input = get_hardware_register(combiner->D_register[_parse_channel_alpha], combiner->D_mapping[_parse_channel_alpha]);
				long ab_output = get_hardware_register(combiner->AB_destination[_parse_channel_alpha], _parse_register_mapping_none);
				long cd_output = get_hardware_register(combiner->CD_destination[_parse_channel_alpha], _parse_register_mapping_none);
				long sum_output = get_hardware_register(combiner->sum_destination[_parse_channel_alpha], _parse_register_mapping_none);
				long flags = (combiner->mux[_parse_channel_alpha] ? PS_COMBINEROUTPUT_AB_CD_MUX : PS_COMBINEROUTPUT_AB_CD_SUM);

				flags |= get_hardware_output_mapping(combiner->output_mapping[_parse_channel_alpha]);

				result->PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(a_input, b_input, c_input, d_input);
				result->PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(ab_output, cd_output, sum_output, flags);
			}

			result->PSConstant0[combiner_index] |= ARGB_CONSTANT(combiner->C0_alpha, combiner->C0_color);
			result->PSConstant1[combiner_index] |= ARGB_CONSTANT(combiner->C1_alpha, combiner->C1_color);

			general_combiner_count++;
		}
		else
		{
			{
				long a_input = get_hardware_register(combiner->final_A_register, combiner->final_A_mapping);
				long b_input = get_hardware_register(combiner->final_B_register, combiner->final_B_mapping);
				long c_input = get_hardware_register(combiner->final_C_register, combiner->final_C_mapping);
				long d_input = get_hardware_register(combiner->final_D_register, combiner->final_D_mapping);
				long e_input = get_hardware_register(combiner->final_E_register, combiner->final_E_mapping);
				long f_input = get_hardware_register(combiner->final_F_register, combiner->final_F_mapping);
				long g_input = get_hardware_register(combiner->final_alpha_register, combiner->final_alpha_mapping);
				long flags = (combiner->invert_R0 ? PS_FINALCOMBINERSETTING_COMPLEMENT_R0 : 0) | (combiner->invert_D1 ? PS_FINALCOMBINERSETTING_COMPLEMENT_V1 : 0) | (combiner->clamp_sum ? 0 : PS_FINALCOMBINERSETTING_CLAMP_SUM);

				result->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(a_input, b_input, c_input, d_input);
				result->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(e_input, f_input, g_input, flags);
			}

			result->PSFinalCombinerConstant0 = ARGB_CONSTANT(combiner->C0_alpha, combiner->C0_color);
			result->PSFinalCombinerConstant1 = ARGB_CONSTANT(combiner->C1_alpha, combiner->C1_color);

			match_assert(THIS_FILE, 400, !final_combiner_written);
			final_combiner_written = true;
		}
	}

	result->PSCombinerCount = PS_COMBINERCOUNT(MAX(1, general_combiner_count - 1), PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
}

void build_default_pixel_shader(XBOX_D3DPixelShaderDef *result)
{
	match_assert(THIS_FILE, 417, result);

	csmemset(result, 0, sizeof(*result));
	result->PSCombinerCount = 1;
	result->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
	result->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, 0);
}

void build_pixel_shader_register(e_parse_register register_index, e_parse_register_mapping register_mapping, byte *result)
{
	match_assert(THIS_FILE, 434, result);

	*result = (byte)get_hardware_register(register_index, register_mapping);
}

/* ---------- private code */

static long get_hardware_register(e_parse_register register_index, e_parse_register_mapping register_mapping)
{
	long hardware_register;

	switch (register_index)
	{
	case _parse_register_none:
		hardware_register = PS_REGISTER_ZERO;
		break;
	case _parse_register_zero:
		hardware_register = PS_REGISTER_ZERO;
		break;
	case _parse_register_R0:
		hardware_register = PS_REGISTER_R0;
		break;
	case _parse_register_R1:
		hardware_register = PS_REGISTER_R1;
		break;
	case _parse_register_T0:
		hardware_register = PS_REGISTER_T0;
		break;
	case _parse_register_T1:
		hardware_register = PS_REGISTER_T1;
		break;
	case _parse_register_T2:
		hardware_register = PS_REGISTER_T2;
		break;
	case _parse_register_T3:
		hardware_register = PS_REGISTER_T3;
		break;
	case _parse_register_D0:
		hardware_register = PS_REGISTER_V0;
		break;
	case _parse_register_D1:
		hardware_register = PS_REGISTER_V1;
		break;
	case _parse_register_C0:
		hardware_register = PS_REGISTER_C0;
		break;
	case _parse_register_C1:
		hardware_register = PS_REGISTER_C1;
		break;
	case _parse_register_R0_alpha:
		hardware_register = PS_REGISTER_R0 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_R1_alpha:
		hardware_register = PS_REGISTER_R1 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_T0_alpha:
		hardware_register = PS_REGISTER_T0 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_T1_alpha:
		hardware_register = PS_REGISTER_T1 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_T2_alpha:
		hardware_register = PS_REGISTER_T2 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_T3_alpha:
		hardware_register = PS_REGISTER_T3 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_D0_alpha:
		hardware_register = PS_REGISTER_V0 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_D1_alpha:
		hardware_register = PS_REGISTER_V1 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_C0_alpha:
		hardware_register = PS_REGISTER_C0 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_C1_alpha:
		hardware_register = PS_REGISTER_C1 | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_R0_blue:
		hardware_register = PS_REGISTER_R0;
		break;
	case _parse_register_R1_blue:
		hardware_register = PS_REGISTER_R1;
		break;
	case _parse_register_T0_blue:
		hardware_register = PS_REGISTER_T0;
		break;
	case _parse_register_T1_blue:
		hardware_register = PS_REGISTER_T1;
		break;
	case _parse_register_T2_blue:
		hardware_register = PS_REGISTER_T2;
		break;
	case _parse_register_T3_blue:
		hardware_register = PS_REGISTER_T3;
		break;
	case _parse_register_D0_blue:
		hardware_register = PS_REGISTER_V0;
		break;
	case _parse_register_D1_blue:
		hardware_register = PS_REGISTER_V1;
		break;
	case _parse_register_C0_blue:
		hardware_register = PS_REGISTER_C0;
		break;
	case _parse_register_C1_blue:
		hardware_register = PS_REGISTER_C1;
		break;
	case _parse_register_fog:
		hardware_register = PS_REGISTER_FOG;
		break;
	case _parse_register_fog_alpha:
		hardware_register = PS_REGISTER_FOG | PS_CHANNEL_ALPHA;
		break;
	case _parse_register_fog_blue:
		hardware_register = PS_REGISTER_FOG;
		break;
	case _parse_register_EF:
		hardware_register = PS_REGISTER_EF_PROD;
		break;
	case _parse_register_R0_plus_D1:
		hardware_register = PS_REGISTER_V1R0_SUM;
		break;
	default:
		hardware_register = PS_REGISTER_ZERO;
		break;
	}

	switch (register_mapping)
	{
	case _parse_register_mapping_none:
		/* a destination */
		hardware_register &= 0xf;
		break;
	case _parse_register_mapping_unsigned:
		hardware_register |= PS_INPUTMAPPING_UNSIGNED_IDENTITY;
		break;
	case _parse_register_mapping_signed:
		hardware_register |= PS_INPUTMAPPING_SIGNED_IDENTITY;
		break;
	case _parse_register_mapping_invert:
		hardware_register |= PS_INPUTMAPPING_UNSIGNED_INVERT;
		break;
	case _parse_register_mapping_negate:
		hardware_register |= PS_INPUTMAPPING_SIGNED_NEGATE;
		break;
	case _parse_register_mapping_expand:
		hardware_register |= PS_INPUTMAPPING_EXPAND_NORMAL;
		break;
	case _parse_register_mapping_expand_negate:
		hardware_register |= PS_INPUTMAPPING_EXPAND_NEGATE;
		break;
	case _parse_register_mapping_half_bias:
		hardware_register |= PS_INPUTMAPPING_HALFBIAS_NORMAL;
		break;
	case _parse_register_mapping_half_bias_negate:
		hardware_register |= PS_INPUTMAPPING_HALFBIAS_NEGATE;
		break;
	default:
		match_unreachable(THIS_FILE, 527);
	}

	return hardware_register;
}

static long get_hardware_output_mapping(e_parse_output_mapping output_mapping)
{
	long hardware_output_mapping = PS_COMBINEROUTPUT_IDENTITY;

	switch (output_mapping)
	{
	case _parse_output_mapping_none:
	case _parse_output_mapping_identity:
		hardware_output_mapping = PS_COMBINEROUTPUT_IDENTITY;
		break;
	case _parse_output_mapping_scale_by_2:
		hardware_output_mapping = PS_COMBINEROUTPUT_SHIFTLEFT_1;
		break;
	case _parse_output_mapping_scale_by_4:
		hardware_output_mapping = PS_COMBINEROUTPUT_SHIFTLEFT_2;
		break;
	case _parse_output_mapping_scale_by_one_half:
		hardware_output_mapping = PS_COMBINEROUTPUT_SHIFTRIGHT_1;
		break;
	case _parse_output_mapping_expand:
		hardware_output_mapping = PS_COMBINEROUTPUT_SHIFTLEFT_1_BIAS;
		break;
	case _parse_output_mapping_signed_bias:
		hardware_output_mapping = PS_COMBINEROUTPUT_BIAS;
		break;
	default:
		match_unreachable(THIS_FILE, 548);
	}

	return hardware_output_mapping;
}
