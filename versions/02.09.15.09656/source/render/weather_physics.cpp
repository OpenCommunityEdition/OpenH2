/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "render/render_weather.h"
#include "render/weather_physics.h"

/* ---------- globals */

static profile_section profile_section_weather_wind_update = { "weather_wind_update", NONE, true };

/* ---------- public code */

void c_wind_model::initialize()
{
}

void c_wind_model::postprocess()
{
	real sin_pitch, cos_pitch;
	real sin_heading, cos_heading;

	sin_heading = sinf(m_primary_direction.i);
	cos_heading = cosf(m_primary_direction.i);
	m_primary_direction.j = k_pi / 2.0f - m_primary_direction.j;
	sin_pitch = sinf(m_primary_direction.j);
	cos_pitch = cosf(m_primary_direction.j);
	m_primary_strength = m_primary_direction.k;
	m_primary_direction.i = cos_heading * sin_pitch;
	m_primary_direction.j = sin_heading * sin_pitch;
	m_primary_direction.k = cos_pitch;

	sin_heading = sinf(m_gust_direction.i);
	cos_heading = cosf(m_gust_direction.i);
	m_gust_direction.j = k_pi / 2.0f - m_gust_direction.j;
	sin_pitch = sinf(m_gust_direction.j);
	cos_pitch = cosf(m_gust_direction.j);
	m_gust_strength = m_gust_direction.k;
	m_gust_direction.i = cos_heading * sin_pitch;
	m_gust_direction.j = sin_heading * sin_pitch;
	m_gust_direction.k = cos_pitch;

	if (m_primary_minimum_strength > m_primary_strength)
	{
		m_primary_minimum_strength = m_primary_strength;
	}

	m_primary_strength_fraction = f_random_01();
	m_gust_strength_fraction = f_random_01();
	m_gust_cone_tangent = tanf(m_gust_cone_angle);
	m_gust_up_fraction = f_random_01() * 2.0f - 1.0f;
	m_gust_left_fraction = f_random_01() * 2.0f - 1.0f;

	cross_product3d(&m_gust_direction, global_up3d, &m_gust_left);
	normalize3d(&m_gust_left);
	cross_product3d(&m_gust_left, &m_gust_direction, &m_gust_up);
	normalize3d(&m_gust_up);
}

void c_wind_model::update()
{
	profile_enter(profile_section_weather_wind_update);

	m_primary_strength_fraction = f_random_walk(m_primary_strength_fraction,
		m_primary_rate_of_change * c_weather_renderer::m_elapsed_time_last_frame, 0.0f, 1.0f);
	real strength = (m_primary_strength - m_primary_minimum_strength) * m_primary_strength_fraction + m_primary_minimum_strength;
	scale_vector3d(&m_primary_direction, strength, &m_wind_velocity);

	m_gust_up_fraction = f_random_walk(m_gust_up_fraction,
		m_gust_directional_rate_of_change * c_weather_renderer::m_elapsed_time_last_frame, -1.0f, 1.0f);
	m_gust_left_fraction = f_random_walk(m_gust_left_fraction,
		(m_gust_directional_rate_of_change * c_weather_renderer::m_elapsed_time_last_frame), -1.0f, 1.0f);
	m_gust_strength_fraction = f_random_walk(m_gust_strength_fraction,
		m_gust_strength_rate_of_change * c_weather_renderer::m_elapsed_time_last_frame, 0.0f, 1.0f);

	point_from_line3d((real_point3d *)&m_gust_direction, &m_gust_up,
		m_gust_up_fraction * m_gust_cone_tangent, (real_point3d *)&m_gust_velocity);
	point_from_line3d((real_point3d *)&m_gust_velocity, &m_gust_left,
		m_gust_left_fraction * m_gust_cone_tangent, (real_point3d *)&m_gust_velocity);
	normalize3d(&m_gust_velocity);
	scale_vector3d(&m_gust_velocity, m_gust_strength_fraction * m_gust_strength, &m_gust_velocity);
	add_vectors3d(&m_wind_velocity, &m_gust_velocity, &m_wind_velocity);

	m_turbulence_step = m_turbulence_rate_of_change * c_weather_renderer::m_elapsed_time_last_frame;

	profile_exit(profile_section_weather_wind_update);
}
