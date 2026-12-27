#ifndef __RENDER_WEATHER_H__
#define __RENDER_WEATHER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"

// The host callback and cache predicate use provisional names.
extern void (*g_weather_intensity_callback)(real intensity);
bool cache_file_suppresses_weather_callback(void);

/* ---------- constants */

enum weather_state
{
	_weather_state_on = 0,
	_weather_state_off
};

enum weather_scripting_action
{
	_weather_scripting_action_none = 0,
	_weather_scripting_action_start,
	_weather_scripting_action_stop,
	_weather_scripting_action_change_intensity
};

enum
{
	k_weather_persistant_data_signature = 0xDEADBEEF
};

/* ---------- types */

/* The scripting's part of the saved game. The signature is there once it has been written. */
struct weather_persistant_data
{
	weather_state current_state;
	real current_intensity;
	real target_intensity;
	weather_scripting_action current_action;
	real intensity_incr;
	unsigned long signature;
};

class c_weather_renderer
{
public:
	static void initialize();
	static void render_weather();

	static bool m_render_weather_enable;
	static real m_elapsed_time_last_frame;
	static real m_timer;
};

/* Fades the weather in and out for the scripts. */
class c_weather_scripting
{
public:
	static void initialize();

	static void allocate_save_game_data()
	{
		m_save_game_data = (weather_persistant_data *)game_state_malloc("weather scripting", NULL, sizeof(weather_persistant_data));
	}

	static weather_state get_weather_state()
	{
		return m_current_state;
	}

	static real get_weather_intensity()
	{
		return m_current_intensity;
	}

	static void update(real elapsed_time)
	{
		load_game_states();

		if (m_current_action != _weather_scripting_action_none)
		{
			switch (m_current_action)
			{
				case _weather_scripting_action_start:
				{
					m_current_intensity += m_intensity_incr * elapsed_time;
					if (m_current_intensity >= m_target_intensity)
					{
						m_current_intensity = m_target_intensity;
						m_current_action = _weather_scripting_action_none;
					}
					m_current_state = _weather_state_on;
					break;
				}
				case _weather_scripting_action_stop:
				{
					m_current_intensity += m_intensity_incr * elapsed_time;
					if (m_current_intensity <= 0.0f)
					{
						m_current_intensity = 0.0f;
						m_current_action = _weather_scripting_action_none;
						m_current_state = _weather_state_off;
					}
					break;
				}
				case _weather_scripting_action_change_intensity:
				{
					m_current_intensity += m_intensity_incr * elapsed_time;
					if (m_intensity_incr > 0.0f && m_current_intensity >= m_target_intensity)
					{
						m_current_intensity = m_target_intensity;
						m_current_action = _weather_scripting_action_none;
					}
					else if (m_intensity_incr < 0.0f && m_current_intensity <= m_target_intensity)
					{
						m_current_intensity = m_target_intensity;
						m_current_action = _weather_scripting_action_none;
						if (m_target_intensity == 0.0f)
						{
							m_current_state = _weather_state_off;
						}
					}
					break;
				}
			}
		}

		write_game_states();
	}

	static void write_game_states()
	{
		if (m_save_game_data)
		{
			m_save_game_data->current_state = m_current_state;
			m_save_game_data->current_intensity = m_current_intensity;
			m_save_game_data->target_intensity = m_target_intensity;
			m_save_game_data->current_action = m_current_action;
			m_save_game_data->intensity_incr = m_intensity_incr;
			m_save_game_data->signature = k_weather_persistant_data_signature;
		}
	}

	static void load_game_states()
	{
		if (m_save_game_data && m_save_game_data->signature == k_weather_persistant_data_signature)
		{
			m_current_state = m_save_game_data->current_state;
			m_current_intensity = m_save_game_data->current_intensity;
			m_target_intensity = m_save_game_data->target_intensity;
			m_current_action = m_save_game_data->current_action;
			m_intensity_incr = m_save_game_data->intensity_incr;
		}
	}

	static void weather_start(real transition_time)
	{
		if (transition_time < k_real_epsilon)
		{
			transition_time = k_real_epsilon;
		}

		if (m_current_state == _weather_state_off)
		{
			m_current_action = _weather_scripting_action_start;
			real intensity_delta = m_target_intensity;
			m_intensity_incr = intensity_delta / transition_time;
		}

		write_game_states();

		if (g_weather_intensity_callback && !cache_file_suppresses_weather_callback())
		{
			g_weather_intensity_callback(m_target_intensity);
		}
	}

	static void weather_stop(real transition_time)
	{
		if (transition_time < k_real_epsilon)
		{
			transition_time = k_real_epsilon;
		}

		if (m_current_state == _weather_state_on)
		{
			m_current_action = _weather_scripting_action_stop;
			real intensity_delta = 0.0f - m_current_intensity;
			m_intensity_incr = intensity_delta / transition_time;
		}

		write_game_states();

		if (g_weather_intensity_callback && !cache_file_suppresses_weather_callback())
		{
			g_weather_intensity_callback(0.0f);
		}
	}

	static void weather_set_target_intensity(real transition_time, real target_intensity)
	{
		if (transition_time < k_real_epsilon)
		{
			transition_time = k_real_epsilon;
		}

		if (target_intensity > 1.0f)
		{
			target_intensity = 1.0f;
		}
		else if (target_intensity < 0.0f)
		{
			target_intensity = 0.0f;
		}

		m_target_intensity = target_intensity;

		if (m_current_state != _weather_state_off)
		{
			real intensity_delta = m_target_intensity - m_current_intensity;
			m_intensity_incr = intensity_delta / transition_time;
			m_current_action = _weather_scripting_action_change_intensity;
		}

		write_game_states();

		if (g_weather_intensity_callback && !cache_file_suppresses_weather_callback())
		{
			g_weather_intensity_callback(m_target_intensity);
		}
	}

private:
	static real m_current_intensity;
	static real m_target_intensity;
	static weather_state m_current_state;
	static weather_scripting_action m_current_action;
	static real m_intensity_incr;
	static weather_persistant_data *m_save_game_data;
};


/* ---------- prototypes */

void render_weather_create_pixel_shaders(void);
void render_weather_release_pixel_shaders(void);

#endif // __RENDER_WEATHER_H__
