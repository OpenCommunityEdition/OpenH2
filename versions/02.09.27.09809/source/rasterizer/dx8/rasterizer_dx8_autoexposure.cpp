/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_autoexposure.h"

/* ---------- code */

c_rasterizer_autoexposure_settings::c_rasterizer_autoexposure_settings(
	void)
{
	m_controller= NULL;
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
	m_white_reference= 1.0f;
	m_grey_reference= 0.5f;
	m_smoothed_black_reference= 0.0f;
	m_smoothed_white_reference= 1.0f;
	m_smoothed_grey_reference= 0.5f;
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
}

void c_rasterizer_autoexposure_controller::update(
	short mode,
	c_rasterizer_autoexposure_settings *settings)
{
}

void c_rasterizer_autoexposure_controller::render_histogram(
	real x0,
	real y0,
	real x1,
	real y1,
	c_rasterizer_autoexposure_settings const &settings)
{
}

void c_rasterizer_autoexposure_controller::render_gamma_curve(
	real x0,
	real y0,
	real x1,
	real y1)
{
}

void c_rasterizer_autoexposure_controller::render_downsample_buffer(
	real x0,
	real y0,
	real x1,
	real y1)
{
}

void c_rasterizer_autoexposure_controller::render_gamma_lut(
	real x0,
	real y0,
	real x1,
	real y1)
{
}

void c_rasterizer_autoexposure_controller::downsample_framebuffer(
	void)
{
}

void c_rasterizer_autoexposure_controller::update_histogram(
	unsigned long const *pixels,
	word pitch)
{
}

void c_rasterizer_autoexposure_controller::normalize_histogram(
	void)
{
}

void c_rasterizer_autoexposure_controller::calculate_gamma_curve_control_values(
	c_rasterizer_autoexposure_settings *settings)
{
}

void c_rasterizer_autoexposure_controller::apply_gamma_curve(
	short mode,
	c_rasterizer_autoexposure_settings const &settings)
{
}

void c_rasterizer_autoexposure_controller::remap_frame_with_gamma_lut(
	void)
{
}
