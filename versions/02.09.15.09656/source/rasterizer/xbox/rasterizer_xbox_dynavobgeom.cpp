/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "effects/contrail_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render_cameras.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_dynavobgeom.cpp"

enum
{
	k_screen_quad_vertex_count = 4
};

enum
{
	_shader_type_effect = 1
};

enum e_screen_multitexture_blend_function
{
	_screen_multitexture_blend_function_add = 0,
	_screen_multitexture_blend_function_multiply,
	_screen_multitexture_blend_function_subtract,
	_screen_multitexture_blend_function_multiply2x,
	_screen_multitexture_blend_function_dot,
	_screen_multitexture_blend_function_phatty_plasma
};

/* _shader_effect.flags */
enum
{
	_shader_effect_uses_nonlinear_tint_bit = 1
};

/* _shader_effect.primary_map_flags */
enum
{
	_shader_effect_map_point_sampled_bit = 0,
	_shader_effect_map_u_clamp_bit,
	_shader_effect_map_v_clamp_bit
};

/* _shader_effect.secondary_map_anchor */
enum
{
	_shader_effect_secondary_map_zsprite = 2
};

enum
{
	_rasterizer_geometry_no_fog_bit = 2,
	_rasterizer_geometry_viewspace_bit = 5
};

/* ---------- structures */

struct render_animation;

struct rasterizer_meter_parameters
{
	unsigned long gradient_min_color;
	unsigned long gradient_max_color;
	unsigned long background_color;
	unsigned long flash_color;
	bool flash_color_is_negative;
	bool tint_mode_2;
	unsigned long tint_color;
	real gradient;
};

struct shader
{
	_shader base;
};

/* ---------- prototypes */

void rasterizer_dynamic_unlit_geometry_draw(shader const *shader, bitmap_data const *primary_map, render_animation const *animation, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags);
void rasterizer_dynamic_unlit_geometry_draw_stopgate(shader const *shader, long bitmap_group_index, long bitmap_index, render_animation const *animation, long dynamic_triangle_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags, short sort_layer);
void rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(rasterizer_dynamic_screen_geometry_parameters *base, rasterizer_dynamic_screen_geometry_parameters const *multitex_params);
static bool screen_quad_build_vertices(void *data, unsigned long size, void *context);

/* ---------- code */

void rasterizer_dynamic_unlit_geometry_draw(
	shader const *shader,
	bitmap_data const *primary_map,
	render_animation const *animation,
	long dynamic_triangle_buffer_index,
	long dynamic_vertex_buffer_index,
	long triangle_count,
	real_point3d const *centroid,
	unsigned long geometry_flags)
{
}

void rasterizer_dynamic_unlit_geometry_draw_stopgate(
	shader const *shader,
	long bitmap_group_index,
	long bitmap_index,
	render_animation const *animation,
	long dynamic_triangle_buffer_index,
	long triangle_count,
	real_point3d const *centroid,
	unsigned long geometry_flags,
	short sort_layer)
{
	match_vassert(THIS_FILE, 65, false, "anyone using this? (rasterizer_dynamic_unlit_geometry_draw_stopgate)");
}

void rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(
	rasterizer_dynamic_screen_geometry_parameters *base,
	rasterizer_dynamic_screen_geometry_parameters const *multitex_params)
{
	match_assert(THIS_FILE, 120, base);
	match_assert(THIS_FILE, 121, multitex_params);

	base->offset = multitex_params->offset;
	base->map_anchor_screen[1] = multitex_params->map_anchor_screen[1];
	base->map_anchor_screen[2] = multitex_params->map_anchor_screen[2];
	base->map[1] = multitex_params->map[1];
	base->map[2] = multitex_params->map[2];
	base->map_wrapped[1] = multitex_params->map_wrapped[1];
	base->map_wrapped[2] = multitex_params->map_wrapped[2];
	base->map_offset[1] = multitex_params->map_offset[1];
	base->map_offset[2] = multitex_params->map_offset[2];
	base->map_scale[1] = multitex_params->map_scale[1];
	base->map_scale[2] = multitex_params->map_scale[2];
	base->map_texture_scale[1] = multitex_params->map_texture_scale[1];
	base->map_texture_scale[2] = multitex_params->map_texture_scale[2];
	base->map_tint[1][0] = multitex_params->map_tint[1][0];
	base->map_tint[1][1] = multitex_params->map_tint[1][1];
	base->map_tint[2][0] = multitex_params->map_tint[2][0];
	base->map_tint[2][1] = multitex_params->map_tint[2][1];
	base->map_fade[1] = multitex_params->map_fade[1];
	base->map_fade[2] = multitex_params->map_fade[2];
	base->map0_to_1_blend_function = multitex_params->map0_to_1_blend_function;
	base->map1_to_2_blend_function = multitex_params->map1_to_2_blend_function;
}

void rasterizer_psuedo_dynamic_screen_quad_draw(
	rasterizer_dynamic_screen_geometry_parameters const *parameters,
	dynamic_screen_vertex *vertices)
{
	bool success = true;

	match_assert(THIS_FILE, 167, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 172, parameters);

		match_assert(THIS_FILE, 174, parameters->map[0]);

		match_assert(THIS_FILE, 176, !parameters->map[2] || parameters->map[1]);

		match_assert(THIS_FILE, 178, !parameters->map[1] || !parameters->meter_parameters);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real_vector2d geometry_offset =
			{
				parameters->offset ? parameters->offset->i * 2.0f / viewport_width : 0.0f,
				parameters->offset ? -parameters->offset->j * 2.0f / viewport_height : 0.0f
			};
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f + geometry_offset.j },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
			};
			real vsh_constants__screenproj2[VSH_CONSTANTS__SCREENPROJ2_COUNT][4] =
			{
				{ parameters->map_texture_scale[1].i, parameters->map_texture_scale[1].j, parameters->map_texture_scale[2].i, parameters->map_texture_scale[2].j },
				{ parameters->map_anchor_screen[0] ? 1.0f : 0.0f, parameters->map_anchor_screen[0] ? 0.0f : 1.0f, parameters->map_anchor_screen[1] ? 1.0f : 0.0f, parameters->map_anchor_screen[1] ? 0.0f : 1.0f },
				{ parameters->map_anchor_screen[2] ? 1.0f : 0.0f, parameters->map_anchor_screen[2] ? 0.0f : 1.0f, parameters->map_offset[0] ? parameters->map_offset[0]->x : 0.0f, parameters->map_offset[0] ? parameters->map_offset[0]->y : 0.0f },
				{ parameters->map_offset[1] ? parameters->map_offset[1]->x : 0.0f, parameters->map_offset[1] ? parameters->map_offset[1]->y : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->x : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->y : 0.0f },
				{ parameters->map_scale[0].i, parameters->map_scale[0].j, parameters->map_scale[1].i, parameters->map_scale[1].j },
				{ parameters->map_scale[2].i, parameters->map_scale[2].j, 0.0f, 0.0f }
			};

			/* the empty test is needed for the match */
			if (parameters->use_shader)
			{
			}

			RASTERIZER_XBOX_CALL(258, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
			RASTERIZER_XBOX_CALL(263, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ2_START_INDEX, vsh_constants__screenproj2, VSH_CONSTANTS__SCREENPROJ2_COUNT));
		}

		for (short map_index = 0; map_index < k_maximum_dynamic_screen_geometry_maps; map_index++)
		{
			if (!parameters->map[map_index])
			{
				break;
			}

			rasterizer_set_texture_bitmap_data(map_index, parameters->map[map_index], 0.0f);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSU, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSV, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		}

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_dynamic_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();

		if (parameters->meter_parameters)
		{
			rasterizer_meter_parameters const *meter = parameters->meter_parameters;

			match_assert(THIS_FILE, 301, meter->tint_mode_2);
			match_assert(THIS_FILE, 302, meter->gradient==1.0f);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, meter->tint_color);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

			pixel_shader.definition.PSConstant0[0] = meter->gradient_min_color;
			pixel_shader.definition.PSConstant1[0] = (meter->gradient_max_color & 0x00ffffff) | real_alpha_to_pixel32(1.0f / MAX(meter->gradient * 8.0f, 1.0f));
			pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T0, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T0);
			pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);

			pixel_shader.definition.PSConstant0[1] = meter->gradient_min_color;
			pixel_shader.definition.PSConstant1[1] = meter->gradient_max_color;
			pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);

			pixel_shader.definition.PSConstant0[2] = meter->gradient_min_color;
			pixel_shader.definition.PSConstant1[2] = meter->flash_color;
			pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, meter->flash_color_is_negative ? PS_REGISTER_C1 | PS_INPUTMAPPING_SIGNED_NEGATE : PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);

			pixel_shader.definition.PSConstant0[3] = meter->background_color;
			pixel_shader.definition.PSConstant1[3] = meter->tint_color;
			pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_AB_CD_MUX);
			pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_AB_CD_MUX);

			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		else if (parameters->map[0])
		{
			real_argb_color tint_colors[k_maximum_dynamic_screen_geometry_maps];
			short combiner_count;

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			combiner_count = 0;
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(parameters->map[0] != NULL, parameters->map[1] != NULL, parameters->map[2] != NULL, PS_TEXTUREMODES_NONE);

			tint_colors[0].rgb = parameters->map_tint[0][0] ? *parameters->map_tint[0][0] : *global_real_rgb_white;
			tint_colors[1].rgb = parameters->map_tint[1][0] ? *parameters->map_tint[1][0] : *global_real_rgb_white;
			tint_colors[2].rgb = parameters->map_tint[2][0] ? *parameters->map_tint[2][0] : *global_real_rgb_white;
			tint_colors[0].alpha = parameters->map_fade[0] ? *parameters->map_fade[0] : 1.0f;
			tint_colors[1].alpha = parameters->map_fade[1] ? *parameters->map_fade[1] : 1.0f;
			tint_colors[2].alpha = parameters->map_fade[2] ? *parameters->map_fade[2] : 1.0f;
			pixel_shader.definition.PSConstant0[0] = real_argb_color_to_pixel32(&tint_colors[0]);
			pixel_shader.definition.PSConstant1[0] = real_argb_color_to_pixel32(&tint_colors[1]);
			pixel_shader.definition.PSConstant0[1] = real_argb_color_to_pixel32(&tint_colors[2]);
			pixel_shader.definition.PSConstant0[4] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[5] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[6] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[7] = real_argb_color_to_pixel32(&parameters->plasma_fade);

			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;
			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_V0);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;

			if (parameters->map[1])
			{
				switch (parameters->map0_to_1_blend_function)
				{
				case _screen_multitexture_blend_function_add:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_multiply:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_subtract:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_multiply2x:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
					break;
				case _screen_multitexture_blend_function_dot:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_phatty_plasma:
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					combiner_count++;
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_R0);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_AB_CD_MUX);
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					combiner_count++;
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_AB_CD_MUX);
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					combiner_count++;
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				}

				combiner_count++;
			}

			if (parameters->map[2])
			{
				switch (parameters->map1_to_2_blend_function)
				{
				case _screen_multitexture_blend_function_add:
					if (parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_phatty_plasma)
					{
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_T2, parameters->doing_plasma_effect ? PS_REGISTER_V0 : PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					}
					else
					{
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					}

					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_multiply:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T2, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_subtract:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				case _screen_multitexture_blend_function_multiply2x:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T2, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
					break;
				case _screen_multitexture_blend_function_dot:
					pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T2, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					break;
				}

				combiner_count++;
			}

			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(combiner_count, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1) | PS_COMBINERCOUNT(0, PS_COMBINERCOUNT_MUX_MSB);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}

		rasterizer_set_pixel_shader(&pixel_shader);

		if (success)
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_dynamic_screen);
			rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_synchronize_textures();
			rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_immediate, _rasterizer_dynamic_geometry_usage_raw_primitives, _rasterizer_dynamic_geometry_primitive_type_quad_list, _rasterizer_vertex_declaration_dynamic_screen, sizeof(dynamic_screen_vertex), k_screen_quad_vertex_count, screen_quad_build_vertices, 0, NULL, vertices);
		}

		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_dynamic_screen_geometry_draw failed");
	}
}

static bool screen_quad_build_vertices(
	void *data,
	unsigned long size,
	void *context)
{
	csmemcpy(data, context, k_screen_quad_vertex_count * sizeof(dynamic_screen_vertex));

	return true;
}

void rasterizer_submit_legacy_shader(
	shader const *shader,
	long bitmap_group_index,
	long bitmap_index,
	unsigned long geometry_flags,
	short sort_layer)
{
	bool success = true;
	bool contrast;
	short combiner_count;

	switch (shader->base.type)
	{
	case _shader_type_effect:
	{
		shader_effect const *effect_definition = (shader_effect const *)shader;
		bool secondary_map_active = effect_definition->effect.secondary_map.index != NONE && effect_definition->effect.secondary_map_anchor != _shader_effect_secondary_map_zsprite;

		contrast = TEST_BIT(effect_definition->effect.flags, _shader_effect_uses_nonlinear_tint_bit);

		secondary_map_active = false;

		rasterizer_set_texture_direct(0, bitmap_group_index, (short)bitmap_index, 0.0f);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_set_framebuffer_blend_function(effect_definition->effect.framebuffer_blend_function);
		rasterizer_submit_stipple(1.0f);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_effect);

		{
			real vsh_constants__inverse[VSH_CONSTANTS__INVERSE_XFORM_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f }
			};

			if (TEST_BIT(geometry_flags, _rasterizer_geometry_viewspace_bit))
			{
				vsh_constants__inverse[0][0] = global_window_parameters.projection.view_to_world.forward.i;
				vsh_constants__inverse[0][1] = global_window_parameters.projection.view_to_world.left.i;
				vsh_constants__inverse[0][2] = global_window_parameters.projection.view_to_world.up.i;
				vsh_constants__inverse[0][3] = global_window_parameters.camera.position.x;
				vsh_constants__inverse[1][0] = global_window_parameters.projection.view_to_world.forward.j;
				vsh_constants__inverse[1][1] = global_window_parameters.projection.view_to_world.left.j;
				vsh_constants__inverse[1][2] = global_window_parameters.projection.view_to_world.up.j;
				vsh_constants__inverse[1][3] = global_window_parameters.camera.position.y;
				vsh_constants__inverse[2][0] = global_window_parameters.projection.view_to_world.forward.k;
				vsh_constants__inverse[2][1] = global_window_parameters.projection.view_to_world.left.k;
				vsh_constants__inverse[2][2] = global_window_parameters.projection.view_to_world.up.k;
				vsh_constants__inverse[2][3] = global_window_parameters.camera.position.z;
			}

			RASTERIZER_XBOX_CALL(715, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_CD_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		combiner_count = 0;
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);

		if (contrast)
		{
			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;
			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;
			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_V1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_V1, PS_REGISTER_T0);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;
		}
		else
		{
			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;
		}

		if (secondary_map_active)
		{
			pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;
		}

		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, secondary_map_active ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);

		if (rasterizer_debug_options.fog_atmosphere && !TEST_BIT(geometry_flags, _rasterizer_geometry_no_fog_bit))
		{
			switch (effect_definition->effect.framebuffer_blend_function)
			{
			case _shader_framebuffer_blend_function_alpha_blend:
				pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				break;
			case _shader_framebuffer_blend_function_multiply:
			case _shader_framebuffer_blend_function_component_min:
				pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT);
				pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				break;
			case _shader_framebuffer_blend_function_double_multiply:
				pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT);
				pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				break;
			case _shader_framebuffer_blend_function_add:
			case _shader_framebuffer_blend_function_subtract:
			case _shader_framebuffer_blend_function_component_max:
				pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				break;
			case _shader_framebuffer_blend_function_alpha_multiply_add:
				pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				break;
			default:
				match_vassert(THIS_FILE, 787, false, "### ERROR unsupported framebuffer blend function");
				break;
			}

			combiner_count++;
		}

		pixel_shader.definition.PSCombinerCount = combiner_count;
		rasterizer_set_pixel_shader(&pixel_shader);
		break;
	}
	}
}
