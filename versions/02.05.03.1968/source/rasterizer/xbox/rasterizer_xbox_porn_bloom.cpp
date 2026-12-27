/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_bloom.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_porn_bloom.cpp"

enum
{
	BLOOM_TARGET_WIDTH = 160,
	NUMBER_OF_VERTICES_PER_QUAD = 4,
	NUMBER_OF_BLOOM_STREAMS = 8,
	BLOOM_POINT_SPRITES_PER_STREAM = 1536
};

/* stencilshadow_control_info.bloom_composite_mode */
enum
{
	_bloom_composite_mode_multiply = 1,
	_bloom_composite_mode_color,
	_bloom_composite_mode_alpha,
	_bloom_composite_mode_replace
};

/* ---------- macros */

#define GRAY_PIXEL32(value) (((value) << 24) | ((value) << 16) | ((value) << 8) | (value))

/* ---------- types */

struct s_bloom_composite_vertex
{
	real_vector4d position;
	real_vector4d texcoord;
	real_vector4d unused;
};

/* ---------- prototypes */

static void bloom_sample_down(void);
static void cuban_assfuck(real x, real y);
static void bloom_with_supablur(void);
static void bloom_with_supablur_composite(void);
static void bloom_with_pointsprites(void);
static void bloom_sample_up(void);
static void bloom_persistence(void);
static void bloom_two_point_oh(void);

/* ---------- public code */

void rasterizer_bloom(void)
{
	if (stencilshadow_control.bloom && global_frame_parameters.frame_type != _render_frame_screenshot_page_no_bloom)
	{
		bloom_sample_down();

		if (stencilshadow_control.bloom_point_sprites)
		{
			if (stencilshadow_control.bloom_mode == 0)
			{
				bloom_with_pointsprites();
			}

			bloom_sample_up();
			bloom_persistence();
		}
		else
		{
			bloom_with_supablur();
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (stencilshadow_control.bloom2)
	{
		bloom_two_point_oh();
	}
}

static void bloom_sample_down(void)
{
	long stage;

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE_HALF, PS_REGISTER_T1, PS_REGISTER_ONE_HALF);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF);
	pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE_HALF, PS_REGISTER_T3, PS_REGISTER_ONE_HALF);
	pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF);
	pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE_HALF, PS_REGISTER_R1, PS_REGISTER_ONE_HALF);
	pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF);
	pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);

	switch ((long)rasterizer_debug_options.f0)
	{
		case 1:
			pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			break;
		case 2:
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			break;
		case 3:
			pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL);
			pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);
			break;
	}

	switch ((long)rasterizer_debug_options.f1)
	{
		case 1:
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			break;
		case 2:
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			break;
		case 3:
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);
			break;
	}

	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);

	for (stage= 0; stage < 4; stage++)
	{
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_render_primary, 0);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	rasterizer_set_target(_rasterizer_target_bloom_source, 0, false);
	rasterizer_synchronize_textures();

	D3DDevice::Begin(D3DPT_TRIANGLEFAN);
	cuban_assfuck(0.0f, 0.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, -1.0f, 1.0f, 1.0f, 1.0f);
	cuban_assfuck(640.0f, 0.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, 1.0f, 1.0f, 1.0f, 1.0f);
	cuban_assfuck(640.0f, 480.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, 1.0f, -1.0f, 1.0f, 1.0f);
	cuban_assfuck(0.0f, 480.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, -1.0f, -1.0f, 1.0f, 1.0f);
	D3DDevice::End();

	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_texture(1, NULL);
	rasterizer_submit_texture(2, NULL);
	rasterizer_submit_texture(3, NULL);
}

static void cuban_assfuck(real x, real y)
{
	D3DDevice::SetVertexData2f(1, x + 1.0f, y + 1.0f);
	D3DDevice::SetVertexData2f(2, x + 1.0f + 2.0f, y + 1.0f);
	D3DDevice::SetVertexData2f(3, x + 1.0f + 2.0f, y + 1.0f + 2.0f);
	D3DDevice::SetVertexData2f(4, x + 1.0f, y + 1.0f + 2.0f);
}

static void bloom_with_supablur(void)
{
	IDirect3DSurface8 *back_buffer;

	IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer);
	IDirect3DDevice8_CopyRects(global_d3d_device, back_buffer, NULL, 0, global_d3d_surface_b, NULL);
	IDirect3DSurface8_Release(back_buffer);

	if (stencilshadow_control.bloom_blur_amount > 0.0f)
	{
		/* nothing */
	}

	if (false)
	{
		IDirect3DSurface8 *blurred_back_buffer;

		IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &blurred_back_buffer);
		IDirect3DDevice8_CopyRects(global_d3d_device, global_d3d_surface_b, NULL, 0, blurred_back_buffer, NULL);
		IDirect3DSurface8_Release(blurred_back_buffer);
	}

	bloom_with_supablur_composite();
}

static void bloom_with_supablur_composite(void)
{
	long composite_mode= stencilshadow_control.bloom_composite_mode;

	switch (global_frame_parameters.frame_type)
	{
		case _render_frame_screenshot_page_bloom:
			composite_mode= _bloom_composite_mode_replace;
			break;
		case _render_frame_screenshot_page_no_bloom:
			match_vassert(THIS_FILE, 237, false, "bloom_with_supablur_composite: invalid frame type (screenshot code is broken)");
			break;
	}

	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, (bool)(composite_mode <= _bloom_composite_mode_multiply));
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_set_target_as_texture(0, _rasterizer_target_bump_accumulate, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(stencilshadow_control.bloom_alpha_factor);
	pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);

	switch (composite_mode)
	{
		case _bloom_composite_mode_multiply:
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			break;
		case _bloom_composite_mode_color:
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ONE, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			break;
		case _bloom_composite_mode_alpha:
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			break;
		default:
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			break;
	}

	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	{
		real x_offset= 0.0f;
		real y_offset= 0.0f;
		real x0= -1.0f + x_offset;
		real y0= -1.0f + y_offset;
		real x1= 1.0f + x_offset;
		real y1= 1.0f + y_offset;
		s_bloom_composite_vertex p[NUMBER_OF_VERTICES_PER_QUAD]=
		{
			{ { x0, y0, 1.0f, 1.0f } },
			{ { x1, y0, 1.0f, 1.0f } },
			{ { x0, y1, 1.0f, 1.0f } },
			{ { x1, y1, 1.0f, 1.0f } }
		};
		real u0= 0.5f;
		real v0= 0.5f;
		real u1= 640.5f;
		real v1= 480.5f;

		p[0].texcoord.i= u0;
		p[0].texcoord.j= v1;
		p[1].texcoord.i= u1;
		p[1].texcoord.j= v1;
		p[2].texcoord.i= u0;
		p[2].texcoord.j= v0;
		p[3].texcoord.i= u1;
		p[3].texcoord.j= v0;

		rasterizer_synchronize_textures();

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLESTRIP);
		for (long vertex_index= 0; vertex_index < NUMBER_OF_VERTICES_PER_QUAD; vertex_index++)
		{
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 1, p[vertex_index].texcoord.i, p[vertex_index].texcoord.j, 0.0f, 1.0f);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, p[vertex_index].position.i, p[vertex_index].position.j, 0.5f, 1.0f);
		}
		IDirect3DDevice8_End(global_d3d_device);
	}

	rasterizer_submit_texture(0, NULL);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_bloom_point_sprite);
}

static void bloom_with_pointsprites(void)
{
	real_rgb_color color= { stencilshadow_control.bloom_red, stencilshadow_control.bloom_green, stencilshadow_control.bloom_blue };

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&color);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_T3, PS_REGISTER_ZERO, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_bloom_point_sprite);

	real_vector4d vertex_shader_constants[2]=
	{
		{ stencilshadow_control.bloom_point_sprite_size * BLOOM_TARGET_WIDTH / RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, 0.0f, 1.0f, 1.0f / 255.0f },
		{ 1.25f, 1.25f, 0.0f, 0.0f }
	};
	long stream_index;

	D3DDevice::SetVertexShaderConstant(VSH_CONSTANTS__TEXANIM_OFFSET, vertex_shader_constants, NUMBEROF(vertex_shader_constants));

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_POINTSPRITEENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_POINTSCALEENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_POINTSCALE_A, 0);
	rasterizer_submit_renderstate(D3DRS_POINTSCALE_B, 0);
	rasterizer_submit_renderstate(D3DRS_POINTSCALE_C, 0);
	rasterizer_set_texture_direct(3, global_rasterizer_data->glow.index, 0, 0.0f);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE);
	rasterizer_set_target(_rasterizer_target_bloom_target, 0, false);
	rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);

	for (stream_index= 0; stream_index < NUMBER_OF_BLOOM_STREAMS; stream_index++)
	{
		D3DDevice::SetStreamSource(0, global_d3d_stream_bloom_position[stream_index], sizeof(unsigned long));
		D3DDevice::SetStreamSource(1, global_d3d_stream_bloom_source[stream_index], sizeof(unsigned long));
		rasterizer_synchronize_textures();
		D3DDevice::DrawPrimitive(D3DPT_POINTLIST, 0, BLOOM_POINT_SPRITES_PER_STREAM);
	}

	rasterizer_submit_renderstate(D3DRS_POINTSPRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_POINTSCALEENABLE, FALSE);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_texture(1, NULL);
	rasterizer_submit_texture(2, NULL);
	rasterizer_submit_texture(3, NULL);
}

static void bloom_sample_up(void)
{
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerConstant0= 0xff000000;
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	if (stencilshadow_control.bloom_mode == 0)
	{
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_set_target_as_texture(0, _rasterizer_target_bloom_target, 0);
	}
	else
	{
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_set_target_as_texture(0, _rasterizer_target_bloom_source, 0);
	}

	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_synchronize_textures();

	D3DDevice::Begin(D3DPT_TRIANGLEFAN);
	D3DDevice::SetVertexData2f(1, -0.5f, -0.5f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, -1.0f, 1.0f, 0.5f, 1.0f);
	D3DDevice::SetVertexData2f(1, 159.5f, -0.5f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, 1.0f, 1.0f, 0.5f, 1.0f);
	D3DDevice::SetVertexData2f(1, 159.5f, 119.5f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, 1.0f, -1.0f, 0.5f, 1.0f);
	D3DDevice::SetVertexData2f(1, -0.5f, 119.5f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, -1.0f, -1.0f, 0.5f, 1.0f);
	D3DDevice::End();

	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_texture(1, NULL);
	rasterizer_submit_texture(2, NULL);
	rasterizer_submit_texture(3, NULL);
}

static void bloom_persistence(void)
{
	real_argb_color color= { stencilshadow_control.bloom_persistence_bias, stencilshadow_control.bloom_persistence_red, stencilshadow_control.bloom_persistence_green, stencilshadow_control.bloom_persistence_blue };

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_REVSUBTRACT);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, real_argb_color_to_pixel32(&color));
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_CONSTANTCOLOR);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_set_target(_rasterizer_target_bloom_source, 0, false);
	rasterizer_synchronize_textures();

	D3DDevice::Begin(D3DPT_TRIANGLEFAN);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, -1.0f, 1.0f, 1.0f, 1.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, 1.0f, 1.0f, 1.0f, 1.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, 1.0f, -1.0f, 1.0f, 1.0f);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, -1.0f, -1.0f, 1.0f, 1.0f);
	D3DDevice::End();

	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_texture(1, NULL);
	rasterizer_submit_texture(2, NULL);
	rasterizer_submit_texture(3, NULL);
}

bool scale_up_setup(void *data)
{
	byte scale= 170;

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSConstant0[0]= GRAY_PIXEL32(scale);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);

	return true;
}

bool scale_down_setup(void *data)
{
	real threshold= 0.75f;
	byte scale_byte= (byte)((1.0f - threshold) * 255.0f);
	byte threshold_byte= (byte)(threshold * 255.0f);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSConstant0[0]= GRAY_PIXEL32(scale_byte);
	pixel_shader.definition.PSConstant1[0]= GRAY_PIXEL32(threshold_byte);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_C1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);

	return true;
}

bool bloom_composite_setup(void *data)
{
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_set_target_as_texture(0, _rasterizer_target_texture_accumulate, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_set_target_as_texture(1, _rasterizer_target_diffuse_accumulate, 0);
	rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_point);
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);

	return true;
}

bool bloom_generic_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
		case 0:
			output->i= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH * location->x + 0.53125f;
			output->j= RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT * location->y + 0.53125f;
			output->k= 1.0f;
			output->l= 1.0f;
			break;
		case 1:
		case 2:
			output->i= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH * location->x + 0.53125f;
			output->j= RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT * location->y + 0.53125f;
			output->k= 0.0f;
			output->l= 1.0f;
			break;
		default:
			return false;
	}

	return true;
}

static void bloom_two_point_oh(void)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, 0.0f, 640.0f, 0.0f, 480.0f);

	if (true)
	{
		rasterizer_draw_fullscreen_quad(&bounds, scale_down_setup, bloom_generic_get_register, NULL, NULL);
	}

	rasterizer_draw_fullscreen_quad(&bounds, scale_up_setup, bloom_generic_get_register, NULL, NULL);
	rasterizer_draw_fullscreen_quad(&bounds, bloom_composite_setup, bloom_generic_get_register, NULL, NULL);
}
