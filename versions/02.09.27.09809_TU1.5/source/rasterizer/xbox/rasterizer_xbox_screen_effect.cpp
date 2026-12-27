/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "bitmaps/bitmaps.h"
#include "camera/observer.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render.h"
#include "render/render_screen_flash.h"

#include <stddef.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_screen_effect.cpp"

enum
{
	_screen_effect_texcoord_register = 1
};

/* ---------- macros */

#define D3DCALL(success, line, call) \
	{ \
		HRESULT result; \
		DEBUG_XBOX_MEMORY_CONSUMER(#call, line); \
		result= (call); \
		xbox_memory_consumer_end(); \
		(success)= (success) && SUCCEEDED(result); \
		if (!(success)) \
		{ \
			rasterizer_error(result, #call); \
		} \
	}

/* ---------- types */

/* Shader submission passes the wrapper directly to Direct3D. */
typedef char t_screen_effect_pixel_shader_layout[
	sizeof(struct pixel_shader) == 0xf0 &&
	offsetof(struct pixel_shader, definition) == 0 &&
	offsetof(D3DPIXELSHADERDEF, PSTextureModes) == 0xd8 &&
	offsetof(D3DPIXELSHADERDEF, PSCombinerCount) == 0xd4 ? 1 : -1];

/* ---------- public code */

void rasterizer_screen_effect_OLD(rasterizer_screen_effect_parameters_OLD const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 264, global_d3d_device);

	parameters= rasterizer_screen_effect_get_cinematic_parameters(parameters);
	if (parameters)
	{
		if (!parameters->enabled)
		{
		}
		else if (parameters->convolution_mask)
		{
			s_observer_result const *observer= observer_get_camera(render.user_index);
			real bitmap_half_width= parameters->convolution_mask->width * 0.5f;
			real bitmap_half_height= parameters->convolution_mask->height * 0.5f;
			real_point2d screen_center;
			real z_far;
			real w;
			long j;
			long i;

			screen_center.x= (real)((render.camera.window_bounds.x1 + render.camera.window_bounds.x0) / 2);
			screen_center.y= (real)((render.camera.window_bounds.y1 + render.camera.window_bounds.y0) / 2);

			if (observer)
			{
				real scale= (render.camera.window_bounds.y1 - render.camera.window_bounds.y0) * 0.5f;

				screen_center.x+= observer->view_offset.i * scale;
				screen_center.y+= observer->view_offset.j * scale;
			}

			rasterizer_set_texture_bitmap_data(0, parameters->convolution_mask, 0.0f);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
			rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
			rasterizer_submit_stream_and_declaration_flush();

			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_synchronize_textures();
			rasterizer_submit_stream_and_declaration_flush();

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			z_far= 16777215.0f;
			w= 16777215.0f;
			for (j= 0; j < 2; j++)
			{
				for (i= 0; i < 2; i++)
				{
					real quad_scale= 5.0f;
					real screen_x_begin;
					real screen_x_end;
					real screen_y_begin;
					real screen_y_end;
					real tex_u_begin;
					real tex_u_end;
					real tex_v_begin;
					real tex_v_end;

					if (parameters->mirror_horizontal)
					{
						if (i == 0)
						{
							tex_u_begin= 1.0f - quad_scale * 0.5f;
						}
						else
						{
							tex_u_begin= 1.0f;
						}
						if (i == 1)
						{
							tex_u_end= 1.0f - quad_scale * 0.5f;
						}
						else
						{
							tex_u_end= 1.0f;
						}
					}
					else
					{
						if (i == 0)
						{
							tex_u_begin= 0.5f - quad_scale * 0.5f;
						}
						else
						{
							tex_u_begin= 0.5f;
						}
						if (i == 1)
						{
							tex_u_end= quad_scale * 0.5f + 0.5f;
						}
						else
						{
							tex_u_end= 0.5f;
						}
					}

					if (parameters->mirror_vertical)
					{
						if (j == 0)
						{
							tex_v_begin= 1.0f - quad_scale * 0.5f;
						}
						else
						{
							tex_v_begin= 1.0f;
						}
						if (j == 1)
						{
							tex_v_end= 1.0f - quad_scale * 0.5f;
						}
						else
						{
							tex_v_end= 1.0f;
						}
					}
					else
					{
						if (j == 0)
						{
							tex_v_begin= 0.5f - quad_scale * 0.5f;
						}
						else
						{
							tex_v_begin= 0.5f;
						}
						if (j == 1)
						{
							tex_v_end= quad_scale * 0.5f + 0.5f;
						}
						else
						{
							tex_v_end= 0.5f;
						}
					}

					if (i == 0)
					{
						screen_x_begin= screen_center.x - bitmap_half_width * quad_scale;
					}
					else
					{
						screen_x_begin= screen_center.x;
					}
					if (i == 1)
					{
						screen_x_end= bitmap_half_width * quad_scale + screen_center.x;
					}
					else
					{
						screen_x_end= screen_center.x;
					}
					if (j == 0)
					{
						screen_y_begin= screen_center.y - bitmap_half_height * quad_scale;
					}
					else
					{
						screen_y_begin= screen_center.y;
					}
					if (j == 1)
					{
						screen_y_end= bitmap_half_height * quad_scale + screen_center.y;
					}
					else
					{
						screen_y_end= screen_center.y;
					}

					D3DDevice::Begin(D3DPT_TRIANGLEFAN);
					D3DDevice::SetVertexData2f(_screen_effect_texcoord_register, tex_u_begin, tex_v_begin);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_x_begin, screen_y_begin, z_far, w);
					D3DDevice::SetVertexData2f(_screen_effect_texcoord_register, tex_u_end, tex_v_begin);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_x_end, screen_y_begin, z_far, w);
					D3DDevice::SetVertexData2f(_screen_effect_texcoord_register, tex_u_end, tex_v_end);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_x_end, screen_y_end, z_far, w);
					D3DDevice::SetVertexData2f(_screen_effect_texcoord_register, tex_u_begin, tex_v_end);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_x_begin, screen_y_end, z_far, w);
					D3DDevice::End();
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_screen_effect_OLD failed");
	}
}

void rasterizer_screen_flash(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1065, global_d3d_device);

	if (rasterizer_debug_options.screen_flashes && global_window_parameters.screen_flash.type)
	{
		real_argb_color real_color;
		real_argb_color inverted_color;
		pixel32 color_pixel;
		pixel32 inverse_color_pixel;
		pixel32 constant_color;
		unsigned long color_combiner_inputs;
		unsigned long alpha_combiner_inputs;

		real_color.alpha= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.alpha;
		real_color.red= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.red;
		real_color.green= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.green;
		real_color.blue= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.blue;
		inverted_color.alpha= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.alpha;
		inverted_color.red= (1.0f - global_window_parameters.screen_flash.color.red) * global_window_parameters.screen_flash.intensity;
		inverted_color.green= (1.0f - global_window_parameters.screen_flash.color.green) * global_window_parameters.screen_flash.intensity;
		inverted_color.blue= (1.0f - global_window_parameters.screen_flash.color.blue) * global_window_parameters.screen_flash.intensity;
		color_pixel= real_argb_color_to_pixel32(&real_color);
		inverse_color_pixel= real_argb_color_to_pixel32(&inverted_color);
		color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		constant_color= 0;

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);

		switch (global_window_parameters.screen_flash.type)
		{
		case _render_screen_flash_type_lighten:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			constant_color= color_pixel;
			color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		case _render_screen_flash_type_darken:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_REVSUBTRACT);
			constant_color= color_pixel;
			color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		case _render_screen_flash_type_max:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, color_pixel);
			constant_color= color_pixel;
			color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_NEGATIVE_ONE);
			alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		case _render_screen_flash_type_min:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MIN);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, color_pixel);
			constant_color= color_pixel;
			color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		case _render_screen_flash_type_invert:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, color_pixel);
			constant_color= color_pixel;
			color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		case _render_screen_flash_type_tint:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, inverse_color_pixel);
			constant_color= inverse_color_pixel;
			color_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			alpha_combiner_inputs= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		default:
			match_vassert(THIS_FILE, 1154, false, "### ERROR unsupported screen flash type");
			match_unreachable(THIS_FILE, 1155);
		}

		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen2);
		rasterizer_submit_stream_and_declaration_flush();

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f }
			};

			D3DCALL(success, 1181, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0]= constant_color;
		pixel_shader.definition.PSAlphaInputs[0]= alpha_combiner_inputs;
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0]= color_combiner_inputs;
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

			rasterizer_synchronize_textures();
			D3DCALL(success, 1203, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			D3DCALL(success, 1204, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, 0, 0));
			D3DCALL(success, 1205, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, viewport_width, 0));
			D3DCALL(success, 1206, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, viewport_width, viewport_height));
			D3DCALL(success, 1207, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, 0, viewport_height));
			D3DCALL(success, 1208, IDirect3DDevice8_End(global_d3d_device));
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_screen_flash failed");
	}
}
