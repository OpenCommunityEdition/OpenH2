/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_lens_flares.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

#include <xtl.h>
#include <xgraphics.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_lens_flares.cpp"

/* The sun glow is drawn unless this is turned off. */
#define SUN_GLOW_ENABLED TRUE

enum
{
	RASTERIZER_TARGET_SUN_GLOW_SIZE = 64
};

enum
{
	VERTEX_SHADER_SUN_GLOW_CONVOLUTION = 1,
	VERTEX_SHADER_LENS_FLARE = 10
};

enum
{
	k_sun_glow_texture_stage_count = 4,
	k_sun_glow_convolution_pass_count = 4
};

/* ---------- prototypes */

static bool rasterizer_project_billboard(real_point3d const *point, real radius, real_point3d *projected_center, real_vector2d *projected_axes);
static void rasterizer_sun_glow_copy_source(short target, real_rectangle2d const *bounds);
static short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short passes);

/* ---------- public code */

void rasterizer_sun_glow_draw(rasterizer_lens_flare_submit_parameters const *flare)
{
	static profile_section profile_section_rasterizer_sun_glow_draw = { "rasterizer_sun_glow_draw", NONE, true };

	bool success = true;

	profile_enter(profile_section_rasterizer_sun_glow_draw);

	match_assert(THIS_FILE, 586, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		real brightness;
		real_vector3d direction;
		real_point3d position;
		real_point3d center;
		real_vector2d axes;

		{
			real_vector3d eye_to_corona_vector;

			vector_from_points3d(&global_window_parameters.camera.position, &flare->position, &eye_to_corona_vector);
			normalize3d(&eye_to_corona_vector);
			brightness = dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
			brightness = PIN((brightness - cosine(_pi / 4.0f)) / (1.0f - cosine(_pi / 4.0f)), 0.0f, 1.0f);
		}

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real w_scale = 1.0f;

			if (TRUE)
			{
				w_scale *= 16777215.0f;
			}

			{
				real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
				{
					{ w_scale * 2.0f / viewport_width, 0.0f, 0.0f, (-1.0f - 1.0f / viewport_width) * w_scale },
					{ 0.0f, -w_scale * 2.0f / viewport_height, 0.0f, (1.0f / viewport_height + 1.0f) * w_scale },
					{ 0.0f, 0.0f, w_scale, 0.0f },
					{ 0.0f, 0.0f, 0.0f, w_scale },
					{ 0.0f, 0.0f, 0.0f, w_scale }
				};

				RASTERIZER_XBOX_CALL(630, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
			}
		}

		uncompress_int32_to_real_vector3d(flare->compressed_direction, &direction);
		point_from_line3d(&flare->position, &direction, (flare->definition->occlusion_radius), &position);

		if (rasterizer_project_billboard(&position, flare->definition->occlusion_radius, &center, &axes))
		{
			real_rectangle2d bounds;
			real_rectangle2d screen_bounds;

			center.x = floor(center.x + 0.5f);
			center.y = floor(center.y + 0.5f);
			bounds.x0 = center.x - 32.0f;
			bounds.y0 = center.y - 32.0f;
			bounds.x1 = center.x + 32.0f;
			bounds.y1 = center.y + 32.0f;
			screen_bounds.x0 = global_window_parameters.camera.viewport_bounds.x0 + bounds.x0;
			screen_bounds.y0 = global_window_parameters.camera.viewport_bounds.y0 + bounds.y0;
			screen_bounds.x1 = global_window_parameters.camera.viewport_bounds.x0 + bounds.x1;
			screen_bounds.y1 = global_window_parameters.camera.viewport_bounds.y0 + bounds.y1;

			if (screen_bounds.x0 < global_window_parameters.camera.viewport_bounds.x1 &&
				screen_bounds.y0 < global_window_parameters.camera.viewport_bounds.y1 &&
				screen_bounds.x1 > global_window_parameters.camera.viewport_bounds.x0 &&
				screen_bounds.y1 > global_window_parameters.camera.viewport_bounds.y0)
			{
				short target = NONE;

				rasterizer_set_vertex_shader(VERTEX_SHADER_LENS_FLARE);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
				pixel_shader.definition.PSFinalCombinerConstant0 = D3DCOLOR_ARGB(0, 0, 0, 0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
				rasterizer_set_pixel_shader(&pixel_shader);

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(686, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(687, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0));
				RASTERIZER_XBOX_CALL(688, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0));
				RASTERIZER_XBOX_CALL(689, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1));
				RASTERIZER_XBOX_CALL(690, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1));
				RASTERIZER_XBOX_CALL(691, IDirect3DDevice8_End(global_d3d_device));

				rasterizer_set_vertex_shader(VERTEX_SHADER_LENS_FLARE);
				rasterizer_set_texture_direct(0, global_rasterizer_data->glow.index, 0, 0.0f);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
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
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
				rasterizer_set_pixel_shader(&pixel_shader);

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(729, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(730, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(731, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0, center.z, 1.0f));
				RASTERIZER_XBOX_CALL(732, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
				RASTERIZER_XBOX_CALL(733, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0, center.z, 1.0f));
				RASTERIZER_XBOX_CALL(734, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
				RASTERIZER_XBOX_CALL(735, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1, center.z, 1.0f));
				RASTERIZER_XBOX_CALL(736, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
				RASTERIZER_XBOX_CALL(737, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1, center.z, 1.0f));
				RASTERIZER_XBOX_CALL(738, IDirect3DDevice8_End(global_d3d_device));

				rasterizer_sun_glow_copy_source(_rasterizer_target_sun_glow_primary, &screen_bounds);
				rasterizer_sun_glow_copy_source(_rasterizer_target_sun_glow_secondary, &screen_bounds);
				target = rasterizer_sun_glow_convolve(_rasterizer_target_sun_glow_primary, _rasterizer_target_sun_glow_secondary, k_sun_glow_convolution_pass_count);

				{
					short const num_passes = 16;
					short pass;

					rasterizer_set_vertex_shader(VERTEX_SHADER_LENS_FLARE);
					rasterizer_set_target_as_texture(0, target, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
					rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
					rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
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
					rasterizer_set_pixel_shader(&pixel_shader);

					for (pass = 0; pass < num_passes; pass++)
					{
						real r = (real)pass / 16.0f;

						r *= 80.0f;
						r -= 4.0f;

						rasterizer_synchronize_textures();
						RASTERIZER_XBOX_CALL(806, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
						RASTERIZER_XBOX_CALL(807, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, 0.0f, 0.0f, 0.0f, brightness/(real)(pass + 1)));
						RASTERIZER_XBOX_CALL(808, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
						RASTERIZER_XBOX_CALL(809, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y0 - r));
						RASTERIZER_XBOX_CALL(810, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
						RASTERIZER_XBOX_CALL(811, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y0 - r));
						RASTERIZER_XBOX_CALL(812, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
						RASTERIZER_XBOX_CALL(813, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y1 + r));
						RASTERIZER_XBOX_CALL(814, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
						RASTERIZER_XBOX_CALL(815, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y1 + r));
						RASTERIZER_XBOX_CALL(816, IDirect3DDevice8_End(global_d3d_device));
					}
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_draw failed");
	}

	profile_exit(profile_section_rasterizer_sun_glow_draw);
}

/* ---------- private code */

static bool rasterizer_project_billboard(real_point3d const *point, real radius, real_point3d *projected_center, real_vector2d *projected_axes)
{
	bool result = false;

	if (radius > 0.0f)
	{
		real x;
		real y;
		real z;
		real w;
		real dx;
		real dy;
		short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

		{
			real_point3d p_view;

			matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, point, &p_view);
			x = global_window_parameters.projection.projection_matrix[0][0] * p_view.x + global_window_parameters.projection.projection_matrix[1][0] * p_view.y + global_window_parameters.projection.projection_matrix[2][0] * p_view.z + global_window_parameters.projection.projection_matrix[3][0];
			y = global_window_parameters.projection.projection_matrix[0][1] * p_view.x + global_window_parameters.projection.projection_matrix[1][1] * p_view.y + global_window_parameters.projection.projection_matrix[2][1] * p_view.z + global_window_parameters.projection.projection_matrix[3][1];
			z = global_window_parameters.projection.projection_matrix[0][2] * p_view.x + global_window_parameters.projection.projection_matrix[1][2] * p_view.y + global_window_parameters.projection.projection_matrix[2][2] * p_view.z + global_window_parameters.projection.projection_matrix[3][2];
			w = global_window_parameters.projection.projection_matrix[0][3] * p_view.x + global_window_parameters.projection.projection_matrix[1][3] * p_view.y + global_window_parameters.projection.projection_matrix[2][3] * p_view.z + global_window_parameters.projection.projection_matrix[3][3];
			dx = global_window_parameters.projection.projection_matrix[0][0] * radius;
			dy = global_window_parameters.projection.projection_matrix[1][1] * radius;
		}

		if (z > 0.0f)
		{
			real one_over_w = 1.0f / w;

			projected_center->x = ((x * one_over_w + 1.0f) * viewport_width - 1.0f) * 0.5f;
			projected_center->y = ((1.0f - y * one_over_w) * viewport_height - 1.0f) * 0.5f;
			projected_center->z = MIN(1.0f, z * one_over_w);
			projected_axes->i = 0.5f * dx * one_over_w * viewport_width;
			projected_axes->j = 0.5f * dy * one_over_w * viewport_height;
			result = true;
		}
	}

	return result;
}

static void rasterizer_sun_glow_copy_source(short target, real_rectangle2d const *bounds)
{
	bool success = true;

	match_assert(THIS_FILE, 324, bounds);
	match_assert(THIS_FILE, 325, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		rasterizer_set_texture_direct(1, global_rasterizer_data->glow.index, 0, 0.0f);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader(VERTEX_SHADER_SUN_GLOW_CONVOLUTION);

		{
			real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4] =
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

			RASTERIZER_XBOX_CALL(372, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0] = D3DCOLOR_ARGB(192, 0, 0, 0);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		rasterizer_set_target(target, 0, false);

		{
			real scale = 1.0f / RASTERIZER_TARGET_SUN_GLOW_SIZE;
			real mysterious_horizontal_offset = -2.0f * scale;

			rasterizer_synchronize_textures();
			RASTERIZER_XBOX_CALL(397, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(398, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
			RASTERIZER_XBOX_CALL(399, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale + 1.0f));
			RASTERIZER_XBOX_CALL(400, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
			RASTERIZER_XBOX_CALL(401, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale + 1.0f));
			RASTERIZER_XBOX_CALL(402, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
			RASTERIZER_XBOX_CALL(403, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale - 1.0f));
			RASTERIZER_XBOX_CALL(404, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
			RASTERIZER_XBOX_CALL(405, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale - 1.0f));
			RASTERIZER_XBOX_CALL(406, IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_copy_source failed");
	}
}

static short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short passes)
{
	bool success = true;

	match_assert(THIS_FILE, 428, primary_target>=0 && primary_target<NUMBER_OF_RASTERIZER_TARGETS);
	match_assert(THIS_FILE, 429, secondary_target>=0 && secondary_target<NUMBER_OF_RASTERIZER_TARGETS);
	match_assert(THIS_FILE, 430, global_d3d_device);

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

		rasterizer_set_vertex_shader(VERTEX_SHADER_SUN_GLOW_CONVOLUTION);

		{
			real const scale = 1.0f / RASTERIZER_TARGET_SUN_GLOW_SIZE;
			real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4] =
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

			RASTERIZER_XBOX_CALL(505, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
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
		rasterizer_set_pixel_shader(&pixel_shader);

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
			}

			rasterizer_set_target(destination_target, 0, false);

			pixel_shader.definition.PSConstant0[0] = (pass > 0 ? 127 : 255) << 24;
			rasterizer_set_pixel_shader(&pixel_shader);

			{
				real scale = 1.0f / RASTERIZER_TARGET_SUN_GLOW_SIZE;
				real mysterious_horizontal_offset = -2.0f * scale;

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(554, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(555, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(556, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale + 1.0f));
				RASTERIZER_XBOX_CALL(557, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
				RASTERIZER_XBOX_CALL(558, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale + 1.0f));
				RASTERIZER_XBOX_CALL(559, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
				RASTERIZER_XBOX_CALL(560, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale - 1.0f));
				RASTERIZER_XBOX_CALL(561, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
				RASTERIZER_XBOX_CALL(562, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale - 1.0f));
				RASTERIZER_XBOX_CALL(563, IDirect3DDevice8_End(global_d3d_device));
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
