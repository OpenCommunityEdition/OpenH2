/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmap_group.h"
#include "interface/interface.h"
#include "interface/new_hud.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_motion_sensor.cpp"

/* ---------- globals */

static bool rasterizer_motion_sensor_begin_said_to_draw;

/* ---------- public code */

void rasterizer_hud_motion_sensor_blip_begin(void)
{
	bool success = true;
	bitmap_data *blip_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	bitmap_data *goo_map_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

	match_assert(THIS_FILE, 35, global_d3d_device);

	rasterizer_shader_submit_initialize();
	rasterizer_motion_sensor_begin_said_to_draw = false;

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		texture_cache_bitmap_precache(blip_texture, 0.0f) &&
		texture_cache_bitmap_precache(goo_map_texture, 0.0f))
	{
		rasterizer_motion_sensor_begin_said_to_draw = true;

		rasterizer_set_target(_rasterizer_target_motion_sensor, 0, false);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);

		rasterizer_set_texture_bitmap_data(0, blip_texture, 0.0f);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_begin failed");
	}
}

void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, bool custom)
{
	bool success = true;
	bitmap_data *blip_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	bitmap_data *goo_map_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);
	bool textures_precached = texture_cache_bitmap_precache(blip_texture, 0.0f) && texture_cache_bitmap_precache(goo_map_texture, 0.0f);

	if (!textures_precached)
	{
		return;
	}

	match_assert(THIS_FILE, 112, global_d3d_device);

	rasterizer_set_texture_bitmap_data(0, custom ? goo_map_texture : blip_texture, 0.0f);

	if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		real const blip_pixel_size = 1.0f / 64.0f;
		real blip_size = 128.0f * blip_pixel_size * radius;
		real_point2d blip_draw_position = *blip_position;

		rasterizer_synchronize_textures();
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		{
			real const z = 16777215.0f;
			real const w = 16777215.0f;
			long const c0 = 5;
			long const texcoord_reg = 1;
			long const position_reg = D3DVSDE_VERTEX;

			D3DDevice::Begin(D3DPT_TRIANGLEFAN);
			D3DDevice::SetVertexData4f(c0, blip_color->red * fade, blip_color->green * fade, blip_color->blue * fade, 1.0f);
			D3DDevice::SetVertexData2s(texcoord_reg, 0, 0);
			D3DDevice::SetVertexData4f(position_reg, blip_draw_position.x - blip_size, blip_draw_position.y + blip_size, z, w);
			D3DDevice::SetVertexData2s(texcoord_reg, 1, 0);
			D3DDevice::SetVertexData4f(position_reg, blip_draw_position.x + blip_size, blip_draw_position.y + blip_size, z, w);
			D3DDevice::SetVertexData2s(texcoord_reg, 1, 1);
			D3DDevice::SetVertexData4f(position_reg, blip_draw_position.x + blip_size, blip_draw_position.y - blip_size, z, w);
			D3DDevice::SetVertexData2s(texcoord_reg, 0, 1);
			D3DDevice::SetVertexData4f(position_reg, blip_draw_position.x - blip_size, blip_draw_position.y - blip_size, z, w);
			D3DDevice::End();
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_draw failed");
	}
}

void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta)
{
	bool success = true;
	bitmap_data *sweep_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep), 0);
	bitmap_data *sweep_mask_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep_mask), 0);

	match_assert(THIS_FILE, 169, global_d3d_device);

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		rasterizer_motion_sensor_begin_said_to_draw &&
		texture_cache_bitmap_precache(sweep_texture, 0.0f) &&
		texture_cache_bitmap_precache(sweep_mask_texture, 0.0f))
	{
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_texture_bitmap_data(0, sweep_texture, 0.0f);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_BORDERCOLOR, D3DCOLOR_ARGB(70, 0, 0, 0));
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real const z = 16777215.0f;
			real const w = 16777215.0f;
			long const c0 = 5;
			long const texcoord_reg = 1;
			long const position_reg = D3DVSDE_VERTEX;
			real const width = 64.0f;
			real_rgb_color const *color = default_hud_color(render.user_index);

			rasterizer_synchronize_textures();

			D3DDevice::Begin(D3DPT_TRIANGLEFAN);
			D3DDevice::SetVertexData4f(c0, color->red, color->green, color->blue, 1.0f);
			D3DDevice::SetVertexData2f(texcoord_reg, theta * 0.5f + 0.5f, theta * -0.5f + 0.5f);
			D3DDevice::SetVertexData4f(position_reg, 0.0f, 0.0f, z, w);
			D3DDevice::SetVertexData2f(texcoord_reg, theta * -0.5f + 0.5f, theta * -0.5f + 0.5f);
			D3DDevice::SetVertexData4f(position_reg, width, 0.0f, z, w);
			D3DDevice::SetVertexData2f(texcoord_reg, theta * -0.5f + 0.5f, theta * 0.5f + 0.5f);
			D3DDevice::SetVertexData4f(position_reg, width, width, z, w);
			D3DDevice::SetVertexData2f(texcoord_reg, theta * 0.5f + 0.5f, theta * 0.5f + 0.5f);
			D3DDevice::SetVertexData4f(position_reg, 0.0f, width, z, w);
			D3DDevice::End();
		}

		rasterizer_set_texture_bitmap_data(0, sweep_mask_texture, 0.0f);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real const z = 16777215.0f;
			real const w = 16777215.0f;
			long const c0 = 5;
			long const texcoord_reg = 1;
			long const position_reg = D3DVSDE_VERTEX;
			long width = 64;

			rasterizer_synchronize_textures();

			D3DDevice::Begin(D3DPT_TRIANGLEFAN);
			D3DDevice::SetVertexData4f(c0, 0.4f, 0.8f, 0.4f, 1.0f);
			D3DDevice::SetVertexData2f(texcoord_reg, 1.0f, 0.0f);
			D3DDevice::SetVertexData4f(position_reg, 0.0f, 0.0f, z, w);
			D3DDevice::SetVertexData2f(texcoord_reg, 0.0f, 0.0f);
			D3DDevice::SetVertexData4f(position_reg, (real)width, 0.0f, z, w);
			D3DDevice::SetVertexData2f(texcoord_reg, 0.0f, 1.0f);
			D3DDevice::SetVertexData4f(position_reg, (real)width, (real)width, z, w);
			D3DDevice::SetVertexData2f(texcoord_reg, 1.0f, 1.0f);
			D3DDevice::SetVertexData4f(position_reg, 0.0f, (real)width, z, w);
			D3DDevice::End();
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_target_as_texture(0, _rasterizer_target_motion_sensor, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_BORDERCOLOR, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

		{
			byte alpha = (byte)(get_global_hud_fade(render.user_index) * 255.0f);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSConstant0[0] = (alpha << 24) | (alpha << 16) | (alpha << 8) | alpha;
			pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSFinalCombinerConstant0 = 0xff00ff00;
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);

			{
				real const z = 16777215.0f;
				real const w = 16777215.0f;
				long const texcoord_reg = 1;
				long const position_reg = D3DVSDE_VERTEX;
				real radius = render_globals.player_window_count > 1 ? 32.0f : 42.0f;

				rasterizer_synchronize_textures();

				D3DDevice::Begin(D3DPT_TRIANGLEFAN);
				D3DDevice::SetVertexData2s(texcoord_reg, 0, 0);
				D3DDevice::SetVertexData4f(position_reg, center_point->x - radius, center_point->y - radius, z, w);
				D3DDevice::SetVertexData2s(texcoord_reg, 1, 0);
				D3DDevice::SetVertexData4f(position_reg, center_point->x + radius, center_point->y - radius, z, w);
				D3DDevice::SetVertexData2s(texcoord_reg, 1, 1);
				D3DDevice::SetVertexData4f(position_reg, center_point->x + radius, center_point->y + radius, z, w);
				D3DDevice::SetVertexData2s(texcoord_reg, 0, 1);
				D3DDevice::SetVertexData4f(position_reg, center_point->x - radius, center_point->y + radius, z, w);
				D3DDevice::End();
			}
		}
	}
	else if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_end failed");
	}
}
