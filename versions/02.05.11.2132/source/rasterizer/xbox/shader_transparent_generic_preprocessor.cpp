/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/shader_transparent_generic_preprocessor.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\shader_transparent_generic_preprocessor.cpp"

/* ---------- prototypes */

static long shader_stage_color_input(short register_index, short mapping_index);
static long shader_stage_color_output(short register_index);
static long shader_stage_color_output_flags(shader_transparent_generic_stage const *stage);
static long shader_stage_alpha_input(short register_index, short mapping_index);
static long shader_stage_alpha_output(short register_index);
static long shader_stage_alpha_output_flags(shader_transparent_generic_stage const *stage);
static bool shader_map_verify(shader_transparent_generic_map const *map, short map_index);
static bool shader_stage_verify(shader_transparent_generic_stage const *stage, short stage_index);

/* ---------- globals */

static long const color_input_registers[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS] =
{
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	PS_REGISTER_T0,
	PS_REGISTER_T1,
	PS_REGISTER_T2,
	PS_REGISTER_T3,
	PS_REGISTER_V0,
	PS_REGISTER_V1,
	PS_REGISTER_R0,
	PS_REGISTER_R1,
	PS_REGISTER_C0,
	PS_REGISTER_C1,
	PS_REGISTER_T0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T2 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
	PS_REGISTER_V0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_V1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_R1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_C0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_C1 | PS_CHANNEL_ALPHA
};

static long const alpha_input_registers[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS] =
{
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	PS_REGISTER_T0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T2 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
	PS_REGISTER_V0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_V1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_R1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_C0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_C1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T0 | PS_CHANNEL_BLUE,
	PS_REGISTER_T1 | PS_CHANNEL_BLUE,
	PS_REGISTER_T2 | PS_CHANNEL_BLUE,
	PS_REGISTER_T3 | PS_CHANNEL_BLUE,
	PS_REGISTER_V0 | PS_CHANNEL_BLUE,
	PS_REGISTER_V1 | PS_CHANNEL_BLUE,
	PS_REGISTER_R0 | PS_CHANNEL_BLUE,
	PS_REGISTER_R1 | PS_CHANNEL_BLUE,
	PS_REGISTER_C0 | PS_CHANNEL_BLUE,
	PS_REGISTER_C1 | PS_CHANNEL_BLUE
};

static long const color_input_mappings[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS] =
{
	PS_INPUTMAPPING_UNSIGNED_IDENTITY,
	PS_INPUTMAPPING_UNSIGNED_INVERT,
	PS_INPUTMAPPING_EXPAND_NORMAL,
	PS_INPUTMAPPING_EXPAND_NEGATE,
	PS_INPUTMAPPING_HALFBIAS_NORMAL,
	PS_INPUTMAPPING_HALFBIAS_NEGATE,
	PS_INPUTMAPPING_SIGNED_IDENTITY,
	PS_INPUTMAPPING_SIGNED_NEGATE
};

static long const alpha_input_mappings[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS] =
{
	PS_INPUTMAPPING_UNSIGNED_IDENTITY,
	PS_INPUTMAPPING_UNSIGNED_INVERT,
	PS_INPUTMAPPING_EXPAND_NORMAL,
	PS_INPUTMAPPING_EXPAND_NEGATE,
	PS_INPUTMAPPING_HALFBIAS_NORMAL,
	PS_INPUTMAPPING_HALFBIAS_NEGATE,
	PS_INPUTMAPPING_SIGNED_IDENTITY,
	PS_INPUTMAPPING_SIGNED_NEGATE
};

static long const constant_input_registers[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_CONSTANT_INPUTS][NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS] =
{
	{PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE_HALF, PS_REGISTER_ONE_HALF, PS_REGISTER_ZERO, PS_REGISTER_ZERO},
	{PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE, PS_REGISTER_ONE_HALF, PS_REGISTER_NEGATIVE_ONE_HALF, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE},
	{PS_REGISTER_ONE_HALF, PS_REGISTER_ONE_HALF, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE_HALF, PS_REGISTER_NEGATIVE_ONE_HALF},
	{PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE_HALF, PS_REGISTER_ONE_HALF, PS_REGISTER_NEGATIVE_ONE, PS_REGISTER_ONE},
	{PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE, PS_REGISTER_ONE, PS_REGISTER_NEGATIVE_ONE_HALF, PS_REGISTER_ONE_HALF, PS_REGISTER_NEGATIVE_ONE_HALF, PS_REGISTER_ONE_HALF}
};

static long const color_output_registers[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS] =
{
	PS_REGISTER_DISCARD,
	PS_REGISTER_R0,
	PS_REGISTER_R1,
	PS_REGISTER_V0,
	PS_REGISTER_V1,
	PS_REGISTER_T0,
	PS_REGISTER_T1,
	PS_REGISTER_T2,
	PS_REGISTER_T3
};

static long const alpha_output_registers[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS] =
{
	PS_REGISTER_DISCARD,
	PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_R1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_V0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_V1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T0 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T2 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T3 | PS_CHANNEL_ALPHA
};

static long const color_output_mappings[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_MAPPINGS] =
{
	PS_COMBINEROUTPUT_IDENTITY,
	PS_COMBINEROUTPUT_SHIFTRIGHT_1,
	PS_COMBINEROUTPUT_SHIFTLEFT_1,
	PS_COMBINEROUTPUT_SHIFTLEFT_2,
	PS_COMBINEROUTPUT_BIAS,
	PS_COMBINEROUTPUT_SHIFTLEFT_1_BIAS
};

static long const alpha_output_mappings[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_MAPPINGS] =
{
	PS_COMBINEROUTPUT_IDENTITY,
	PS_COMBINEROUTPUT_SHIFTRIGHT_1,
	PS_COMBINEROUTPUT_SHIFTLEFT_1,
	PS_COMBINEROUTPUT_SHIFTLEFT_2,
	PS_COMBINEROUTPUT_BIAS,
	PS_COMBINEROUTPUT_SHIFTLEFT_1_BIAS
};

/* ---------- public code */

bool shader_transparent_generic_create(shader const *base_shader, struct pixel_shader *pixel_shader)
{
	bool success = true;
	_shader_transparent_generic const *generic = NULL;

	match_assert(THIS_FILE, 388, base_shader);
	match_assert(THIS_FILE, 389, pixel_shader);

	generic = &((shader_transparent_generic const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_generic))->generic;
	csmemset(pixel_shader, 0, sizeof(*pixel_shader));

	if (generic->maps.count>0 || generic->stages.count>0)
	{
		short map_index;

		pixel_shader->definition.PSTextureModes = PS_TEXTUREMODES(
			generic->maps.count>0 ? (generic->type!=_shader_transparent_generic_type_2d_map ? PS_TEXTUREMODES_CUBEMAP : PS_TEXTUREMODES_PROJECT2D) : PS_TEXTUREMODES_NONE,
			generic->maps.count>1 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE,
			generic->maps.count>2 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE,
			generic->maps.count>3 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE);

		for (map_index = 0; map_index<generic->maps.count; map_index++)
		{
			shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&generic->maps, map_index, shader_transparent_generic_map);

			if (success)
			{
				success = shader_map_verify(map, map_index);
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR generic shader has no maps or stages");
		success = false;
	}

	pixel_shader->definition.PSCombinerCount = MAX(1, generic->stages.count) | PS_COMBINERCOUNT_UNIQUE_C0 << 8 | PS_COMBINERCOUNT_UNIQUE_C1 << 8 | PS_COMBINERCOUNT_MUX_MSB << 8;

	if (generic->stages.count>0)
	{
		short stage_index;

		for (stage_index = 0; stage_index<generic->stages.count; stage_index++)
		{
			shader_transparent_generic_stage const *stage = TAG_BLOCK_GET_ELEMENT(&generic->stages, stage_index, shader_transparent_generic_stage);

			if (success)
			{
				success = shader_stage_verify(stage, stage_index);
			}

			pixel_shader->definition.PSConstant1[stage_index] = real_argb_color_to_pixel32(&stage->constant_color1);

			{
				long a_input = shader_stage_color_input(stage->color_input_A, stage->color_input_A_mapping);
				long b_input = shader_stage_color_input(stage->color_input_B, stage->color_input_B_mapping);
				long c_input = shader_stage_color_input(stage->color_input_C, stage->color_input_C_mapping);
				long d_input = shader_stage_color_input(stage->color_input_D, stage->color_input_D_mapping);
				long ab_output = shader_stage_color_output(stage->color_output_AB);
				long cd_output = shader_stage_color_output(stage->color_output_CD);
				long ab_cd_output = shader_stage_color_output(stage->color_output_AB_CD_mux_sum);
				long function = shader_stage_color_output_flags(stage);

				pixel_shader->definition.PSRGBInputs[stage_index] = PS_COMBINERINPUTS(a_input, b_input, c_input, d_input);
				pixel_shader->definition.PSRGBOutputs[stage_index] = PS_COMBINEROUTPUTS(ab_output & MASK(4), cd_output & MASK(4), ab_cd_output & MASK(4), function);
			}

			{
				long a_input = shader_stage_alpha_input(stage->alpha_input_A, stage->alpha_input_A_mapping);
				long b_input = shader_stage_alpha_input(stage->alpha_input_B, stage->alpha_input_B_mapping);
				long c_input = shader_stage_alpha_input(stage->alpha_input_C, stage->alpha_input_C_mapping);
				long d_input = shader_stage_alpha_input(stage->alpha_input_D, stage->alpha_input_D_mapping);
				long ab_output = shader_stage_alpha_output(stage->alpha_output_AB);
				long cd_output = shader_stage_alpha_output(stage->alpha_output_CD);
				long ab_cd_output = shader_stage_alpha_output(stage->alpha_output_AB_CD_mux_sum);
				long function = shader_stage_alpha_output_flags(stage);

				pixel_shader->definition.PSAlphaInputs[stage_index] = PS_COMBINERINPUTS(a_input, b_input, c_input, d_input);
				pixel_shader->definition.PSAlphaOutputs[stage_index] = PS_COMBINEROUTPUTS(ab_output & MASK(4), cd_output & MASK(4), ab_cd_output & MASK(4), function);
			}
		}
	}
	else
	{
		pixel_shader->definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader->definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
	}

	pixel_shader->definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	pixel_shader->definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);

	return success;
}

/* ---------- private code */

static long shader_stage_color_input(short register_index, short mapping_index)
{
	long result = 0;

	match_assert(THIS_FILE, 212, register_index>=0 && register_index<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS);
	match_assert(THIS_FILE, 213, mapping_index>=0 && mapping_index<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS);

	if (color_input_registers[register_index]==NONE)
	{
		result = constant_input_registers[register_index][mapping_index];
	}
	else
	{
		result = color_input_registers[register_index] | color_input_mappings[mapping_index];
	}

	return result;
}

static long shader_stage_color_output(short register_index)
{
	long result = 0;

	match_assert(THIS_FILE, 233, register_index>=0 && register_index<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS);

	result = color_output_registers[register_index];

	return result;
}

static long shader_stage_color_output_flags(shader_transparent_generic_stage const *stage)
{
	long flags = 0;

	match_assert(THIS_FILE, 246, stage);
	match_assert(THIS_FILE, 247, stage->color_output_mapping>=0 && stage->color_output_mapping<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_MAPPINGS);
	match_assert(THIS_FILE, 248, stage->color_output_AB_function>=0 && stage->color_output_AB_function<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_FUNCTIONS);
	match_assert(THIS_FILE, 249, stage->color_output_CD_function>=0 && stage->color_output_CD_function<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_FUNCTIONS);

	flags = color_output_mappings[stage->color_output_mapping];

	if (stage->color_output_AB_function==_shader_transparent_generic_stage_output_function_dot_product)
	{
		flags |= PS_COMBINEROUTPUT_AB_DOT_PRODUCT;
	}

	if (stage->color_output_CD_function==_shader_transparent_generic_stage_output_function_dot_product)
	{
		flags |= PS_COMBINEROUTPUT_CD_DOT_PRODUCT;
	}

	if (TEST_FLAG(stage->flags, _shader_transparent_generic_stage_color_mux_bit))
	{
		flags |= PS_COMBINEROUTPUT_AB_CD_MUX;
	}

	return flags;
}

static long shader_stage_alpha_input(short register_index, short mapping_index)
{
	long result = 0;

	match_assert(THIS_FILE, 266, register_index>=0 && register_index<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS);
	match_assert(THIS_FILE, 267, mapping_index>=0 && mapping_index<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS);

	if (alpha_input_registers[register_index]==NONE)
	{
		result = constant_input_registers[register_index][mapping_index];
	}
	else
	{
		result = alpha_input_registers[register_index] | alpha_input_mappings[mapping_index];
	}

	return result;
}

static long shader_stage_alpha_output(short register_index)
{
	long result = 0;

	match_assert(THIS_FILE, 287, register_index>=0 && register_index<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS);

	result = alpha_output_registers[register_index];

	return result;
}

static long shader_stage_alpha_output_flags(shader_transparent_generic_stage const *stage)
{
	long flags = 0;

	match_assert(THIS_FILE, 300, stage);
	match_assert(THIS_FILE, 301, stage->alpha_output_mapping>=0 && stage->alpha_output_mapping<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_MAPPINGS);

	flags = alpha_output_mappings[stage->alpha_output_mapping];

	if (TEST_FLAG(stage->flags, _shader_transparent_generic_stage_alpha_mux_bit))
	{
		flags |= PS_COMBINEROUTPUT_AB_CD_MUX;
	}

	return flags;
}

static bool shader_map_verify(shader_transparent_generic_map const *map, short map_index)
{
	bool success = true;

	match_assert(THIS_FILE, 316, map);

	if (map->map.index==NONE)
	{
		error(_error_silent, "### ERROR transparent shader map #%d has no associated bitmap", map_index);
		success = false;
	}

	return success;
}

static bool shader_stage_verify(shader_transparent_generic_stage const *stage, short stage_index)
{
	bool success = true;

	match_assert(THIS_FILE, 340, stage);

	if ((stage->color_output_AB && stage->color_output_CD && stage->color_output_AB==stage->color_output_CD) ||
		(stage->color_output_AB && stage->color_output_AB_CD_mux_sum && stage->color_output_AB==stage->color_output_AB_CD_mux_sum) ||
		(stage->color_output_CD && stage->color_output_AB_CD_mux_sum && stage->color_output_CD==stage->color_output_AB_CD_mux_sum) ||
		(stage->alpha_output_AB && stage->alpha_output_CD && stage->alpha_output_AB==stage->alpha_output_CD) ||
		(stage->alpha_output_AB && stage->alpha_output_AB_CD_mux_sum && stage->alpha_output_AB==stage->alpha_output_AB_CD_mux_sum) ||
		(stage->alpha_output_CD && stage->alpha_output_AB_CD_mux_sum && stage->alpha_output_CD==stage->alpha_output_AB_CD_mux_sum))
	{
		error(_error_silent, "### ERROR transparent shader output conflict in stage #%d", stage_index);
		success = false;
	}

	if ((stage->color_output_AB_function || stage->color_output_CD_function) && stage->color_output_AB_CD_mux_sum)
	{
		error(_error_silent, "### ERROR transparent shader evaluates dot product and AB+CD sum in stage #%d", stage_index);
		success = false;
	}

	if (stage->alpha_output_AB==_shader_transparent_generic_stage_output_vertex_0_fog || stage->alpha_output_AB==_shader_transparent_generic_stage_output_vertex_0_fog || stage->alpha_output_AB_CD_mux_sum==_shader_transparent_generic_stage_output_vertex_0_fog)
	{
		error(_error_silent, "### ERROR transparent shader writes to fog density register in stage #%d", stage_index);
		success = false;
	}

	if (TEST_FLAG(stage->flags, _shader_transparent_generic_stage_color_mux_bit) && (stage->color_output_AB_function || stage->color_output_CD_function))
	{
		error(_error_silent, "### ERROR transparent shader evaluates dot product and mux[AB,CD] in stage #%d", stage_index);
		success = false;
	}

	return success;
}
