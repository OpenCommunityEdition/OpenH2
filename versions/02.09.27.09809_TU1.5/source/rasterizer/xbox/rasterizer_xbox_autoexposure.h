#ifndef __RASTERIZER_XBOX_AUTOEXPOSURE_H__
#define __RASTERIZER_XBOX_AUTOEXPOSURE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_autoexposure_histogram_bucket_count = 256
};

/* ---------- forward declarations */

class c_rasterizer_autoexposure_controller;

/* ---------- classes */

class c_rasterizer_autoexposure_settings
{
public:
	c_rasterizer_autoexposure_settings();
	void set_controller(c_rasterizer_autoexposure_controller *controller);
	c_rasterizer_autoexposure_controller *get_controller() const;
	void reset_to_default_state();
	void set_control_values(real black_reference, real white_reference, real grey_reference);

	void set_view_index(long view_index)
	{
		m_view_index = view_index;
	}

	long get_view_index() const
	{
		return m_view_index;
	}

	real get_black_reference() const
	{
		return m_smoothed_black_reference;
	}

	real get_white_reference() const
	{
		return m_smoothed_white_reference;
	}

	real get_grey_reference() const
	{
		return m_smoothed_grey_reference;
	}

	bool get_okay_to_update() const
	{
		return (m_frame_count & 7) == 0;
	}

	void signal_frame_complete()
	{
		m_frame_count++;
	}

private:
	void smooth_gamma_curve_control_values();

	real m_black_reference;
	real m_white_reference;
	real m_grey_reference;
	real m_smoothed_black_reference;
	real m_smoothed_white_reference;
	real m_smoothed_grey_reference;
	c_rasterizer_autoexposure_controller *m_controller;
	long m_view_index;
	unsigned long m_frame_count;
};

class c_rasterizer_autoexposure_controller
{
public:
	c_rasterizer_autoexposure_controller()
	{
	}

	~c_rasterizer_autoexposure_controller()
	{
	}

	void update(short mode, c_rasterizer_autoexposure_settings *settings);
	void render_histogram(real x0, real y0, real x1, real y1, c_rasterizer_autoexposure_settings const &settings);
	void render_gamma_curve(real x0, real y0, real x1, real y1);
	void render_downsample_buffer(real x0, real y0, real x1, real y1);
	void render_gamma_lut(real x0, real y0, real x1, real y1);

protected:
	void downsample_framebuffer();
	void update_histogram(unsigned long const *pixels, word pitch);
	void normalize_histogram();
	void calculate_gamma_curve_control_values(c_rasterizer_autoexposure_settings *settings);
	void apply_gamma_curve(short mode, c_rasterizer_autoexposure_settings const &settings);
	void remap_frame_with_gamma_lut();

	friend void __cdecl downsample_complete_callback(unsigned long context);

private:
	real m_histogram[k_autoexposure_histogram_bucket_count];
};

#endif // __RASTERIZER_XBOX_AUTOEXPOSURE_H__
