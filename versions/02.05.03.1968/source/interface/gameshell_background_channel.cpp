/*
GAMESHELL_BACKGROUND_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/gameshell_background_channel.h"
#include "interface/screens/screen_gameshell_background_pane.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\gameshell_background_channel.cpp"

/* ---------- public code */

c_gameshell_background_channel::c_gameshell_background_channel()
{
	m_gameshell_background_animation_direction = 0;
	m_gameshell_depth = 0;
	csmemset(m_gameshell_background_animation_keyframes, 0, sizeof(m_gameshell_background_animation_keyframes));
	csmemset(m_gameshell_background_animation_period_milliseconds, 0, sizeof(m_gameshell_background_animation_period_milliseconds));
}

void c_gameshell_background_channel::initialize()
{
	csmemset(m_gameshell_background_animation_keyframes, 0, sizeof(m_gameshell_background_animation_keyframes));
	csmemset(m_gameshell_background_animation_period_milliseconds, 0, sizeof(m_gameshell_background_animation_period_milliseconds));
	m_gameshell_background_animation_direction = 0;
	m_gameshell_depth = 0;
	c_user_interface_channel::initialize();
}

void c_gameshell_background_channel::initialize_for_new_map()
{
	if (user_interface_get_loaded_scenario_type() == _scenario_type_main_menu)
	{
		s_screen_widget_setup_parameters parameters;

		match_assert(THIS_FILE, 50, m_active_screen==NULL);

		parameters.flags = 0;
		parameters.controller_mask = 0;
		parameters.channel = _gameshell_background_channel;
		parameters.window_index = _console_window;
		csmemset(&parameters.state, NONE, sizeof(parameters.state));
		parameters.load_function = c_screen_background_pane::load;

		m_active_screen = UI_NEW c_screen_background_pane(parameters.channel, parameters.window_index);
		match_assert(THIS_FILE, 67, m_active_screen!=NULL);

		m_active_screen->set_allocated(true);
		m_active_screen->initialize(&parameters);
		update_gameshell_background_animation_keyframes(0);
		m_active_screen->set_current_animation_from_tag_recursive(_widget_animation_state_idle);
		c_user_interface_channel::initialize_for_new_map();
	}
}

void c_gameshell_background_channel::dispose_from_old_map()
{
	c_user_interface_channel::dispose_from_old_map();
	csmemset(m_gameshell_background_animation_keyframes, 0, sizeof(m_gameshell_background_animation_keyframes));
	csmemset(m_gameshell_background_animation_period_milliseconds, 0, sizeof(m_gameshell_background_animation_period_milliseconds));
	m_gameshell_background_animation_direction = 0;
	m_gameshell_depth = 0;
}

void c_gameshell_background_channel::go_forward(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters)
{
	match_assert(THIS_FILE, 98, new_screen==NULL);
	match_assert(THIS_FILE, 99, parameters==NULL);

	update_gameshell_background_animation_keyframes(1);
}

void c_gameshell_background_channel::go_backward()
{
	update_gameshell_background_animation_keyframes(-1);
}

void c_gameshell_background_channel::update_gameshell_background_animation_keyframes(short direction)
{
	if (m_active_screen != NULL)
	{
		s_user_interface_tag_globals *tag_globals = user_interface_tag_globals_get();
		s_gameshell_background_animation_definition *animations = (s_gameshell_background_animation_definition *)tag_globals->gameshell_background_animations.address;
		long animation_count = tag_globals->gameshell_background_animations.count;
		long new_gameshell_depth;

		m_gameshell_depth += direction;
		m_gameshell_depth = FLOOR(m_gameshell_depth, 0);
		new_gameshell_depth = m_gameshell_depth + 1;

		csmemset(m_gameshell_background_animation_keyframes, 0, sizeof(m_gameshell_background_animation_keyframes));
		m_gameshell_background_animation_direction = SGN(direction) < 0 ? -1 : 1;

		for (long animation_index = 0; animation_index < animation_count; animation_index++)
		{
			s_gameshell_background_keyframe_definition *keyframes = (s_gameshell_background_keyframe_definition *)animations[animation_index].keyframes.address;
			long number_of_keyframes = animations[animation_index].keyframes.count;
			long index0 = 0;
			long index1 = 1;

			m_gameshell_background_animation_period_milliseconds[animation_index] = animations[animation_index].period_milliseconds;
			match_vassert(THIS_FILE, 144, number_of_keyframes>=2, "must be 2 or more gameshell background animation keyframes to interpolate between");

			while (index1 < number_of_keyframes)
			{
				if (keyframes[index0].gameshell_depth <= new_gameshell_depth && new_gameshell_depth <= keyframes[index1].gameshell_depth)
				{
					break;
				}

				index0++;
				index1++;
			}

			if (index1 < number_of_keyframes)
			{
				s_gameshell_background_keyframe_definition *first_keyframe = &keyframes[index0];
				s_gameshell_background_keyframe_definition *end_keyframe = &keyframes[index1];
				long initial_depth = new_gameshell_depth - 1 > 0 ? new_gameshell_depth - 1 : 0;
				long end_depth = new_gameshell_depth;
				real r0 = end_keyframe->gameshell_depth - first_keyframe->gameshell_depth > 0 ? (real)(initial_depth - first_keyframe->gameshell_depth) / (end_keyframe->gameshell_depth - first_keyframe->gameshell_depth) : 0.0f;
				real r1 = end_keyframe->gameshell_depth - first_keyframe->gameshell_depth > 0 ? (real)(end_depth - first_keyframe->gameshell_depth) / (end_keyframe->gameshell_depth - first_keyframe->gameshell_depth) : 0.0f;
				real start_alpha;
				real final_alpha;
				real_point3d initial_position;
				real_point3d final_position;

				match_assert(THIS_FILE, 168, 0.f<=r0 && r0<=1.f);
				match_assert(THIS_FILE, 169, 0.f<=r1 && r1<=1.f);

				start_alpha = (end_keyframe->alpha - first_keyframe->alpha) * r0 + first_keyframe->alpha;
				final_alpha = (end_keyframe->alpha - first_keyframe->alpha) * r1 + first_keyframe->alpha;
				initial_position.x = (end_keyframe->position.x - first_keyframe->position.x) * r0 + first_keyframe->position.x;
				initial_position.y = (end_keyframe->position.y - first_keyframe->position.y) * r0 + first_keyframe->position.y;
				initial_position.z = (end_keyframe->position.z - first_keyframe->position.z) * r0 + first_keyframe->position.z;
				final_position.x = (end_keyframe->position.x - first_keyframe->position.x) * r1 + first_keyframe->position.x;
				final_position.y = (end_keyframe->position.y - first_keyframe->position.y) * r1 + first_keyframe->position.y;
				final_position.z = (end_keyframe->position.z - first_keyframe->position.z) * r1 + first_keyframe->position.z;

				m_gameshell_background_animation_keyframes[animation_index][0].alpha = start_alpha;
				m_gameshell_background_animation_keyframes[animation_index][0].position = initial_position;
				m_gameshell_background_animation_keyframes[animation_index][1].alpha = final_alpha;
				m_gameshell_background_animation_keyframes[animation_index][1].position = final_position;
			}
		}

		m_active_screen->set_current_animation_from_tag_recursive(_widget_animation_state_idle);
	}
}

s_animation_keyframe_reference *c_gameshell_background_channel::get_gameshell_background_animation_keyframes(short animation_index, long *period_milliseconds, short *direction, short *number_of_keyframes)
{
	match_assert(THIS_FILE, 203, period_milliseconds!=NULL);
	match_assert(THIS_FILE, 204, direction!=NULL);
	match_assert(THIS_FILE, 205, number_of_keyframes!=NULL);

	if (animation_index == NONE)
	{
		*period_milliseconds = 0;
		*direction = 1;
		*number_of_keyframes = 0;

		return NULL;
	}

	match_assert(THIS_FILE, 216, 0<=animation_index && animation_index<NUMBEROF(m_gameshell_background_animation_period_milliseconds));

	*period_milliseconds = m_gameshell_background_animation_period_milliseconds[animation_index];
	*direction = (short)m_gameshell_background_animation_direction;
	*number_of_keyframes = k_gameshell_background_animation_keyframe_count;

	return m_gameshell_background_animation_keyframes[animation_index];
}
