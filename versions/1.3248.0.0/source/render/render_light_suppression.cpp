#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_light_suppression.cpp"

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

c_environment_light_suppressor::c_environment_light_suppressor()
{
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
		match_unreachable(THIS_FILE, 308);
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
				s_light_suppressor_light temp = m_lights[index - 1];
				m_lights[index - 1] = m_lights[index];
				m_lights[index] = temp;
			}
		}
	}
}
