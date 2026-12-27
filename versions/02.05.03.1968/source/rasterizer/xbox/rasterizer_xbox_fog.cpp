/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps_inlines.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"

#include <xtl.h>
#include <xgraphics.h>

/* ---------- constants */

enum
{
	VERTEX_SHADER_FULLSCREEN_QUAD = 11
};

/* ---------- prototypes */

static bool fog_stencil_setup(void *data);
static bool fog_stencil_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool fog_atmospheric_setup(void *data);
static bool fog_atmospheric_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- code */

void rasterizer_fog_draw(void)
{
	if (global_window_parameters.fog.atmospheric_maximum_distance > global_window_parameters.fog.atmospheric_minimum_distance &&
		global_window_parameters.fog.atmospheric_maximum_density > 0.0f &&
		TRUE)
	{
		real_rectangle2d bounds;

		set_real_rectangle2d(&bounds,
			global_window_parameters.camera.viewport_bounds.x0,
			global_window_parameters.camera.viewport_bounds.x1,
			global_window_parameters.camera.viewport_bounds.y0,
			global_window_parameters.camera.viewport_bounds.y1);
		rasterizer_draw_fullscreen_quad(&bounds, fog_stencil_setup, fog_stencil_get_register, NULL, NULL);
		rasterizer_draw_fullscreen_quad(&bounds, fog_atmospheric_setup, fog_atmospheric_get_register, NULL, NULL);
	}
}

/* ---------- private code */

/* Marks what the depth buffer holds nothing for. */
static bool fog_stencil_setup(void *data)
{
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_GREATER);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_ZERO);
	rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_REPLACE);
	rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
	rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xFF);
	rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFF);
	rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xFF);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(VERTEX_SHADER_FULLSCREEN_QUAD);

	return true;
}

static bool fog_stencil_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	static real z = rasterizer_globals.z_far_value - 1.0f;

	switch (register_index)
	{
	case 0:
		rasterizer_fullscreen_quad_set_position(bounds, location, z, output);
		break;
	default:
		return false;
	}

	return true;
}

static bool fog_atmospheric_setup(void *data)
{
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, false);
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
	rasterizer_set_texture_direct(2, global_rasterizer_data->atmospheric_fog_density.index, 0, 0.0f);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_ST, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_HILO_1, PS_DOTMAPPING_HILO_1, 0);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, 0);
	pixel_shader.definition.PSConstant0[0] = real_alpha_to_pixel32(global_window_parameters.fog.atmospheric_maximum_density);
	pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_BLUE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&global_window_parameters.fog.atmospheric_color);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(VERTEX_SHADER_FULLSCREEN_QUAD);

	return true;
}

static bool fog_atmospheric_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case 0:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case 1:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case 2:
		if (global_window_parameters.fog.atmospheric_maximum_distance > global_window_parameters.fog.atmospheric_minimum_distance)
		{
			real scale = 1.0f / (global_window_parameters.fog.atmospheric_maximum_distance - global_window_parameters.fog.atmospheric_minimum_distance);

			output->i = scale * global_window_parameters.camera.z_far;
			output->j = 0.0f;
			output->k = -scale * global_window_parameters.fog.atmospheric_minimum_distance;
			output->l = 0.0f;
			break;
		}
	case 3:
		output->i = 0.0f;
		output->j = 0.0f;
		output->k = 0.0f;
		output->l = 1.0f;
		break;
	default:
		return false;
	}

	return true;
}
