/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_autoexposure.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"

#include <xtl.h>

/* ---------- constants */

enum
{
	k_autoexposure_downsample_width = 64,
	k_autoexposure_downsample_height = 48,
	k_autoexposure_gamma_lut_size = 64,
	k_autoexposure_gamma_lut_step = k_autoexposure_histogram_bucket_count / k_autoexposure_gamma_lut_size,
	k_autoexposure_reference_count = 3,
	k_autoexposure_view_count = 2
};

enum e_autoexposure_mode
{
	_autoexposure_mode_none = 0,
	_autoexposure_mode_gamma_ramp,
	_autoexposure_mode_remap,
	_autoexposure_mode_measure,
	k_autoexposure_mode_count
};

enum
{
	_screen_vertex_position_register = 0,
	_screen_vertex_texcoord_register,
	_screen_vertex_color_register = 5
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_autoexposure.cpp"

/* ---------- prototypes */

void __cdecl downsample_complete_callback(unsigned long context);
unsigned long swizzle_address(word x, word y);

static bool rasterizer_autoexposure_setup(void *data);
static bool rasterizer_autoexposure_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_autoexposure_remap_setup(void *data);
static bool rasterizer_autoexposure_remap_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- globals */

static D3DGAMMARAMP autoexposure_gamma_ramps[k_autoexposure_view_count];

long g_scanlines_missed;

/* ---------- code */

c_rasterizer_autoexposure_settings::c_rasterizer_autoexposure_settings(
	void)
{
	m_controller= NULL;
	m_view_index= 0;
	reset_to_default_state();
}

void c_rasterizer_autoexposure_settings::set_controller(
	c_rasterizer_autoexposure_controller *controller)
{
	m_controller= controller;
}

c_rasterizer_autoexposure_controller *c_rasterizer_autoexposure_settings::get_controller(
	void) const
{
	return m_controller;
}

void c_rasterizer_autoexposure_settings::reset_to_default_state(
	void)
{
	m_black_reference= 0.0f;
	m_white_reference= 0.75f;
	m_grey_reference= 0.4f;
	m_smoothed_black_reference= 0.0f;
	m_smoothed_white_reference= 0.75f;
	m_smoothed_grey_reference= 0.4f;
	m_frame_count= 0;
}

void c_rasterizer_autoexposure_settings::set_control_values(
	real black_reference,
	real white_reference,
	real grey_reference)
{
	m_black_reference= black_reference;
	m_white_reference= white_reference;
	m_grey_reference= grey_reference;
	smooth_gamma_curve_control_values();
}

void c_rasterizer_autoexposure_settings::smooth_gamma_curve_control_values(
	void)
{
	if (m_smoothed_black_reference > m_black_reference)
	{
		m_smoothed_black_reference= (1.0f - rasterizer_debug_options.dynamic_gamma_dark_adjust_dt) * m_smoothed_black_reference + m_black_reference * rasterizer_debug_options.dynamic_gamma_dark_adjust_dt;
	}
	else
	{
		m_smoothed_black_reference= (1.0f - rasterizer_debug_options.dynamic_gamma_light_adjust_dt) * m_smoothed_black_reference + m_black_reference * rasterizer_debug_options.dynamic_gamma_light_adjust_dt;
	}

	if (m_smoothed_white_reference > m_white_reference)
	{
		m_smoothed_white_reference= (1.0f - rasterizer_debug_options.dynamic_gamma_dark_adjust_dt) * m_smoothed_white_reference + m_white_reference * rasterizer_debug_options.dynamic_gamma_dark_adjust_dt;
	}
	else
	{
		m_smoothed_white_reference= (1.0f - rasterizer_debug_options.dynamic_gamma_light_adjust_dt) * m_smoothed_white_reference + m_white_reference * rasterizer_debug_options.dynamic_gamma_light_adjust_dt;
	}

	m_smoothed_grey_reference= (1.0f - rasterizer_debug_options.dynamic_gamma_contrast_adjust_dt) * m_smoothed_grey_reference + m_grey_reference * rasterizer_debug_options.dynamic_gamma_contrast_adjust_dt;

	m_smoothed_black_reference= PIN(m_smoothed_black_reference, 0.0f, rasterizer_debug_options.dynamic_gamma_light_clamp);
	m_smoothed_white_reference= PIN(m_smoothed_white_reference, rasterizer_debug_options.dynamic_gamma_dark_clamp, 1.0f);
	m_smoothed_grey_reference= PIN(m_smoothed_grey_reference, m_smoothed_black_reference, m_smoothed_white_reference);
}

void c_rasterizer_autoexposure_controller::update(
	short mode,
	c_rasterizer_autoexposure_settings *settings)
{
	settings->set_controller(this);

	switch (mode)
	{
	case _autoexposure_mode_gamma_ramp:
	case _autoexposure_mode_remap:
	case _autoexposure_mode_measure:
		if (settings->get_okay_to_update())
		{
			downsample_framebuffer();
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			D3DDevice::InsertCallback(D3DCALLBACK_WRITE, downsample_complete_callback, (DWORD)settings);
		}
		break;
	default:
		settings->reset_to_default_state();
	}

	if (mode == _autoexposure_mode_remap || settings->get_okay_to_update())
	{
		apply_gamma_curve(mode, *settings);
	}

	settings->signal_frame_complete();
}

void c_rasterizer_autoexposure_controller::render_histogram(
	real x0,
	real y0,
	real x1,
	real y1,
	c_rasterizer_autoexposure_settings const &settings)
{
	x0= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x0) + (real)global_window_parameters.camera.viewport_bounds.x1 * x0;
	x1= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x1) + (real)global_window_parameters.camera.viewport_bounds.x1 * x1;
	y0= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y0) + (real)global_window_parameters.camera.viewport_bounds.y1 * y0;
	y1= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y1) + (real)global_window_parameters.camera.viewport_bounds.y1 * y1;

	real z= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_z_buffer);
	real w= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_w_buffer);
	real dx= x1 - x0;
	real dy= y1 - y0;

	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	D3DDevice::SetVertexData4f(_screen_vertex_color_register, 0.0f, 0.0f, 0.0f, 0.0f);
	D3DDevice::Begin(D3DPT_QUADLIST);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y0, z, w);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y0, z, w);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y1, z, w);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y1, z, w);
	D3DDevice::End();

	D3DDevice::SetVertexData4f(_screen_vertex_color_register, 1.0f, 1.0f, 1.0f, 1.0f);
	D3DDevice::Begin(D3DPT_TRIANGLELIST);
	for (long reference_index= 0; reference_index < k_autoexposure_reference_count; reference_index++)
	{
		real reference;

		switch (reference_index)
		{
		case 0:
			reference= settings.get_black_reference();
			break;
		case 1:
			reference= settings.get_white_reference();
			break;
		case 2:
			reference= settings.get_grey_reference();
			break;
		}

		D3DDevice::SetVertexData4f(_screen_vertex_position_register, (0.9f * reference + 0.05f) * dx + x0, y1 - dy * 0.05f, z, w);
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, (0.9f * reference + 0.05f + 0.05f) * dx + x0, y1, z, w);
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, (0.9f * reference + 0.05f - 0.05f) * dx + x0, y1, z, w);
	}
	D3DDevice::End();

	real largest= 0.0f;
	real scale= 1.0f;

	for (long bucket_index= 0; bucket_index < k_autoexposure_histogram_bucket_count; bucket_index++)
	{
		largest= MAX(m_histogram[bucket_index], largest);
	}
	if (largest > 0.0f)
	{
		scale= 1.0f / largest;
	}

	D3DDevice::SetVertexData4f(_screen_vertex_color_register, 1.0f, 0.0f, 0.0f, 0.0f);
	D3DDevice::Begin(D3DPT_LINELIST);
	for (long bucket_index= 0; bucket_index < k_autoexposure_histogram_bucket_count; bucket_index++)
	{
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, ((real)bucket_index * 0.9f / 255.0f + 0.05f) * dx + x0, y1 - dy * 0.05f, z, w);
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, ((real)bucket_index * 0.9f / 255.0f + 0.05f) * dx + x0, y1 - (0.9f * m_histogram[bucket_index] * scale + 0.05f) * dy, z, w);
	}
	D3DDevice::End();
}

void c_rasterizer_autoexposure_controller::render_gamma_curve(
	real x0,
	real y0,
	real x1,
	real y1)
{
	x0= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x0) + (real)global_window_parameters.camera.viewport_bounds.x1 * x0;
	x1= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x1) + (real)global_window_parameters.camera.viewport_bounds.x1 * x1;
	y0= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y0) + (real)global_window_parameters.camera.viewport_bounds.y1 * y0;
	y1= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y1) + (real)global_window_parameters.camera.viewport_bounds.y1 * y1;

	real z= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_z_buffer);
	real w= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_w_buffer);
	real dx= x1 - x0;
	real dy= y1 - y0;
	D3DGAMMARAMP gamma_ramp;

	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	D3DDevice::SetVertexData4f(_screen_vertex_color_register, 0.0f, 0.0f, 0.0f, 0.0f);
	D3DDevice::Begin(D3DPT_QUADLIST);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y0, z, w);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y0, z, w);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y1, z, w);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y1, z, w);
	D3DDevice::End();

	D3DDevice::SetVertexData4f(_screen_vertex_color_register, 1.0f, 1.0f, 1.0f, 1.0f);
	D3DDevice::GetGammaRamp(&gamma_ramp);

	dx*= 1.0f / 255.0f;
	dy*= 1.0f / 255.0f;

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED);
	D3DDevice::Begin(D3DPT_LINESTRIP);
	for (long red_index= 0; red_index < k_autoexposure_histogram_bucket_count; red_index++)
	{
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, (real)red_index * dx + x0, y1 - (real)gamma_ramp.red[red_index] * dy, z, w);
	}
	D3DDevice::End();

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_GREEN);
	D3DDevice::Begin(D3DPT_LINESTRIP);
	for (long green_index= 0; green_index < k_autoexposure_histogram_bucket_count; green_index++)
	{
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, (real)green_index * dx + x0, y1 - (real)gamma_ramp.green[green_index] * dy, z, w);
	}
	D3DDevice::End();

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_BLUE);
	D3DDevice::Begin(D3DPT_LINESTRIP);
	for (long blue_index= 0; blue_index < k_autoexposure_histogram_bucket_count; blue_index++)
	{
		D3DDevice::SetVertexData4f(_screen_vertex_position_register, (real)blue_index * dx + x0, y1 - (real)gamma_ramp.blue[blue_index] * dy, z, w);
	}
	D3DDevice::End();

	D3DDevice::SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
}

void c_rasterizer_autoexposure_controller::render_downsample_buffer(
	real x0,
	real y0,
	real x1,
	real y1)
{
	x0= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x0) + (real)global_window_parameters.camera.viewport_bounds.x1 * x0;
	x1= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x1) + (real)global_window_parameters.camera.viewport_bounds.x1 * x1;
	y0= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y0) + (real)global_window_parameters.camera.viewport_bounds.y1 * y0;
	y1= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y1) + (real)global_window_parameters.camera.viewport_bounds.y1 * y1;

	real z= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_z_buffer);
	real w= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_w_buffer);

	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	D3DDevice::SetTexture(0, (D3DBaseTexture *)rasterizer_target_get_d3d_texture(_rasterizer_target_dynamic_gamma));
	D3DDevice::Begin(D3DPT_QUADLIST);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, 0.0f, 0.0f);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y0, z, w);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, (real)k_autoexposure_downsample_width, 0.0f);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y0, z, w);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, (real)k_autoexposure_downsample_width, (real)k_autoexposure_downsample_height);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y1, z, w);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, 0.0f, (real)k_autoexposure_downsample_height);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y1, z, w);
	D3DDevice::End();
}

void c_rasterizer_autoexposure_controller::render_gamma_lut(
	real x0,
	real y0,
	real x1,
	real y1)
{
	x0= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x0) + (real)global_window_parameters.camera.viewport_bounds.x1 * x0;
	x1= (real)global_window_parameters.camera.viewport_bounds.x0 * (1.0f - x1) + (real)global_window_parameters.camera.viewport_bounds.x1 * x1;
	y0= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y0) + (real)global_window_parameters.camera.viewport_bounds.y1 * y0;
	y1= (real)global_window_parameters.camera.viewport_bounds.y0 * (1.0f - y1) + (real)global_window_parameters.camera.viewport_bounds.y1 * y1;

	real z= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_z_buffer);
	real w= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_w_buffer);

	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	D3DDevice::SetTexture(0, (D3DBaseTexture *)rasterizer_target_get_d3d_texture(_rasterizer_target_autoexposure_gamma_lut));
	D3DDevice::Begin(D3DPT_QUADLIST);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, 0.0f, 0.0f);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y0, z, w);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, 1.0f, 0.0f);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y0, z, w);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, 1.0f, 1.0f);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x1, y1, z, w);
	D3DDevice::SetVertexData2f(_screen_vertex_texcoord_register, 0.0f, 1.0f);
	D3DDevice::SetVertexData4f(_screen_vertex_position_register, x0, y1, z, w);
	D3DDevice::End();
}

void __cdecl downsample_complete_callback(
	unsigned long context)
{
	c_rasterizer_autoexposure_settings *settings= (c_rasterizer_autoexposure_settings *)context;

	match_assert(THIS_FILE, 531, settings!=NULL);

	c_rasterizer_autoexposure_controller *controller= settings->get_controller();

	match_assert(THIS_FILE, 534, controller!=NULL);

	XSaveFloatingPointStateForDpc();

	D3DTexture *texture= (D3DTexture *)rasterizer_target_get_d3d_texture(_rasterizer_target_dynamic_gamma);
	D3DLOCKED_RECT lock;

	texture->LockRect(0, &lock, NULL, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE);

	unsigned long const *pixels= (unsigned long const *)lock.pBits;

	controller->update_histogram(pixels, lock.Pitch / sizeof(unsigned long));
	controller->normalize_histogram();
	controller->calculate_gamma_curve_control_values(settings);

	XRestoreFloatingPointStateForDpc();
}

void c_rasterizer_autoexposure_controller::downsample_framebuffer(
	void)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds,
		(real)global_window_parameters.camera.viewport_bounds.x0,
		(real)global_window_parameters.camera.viewport_bounds.x1,
		(real)global_window_parameters.camera.viewport_bounds.y0,
		(real)global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_set_target(_rasterizer_target_dynamic_gamma, 0, true);
	rasterizer_set_target_as_texture(0, (short)global_rasterizer_state.rasterizer_target, 0);
	rasterizer_fullscreen_quad_draw(&bounds, rasterizer_autoexposure_setup, rasterizer_autoexposure_get_register, NULL, NULL);
}

static bool rasterizer_autoexposure_setup(
	void *data)
{
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0);
	pixel_shader.definition.PSConstant0[0]= D3DCOLOR_ARGB(255, 76, 150, 28);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_autoexposure_get_register(
	long register_index,
	real_rectangle2d const *bounds,
	real_point2d const *location,
	real_vector4d *output,
	void *data)
{
	switch (register_index)
	{
	case _screen_vertex_position_register:
		output->i= location->x * (real)k_autoexposure_downsample_width;
		output->j= location->y * (real)k_autoexposure_downsample_height;
		output->k= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_z_buffer);
		output->l= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_w_buffer);
		break;
	case _screen_vertex_texcoord_register:
		output->i= (bounds->x1 - bounds->x0) * location->x + bounds->x0;
		output->j= (bounds->y1 - bounds->y0) * location->y + bounds->y0;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	default:
		return false;
	}

	return true;
}

void c_rasterizer_autoexposure_controller::update_histogram(
	unsigned long const *pixels,
	word pitch)
{
	csmemset(m_histogram, 0, sizeof(m_histogram));

	for (long y= 0; y < k_autoexposure_downsample_height; y++)
	{
		for (long x= 0; x < k_autoexposure_downsample_width; x++)
		{
			byte luminance= (byte)*pixels;

			pixels++;
			m_histogram[luminance]+= 1.0f;
		}
		pixels+= pitch - k_autoexposure_downsample_width;
	}
}

void c_rasterizer_autoexposure_controller::normalize_histogram(
	void)
{
	real total= 0.0f;

	for (long bucket_index= 0; bucket_index < k_autoexposure_histogram_bucket_count; bucket_index++)
	{
		total+= m_histogram[bucket_index];
	}

	if (total != 0.0f)
	{
		real scale= 1.0f / total;

		for (long bucket_index= 0; bucket_index < k_autoexposure_histogram_bucket_count; bucket_index++)
		{
			m_histogram[bucket_index]*= scale;
		}
	}
}

void c_rasterizer_autoexposure_controller::calculate_gamma_curve_control_values(
	c_rasterizer_autoexposure_settings *settings)
{
	real black;
	real white;
	real grey;
	real threshold= rasterizer_debug_options.dynamic_gamma_dark_threshold;
	real sum= 0.0f;

	for (long bucket_index= 0; bucket_index < k_autoexposure_histogram_bucket_count; bucket_index++)
	{
		sum+= m_histogram[bucket_index];
		if (sum >= threshold)
		{
			black= (real)bucket_index / 255.0f;
			break;
		}
	}

	threshold= rasterizer_debug_options.dynamic_gamma_light_threshold;
	sum= 0.0f;

	for (long bucket_index= k_autoexposure_histogram_bucket_count - 1; bucket_index >= 0; bucket_index--)
	{
		sum+= m_histogram[bucket_index];
		if (sum >= threshold)
		{
			white= (real)bucket_index / 255.0f;
			break;
		}
	}

	grey= 0.0f;
	for (long bucket_index= 0; bucket_index < k_autoexposure_histogram_bucket_count; bucket_index++)
	{
		grey+= (real)bucket_index * m_histogram[bucket_index];
	}
	grey/= 255.0f;

	settings->set_control_values(black, white, grey);
}

void c_rasterizer_autoexposure_controller::apply_gamma_curve(
	short mode,
	c_rasterizer_autoexposure_settings const &settings)
{
	D3DTexture *gamma_texture= (D3DTexture *)rasterizer_target_get_d3d_texture(_rasterizer_target_autoexposure_gamma_lut);
	byte gamma_table[k_autoexposure_histogram_bucket_count];
	D3DLOCKED_RECT rect;
	unsigned long *gamma_pixels;

	gamma_texture->Size= 0;
	gamma_texture->Format= D3DFORMAT_DMACHANNEL_A | D3DFORMAT_BORDERSOURCE_COLOR | (2 << D3DFORMAT_DIMENSION_SHIFT) | (D3DFMT_A8R8G8B8 << D3DFORMAT_FORMAT_SHIFT) | (1 << D3DFORMAT_MIPMAP_SHIFT) | (6 << D3DFORMAT_USIZE_SHIFT) | (6 << D3DFORMAT_VSIZE_SHIFT);

	long view_index= PIN(settings.get_view_index(), 0, k_autoexposure_view_count - 1);
	real black= settings.get_black_reference();
	real white= settings.get_white_reference();
	real grey= settings.get_grey_reference();
	real normalized_grey_reference= (grey - black) / (white - black);
	real power_value= 1.0f;

	if (mode != _autoexposure_mode_none)
	{
		power_value+= normalized_grey_reference * rasterizer_debug_options.dynamic_gamma_bias;
	}

	for (long index= 0; index < k_autoexposure_histogram_bucket_count; index++)
	{
		real input= (real)index / 255.0f;
		real output;

		if (black >= input)
		{
			output= 0.0f;
		}
		else if (input >= white)
		{
			output= 1.0f;
		}
		else
		{
			output= powf((input - black) / (white - black), power_value);
			output= PIN(output, 0.0f, 1.0f);
		}
		gamma_table[index]= (byte)(output * 255.0f + 0.5f);

		if (mode == _autoexposure_mode_gamma_ramp && render_globals.player_window_count == 1)
		{
			autoexposure_gamma_ramps[view_index].red[index]= autoexposure_gamma_ramps[view_index].green[index]= autoexposure_gamma_ramps[view_index].blue[index]= gamma_table[index];
		}
		else
		{
			autoexposure_gamma_ramps[view_index].blue[index]= (byte)index;
			autoexposure_gamma_ramps[view_index].green[index]= (byte)index;
			autoexposure_gamma_ramps[view_index].red[index]= (byte)index;
		}
	}

	if (mode == _autoexposure_mode_remap)
	{
		gamma_texture->LockRect(0, &rect, NULL, 0);
		gamma_pixels= (unsigned long *)rect.pBits;

		for (long y= 0; y < k_autoexposure_gamma_lut_size; y++)
		{
			byte red= gamma_table[y * k_autoexposure_gamma_lut_step];

			for (long x= 0; x < k_autoexposure_gamma_lut_size; x++)
			{
				byte green= gamma_table[x * k_autoexposure_gamma_lut_step];

				gamma_pixels[swizzle_address((word)x, (word)y)]= 0xff000000 | (red << 16) | (green << 8) | red;
			}
		}

		gamma_texture->UnlockRect(0);
	}

	if (mode == _autoexposure_mode_gamma_ramp)
	{
		/* The gamma ramp is built above but no longer handed to the device. */
	}

	if (mode == _autoexposure_mode_remap)
	{
		remap_frame_with_gamma_lut();
	}
}

inline unsigned long swizzle_address(
	word x,
	word y)
{
	static byte const swizzle_table[16]=
	{
		0x00, 0x01, 0x04, 0x05, 0x10, 0x11, 0x14, 0x15,
		0x40, 0x41, 0x44, 0x45, 0x50, 0x51, 0x54, 0x55
	};
	unsigned long swizzled_x= swizzle_table[x & 0xf] | (swizzle_table[(x >> 4) & 0xf] << 8) | (swizzle_table[(x >> 8) & 0xf] << 16) | (swizzle_table[(x >> 12) & 0xf] << 24);
	unsigned long swizzled_y= swizzle_table[y & 0xf] | (swizzle_table[(y >> 4) & 0xf] << 8) | (swizzle_table[(y >> 8) & 0xf] << 16) | (swizzle_table[(y >> 12) & 0xf] << 24);

	return (swizzled_y << 1) | swizzled_x;
}

void c_rasterizer_autoexposure_controller::remap_frame_with_gamma_lut(
	void)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds,
		(real)global_window_parameters.camera.viewport_bounds.x0,
		(real)global_window_parameters.camera.viewport_bounds.x1,
		(real)global_window_parameters.camera.viewport_bounds.y0,
		(real)global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_fullscreen_quad_draw(&bounds, rasterizer_autoexposure_remap_setup, rasterizer_autoexposure_remap_get_register, NULL, (void *)0);
	rasterizer_fullscreen_quad_draw(&bounds, rasterizer_autoexposure_remap_setup, rasterizer_autoexposure_remap_get_register, NULL, (void *)1);
}

static bool rasterizer_autoexposure_remap_setup(
	void *data)
{
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

	if (data == NULL)
	{
		rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);
		rasterizer_set_target_as_texture(0, (short)global_rasterizer_state.rasterizer_target, 0);
		rasterizer_set_target_as_texture(1, _rasterizer_target_autoexposure_gamma_lut, 0);
		rasterizer_set_target_as_texture(2, _rasterizer_target_autoexposure_gamma_lut, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DPNDNT_AR, PS_TEXTUREMODES_DPNDNT_GB, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= 0x00ff0000;
		pixel_shader.definition.PSConstant1[0]= 0x0000ff00;
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T2, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSConstant1[1]= 0x000000ff;
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_T2, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	}
	else
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_target_as_texture(0, _rasterizer_target_texture_accumulate, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	}
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_autoexposure_remap_get_register(
	long register_index,
	real_rectangle2d const *bounds,
	real_point2d const *location,
	real_vector4d *output,
	void *data)
{
	switch (register_index)
	{
	case _screen_vertex_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _screen_vertex_texcoord_register:
		output->i= (bounds->x1 - bounds->x0) * location->x + bounds->x0;
		output->j= (bounds->y1 - bounds->y0) * location->y + bounds->y0;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	default:
		return false;
	}

	return true;
}
