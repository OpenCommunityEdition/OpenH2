/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "game/game_time.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\animations\\animation_interpolation.cpp"

enum
{
	k_maximum_interpolation_ticks = 127
};

/* ---------- globals */

extern real const k_standard_interpolation_time = 0.267f;

/* ---------- public code */

void c_interpolator_control::set_status(bool on_off, real duration_seconds)
{
	match_assert(THIS_FILE, 21, duration_seconds>=0.0f);

	long duration_ticks = game_seconds_to_ticks_round(duration_seconds);
	duration_ticks = PIN(duration_ticks, 1, k_maximum_interpolation_ticks);
	duration_ticks--;

	if (duration_ticks > 0)
	{
		if (!enabled() || on_off != interpolating_on() || duration_ticks != m_ticks_total)
		{
			real ticks_elapsed = 0.0f;

			if (enabled())
			{
				real ticks_total = MAX((real)m_ticks_total, 1.0f);

				ticks_elapsed = m_ticks_elapsed / ticks_total;
				ticks_elapsed = (duration_ticks - 1) * ticks_elapsed;
				m_ticks_elapsed = (char)real_to_long_chop(ticks_elapsed);
			}
			else
			{
				m_ticks_elapsed = (char)(on_off ? 1 : duration_ticks - 1);
			}

			m_ticks_total = (char)duration_ticks;
			m_flags = on_off ? FLAG(k_interpolating_on) : 0;
		}
	}
	else
	{
		disable();
	}
}

void c_interpolator_control::set_interpolation_type(e_interpolation_type type)
{
	m_interpolation_type = (char)type;
}

void c_interpolator_control::disable()
{
	m_ticks_total = 0;
	m_ticks_elapsed = 0;
	m_flags = 0;
}

bool c_interpolator_control::update()
{
	bool awake = false;

	if (enabled() && !finished())
	{
		if (TEST_BIT(m_flags, k_interpolating_on))
		{
			m_ticks_elapsed++;
			if (m_ticks_elapsed >= m_ticks_total)
			{
				m_ticks_elapsed = m_ticks_total;
				SET_BIT(m_flags, k_finished, true);
			}
		}
		else
		{
			m_ticks_elapsed--;
			if (m_ticks_elapsed <= 0)
			{
				m_ticks_elapsed = 0;
				SET_BIT(m_flags, k_finished, true);
			}
		}

		awake = true;
	}

	return awake;
}

bool c_interpolator_control::enabled() const
{
	return m_ticks_total != 0;
}

bool c_interpolator_control::finished() const
{
	return TEST_BIT(m_flags, k_finished);
}

bool c_interpolator_control::interpolating_on() const
{
	return enabled() && TEST_BIT(m_flags, k_interpolating_on);
}

bool c_interpolator_control::interpolating_off() const
{
	return enabled() && !TEST_BIT(m_flags, k_interpolating_on);
}

real c_interpolator_control::get_ratio() const
{
	real ratio = 0.0f;

	if (enabled())
	{
		real ticks_total = MAX((real)m_ticks_total, 1.0f);

		ratio = m_ticks_elapsed / ticks_total;

		switch (m_interpolation_type)
		{
			case k_light_ease_in_out_interpolation:
				ratio = ease_in_ease_out(ratio);
				break;

			case k_heavy_ease_in_out_interpolation:
				ratio = ease_in_ease_out_heavy(ratio);
				break;

			case k_light_deceleration_interpolation:
				ratio = 1.0f - (ratio - 1.0f) * (ratio - 1.0f);
				break;

			case k_heavy_deceleration_interpolation:
				ratio = 1.0f - (1.0f - ratio) * (1.0f - ratio) * (1.0f - ratio);
				break;
		}

		ratio = PIN(ratio, 0.0f, 1.0f);
	}

	return ratio;
}

real c_interpolator_control::get_time_remaining() const
{
	real time_remaining = 0.0f;

	if (enabled())
	{
		long ticks_remaining;

		if (TEST_BIT(m_flags, k_interpolating_on))
		{
			ticks_remaining = m_ticks_total - m_ticks_elapsed;
		}
		else
		{
			ticks_remaining = m_ticks_elapsed;
		}

		time_remaining = game_ticks_to_seconds((real)ticks_remaining);
	}

	return time_remaining;
}

void c_interpolator_control::interpolate_node_orientations(long node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations) const
{
	if (enabled())
	{
		real ratio = get_ratio();

		for (short node_index = 0; node_index < node_count; node_index++)
		{
			if (node_mask == NULL || node_mask->test(node_index))
			{
				orientations_interpolate(original_node_orientations, target_node_orientations, ratio, target_node_orientations);
			}

			original_node_orientations++;
			target_node_orientations++;
		}
	}
}

/* Switched off: the target orientations stay as they are. */
void c_interpolator_control::approximate_interpolate_node_orientations(long node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations) const
{
	if (false)
	{
		real ratio = get_ratio();

		for (short node_index = 0; node_index < node_count; node_index++)
		{
			if (node_mask == NULL || node_mask->test(node_index))
			{
				approximate_orientations_interpolate(original_node_orientations, target_node_orientations, ratio, target_node_orientations);
			}

			original_node_orientations++;
			target_node_orientations++;
		}
	}
}
