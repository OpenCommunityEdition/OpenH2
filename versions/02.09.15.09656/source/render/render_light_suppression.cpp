/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "main/console.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_light_suppression.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\render\\render_light_suppression.cpp"

enum
{
	k_lights_exceeded_reset_delay = 5000
};

/* ---------- globals */

bool render_light_suppressor_enabled = true;
long debug_light_suppressor = _debug_light_suppressor_none;

static bool lights_exceeded = false;
static short lights_exceeded_reset_timer = k_lights_exceeded_reset_delay;

/* ---------- public code */

c_environment_light_suppressor::c_environment_light_suppressor(real fade_rate)
{
	m_fade_rate = fade_rate;
}

c_environment_light_suppressor::c_environment_light_suppressor()
{
}

c_environment_light_suppressor::~c_environment_light_suppressor()
{
}

void c_environment_light_suppressor::add_light_list(s_incoming_light *lights, long light_count)
{
	unsigned long known_flags = 0;

	if (light_count > MAXIMUM_LIGHT_SUPPRESSOR_LIGHTS)
	{
		lights_exceeded = true;
		error(_error_silent, "max consider drawn lights of 32 exceeded");
	}
	else if (!lights_exceeded_reset_timer--)
	{
		lights_exceeded = false;
		lights_exceeded_reset_timer = k_lights_exceeded_reset_delay;
	}

	for (long index = 0; index < m_light_count; index++)
	{
		for (long light_index = 0; light_index < light_count; light_index++)
		{
			if (m_lights[index].light.light_index == lights[light_index].light_index)
			{
				m_lights[index].light = lights[light_index];
				m_lights[index].last_frame_index = render_globals.frame_index;
				SET_FLAG(known_flags, light_index, true);
				break;
			}
		}
	}

	for (long index = 0; index < m_light_count; index++)
	{
		if (m_light_count > 0 && m_lights[index].last_frame_index != render_globals.frame_index)
		{
			m_lights[index] = m_lights[m_light_count - 1];
			m_light_count--;
			index--;
		}
	}

	for (long light_index = 0; light_index < light_count; light_index++)
	{
		if (m_light_count < MAXIMUM_LIGHT_SUPPRESSOR_LIGHTS && !TEST_FLAG(known_flags, light_index))
		{
			m_lights[m_light_count].light = lights[light_index];
			m_lights[m_light_count].last_frame_index = render_globals.frame_index;
			m_lights[m_light_count].first_frame_index = render_globals.frame_index;
			m_lights[m_light_count].fade = m_lights[m_light_count].light.scale;
			m_lights[m_light_count].fade_velocity = 0.0f;
			m_light_count++;
			SET_FLAG(known_flags, light_index, true);
		}
	}
}

char const *object_get_tag_name(long object_index)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		return tag_name_strip_path(tag_get_name(object->definition_index));
	}

	return NULL;
}

long c_environment_light_suppressor::get_light_render_list(s_incoming_light *lights, long maximum_light_count)
{
	if (render_light_suppressor_enabled && m_light_count > 0 && !cinematic_in_progress())
	{
		long first_index = 0;
		long last_index = m_light_count - 1;
		long allowed_render_count = maximum_light_count;
		bool flashlight_found;
		real fade_delta;

		maximum_light_count = MIN(maximum_light_count, m_light_count);
		flashlight_found = false;

		/* the lights of the player come first */
		for (long index = first_index; index <= last_index; index++)
		{
			if (last_index > index && m_lights[index].light.first_person && m_lights[index].light.render_first_person_only)
			{
				if (debug_light_suppressor == _debug_light_suppressor_decisions)
				{
					console_printf("flashlight #1! %s, rendering %d lights", object_get_tag_name(m_lights[last_index].light.object_index), m_light_count);
				}

				s_light_suppressor_light light = m_lights[index];
				/* an original bug: this should be first_index; a second flashlight moves the first one out of the protected part of the list */
				m_lights[index] = m_lights[0];
				m_lights[0] = light;
				first_index++;
				flashlight_found = true;
			}
		}

		if (!flashlight_found)
		{
			for (long index = first_index; index <= last_index; index++)
			{
				if (first_index <= last_index && m_lights[index].light.first_person)
				{
					if (debug_light_suppressor == _debug_light_suppressor_decisions)
					{
						console_printf("fp #1! %s, rendering %d lights", object_get_tag_name(m_lights[index].light.object_index), m_light_count);
					}

					s_light_suppressor_light light = m_lights[index];
					m_lights[index] = m_lights[first_index];
					m_lights[first_index] = light;
					first_index++;
					break;
				}
			}
		}

		/* new lights of weapons go to the end */
		if (m_light_count > allowed_render_count)
		{
			for (long index = first_index; index <= last_index; index++)
			{
				if (last_index >= index && m_lights[index].light.attached_to_weapon && m_lights[index].first_frame_index == render_globals.frame_index)
				{
					m_lights[index].fade = 0.0f;

					s_light_suppressor_light light = m_lights[index];
					m_lights[index] = m_lights[last_index];
					m_lights[last_index] = light;

					if (debug_light_suppressor == _debug_light_suppressor_decisions)
					{
						console_printf("didn't create weapon %s, rendering %d lights", object_get_tag_name(m_lights[last_index].light.object_index), m_light_count);
					}

					last_index--;
					index--;
				}
			}
		}

		fade_delta = m_fade_rate;

		/* one light for every object */
		sort_list_by(_sort_variable_object_index, first_index, last_index);

		for (long index = first_index; index <= last_index; index++)
		{
			if (index > 0
				&& m_lights[index].light.object_index != NONE
				&& m_lights[index].light.object_index == m_lights[index - 1].light.object_index
				&& !m_lights[index].light.framerate_killer)
			{
				if (debug_light_suppressor == _debug_light_suppressor_decisions)
				{
					console_printf("ignore multiple %s, rendering %d lights", object_get_tag_name(m_lights[last_index].light.object_index), m_light_count);
				}

				m_lights[index].fade = 0.0f;
				m_lights[index].fade_velocity = -m_fade_rate;

				s_light_suppressor_light light = m_lights[index];
				m_lights[index] = m_lights[last_index];
				m_lights[last_index] = light;
				/* an original bug: without index-- the light that came from the end is not looked at, so a third light of an object stays */
				last_index--;
			}
		}

		sort_list_by(_sort_variable_screen_size, first_index, last_index);

		if (m_light_count > 0 && allowed_render_count < m_light_count)
		{
			for (long index = m_light_count - 1; index >= maximum_light_count; index--)
			{
				if (!m_lights[index].light.framerate_killer && m_lights[index].fade > 0.0f)
				{
					m_lights[index].fade_velocity -= fade_delta;
					m_lights[index].fade += m_lights[index].fade_velocity;
					m_lights[index].fade = PIN(m_lights[index].fade, 0.0f, m_lights[index].light.scale);

					if (debug_light_suppressor == _debug_light_suppressor_decisions && maximum_light_count < m_light_count)
					{
						console_printf("fading out %s (%.2f), rendering %d lights", object_get_tag_name(m_lights[last_index].light.object_index), m_lights[index].fade, m_light_count);
					}
				}
				else
				{
					m_lights[index].fade_velocity = 0.0f;
				}
			}
		}

		for (long index = 0; index < maximum_light_count; index++)
		{
			if (m_lights[index].fade < m_lights[index].light.scale)
			{
				m_lights[index].fade_velocity += fade_delta;
				m_lights[index].fade += m_lights[index].fade_velocity;
				m_lights[index].fade = PIN(m_lights[index].fade, 0.0f, m_lights[index].light.scale);

				if (debug_light_suppressor == _debug_light_suppressor_decisions && maximum_light_count < m_light_count)
				{
					console_printf("fading in %s (%.2f), rendering %d lights", object_get_tag_name(m_lights[last_index].light.object_index), m_lights[index].fade, m_light_count);
				}
			}
			else
			{
				m_lights[index].fade_velocity = 0.0f;
			}
		}
	}

	for (long index = 0; index < m_light_count; index++)
	{
		lights[index] = m_lights[index].light;
		lights[index].scale = m_lights[index].fade;
	}

	return m_light_count;
}

bool c_environment_light_suppressor::should_swap(long index0, long index1, e_sort_variable sort_variable)
{
	bool swap;

	switch (sort_variable)
	{
	case _sort_variable_fade:
		swap = m_lights[index0].fade < m_lights[index1].fade;
		break;
	case _sort_variable_object_index:
		swap = m_lights[index0].light.object_index < m_lights[index1].light.object_index;
		break;
	case _sort_variable_screen_size:
		swap = m_lights[index0].light.screen_size < m_lights[index1].light.screen_size;
		break;
	default:
		match_unreachable(THIS_FILE, 320);
		break;
	}

	return swap;
}

void c_environment_light_suppressor::sort_list_by(e_sort_variable sort_variable, long first_index, long last_index)
{
	for (long pass = first_index; pass <= last_index; pass++)
	{
		for (long index = first_index + 1; index <= last_index; index++)
		{
			if (should_swap(index - 1, index, sort_variable))
			{
				s_light_suppressor_light light = m_lights[index - 1];
				m_lights[index - 1] = m_lights[index];
				m_lights[index] = light;
			}
		}
	}
}
