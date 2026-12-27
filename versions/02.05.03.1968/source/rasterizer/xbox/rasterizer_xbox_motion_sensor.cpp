/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmap_group.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_motion_sensor.cpp"

/* ---------- macros */

/* the texture coordinate of the sweep, which grows from the center */
#define SCALE_TCOORD(t) (theta * ((t) - 0.5f) + 0.5f)

/* ---------- globals */

static bool rasterizer_motion_sensor_begin_said_to_draw;

/* ---------- public code */

void rasterizer_hud_motion_sensor_blip_begin(void)
{
	bool success= true;
	bitmap_data *blip_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	bitmap_data *goo_map_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

	match_assert(THIS_FILE, 29, global_d3d_device);

	rasterizer_motion_sensor_begin_said_to_draw= false;

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		texture_cache_bitmap_precache(blip_texture, 0.0f) &&
		texture_cache_bitmap_precache(goo_map_texture, 0.0f))
	{
		rasterizer_motion_sensor_begin_said_to_draw= true;

		rasterizer_set_target(_rasterizer_target_motion_sensor, 0, false);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);

		rasterizer_set_texture_bitmap_data(0, blip_texture, 0.0f);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_screen2);

		{
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			RASTERIZER_XBOX_CALL(77, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_begin failed");
	}
}

void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, bool custom)
{
	bool success= true;
	bitmap_data *blip_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	bitmap_data *goo_map_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);
	bool textures_precached= texture_cache_bitmap_precache(blip_texture, 0.0f) && texture_cache_bitmap_precache(goo_map_texture, 0.0f);

	if (!textures_precached)
	{
		return;
	}

	match_assert(THIS_FILE, 116, global_d3d_device);

	rasterizer_set_texture_bitmap_data(0, custom ? goo_map_texture : blip_texture, 0.0f);

	if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		real const blip_pixel_size= 1.0f / 64.0f;
		real blip_radius= 4.0f * blip_pixel_size * radius;
		real_point2d blip_draw_position;

		blip_draw_position.x= -blip_position->x / 32.0f;
		blip_draw_position.y= -blip_position->y / 32.0f;

		rasterizer_synchronize_textures();

		RASTERIZER_XBOX_CALL(135, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
		RASTERIZER_XBOX_CALL(136, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, blip_color->red*fade, blip_color->green*fade, blip_color->blue*fade, 1.f));
		RASTERIZER_XBOX_CALL(137, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
		RASTERIZER_XBOX_CALL(138, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, blip_draw_position.x - blip_radius, blip_draw_position.y + blip_radius));
		RASTERIZER_XBOX_CALL(139, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
		RASTERIZER_XBOX_CALL(140, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, blip_draw_position.x + blip_radius, blip_draw_position.y + blip_radius));
		RASTERIZER_XBOX_CALL(141, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
		RASTERIZER_XBOX_CALL(142, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, blip_draw_position.x + blip_radius, blip_draw_position.y - blip_radius));
		RASTERIZER_XBOX_CALL(143, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
		RASTERIZER_XBOX_CALL(144, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, blip_draw_position.x - blip_radius, blip_draw_position.y - blip_radius));
		RASTERIZER_XBOX_CALL(145, IDirect3DDevice8_End(global_d3d_device));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_draw failed");
	}
}

void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta)
{
	bool success= true;
	bitmap_data *sweep_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep), 0);
	bitmap_data *sweep_mask_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep_mask), 0);

	match_assert(THIS_FILE, 165, global_d3d_device);

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		rasterizer_motion_sensor_begin_said_to_draw &&
		texture_cache_bitmap_precache(sweep_texture, 0.0f) &&
		texture_cache_bitmap_precache(sweep_mask_texture, 0.0f))
	{
		rasterizer_set_texture_bitmap_data(0, sweep_texture, 0.0f);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_BORDERCOLOR, D3DCOLOR_ARGB(70, 0, 0, 0));
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_screen2);

		{
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			RASTERIZER_XBOX_CALL(213, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real const scale= 1.0f / 64.0f;
			real const scale2= 1.0f / 32.0f;

			rasterizer_synchronize_textures();

			RASTERIZER_XBOX_CALL(238, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(239, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, 0.4588f, 0.7294f, 1.0f, 1.0f));
			RASTERIZER_XBOX_CALL(240, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(1.0f), SCALE_TCOORD(0.0f)));
			RASTERIZER_XBOX_CALL(241, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(242, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(0.0f), SCALE_TCOORD(0.0f)));
			RASTERIZER_XBOX_CALL(243, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(244, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(0.0f), SCALE_TCOORD(1.0f)));
			RASTERIZER_XBOX_CALL(245, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + (1+scale2), scale - (1+scale2)));
			RASTERIZER_XBOX_CALL(246, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(1.0f), SCALE_TCOORD(1.0f)));
			RASTERIZER_XBOX_CALL(247, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - (1+scale2), scale -(1+scale2)));
			RASTERIZER_XBOX_CALL(248, IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_texture_bitmap_data(0, sweep_mask_texture, 0.0f);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real const scale= 1.0f / 64.0f;
			real const scale2= 1.0f / 32.0f;

			rasterizer_synchronize_textures();

			RASTERIZER_XBOX_CALL(277, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(278, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, 0.4f, 0.8f, 0.4f, 1.0f));
			RASTERIZER_XBOX_CALL(279, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 1.0f, 0.0f));
			RASTERIZER_XBOX_CALL(280, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(281, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 0.0f, 0.0f));
			RASTERIZER_XBOX_CALL(282, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(283, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 0.0f, 1.0f));
			RASTERIZER_XBOX_CALL(284, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + (1+scale2), scale - (1+scale2)));
			RASTERIZER_XBOX_CALL(285, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 1.0f, 1.0f));
			RASTERIZER_XBOX_CALL(286, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - (1+scale2), scale -(1+scale2)));
			RASTERIZER_XBOX_CALL(287, IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_target_as_texture(0, _rasterizer_target_motion_sensor, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_BORDERCOLOR, 0);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_screen2);

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			RASTERIZER_XBOX_CALL(334, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real radius= render_globals.player_window_count > 1 ? 32.0f : 42.0f;

			rasterizer_synchronize_textures();

			RASTERIZER_XBOX_CALL(351, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(352, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
			RASTERIZER_XBOX_CALL(353, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, center_point->x - radius, center_point->y - radius));
			RASTERIZER_XBOX_CALL(354, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
			RASTERIZER_XBOX_CALL(355, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, center_point->x + radius, center_point->y - radius));
			RASTERIZER_XBOX_CALL(356, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
			RASTERIZER_XBOX_CALL(357, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, center_point->x + radius, center_point->y + radius));
			RASTERIZER_XBOX_CALL(358, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
			RASTERIZER_XBOX_CALL(359, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, center_point->x - radius, center_point->y + radius));
			RASTERIZER_XBOX_CALL(360, IDirect3DDevice8_End(global_d3d_device));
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
