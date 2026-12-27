#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_widgets.cpp"

enum
{
	_rasterizer_vertex_register_texcoord = 3
};

enum e_rasterizer_widget_alpha_test
{
	_rasterizer_widget_alpha_test_none = 0,
	_rasterizer_widget_alpha_test_less,
	_rasterizer_widget_alpha_test_equal,
	_rasterizer_widget_alpha_test_less_equal,
	_rasterizer_widget_alpha_test_greater,
	_rasterizer_widget_alpha_test_not_equal,
	_rasterizer_widget_alpha_test_greater_equal,
	k_rasterizer_widget_alpha_test_count
};

/* ---------- macros */

#define D3DCALL(success, call, line) \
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

/* ---------- structures */

typedef void (*widget_render_proc)(long object_index, long widget_index);

struct s_widget_node_data
{
	long object_index;
	long widget_index;
	widget_render_proc render_proc;
};

/* ---------- prototypes */

static void rasterizer_widget_set_texture_stage(short stage, long texture_flags);
void rasterizer_widget_set_alpha_test(long alpha_test_type, real alpha_reference);
void rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real scale, unsigned long color);

static void widget_node_draw(byte *data);

/* ---------- code */

void rasterizer_widget_submit(
	long object_index,
	long widget_index,
	real_point3d const *centroid,
	widget_render_proc render_proc,
	char const *name)
{
	static bool warned= false;

	if (render_proc)
	{
		s_rasterizer_transparent_node *node= rasterizer_transparent_geometry_new_node();

		match_assert(THIS_FILE, 45, centroid);

		if (node)
		{
			s_widget_node_data *node_data= (s_widget_node_data *)node->render_func_data;
			real_vector3d forward;

			match_assert(THIS_FILE, 52, sizeof(s_widget_node_data)<=k_rasterizer_transparent_node_data_size);

			vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);
			node->sort_layer= _transparent_sort_layer_default;
			node->z_sort= -dot_product3d(&global_window_parameters.camera.forward, &forward);
			node->render_func= widget_node_draw;
			node->centroid= *centroid;
			if (global_rasterizer_state.transparent_node_names_enabled)
			{
				csstrnzcpy(node->name, name, sizeof(node->name));
			}

			node_data->object_index= object_index;
			node_data->widget_index= widget_index;
			node_data->render_proc= render_proc;
		}
		else if (!warned)
		{
			error(_error_silent, "### ERROR too many transparent geometry groups");
			warned= true;
		}
	}
}

void rasterizer_widget_begin(
	long type,
	long blend_mode,
	word flags)
{
	bool success= true;

	match_assert(THIS_FILE, 94, global_d3d_device);

	if (type == _rasterizer_widget_type_occlusion_test && rasterizer_debug_options.lens_flares_occlusion_debug)
	{
		SET_FLAG(flags, _rasterizer_widget_zbuffer_write_bit, true);
		SET_FLAG(flags, _rasterizer_widget_no_color_write_bit, false);
	}

	rasterizer_submit_renderstate(D3DRS_CULLMODE, TEST_FLAG(flags, _rasterizer_widget_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_no_color_write_bit) ? 0 : D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_bit) ? D3DZB_USEW : D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_write_bit));
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_widget_set_tint_factor(1.0f);
	rasterizer_widget_set_color(global_real_argb_white);
	rasterizer_submit_stipple(1.0f);

	switch (type)
	{
	case _rasterizer_widget_type_sprite:
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit_compressed);
		rasterizer_submit_stream_and_declaration_flush();
		break;
	case _rasterizer_widget_type_world_space:
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_effect);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
		{
			real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_XFORM_COUNT]=
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f }
			};

			D3DCALL(success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT), 141);
		}
		rasterizer_submit_stream_and_declaration_flush();
		break;
	case _rasterizer_widget_type_occlusion_test:
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit_compressed);
		rasterizer_submit_stream_and_declaration_flush();
		break;
	default:
		match_unreachable(THIS_FILE, 152);
	}

	switch (blend_mode)
	{
	case _rasterizer_widget_blend_mode_opaque:
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE);
		rasterizer_submit_pixel_shader(&pixel_shader);
		break;
	case _rasterizer_widget_blend_mode_alpha_test:
	case _rasterizer_widget_blend_mode_alpha_test_vertex_alpha:
	case _rasterizer_widget_blend_mode_alpha_test_two_textures:
	case _rasterizer_widget_blend_mode_alpha_blend:
	case _rasterizer_widget_blend_mode_alpha_blend_two_textures:
	case _rasterizer_widget_blend_mode_additive:
	case _rasterizer_widget_blend_mode_additive_glow:
	case _rasterizer_widget_blend_mode_additive_two_textures:
		if (blend_mode == _rasterizer_widget_blend_mode_alpha_test ||
			blend_mode == _rasterizer_widget_blend_mode_alpha_test_vertex_alpha ||
			blend_mode == _rasterizer_widget_blend_mode_alpha_test_two_textures)
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		}
		else if (blend_mode == _rasterizer_widget_blend_mode_alpha_blend ||
			blend_mode == _rasterizer_widget_blend_mode_alpha_blend_two_textures)
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		}
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		if (blend_mode == _rasterizer_widget_blend_mode_alpha_test_two_textures ||
			blend_mode == _rasterizer_widget_blend_mode_alpha_blend_two_textures ||
			blend_mode == _rasterizer_widget_blend_mode_additive_two_textures)
		{
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		}
		else
		{
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		}

		if (blend_mode == _rasterizer_widget_blend_mode_additive_glow)
		{
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		else if (blend_mode == _rasterizer_widget_blend_mode_alpha_test_two_textures ||
			blend_mode == _rasterizer_widget_blend_mode_alpha_blend_two_textures ||
			blend_mode == _rasterizer_widget_blend_mode_additive_two_textures)
		{
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			if (TEST_FLAG(flags, _rasterizer_widget_color_scale_by_four_bit))
			{
				pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			}
			else if (TEST_FLAG(flags, _rasterizer_widget_color_scale_by_two_bit))
			{
				pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			}
			else
			{
				pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			}
			pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			if (TEST_FLAG(flags, _rasterizer_widget_alpha_scale_by_four_bit))
			{
				pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			}
			else if (TEST_FLAG(flags, _rasterizer_widget_alpha_scale_by_two_bit))
			{
				pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			}
			else
			{
				pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			}
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		else if (blend_mode == _rasterizer_widget_blend_mode_alpha_test_vertex_alpha)
		{
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V1);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		else
		{
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		rasterizer_submit_pixel_shader(&pixel_shader);
		break;
	default:
		match_unreachable(THIS_FILE, 294);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_begin failed");
	}
}

bool rasterizer_widget_set_texture(
	short stage,
	long bitmap_group_index,
	short bitmap_index,
	long texture_flags)
{
	bool texture_missing;

	match_assert(THIS_FILE, 352, global_d3d_device);

	if (bitmap_group_index != NONE)
	{
		texture_missing= rasterizer_set_texture_non_blocking(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, bitmap_index);
	}
	else
	{
		texture_missing= rasterizer_set_texture_direct_non_blocking(stage, global_rasterizer_data->glow.index, bitmap_index);
	}

	if (!texture_missing)
	{
		rasterizer_widget_set_texture_stage(stage, texture_flags);
	}

	return texture_missing;
}

static void rasterizer_widget_set_texture_stage(
	short stage,
	long texture_flags)
{
	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_clamp_bit))
	{
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
	}
	else
	{
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	}

	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_point_sample_bit))
	{
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_POINT);
	}
	else
	{
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	}

	rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_ALPHAKILL, 0);
}

bool rasterizer_widget_set_texture_direct(
	short stage,
	bitmap_data *bitmap,
	long texture_flags)
{
	bool texture_missing= false;

	if (texture_cache_bitmap_precache(bitmap, 0.0f))
	{
		rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
	}
	else
	{
		texture_missing= true;
	}

	if (!texture_missing)
	{
		rasterizer_widget_set_texture_stage(stage, texture_flags);
	}

	return texture_missing;
}

void rasterizer_widget_set_texture_border_color(
	short stage,
	unsigned long color)
{
	rasterizer_submit_texture_stage_state(stage, D3DTSS_BORDERCOLOR, color);
}

void rasterizer_widget_set_color(
	real_argb_color const *color)
{
	bool success= true;

	match_assert(THIS_FILE, 407, global_d3d_device);
	match_assert(THIS_FILE, 408, color);

	D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color->red, color->green, color->blue, color->alpha), 408);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_tint_factor failed");
	}
}

void rasterizer_widget_set_tint_factor(
	real tint_factor)
{
	bool success= true;

	match_assert(THIS_FILE, 425, global_d3d_device);

	D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 8, tint_factor, 0.0f), 425);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_tint_factor failed");
	}
}

void rasterizer_widget_set_zbuffer_enable(
	bool zbuffer_enable)
{
	bool success= true;

	match_assert(THIS_FILE, 441, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_ZENABLE, zbuffer_enable ? D3DZB_USEW : D3DZB_FALSE);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_zbuffer_read failed");
	}
}

void rasterizer_widget_set_alpha_test(
	long alpha_test_type,
	real alpha_reference)
{
	match_assert(THIS_FILE, 457, alpha_test_type>=0 && alpha_test_type<k_rasterizer_widget_alpha_test_count);

	if (alpha_test_type == _rasterizer_widget_alpha_test_none)
	{
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	}
	else
	{
		long alpha_reference_value= real_to_long_round(alpha_reference * 255.0f);

		alpha_reference_value= PIN(alpha_reference_value, 0, 255);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, alpha_reference_value);

		switch (alpha_test_type)
		{
		case _rasterizer_widget_alpha_test_less:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_LESS);
			break;
		case _rasterizer_widget_alpha_test_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_EQUAL);
			break;
		case _rasterizer_widget_alpha_test_less_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_LESSEQUAL);
			break;
		case _rasterizer_widget_alpha_test_greater:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
			break;
		case _rasterizer_widget_alpha_test_not_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_NOTEQUAL);
			break;
		case _rasterizer_widget_alpha_test_greater_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
			break;
		default:
			match_unreachable(THIS_FILE, 498);
		}
	}
}

void rasterizer_widget_set_sample_alpha(
	long sample_alpha_type)
{
	unsigned long sample_alpha= 0;

	switch (sample_alpha_type)
	{
	case _rasterizer_widget_sample_alpha_none:
		break;
	case _rasterizer_widget_sample_alpha_to_coverage:
		sample_alpha|= D3DSAMPLEALPHA_TOCOVERAGE;
		break;
	case _rasterizer_widget_sample_alpha_to_coverage_and_one:
		sample_alpha|= D3DSAMPLEALPHA_TOCOVERAGE;
		sample_alpha|= D3DSAMPLEALPHA_TOONE;
		break;
	default:
		match_unreachable(THIS_FILE, 525);
	}

	rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, sample_alpha);
}

void rasterizer_widget_set_stipple(
	real stipple_value)
{
	rasterizer_submit_stipple(stipple_value);
}

void rasterizer_widget_draw_sprite3d(
	real_point3d const *point,
	real radius,
	real scale,
	unsigned long color)
{
	bool success= true;
	real_vector4d center;
	real_vector2d axes;

	match_assert(THIS_FILE, 622, point);
	match_assert(THIS_FILE, 623, global_d3d_device);

	if (radius > 0.0f && rasterizer_widget_project_billboard(point, radius, &center, &axes))
	{
		rasterizer_synchronize_textures();

		D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN), 626);
		D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color), 627);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0), 628);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - (scale)*axes.i, center.j - (scale)*axes.j, center.k, center.l), 629);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0), 630);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + (scale)*axes.i, center.j - (scale)*axes.j, center.k, center.l), 631);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1), 632);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + (scale)*axes.i, center.j + (scale)*axes.j, center.k, center.l), 633);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1), 634);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - (scale)*axes.i, center.j + (scale)*axes.j, center.k, center.l), 635);
		D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 636);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite3d failed");
	}
}

void rasterizer_widget_draw_sprite3d_rotated(
	real_point3d const *point,
	real radius_x,
	real radius_y,
	real cos_theta,
	real sin_theta,
	unsigned long color)
{
	bool success= true;
	real_vector4d center;
	real_vector2d scale;

	match_assert(THIS_FILE, 662, point);
	match_assert(THIS_FILE, 663, global_d3d_device);

	if (radius_x > 0.0f && radius_y > 0.0f && rasterizer_widget_project_billboard(point, 1.0f, &center, &scale))
	{
		match_assert(THIS_FILE, 667, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

		rasterizer_synchronize_textures();

		D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN), 668);
		D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color), 669);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0), 670);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + (radius_x*cos_theta - radius_y*sin_theta)*scale.i, center.j - (radius_x*sin_theta + radius_y*cos_theta)*scale.j, center.k, center.l), 671);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1), 672);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + (radius_x*cos_theta + radius_y*sin_theta)*scale.i, center.j - (radius_x*sin_theta - radius_y*cos_theta)*scale.j, center.k, center.l), 673);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1), 674);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - (radius_x*cos_theta - radius_y*sin_theta)*scale.i, center.j + (radius_x*sin_theta + radius_y*cos_theta)*scale.j, center.k, center.l), 675);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0), 676);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - (radius_x*cos_theta + radius_y*sin_theta)*scale.i, center.j + (radius_x*sin_theta - radius_y*cos_theta)*scale.j, center.k, center.l), 677);
		D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 678);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite3d failed");
	}
}

void rasterizer_widget_draw_sprite3d_rotated2(
	real_point3d const *point,
	real depth,
	real radius_x,
	real radius_y,
	real cos_theta,
	real sin_theta,
	unsigned long color)
{
	bool success= true;
	real_vector4d center;
	real_vector2d scale;

	match_assert(THIS_FILE, 707, point);
	match_assert(THIS_FILE, 708, global_d3d_device);

	if (radius_x > 0.0f && radius_y > 0.0f && rasterizer_widget_project_billboard(point, 1.0f, &center, &scale))
	{
		center.k= rasterizer_distance_to_z_value(depth, _rasterizer_z_value_z_buffer);
		center.l= rasterizer_distance_to_z_value(depth, _rasterizer_z_value_w_buffer);

		match_assert(THIS_FILE, 715, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

		rasterizer_synchronize_textures();

		D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN), 716);
		D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 5, color), 717);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 2, 1, 0), 718);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 1, center.i + (radius_x*cos_theta - radius_y*sin_theta)*scale.i, center.j - (radius_x*sin_theta + radius_y*cos_theta)*scale.j), 719);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + (radius_x*cos_theta - radius_y*sin_theta)*scale.i, center.j - (radius_x*sin_theta + radius_y*cos_theta)*scale.j, center.k, center.l), 720);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 2, 1, 1), 721);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 1, center.i + (radius_x*cos_theta + radius_y*sin_theta)*scale.i, center.j - (radius_x*sin_theta - radius_y*cos_theta)*scale.j), 722);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + (radius_x*cos_theta + radius_y*sin_theta)*scale.i, center.j - (radius_x*sin_theta - radius_y*cos_theta)*scale.j, center.k, center.l), 723);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 2, 0, 1), 724);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 1, center.i - (radius_x*cos_theta - radius_y*sin_theta)*scale.i, center.j + (radius_x*sin_theta + radius_y*cos_theta)*scale.j), 725);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - (radius_x*cos_theta - radius_y*sin_theta)*scale.i, center.j + (radius_x*sin_theta + radius_y*cos_theta)*scale.j, center.k, center.l), 726);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 2, 0, 0), 727);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 1, center.i - (radius_x*cos_theta + radius_y*sin_theta)*scale.i, center.j + (radius_x*sin_theta - radius_y*cos_theta)*scale.j), 728);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - (radius_x*cos_theta + radius_y*sin_theta)*scale.i, center.j + (radius_x*sin_theta - radius_y*cos_theta)*scale.j, center.k, center.l), 729);
		D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 730);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite3d failed");
	}
}

void rasterizer_widget_draw_triangle(
	real_point3d const *points,
	real_vector2d const *texcoords,
	real_vector2d const *secondary_texcoords,
	unsigned long const *colors)
{
	bool success= true;
	long vertex_index;

	match_assert(THIS_FILE, 752, points);
	match_assert(THIS_FILE, 753, texcoords);
	match_assert(THIS_FILE, 754, global_d3d_device);

	rasterizer_synchronize_textures();

	D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLELIST), 755);
	for (vertex_index= 0; vertex_index < 3; vertex_index++)
	{
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 1, texcoords[vertex_index].i, texcoords[vertex_index].j), 760);
		if (secondary_texcoords)
		{
			D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 2, secondary_texcoords[vertex_index].i, secondary_texcoords[vertex_index].j), 761);
		}
		if (colors)
		{
			D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 3, colors[vertex_index]), 762);
		}
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, points[vertex_index].x, points[vertex_index].y, points[vertex_index].z, 1.0f), 764);
	}
	D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 766);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_triangle failed");
	}
}

void rasterizer_widget_draw_quad(
	real_point3d const *points,
	real_vector2d const *texcoords,
	real_vector2d const *secondary_texcoords,
	unsigned long const *colors)
{
	bool success= true;
	long vertex_index;

	match_assert(THIS_FILE, 786, points);
	match_assert(THIS_FILE, 787, texcoords);
	match_assert(THIS_FILE, 788, global_d3d_device);

	rasterizer_synchronize_textures();

	D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST), 790);
	for (vertex_index= 0; vertex_index < 4; vertex_index++)
	{
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 1, texcoords[vertex_index].i, texcoords[vertex_index].j), 795);
		if (secondary_texcoords)
		{
			D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 2, secondary_texcoords[vertex_index].i, secondary_texcoords[vertex_index].j), 796);
		}
		if (colors)
		{
			D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 3, colors[vertex_index]), 797);
		}
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, points[vertex_index].x, points[vertex_index].y, points[vertex_index].z, 1.0f), 799);
	}
	D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 801);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_quad failed");
	}
}

void rasterizer_widget_end(void)
{
	rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, 0);
}

long rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	long index)
{
	long occlusion_pixels;

	match_vassert(THIS_FILE, 826, false, "BAD PROGRAMMER!!");
	occlusion_pixels= 0;

	return occlusion_pixels;
}

long rasterizer_widget_get_occlusion_test_result(
	long index)
{
	long occlusion_test_result;

	match_vassert(THIS_FILE, 897, false, "BAD PROGRAMMER!!");
	occlusion_test_result= 0;

	return occlusion_test_result;
}

bool rasterizer_widget_project_billboard(
	real_point3d const *point,
	real radius,
	real_vector4d *projected_center,
	real_vector2d *projected_axes)
{
	bool result= false;

	if (radius > 0.0f)
	{
		real dx;
		real z;
		real x;
		real y;
		real dy;
		real w;
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

		{
			real_point3d p_view;

			matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, point, &p_view);
			x= global_window_parameters.projection.projection_matrix[0][0] * p_view.x + global_window_parameters.projection.projection_matrix[1][0] * p_view.y + global_window_parameters.projection.projection_matrix[2][0] * p_view.z + global_window_parameters.projection.projection_matrix[3][0];
			y= global_window_parameters.projection.projection_matrix[0][1] * p_view.x + global_window_parameters.projection.projection_matrix[1][1] * p_view.y + global_window_parameters.projection.projection_matrix[2][1] * p_view.z + global_window_parameters.projection.projection_matrix[3][1];
			z= global_window_parameters.projection.projection_matrix[0][2] * p_view.x + global_window_parameters.projection.projection_matrix[1][2] * p_view.y + global_window_parameters.projection.projection_matrix[2][2] * p_view.z + global_window_parameters.projection.projection_matrix[3][2];
			w= global_window_parameters.projection.projection_matrix[0][3] * p_view.x + global_window_parameters.projection.projection_matrix[1][3] * p_view.y + global_window_parameters.projection.projection_matrix[2][3] * p_view.z + global_window_parameters.projection.projection_matrix[3][3];

			dx= global_window_parameters.projection.projection_matrix[0][0] * radius;
			dy= global_window_parameters.projection.projection_matrix[1][1] * radius;
		}

		if (z > 0.0f)
		{
			real one_over_w= 1.0f / w;

			projected_center->i= ((x * one_over_w + 1.0f) * viewport_width + global_window_parameters.camera.viewport_bounds.x0 * 2.0f - 1.0f) * 0.5f;
			projected_center->j= ((1.0f - y * one_over_w) * viewport_height + global_window_parameters.camera.viewport_bounds.y0 * 2.0f - 1.0f) * 0.5f;
			projected_center->k= 16777215.0f * MIN(1.0f, z * one_over_w);
			projected_center->l= 16777215.0f * w / global_window_parameters.camera.z_far;
			projected_axes->i= 0.5f * dx * one_over_w * viewport_width;
			projected_axes->j= 0.5f * dy * one_over_w * viewport_height;
			result= true;
		}
	}

	return result;
}

static void widget_node_draw(byte *data)
{
	s_widget_node_data *node_data= (s_widget_node_data *)data;

	rasterizer_shader_submit_initialize();
	node_data->render_proc(node_data->object_index, node_data->widget_index);
}

#else

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

/* ---------- code */

void rasterizer_widget_submit(
	long object_index,
	long widget_index,
	real_point3d const *centroid,
	void (*render_proc)(long, long),
	char const *name)
{
}

bool rasterizer_widget_project_billboard(
	real_point3d const *point,
	real radius,
	real_vector4d *projected_center,
	real_vector2d *projected_axes)
{
	return false;
}

void rasterizer_widget_begin(
	long type,
	long blend_mode,
	word flags)
{
}

bool rasterizer_widget_set_texture(
	short stage,
	long bitmap_group_index,
	short bitmap_index,
	long texture_flags)
{
	return false;
}

bool rasterizer_widget_set_texture_direct(
	short stage,
	bitmap_data *bitmap,
	long texture_flags)
{
	return false;
}

void rasterizer_widget_set_texture_border_color(
	short stage,
	unsigned long color)
{
}

void rasterizer_widget_set_color(
	real_argb_color const *color)
{
}

void rasterizer_widget_set_tint_factor(
	real tint_factor)
{
}

void rasterizer_widget_set_zbuffer_enable(
	bool zbuffer_enable)
{
}

void rasterizer_widget_set_alpha_test(
	long alpha_test_type,
	real alpha_reference)
{
}

void rasterizer_widget_set_sample_alpha(
	long sample_alpha_type)
{
}

void rasterizer_widget_set_stipple(
	real stipple_value)
{
}

void rasterizer_widget_draw_sprite3d(
	real_point3d const *point,
	real radius,
	real scale,
	unsigned long color)
{
}

void rasterizer_widget_draw_sprite3d_rotated(
	real_point3d const *point,
	real radius_x,
	real radius_y,
	real cos_theta,
	real sin_theta,
	unsigned long color)
{
}

void rasterizer_widget_draw_sprite3d_rotated2(
	real_point3d const *point,
	real depth,
	real radius_x,
	real radius_y,
	real cos_theta,
	real sin_theta,
	unsigned long color)
{
}

void rasterizer_widget_draw_triangle(
	real_point3d const *points,
	real_vector2d const *texcoords,
	real_vector2d const *secondary_texcoords,
	unsigned long const *colors)
{
}

void rasterizer_widget_draw_quad(
	real_point3d const *points,
	real_vector2d const *texcoords,
	real_vector2d const *secondary_texcoords,
	unsigned long const *colors)
{
}

void rasterizer_widget_end(void)
{
}

long rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	long index)
{
	return 0;
}

long rasterizer_widget_get_occlusion_test_result(
	long index)
{
	return 0;
}

/* May 2003 has the following two here. */

void _rasterizer_lens_flares_submit_occlusion_tests(void)
{
}

void _rasterizer_lens_flares_draw(void)
{
}

#endif // _XBOX
