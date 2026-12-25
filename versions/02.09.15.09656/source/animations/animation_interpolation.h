#ifndef __ANIMATION_INTERPOLATION_H__
#define __ANIMATION_INTERPOLATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_interpolation_type
{
	k_linear_interpolation = 0,
	k_light_ease_in_out_interpolation,
	k_heavy_ease_in_out_interpolation,
	k_light_deceleration_interpolation,
	k_heavy_deceleration_interpolation,
	k_total_interpolation_control_types
};

/* ---------- forward declarations */

struct real_orientation;

/* ---------- classes */

class c_interpolator_control
{
public:
	enum e_flags
	{
		k_interpolating_on = 0,
		k_finished
	};

	c_interpolator_control()
	{
		m_ticks_elapsed = 0;
		m_ticks_total = 0;
		m_interpolation_type = k_linear_interpolation;
		m_flags = 0;
	}

	c_interpolator_control(c_interpolator_control const &source)
	{
		m_ticks_elapsed = source.m_ticks_elapsed;
		m_ticks_total = source.m_ticks_total;
		m_interpolation_type = source.m_interpolation_type;
		m_flags = source.m_flags;
	}

	~c_interpolator_control()
	{
	}

	c_interpolator_control &operator=(c_interpolator_control const &source)
	{
		m_ticks_elapsed = source.m_ticks_elapsed;
		m_ticks_total = source.m_ticks_total;
		m_interpolation_type = source.m_interpolation_type;
		m_flags = source.m_flags;

		return *this;
	}

	void set_status(bool on_off, real duration_seconds);
	void set_interpolation_type(e_interpolation_type type);
	void disable();
	bool update();
	bool enabled() const;
	bool finished() const;
	bool interpolating_on() const;
	bool interpolating_off() const;
	real get_ratio() const;
	real get_time_remaining() const;
	void interpolate_node_orientations(long node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations) const;
	void approximate_interpolate_node_orientations(long node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations) const;

private:
	char m_ticks_elapsed;
	char m_ticks_total;
	char m_interpolation_type;
	byte m_flags;
};

/* ---------- globals */

extern real const k_standard_interpolation_time;

#endif // __ANIMATION_INTERPOLATION_H__
