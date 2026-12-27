#ifndef __RASTERIZER_DX9_PIXEL_SHADER_H__
#define __RASTERIZER_DX9_PIXEL_SHADER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The code still fills in the register combiners of the Xbox, although rasterizer_submit_pixel_shader does nothing with them. The names are those of the Xbox. */
enum
{
	PS_REGISTER_ZERO= 0x0,
	PS_REGISTER_DISCARD= 0x0,
	PS_REGISTER_C0= 0x1,
	PS_REGISTER_C1= 0x2,
	PS_REGISTER_FOG= 0x3,
	PS_REGISTER_V0= 0x4,
	PS_REGISTER_V1= 0x5,
	PS_REGISTER_T0= 0x8,
	PS_REGISTER_T1= 0x9,
	PS_REGISTER_T2= 0xA,
	PS_REGISTER_T3= 0xB,
	PS_REGISTER_R0= 0xC,
	PS_REGISTER_R1= 0xD,
	PS_REGISTER_V1R0_SUM= 0xE,
	PS_REGISTER_EF_PROD= 0xF,
	PS_REGISTER_ONE= 0x20,

	PS_CHANNEL_RGB= 0x0,
	PS_CHANNEL_BLUE= 0x0,
	PS_CHANNEL_ALPHA= 0x10,

	PS_INPUTMAPPING_UNSIGNED_IDENTITY= 0x0,
	PS_INPUTMAPPING_UNSIGNED_INVERT= 0x20,
	PS_INPUTMAPPING_EXPAND_NORMAL= 0x40,
	PS_INPUTMAPPING_EXPAND_NEGATE= 0x60,
	PS_INPUTMAPPING_HALFBIAS_NORMAL= 0x80,
	PS_INPUTMAPPING_HALFBIAS_NEGATE= 0xA0,
	PS_INPUTMAPPING_SIGNED_IDENTITY= 0xC0,
	PS_INPUTMAPPING_SIGNED_NEGATE= 0xE0,

	PS_COMBINEROUTPUT_IDENTITY= 0x0,
	PS_COMBINEROUTPUT_BIAS= 0x8,
	PS_COMBINEROUTPUT_SHIFTLEFT_1= 0x10,
	PS_COMBINEROUTPUT_SHIFTLEFT_2= 0x20,
	PS_COMBINEROUTPUT_SHIFTRIGHT_1= 0x30,
	PS_COMBINEROUTPUT_AB_MULTIPLY= 0x0,
	PS_COMBINEROUTPUT_CD_MULTIPLY= 0x0,
	PS_COMBINEROUTPUT_AB_DOT_PRODUCT= 0x2,
	PS_COMBINEROUTPUT_CD_DOT_PRODUCT= 0x1,
	PS_COMBINEROUTPUT_AB_CD_SUM= 0x0,
	PS_COMBINEROUTPUT_AB_CD_MUX= 0x4,

	PS_COMBINERCOUNT_MUX_LSB= 0x0,
	PS_COMBINERCOUNT_MUX_MSB= 0x1,
	PS_COMBINERCOUNT_SAME_C0= 0x0,
	PS_COMBINERCOUNT_UNIQUE_C0= 0x10,
	PS_COMBINERCOUNT_SAME_C1= 0x0,
	PS_COMBINERCOUNT_UNIQUE_C1= 0x100,

	PS_TEXTUREMODES_NONE= 0x0,
	PS_TEXTUREMODES_PROJECT2D= 0x1,
	PS_TEXTUREMODES_PROJECT3D= 0x2,
	PS_TEXTUREMODES_CUBEMAP= 0x3
};

/* ---------- macros */

#define PS_COMBINERINPUTS(a, b, c, d) (((a) << 24) | ((b) << 16) | ((c) << 8) | (d))
#define PS_COMBINEROUTPUTS(ab, cd, mux_sum, flags) (((flags) << 12) | ((mux_sum) << 8) | ((ab) << 4) | (cd))
#define PS_COMBINERCOUNT(count, flags) (((flags) << 8) | (count))
#define PS_TEXTUREMODES(t0, t1, t2, t3) (((t3) << 15) | ((t2) << 10) | ((t1) << 5) | (t0))

/* ---------- types */

struct s_pixel_shader_definition
{
	DWORD PSAlphaInputs[8];
	DWORD PSFinalCombinerInputsABCD;
	DWORD PSFinalCombinerInputsEFG;
	DWORD PSConstant0[8];
	DWORD PSConstant1[8];
	DWORD PSAlphaOutputs[8];
	DWORD PSRGBInputs[8];
	DWORD PSCompareMode;
	DWORD PSFinalCombinerConstant0;
	DWORD PSFinalCombinerConstant1;
	DWORD PSRGBOutputs[8];
	DWORD PSCombinerCount;
	DWORD PSTextureModes;
	DWORD PSDotMapping;
	DWORD PSInputTexture;
	DWORD PSC0Mapping;
	DWORD PSC1Mapping;
	DWORD PSFinalCombinerConstants;
};

struct pixel_shader
{
	s_pixel_shader_definition definition;
};

/* ---------- globals */

/* The variable hides the type: write struct pixel_shader for the type after this. */
extern pixel_shader pixel_shader;

#endif // __RASTERIZER_DX9_PIXEL_SHADER_H__
