#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_lens_flares.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "scenario/scenario_fog.h"
#include "tag_files/tag_group_tags.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_lens_flares.cpp"

/* The sun glow is drawn unless this is turned off. */
#define SUN_GLOW_ENABLED true

enum
{
	_rasterizer_vertex_register_texcoord = 3
};

enum
{
	VSH_CONSTANTS__TEXTURE_XFORM_START_INDEX = -78,
	VSH_CONSTANTS__TEXTURE_XFORM_COUNT = 8
};

enum
{
	k_sun_glow_texture_stage_count = 4,
	k_sun_glow_convolution_pass_count = 4
};

/* ---------- prototypes */

static void rasterizer_sun_glow_copy_source(short target, real_rectangle2d const *bounds);
static short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short passes);

/* ---------- globals */

static profile_section rasterizer_sun_glow_draw_profile = { "rasterizer_sun_glow_draw", NONE, true };

/* ---------- public code */

void rasterizer_sun_glow_draw(
	long lens_flare_index,
	real_point3d const *point)
{
	bool success = true;

	profile_enter(rasterizer_sun_glow_draw_profile);

	match_assert(THIS_FILE, 581, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		s_lens_flare_definition const *definition = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_index);
		real cosine_angle;
		real_vector3d eye_to_corona_vector;
		real brightness;
		real_point3d position;
		real_vector4d center;
		real_vector2d axes;

		vector_from_points3d(&global_window_parameters.camera.position, point, &eye_to_corona_vector);
		normalize3d(&eye_to_corona_vector);
		cosine_angle = dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
		brightness = PIN((cosine_angle - 0.70710677f) / (1.0f - 0.70710677f), 0.0f, 1.0f);
		point_from_line3d(&global_window_parameters.camera.position, &eye_to_corona_vector, global_window_parameters.camera.z_far / cosine_angle, &position);

		if (rasterizer_widget_project_billboard(&position, definition->occlusion_radius, &center, &axes))
		{
			real_rectangle2d bounds;
			real_rectangle2d screen_bounds;

			center.i = floor(center.i + 0.5f);
			center.j = floor(center.j + 0.5f);
			bounds.x0 = center.i - 32.0f;
			bounds.y0 = center.j - 32.0f;
			bounds.x1 = center.i + 32.0f;
			bounds.y1 = center.j + 32.0f;
			screen_bounds = bounds;

			if (screen_bounds.x0 < global_window_parameters.camera.viewport_bounds.x1 &&
				screen_bounds.y0 < global_window_parameters.camera.viewport_bounds.y1 &&
				screen_bounds.x1 > global_window_parameters.camera.viewport_bounds.x0 &&
				screen_bounds.y1 > global_window_parameters.camera.viewport_bounds.y0)
			{
				short target = NONE;

				center.k = 16777215.0f;
				center.l = 16777215.0f;

				rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
				rasterizer_submit_stream_and_declaration_flush();
				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
				pixel_shader.definition.PSFinalCombinerConstant0 = D3DCOLOR_ARGB(0, 0, 0, 0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
				rasterizer_submit_pixel_shader(&pixel_shader);

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(661, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(662, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(663, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(664, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(665, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(666, IDirect3DDevice8_End(global_d3d_device));

				rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

				rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
				rasterizer_submit_stream_and_declaration_flush();
				rasterizer_set_texture_direct(0, global_rasterizer_data->glow.index, 0, 0.0f);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
				rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
				pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
				rasterizer_submit_pixel_shader(&pixel_shader);

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(711, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(712, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(713, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(714, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
				RASTERIZER_XBOX_CALL(715, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(716, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
				RASTERIZER_XBOX_CALL(717, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(718, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
				RASTERIZER_XBOX_CALL(719, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(720, IDirect3DDevice8_End(global_d3d_device));

				rasterizer_sun_glow_copy_source(_rasterizer_target_sun_glow_primary, &screen_bounds);
				rasterizer_sun_glow_copy_source(_rasterizer_target_sun_glow_secondary, &screen_bounds);
				target = rasterizer_sun_glow_convolve(_rasterizer_target_sun_glow_primary, _rasterizer_target_sun_glow_secondary, k_sun_glow_convolution_pass_count);

				{
					short const num_passes = 16;
					short pass;

					rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

					rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
					rasterizer_submit_stream_and_declaration_flush();
					rasterizer_set_target_as_texture(0, target, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
					rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
					rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
					rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
					rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSConstant0[0] = D3DCOLOR_ARGB(0, 176, 176, 128);
					pixel_shader.definition.PSConstant1[0] = D3DCOLOR_ARGB(0, 255, 255, 255);
					pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1);
					pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
					rasterizer_submit_pixel_shader(&pixel_shader);

					brightness *= PIN(1.0f - global_window_parameters.fog.sky_fog_alpha, 0.0f, 1.0f);

					for (pass = 0; pass < num_passes; pass++)
					{
						real r = (real)pass / 16.0f;

						r *= 80.0f;
						r -= 4.0f;

						rasterizer_synchronize_textures();
						RASTERIZER_XBOX_CALL(797, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
						RASTERIZER_XBOX_CALL(798, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, 0.0f, 0.0f, 0.0f, brightness/(real)(pass + 1)));
						RASTERIZER_XBOX_CALL(799, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
						RASTERIZER_XBOX_CALL(800, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y0 - r, center.k, center.l));
						RASTERIZER_XBOX_CALL(801, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
						RASTERIZER_XBOX_CALL(802, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y0 - r, center.k, center.l));
						RASTERIZER_XBOX_CALL(803, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
						RASTERIZER_XBOX_CALL(804, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y1 + r, center.k, center.l));
						RASTERIZER_XBOX_CALL(805, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
						RASTERIZER_XBOX_CALL(806, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y1 + r, center.k, center.l));
						RASTERIZER_XBOX_CALL(807, IDirect3DDevice8_End(global_d3d_device));
					}
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_draw failed");
	}

	profile_exit(rasterizer_sun_glow_draw_profile);
}

/* ---------- private code */

static void rasterizer_sun_glow_copy_source(
	short target,
	real_rectangle2d const *bounds)
{
	bool success = true;

	match_assert(THIS_FILE, 272, bounds);
	match_assert(THIS_FILE, 273, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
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

		rasterizer_set_texture_direct(1, global_rasterizer_data->glow.index, 0, 0.0f);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_convolution);
		rasterizer_submit_stream_and_declaration_flush();

		{
			real vsh_constants__texanim[VSH_CONSTANTS__TEXTURE_XFORM_COUNT][4] =
			{
				{ bounds->x1 - bounds->x0, 0.0f, 0.0f, bounds->x0 },
				{ 0.0f, bounds->y1 - bounds->y0, 0.0f, bounds->y0 },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f }
			};

			RASTERIZER_XBOX_CALL(330, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXTURE_XFORM_START_INDEX, vsh_constants__texanim, VSH_CONSTANTS__TEXTURE_XFORM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0] = D3DCOLOR_ARGB(192, 0, 0, 0);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_set_target(target, 0, false);

		{
			real z = 16777215.0f;
			real w = 16777215.0f;
			real offset = 0.53125f;
			real width = 64.0f;
			real height = 64.0f;

			rasterizer_synchronize_textures();
			RASTERIZER_XBOX_CALL(358, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(359, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
			RASTERIZER_XBOX_CALL(360, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, offset, z, w));
			RASTERIZER_XBOX_CALL(361, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
			RASTERIZER_XBOX_CALL(362, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, offset, z, w));
			RASTERIZER_XBOX_CALL(363, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
			RASTERIZER_XBOX_CALL(364, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, height + offset, z, w));
			RASTERIZER_XBOX_CALL(365, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
			RASTERIZER_XBOX_CALL(366, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, height + offset, z, w));
			RASTERIZER_XBOX_CALL(367, IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_copy_source failed");
	}
}

static short rasterizer_sun_glow_convolve(
	short primary_target,
	short secondary_target,
	short passes)
{
	bool success = true;

	match_assert(THIS_FILE, 401, primary_target>=0 && primary_target<k_rasterizer_target_count);
	match_assert(THIS_FILE, 402, secondary_target>=0 && secondary_target<k_rasterizer_target_count);
	match_assert(THIS_FILE, 403, global_d3d_device);

	if (passes > 0)
	{
		short pass;

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_convolution);
		rasterizer_submit_stream_and_declaration_flush();

		{
			real const scale = 1.0f / 64.0f;
			real vsh_constants__texanim[VSH_CONSTANTS__TEXTURE_XFORM_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, -0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, -0.5f * scale },
				{ 1.0f, 0.0f, 0.0f, 0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, 0.5f * scale },
				{ 1.0f, 0.0f, 0.0f, -0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, 0.5f * scale },
				{ 1.0f, 0.0f, 0.0f, 0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, -0.5f * scale }
			};

			RASTERIZER_XBOX_CALL(480, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXTURE_XFORM_START_INDEX, vsh_constants__texanim, VSH_CONSTANTS__TEXTURE_XFORM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0] = D3DCOLOR_ARGB(255, 0, 0, 0);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE_HALF, PS_REGISTER_T1, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE_HALF, PS_REGISTER_T3, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		for (pass = 0; pass < passes; pass++)
		{
			short stage_index;
			short source_target = (pass & 1) ? secondary_target : primary_target;
			short destination_target = (pass & 1) ? primary_target : secondary_target;

			for (stage_index = 0; stage_index < k_sun_glow_texture_stage_count; stage_index++)
			{
				rasterizer_set_target_as_texture(stage_index, source_target, 0);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPFILTER, D3DTEXF_POINT);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXANISOTROPY, 0);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPMAPLODBIAS, 0);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXMIPLEVEL, 0);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_COLORSIGN, 0);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
			}

			rasterizer_set_target(destination_target, 0, false);

			pixel_shader.definition.PSConstant0[0] = (pass > 0 ? 127 : 255) << 24;
			rasterizer_submit_pixel_shader(&pixel_shader);

			{
				real z = 16777215.0f;
				real w = 16777215.0f;
				real offset = 0.53125f;
				real width = 64.0f;
				real height = 64.0f;

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(536, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(537, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(538, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, offset, z, w));
				RASTERIZER_XBOX_CALL(539, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
				RASTERIZER_XBOX_CALL(540, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, offset, z, w));
				RASTERIZER_XBOX_CALL(541, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
				RASTERIZER_XBOX_CALL(542, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, height + offset, z, w));
				RASTERIZER_XBOX_CALL(543, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
				RASTERIZER_XBOX_CALL(544, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, height + offset, z, w));
				RASTERIZER_XBOX_CALL(545, IDirect3DDevice8_End(global_d3d_device));
			}
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_convolve failed");
	}

	return (passes & 1) ? secondary_target : primary_target;
}

#else

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_lens_flares.h"

/* ---------- code */

void rasterizer_sun_glow_draw(long lens_flare_index, real_point3d const *point)
{
}

#endif // _XBOX
