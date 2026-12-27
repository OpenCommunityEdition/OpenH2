/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "scenario/scenario_fog.h"

#include <math.h>
#include <stddef.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\rasterizer_fog.cpp"

/* An assert wants them equal; reg_d0 and reg_d0b choose between them and the unshifted depth. */
enum
{
	REG_D0 = PS_REGISTER_V0,
	REG_D0b = PS_REGISTER_V0
};

/* ---------- types */

/* The mode selects the layout of the untyped fog data. */
typedef char t_patchy_fog_layout[
	sizeof(s_rasterizer_fog_patchy_data) == 0x18 &&
	offsetof(s_rasterizer_fog_patchy_data, separate_target) == 0x14 ? 1 : -1];

typedef char t_fog_plate_layout[
	sizeof(s_rasterizer_fog_plate_data) == 0x34 &&
	offsetof(s_rasterizer_fog_plate_data, tint_color) == 0x28 ? 1 : -1];

/* ---------- public code */

bool rasterizer_fog_amazing_incredible_shit(void const *data, real zmin, real zmax, long mode, bool centered_adjustment, bool zmin_adjustment_allowed, bool zmax_adjustment_allowed, bool setup_only, real *distance)
{
	bool shift_by_8 = false;
	bool shift_by_8_allowed = false;
	bool bias_neg_z = false;
	bool bias_neg_z_allowed = false;
	real bias = 0.0f;
	real zrange = 0.0f;
	real zslope = 1.0f;
	real max_zslope = 1.0f;

	match_assert(THIS_FILE, 53, global_window_parameters.camera.z_far>0.0f);

	zmin /= global_window_parameters.camera.z_far;
	zmax /= global_window_parameters.camera.z_far;

	if (centered_adjustment)
	{
		match_assert(THIS_FILE, 61, zmin_adjustment_allowed);
		match_assert(THIS_FILE, 62, zmax_adjustment_allowed);
	}

	switch (mode)
	{
	case _rasterizer_fog_mode_light_volumes:
		shift_by_8_allowed = true;
		bias_neg_z_allowed = true;
		max_zslope = 512.0f;
		break;
	case _rasterizer_fog_mode_atmospheric:
		shift_by_8_allowed = false;
		bias_neg_z_allowed = true;
		max_zslope = 64.0f;
		break;
	case _rasterizer_fog_mode_patchy:
		shift_by_8_allowed = true;
		bias_neg_z_allowed = false;
		max_zslope = 128.0f;
		break;
	case _rasterizer_fog_mode_plates:
		shift_by_8_allowed = false;
		bias_neg_z_allowed = false;
		max_zslope = 128.0f;
		break;
	}

	if (zmax * 256.0f <= 1.0f && shift_by_8_allowed)
	{
		zmin *= 256.0f;
		zmax *= 256.0f;
		shift_by_8 = true;
	}

	{
		long zmin_int = (long)floorf(zmin * 65536.0f);
		long zmax_int = (long)floorf(zmax * 65536.0f);

		zmin = (real)zmin_int / 65536.0f;
		zmax = (real)zmax_int / 65536.0f;
	}

	if (zmax > zmin)
	{
		zrange = zmax - zmin;
		zslope = 1.0f / zrange;
		if (zslope > max_zslope)
		{
			zrange = 1.0f / max_zslope;
			zslope = max_zslope;
			if (shift_by_8)
			{
				return false;
			}

			if (centered_adjustment)
			{
				real zcenter = (zmin + zmax) * 0.5f;
				zmin = zcenter - 0.5f * zrange;
				zmax = zcenter + 0.5f * zrange;
			}
			else if (zmin_adjustment_allowed)
			{
				zmin = zmax - zrange;
			}
			else if (zmax_adjustment_allowed)
			{
				zmax = zmin + zrange;
			}
			else
			{
				return false;
			}
		}

		if (zmin < 0.0f)
		{
			if (bias_neg_z_allowed)
			{
				bias = PIN(-zmin * zslope, 0.0f, 1.0f);
				bias_neg_z = true;
				zmax += -zmin;
				zmin = 0.0f;
			}
			else if (zmin_adjustment_allowed && zmax_adjustment_allowed)
			{
				zmax += -zmin;
				zmin = 0.0f;
			}
			else
			{
				return false;
			}
		}
	}
	else
	{
		return false;
	}

	if (!setup_only)
	{
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CLAMP);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();
	}

	{
		long reg_d0;
		long reg_d0b;
		long zbias_bits = (long)floorf(zmin * 65536.0f);
		long zbias_high = zbias_bits >> 8;
		long zbias_low = zbias_bits & 0xff;
		long zslope_log2;

		reg_d0 = shift_by_8 ? PS_REGISTER_V1 : REG_D0;
		reg_d0b = shift_by_8 ? REG_D0b : PS_REGISTER_T0 | PS_CHANNEL_ALPHA;
		match_assert(THIS_FILE, 224, REG_D0==REG_D0b);
		if (zbias_high > 255)
		{
			zbias_high = 255;
			zbias_low = 255;
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

		pixel_shader.definition.PSConstant0[0] = 0x00ff0000;
		pixel_shader.definition.PSConstant1[0] = 0x0000ff00;
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);

		pixel_shader.definition.PSConstant0[1] = zbias_low << 24;
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(reg_d0, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(reg_d0, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_INPUTMAPPING_HALFBIAS_NORMAL | PS_CHANNEL_ALPHA, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);

		pixel_shader.definition.PSConstant0[2] = zbias_high << 24;
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);
		pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(reg_d0b, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);

		pixel_shader.definition.PSConstant0[3] = 0x01000000;
		pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_NEGATE | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);

		zslope_log2 = 0;
		while (zslope > (real)(1 << zslope_log2))
		{
			zslope_log2++;
		}

		if (mode == _rasterizer_fog_mode_light_volumes)
		{
			real zbias_scale;
			bool textured = data == (void const *)NONE;

			if (textured)
			{
				if (!setup_only)
				{
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
					rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
					rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
					rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
					rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
				}

				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				match_vassert(THIS_FILE, 311, pixel_shader.definition.PSAlphaInputs[0] == 0, "pixel_shader.alpha_inputs[0]==0");
				match_vassert(THIS_FILE, 312, pixel_shader.definition.PSAlphaOutputs[0] == 0, "pixel_shader.alpha_outputs[0]==0");
				pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			}

			pixel_shader.definition.PSConstant0[4] = 0x80000000;
			pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, zslope_log2 > 3 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 2 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 1 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));
			pixel_shader.definition.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);
			pixel_shader.definition.PSAlphaInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_BLUE, zslope_log2 > 6 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 5 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 4 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));

			zbias_scale = 1.0f;
			zbias_scale /= zslope_log2 > 8 ? 4.0f : (zslope_log2 > 7 ? 2.0f : 1.0f);
			zbias_scale /= zslope_log2 > 0 ? 2.0f : 1.0f;
			zbias_scale /= zslope / (real)(1 << zslope_log2);
			pixel_shader.definition.PSConstant1[6] = real_alpha_to_pixel32(PIN(bias * zbias_scale, 0.0f, 1.0f));
			pixel_shader.definition.PSConstant0[6] = 0x7f000000;
			pixel_shader.definition.PSRGBInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 8 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 7 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));
			pixel_shader.definition.PSAlphaInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSConstant1[7] = (PIN((long)floorf(256.0f * zslope / (real)(1 << zslope_log2)), 0, 255) << 24) | PIN((long)floorf(256.0f * zslope / 512.0f), 0, 255);
			pixel_shader.definition.PSRGBInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, shift_by_8 ? PS_REGISTER_ONE : PS_REGISTER_ZERO, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);
			pixel_shader.definition.PSAlphaInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_C1 | PS_CHANNEL_BLUE);
			pixel_shader.definition.PSAlphaOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 0 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSFinalCombinerConstant0 = real_alpha_to_pixel32(bias);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, textured ? PS_REGISTER_T1 | PS_CHANNEL_ALPHA : PS_REGISTER_ONE, 0);
		}
		else if (mode == _rasterizer_fog_mode_atmospheric)
		{
			s_render_fog const *fog;
			real_argb_color atmospheric_color;
			real_argb_color sky_color;
			real zbias_scale;

			match_assert(THIS_FILE, 376, data);
			fog = (s_render_fog const *)data;

			atmospheric_color.alpha = PIN(fog->atmospheric_max_density, 0.0f, 1.0f);
			atmospheric_color.red = PIN(fog->atmospheric_max_density * fog->atmospheric_color.red, 0.0f, 1.0f);
			atmospheric_color.green = PIN(fog->atmospheric_max_density * fog->atmospheric_color.green, 0.0f, 1.0f);
			atmospheric_color.blue = PIN(fog->atmospheric_max_density * fog->atmospheric_color.blue, 0.0f, 1.0f);
			sky_color.alpha = PIN(fog->sky_fog_alpha, 0.0f, 1.0f);
			sky_color.red = PIN(fog->sky_fog_color_adjusted.red, 0.0f, 1.0f);
			sky_color.green = PIN(fog->sky_fog_color_adjusted.green, 0.0f, 1.0f);
			sky_color.blue = PIN(fog->sky_fog_color_adjusted.blue, 0.0f, 1.0f);

			match_assert(THIS_FILE, 395, !shift_by_8);
			match_assert(THIS_FILE, 396, zslope_log2<=6);
			match_vassert(THIS_FILE, 398, fog->atmospheric_secondary_max_density == 0.0f, "fog->atmospheric_secondary_max_density==0.0f");

			if (!setup_only)
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			}

			match_vassert(THIS_FILE, 416, pixel_shader.definition.PSAlphaInputs[0] == 0, "pixel_shader.alpha_inputs[0]==0");
			match_vassert(THIS_FILE, 417, pixel_shader.definition.PSAlphaOutputs[0] == 0, "pixel_shader.alpha_outputs[0]==0");
			pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, zslope_log2 > 3 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 2 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 1 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));

			zbias_scale = 1.0f;
			zbias_scale /= zslope_log2 > 5 ? 4.0f : (zslope_log2 > 4 ? 2.0f : 1.0f);
			zbias_scale /= zslope_log2 > 0 ? 2.0f : 1.0f;
			zbias_scale /= zslope / (real)(1 << zslope_log2);
			pixel_shader.definition.PSConstant1[5] = real_alpha_to_pixel32(PIN(bias * zbias_scale, 0.0f, 1.0f));
			pixel_shader.definition.PSAlphaInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 5 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 4 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));

			pixel_shader.definition.PSConstant0[6] = real_argb_color_to_pixel32(&atmospheric_color);
			pixel_shader.definition.PSConstant1[6] = (PIN((long)floorf(256.0f * zslope / (real)(1 << zslope_log2)), 0, 255) << 24) | PIN((long)floorf(256.0f * zslope / 512.0f), 0, 255);
			pixel_shader.definition.PSRGBInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_C1 | PS_CHANNEL_BLUE);
			pixel_shader.definition.PSAlphaOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 0 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSConstant0[7] = real_argb_color_to_pixel32(&sky_color);
			pixel_shader.definition.PSAlphaInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_BLUE);
			pixel_shader.definition.PSAlphaOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSFinalCombinerConstant0 = real_argb_color_to_pixel32(&sky_color);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_EF_PROD);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
		}
		else if (mode == _rasterizer_fog_mode_patchy)
		{
			s_rasterizer_fog_patchy_data const *patchy_data;

			match_assert(THIS_FILE, 477, data);
			patchy_data = (s_rasterizer_fog_patchy_data const *)data;
			match_assert(THIS_FILE, 481, !bias_neg_z);
			match_assert(THIS_FILE, 482, zslope_log2<=7);

			if (!setup_only)
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			}

			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);

			pixel_shader.definition.PSConstant0[4] = shift_by_8 ? 0x7f0000ff : 0;
			pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, zslope_log2 > 3 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 2 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 1 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));
			pixel_shader.definition.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_BLUE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSConstant0[5] = real_alpha_to_pixel32(patchy_data->minimum_density);
			pixel_shader.definition.PSConstant1[5] = real_alpha_to_pixel32(patchy_data->maximum_density);
			pixel_shader.definition.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_BLUE, zslope_log2 > 6 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 5 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 4 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));

			pixel_shader.definition.PSConstant1[6] = (PIN((long)floorf(256.0f * zslope / (real)(1 << zslope_log2)), 0, 255) << 24) | PIN((long)floorf(256.0f * zslope / 512.0f), 0, 255);
			pixel_shader.definition.PSAlphaInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_C1 | PS_CHANNEL_BLUE);
			pixel_shader.definition.PSAlphaOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 0 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSAlphaInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);

			if (patchy_data->separate_target)
			{
				if (!setup_only)
				{
					rasterizer_set_target(_rasterizer_target_z, 0, true);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_BLUE);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				}

				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			}
			else
			{
				pixel_shader.definition.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&patchy_data->color);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, 0);
			}
		}
		else if (mode == _rasterizer_fog_mode_plates)
		{
			s_rasterizer_fog_plate_data const *plate_data;

			match_assert(THIS_FILE, 566, data);
			plate_data = (s_rasterizer_fog_plate_data const *)data;
			match_assert(THIS_FILE, 570, !shift_by_8);
			match_assert(THIS_FILE, 571, !bias_neg_z);
			match_assert(THIS_FILE, 572, zslope_log2<=7);

			if (!setup_only)
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			}

			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);

			pixel_shader.definition.PSConstant0[4] = real_rgb_color_to_pixel32(&plate_data->opacity_colors[0]);
			pixel_shader.definition.PSConstant1[4] = real_rgb_color_to_pixel32(&plate_data->opacity_colors[1]);
			pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(plate_data->enabled ? PS_REGISTER_T1 | PS_CHANNEL_ALPHA : PS_REGISTER_T1, PS_REGISTER_C0, plate_data->enabled ? PS_REGISTER_T2 | PS_CHANNEL_ALPHA : PS_REGISTER_T2, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader.definition.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, zslope_log2 > 3 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 2 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 1 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));

			pixel_shader.definition.PSConstant0[5] = real_rgb_color_to_pixel32(&plate_data->opacity_colors[2]);
			pixel_shader.definition.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_INPUTMAPPING_UNSIGNED_INVERT, plate_data->enabled ? PS_REGISTER_T3 | PS_CHANNEL_ALPHA : PS_REGISTER_T3, PS_REGISTER_C0);
			pixel_shader.definition.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader.definition.PSAlphaInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, zslope_log2 > 6 ? PS_REGISTER_ONE : PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 5 ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : (zslope_log2 > 4 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY));

			pixel_shader.definition.PSConstant1[6] = (PIN((long)floorf(256.0f * zslope / (real)(1 << zslope_log2)), 0, 255) << 24) | PIN((long)floorf(256.0f * zslope / 512.0f), 0, 255);
			pixel_shader.definition.PSRGBInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_V1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_C1 | PS_CHANNEL_BLUE);
			pixel_shader.definition.PSAlphaOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, zslope_log2 > 0 ? PS_COMBINEROUTPUT_SHIFTLEFT_1 : PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSAlphaInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&plate_data->tint_color);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, 0);
		}

		rasterizer_submit_pixel_shader(&pixel_shader);
	}

	if (distance)
	{
		real fog_distance = zmin * global_window_parameters.camera.z_far;

		if (shift_by_8)
		{
			fog_distance /= 256.0f;
		}

		if (global_window_parameters.camera.z_near >= fog_distance)
		{
			if (!setup_only)
			{
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
			}

			match_assert(THIS_FILE, 662, global_window_parameters.camera.z_near>0.0f);
			fog_distance = global_window_parameters.camera.z_near;
		}

		*distance = fog_distance;
	}

	return true;
}
