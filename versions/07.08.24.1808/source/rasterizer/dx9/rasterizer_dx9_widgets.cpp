/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_pixel_shader.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_widgets.cpp"

enum
{
	NUMBER_OF_WIDGET_SHADERS= 1
};

enum
{
	VSH_CONSTANTS__INVERSE_XFORM_START_INDEX= 174,
	VSH_CONSTANTS__INVERSE_XFORM_COUNT= 3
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

/* ---------- structures */

struct s_widget_vertex
{
	real_point3d position;
	real_point2d texcoord;
	pixel32 color;
};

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

/* ---------- globals */

/* the compiled pixel shaders, which are not here */
extern DWORD const *rasterizer_dx9_widgets[NUMBER_OF_WIDGET_SHADERS];

static IDirect3DPixelShader9 *local_pixel_shaders[NUMBER_OF_WIDGET_SHADERS];

/* ---------- code */

void rasterizer_widgets_initialize(void)
{
	HRESULT hr;

	for (long i= 0; i<NUMBER_OF_WIDGET_SHADERS; i++)
	{
		hr= global_d3d_device->CreatePixelShader(rasterizer_dx9_widgets[i], &local_pixel_shaders[i]);
		match_assert(THIS_FILE, 41, SUCCEEDED(hr));
	}
}

void rasterizer_widgets_dispose(void)
{
	for (long i= 0; i<NUMBER_OF_WIDGET_SHADERS; i++)
	{
		if (local_pixel_shaders[i])
		{
			local_pixel_shaders[i]->Release();
			local_pixel_shaders[i]= NULL;
		}
	}
}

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

		match_assert(THIS_FILE, 67, centroid);

		if (node)
		{
			s_widget_node_data *node_data= (s_widget_node_data *)node->render_func_data;
			real_vector3d forward;

			match_assert(THIS_FILE, 74, sizeof(s_widget_node_data)<=k_rasterizer_transparent_node_data_size);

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

	match_assert(THIS_FILE, 116, global_d3d_device);

	if (type == _rasterizer_widget_type_occlusion_test && rasterizer_debug_options.lens_flares_occlusion_debug)
	{
		SET_FLAG(flags, _rasterizer_widget_zbuffer_write_bit, true);
		SET_FLAG(flags, _rasterizer_widget_no_color_write_bit, false);
	}

	rasterizer_submit_renderstate(D3DRS_CULLMODE, TEST_FLAG(flags, _rasterizer_widget_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_no_color_write_bit) ? 0 : D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_bit) ? D3DZB_TRUE : D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_write_bit));
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_widget_set_tint_factor(1.0f);
	rasterizer_widget_set_color(global_real_argb_white);
	rasterizer_submit_stipple(1.0f);

	switch (type)
	{
	case _rasterizer_widget_type_sprite:
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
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

			rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT, true);
		}
		rasterizer_submit_stream_and_declaration_flush();
		break;
	case _rasterizer_widget_type_occlusion_test:
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
		rasterizer_submit_stream_and_declaration_flush();
		break;
	default:
		match_unreachable(THIS_FILE, 176);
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
		global_d3d_device->SetPixelShader(local_pixel_shaders[0]);
		break;
	default:
		match_unreachable(THIS_FILE, 319);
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

	match_assert(THIS_FILE, 375, global_d3d_device);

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
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
	}
	else
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	}

	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_point_sample_bit))
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
	}
	else
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	}

	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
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
	rasterizer_submit_sampler_state(stage, D3DSAMP_BORDERCOLOR, color);
}

void rasterizer_widget_set_color(
	real_argb_color const *color)
{
	bool success= true;

	match_assert(THIS_FILE, 430, global_d3d_device);
	match_assert(THIS_FILE, 431, color);


	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_tint_factor failed");
	}
}

void rasterizer_widget_set_tint_factor(
	real tint_factor)
{
	bool success= true;

	match_assert(THIS_FILE, 450, global_d3d_device);


	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_tint_factor failed");
	}
}

void rasterizer_widget_set_zbuffer_enable(
	bool zbuffer_enable)
{
	bool success= true;

	match_assert(THIS_FILE, 468, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_ZENABLE, zbuffer_enable ? D3DZB_TRUE : D3DZB_FALSE);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_zbuffer_read failed");
	}
}

void rasterizer_widget_set_alpha_test(
	long alpha_test_type,
	real alpha_reference)
{
	match_assert(THIS_FILE, 484, alpha_test_type>=0 && alpha_test_type<k_rasterizer_widget_alpha_test_count);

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
			match_unreachable(THIS_FILE, 525);
		}
	}
}

void rasterizer_widget_set_sample_alpha(
	long sample_alpha_type)
{
	switch (sample_alpha_type)
	{
	case _rasterizer_widget_sample_alpha_none:
		break;
	case _rasterizer_widget_sample_alpha_to_coverage:
		break;
	case _rasterizer_widget_sample_alpha_to_coverage_and_one:
		break;
	default:
		match_unreachable(THIS_FILE, 558);
	}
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

	match_assert(THIS_FILE, 658, point);
	match_assert(THIS_FILE, 659, global_d3d_device);

	if (radius > 0.0f && rasterizer_widget_project_billboard(point, radius, &center, &axes))
	{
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

	match_assert(THIS_FILE, 699, point);
	match_assert(THIS_FILE, 700, global_d3d_device);

	if (radius_x > 0.0f && radius_y > 0.0f && rasterizer_widget_project_billboard(point, 1.0f, &center, &scale))
	{
		match_assert(THIS_FILE, 704, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

		s_widget_vertex vertices[4];

		vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= color;
		vertices[0].texcoord.x= 1.0f;
		vertices[0].texcoord.y= 0.0f;
		vertices[0].position.x= center.i + (radius_x*cos_theta - radius_y*sin_theta)*scale.i;
		vertices[0].position.y= center.j - (radius_x*sin_theta + radius_y*cos_theta)*scale.j;
		vertices[0].position.z= center.k;
		vertices[3].texcoord.x= 1.0f;
		vertices[3].texcoord.y= 1.0f;
		vertices[3].position.x= center.i + (radius_x*cos_theta + radius_y*sin_theta)*scale.i;
		vertices[3].position.y= center.j - (radius_x*sin_theta - radius_y*cos_theta)*scale.j;
		vertices[3].position.z= center.k;
		vertices[2].texcoord.x= 0.0f;
		vertices[2].texcoord.y= 1.0f;
		vertices[2].position.x= center.i - (radius_x*cos_theta - radius_y*sin_theta)*scale.i;
		vertices[2].position.y= center.j + (radius_x*sin_theta + radius_y*cos_theta)*scale.j;
		vertices[2].position.z= center.k;
		vertices[1].texcoord.x= 0.0f;
		vertices[1].texcoord.y= 0.0f;
		vertices[1].position.x= center.i - (radius_x*cos_theta + radius_y*sin_theta)*scale.i;
		vertices[1].position.y= center.j + (radius_x*sin_theta - radius_y*cos_theta)*scale.j;
		vertices[1].position.z= center.k;
		rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(s_widget_vertex));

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

	match_assert(THIS_FILE, 794, point);
	match_assert(THIS_FILE, 795, global_d3d_device);

	if (radius_x > 0.0f && radius_y > 0.0f && rasterizer_widget_project_billboard(point, 1.0f, &center, &scale))
	{
		center.k= rasterizer_distance_to_z_value(depth, _rasterizer_z_value_z_buffer);
		center.l= rasterizer_distance_to_z_value(depth, _rasterizer_z_value_w_buffer);

		match_assert(THIS_FILE, 802, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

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

	match_assert(THIS_FILE, 842, points);
	match_assert(THIS_FILE, 843, texcoords);
	match_assert(THIS_FILE, 844, global_d3d_device);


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
	match_assert(THIS_FILE, 879, points);
	match_assert(THIS_FILE, 880, texcoords);
	match_assert(THIS_FILE, 881, global_d3d_device);
}

void rasterizer_widget_end(void)
{
}

long rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	long index)
{
	long occlusion_pixels;

	match_vassert(THIS_FILE, 920, false, "BAD PROGRAMMER!!");
	occlusion_pixels= 0;

	return occlusion_pixels;
}

long rasterizer_widget_get_occlusion_test_result(
	long index)
{
	long occlusion_test_result;

	match_vassert(THIS_FILE, 990, false, "BAD PROGRAMMER!!");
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
		real x;
		real y;
		real dx;
		real dy;
		real z;
		real w;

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
			projected_center->i= x / w;
			projected_center->j= y / w;
			projected_center->k= z / w;
			projected_center->l= 1.0f;
			projected_axes->i= dx / w;
			projected_axes->j= dy / w;
			result= true;
		}
	}

	return result;
}

static void widget_node_draw(byte *data)
{
	s_widget_node_data *node_data= (s_widget_node_data *)data;

	rasterizer_shader_submit_reset();
	node_data->render_proc(node_data->object_index, node_data->widget_index);
}
