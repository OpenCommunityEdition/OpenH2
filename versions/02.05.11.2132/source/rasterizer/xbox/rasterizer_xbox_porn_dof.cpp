/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"

#include <xtl.h>

/* ---------- constants */

enum
{
	k_filter_sample_count = 4
};

/* ---------- types */

/* the samples that a pass takes, one for each texture stage */
class c_filter_pass
{
public:
	void build_box_filter(void);
	void scale(real scale);

	struct s_sample
	{
		real weight;
		real x;
		real y;
	};

	s_sample samples[k_filter_sample_count];
};

struct s_filter_pass_parameters
{
	real alpha;
	c_filter_pass const *filter;
	real filter_scale_x;
	real filter_scale_y;
	long source;
	long destination;
	real source_scale;
	real destination_scale;
};

/* ---------- prototypes */

static void rasterizer_dof_supablur(real amount, long target, long temporary_target, long source_target, real threshold);
static void filter_copy(real alpha, long sample_count, c_filter_pass *filter, real filter_scale_x, real filter_scale_y, long source, long destination, real source_scale, real destination_scale);
static bool filter_copy_pass_setup(void *data);
static bool filter_copy_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool dof_fake_far_plane_setup(void *data);
static bool dof_fake_far_plane_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool dof_composite_pass_setup(void *data);
static bool dof_composite_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static void fixup_alpha(real z);
static bool fixup_alpha_pass_setup(void *data);
static bool fixup_alpha_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- public code */

void rasterizer_dof_blur_near_field(real amount, real z)
{
	rasterizer_set_target(_rasterizer_target_depth_of_field_near, 0, true);
	fixup_alpha(z);
	rasterizer_dof_supablur(amount, _rasterizer_target_depth_of_field_near, _rasterizer_target_diffuse_accumulate, _rasterizer_target_depth_of_field_near, 0.0f);
}

void rasterizer_dof_blur_far_field(real amount)
{
	rasterizer_dof_supablur(amount, _rasterizer_target_render_primary, _rasterizer_target_diffuse_accumulate, _rasterizer_target_render_primary, 0.0f);
}

void rasterizer_dof_bloom(real amount, real threshold, real intensity)
{
	rasterizer_dof_supablur(amount, _rasterizer_target_render_primary, _rasterizer_target_diffuse_accumulate, _rasterizer_target_bump_accumulate, threshold);
}

static void rasterizer_dof_supablur(real amount, long target, long temporary_target, long source_target, real threshold)
{
	if (true)
	{
		real const filter_growth_factor= square_root(2.0f);
		real const downscale= 0.5f;
		long const iteration_count= 2;
		c_filter_pass filter;
		long iteration_index;

		filter.build_box_filter();

		for (iteration_index= 0; iteration_index < iteration_count; iteration_index++)
		{
			real start_amount= (real)iteration_index / iteration_count;
			real end_amount= (real)(iteration_index + 1) / iteration_count;
			real read_scale= iteration_index != 0 ? downscale : 1.0f;
			real destination_scale= downscale;
			bool last_iteration= false;

			if (amount <= end_amount || iteration_index == iteration_count - 1)
			{
				last_iteration= true;
			}

			if (amount <= start_amount)
			{
				break;
			}

			long const subpass_count= 2;
			real blend= (amount - start_amount) / (end_amount - start_amount);
			long step_index;

			for (step_index= 0; step_index < subpass_count; step_index++)
			{
				long source= step_index > 0 ? temporary_target : last_iteration ? target : source_target;
				long destination= step_index > 0 ? last_iteration ? target : source_target : temporary_target;
				real source_scale= step_index > 0 ? destination_scale : read_scale;
				real output_scale= step_index > 0 && last_iteration ? 1.0f : destination_scale;

				filter_copy(1.0f, k_filter_sample_count, &filter, blend / downscale, blend / downscale, source, destination, source_scale, output_scale);
				filter.scale(filter_growth_factor);
			}
		}
	}
}

inline void c_filter_pass::build_box_filter(void)
{
	samples[0].weight= 0.25f;
	samples[0].x= -0.5f;
	samples[0].y= -0.5f;
	samples[1].weight= 0.25f;
	samples[1].x= 0.5f;
	samples[1].y= -0.5f;
	samples[2].weight= 0.25f;
	samples[2].x= -0.5f;
	samples[2].y= 0.5f;
	samples[3].weight= 0.25f;
	samples[3].x= 0.5f;
	samples[3].y= 0.5f;
}

inline void c_filter_pass::scale(real scale)
{
	for (long i= 0; i < NUMBEROF(samples); i++)
	{
		samples[i].x= scale * samples[i].x;
		samples[i].y= scale * samples[i].y;
	}
}

static void filter_copy(real alpha, long sample_count, c_filter_pass *filter, real filter_scale_x, real filter_scale_y, long source, long destination, real source_scale, real destination_scale)
{
	s_filter_pass_parameters parameters= { alpha, filter, filter_scale_x, filter_scale_y, source, destination, source_scale, destination_scale };
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, filter_copy_pass_setup, filter_copy_pass_get_register, NULL, &parameters);
}

static bool filter_copy_pass_setup(void *data)
{
	s_filter_pass_parameters const *parameters= (s_filter_pass_parameters const *)data;
	unsigned long alpha= real_alpha_to_pixel32(parameters->alpha) >> 24;

	if (true)
	{
		for (long stage= 0; stage < k_filter_sample_count; stage++)
		{
			rasterizer_set_target_as_texture((short)stage, (short)parameters->source, 0);
			rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
		}

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

		if (alpha == 255)
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, alpha << 24);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTALPHA);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
		rasterizer_set_target((short)parameters->destination, 0, true);
	}

	return true;
}

static bool filter_copy_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_filter_pass_parameters const *parameters= (s_filter_pass_parameters const *)data;

	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
			output->i= output->i * parameters->destination_scale;
			output->j= output->j * parameters->destination_scale;
			break;
		case 1:
		case 2:
		case 3:
		case 4:
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			output->i= (parameters->filter->samples[register_index - 1].x * parameters->filter_scale_x + output->i) * parameters->source_scale;
			output->j= (parameters->filter->samples[register_index - 1].y * parameters->filter_scale_y + output->j) * parameters->source_scale;
			break;
		default:
			return false;
	}

	return true;
}

void rasterizer_dof_prepare_fake_far_plane(real z)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, dof_fake_far_plane_setup, dof_fake_far_plane_get_register, NULL, &z);
}

void rasterizer_dof_begin_far_region(real z)
{
}

void rasterizer_dof_end_far_region(void)
{
}

void rasterizer_dof_begin_near_region(real z)
{
}

void rasterizer_dof_end_near_region(void)
{
}

void rasterizer_dof_restore(void)
{
}

static bool dof_fake_far_plane_setup(void *data)
{
	if (true)
	{
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerConstant0= 0;
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	}

	return true;
}

static bool dof_fake_far_plane_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	real z= *(real const *)data;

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

void rasterizer_dof_composite(void)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, dof_composite_pass_setup, dof_composite_pass_get_register, NULL, NULL);
}

static bool dof_composite_pass_setup(void *data)
{
	if (true)
	{
		rasterizer_set_target_as_texture(0, _rasterizer_target_depth_of_field_near, 0);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
		rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	}

	return true;
}

static bool dof_composite_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
			break;
		case 1:
		case 2:
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			break;
		default:
			return false;
	}

	return true;
}

static void fixup_alpha(real z)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, fixup_alpha_pass_setup, fixup_alpha_pass_get_register, NULL, &z);
}

static bool fixup_alpha_pass_setup(void *data)
{
	if (true)
	{
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_GREATER);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	}

	return true;
}

static bool fixup_alpha_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	real z= *(real const *)data;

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
