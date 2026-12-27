/* ---------- headers */

#include "stdafx.h"
#include "sapien/animation_recorder_tool.h"

#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "render/render_cameras.h"
#include "sapien/cinematic_toolbox.h"
#include "sapien/editor.h"
#include "sapien/editor_windows.h"
#include "sapien/recorded_animation_compress.h"
#include "scenario/scenario.h"
#include "units/unit_control.h"
#include "units/units.h"

#include "boost/bind.hpp"

#include <algorithm>

/* ---------- structures */

/* The recorder of 2004 is gone, but not its members: nothing activates the task and it does nothing. */
class unit_input_recorder
{
private:
	animation_compressor m_compressor;
	std::deque<unit_control_data> m_control_stream;
	long m_unit_index;
};

class recording_manager : public animation_recorder_tool::task
{
public:
	recording_manager(short const *object_name_index) :
		m_object_name_index(object_name_index)
	{
	}

	virtual bool can_activate()
	{
		return false;
	}

	virtual void initialize()
	{
	}

	virtual bool update(bool stop)
	{
		return m_recording;
	}

	virtual void dispose()
	{
	}

private:
	short const *m_object_name_index;
	bool m_recording;
	unit_input_recorder m_input_recorder;
	CString m_initialization_script;
	long m_unit_index;
};

/* ---------- globals */

static animation_recorder_tool *g_animation_recorder_tool;

/* ---------- code */

animation_recorder_tool::animation_recorder_tool()
{
	m_tasks.push_back(boost::shared_ptr<task>(new recording_manager(&m_object_name_index)));
}

void animation_recorder_tool::activate()
{
	g_animation_recorder_tool = this;
	m_object_name_index = NONE;
	m_current_task = NULL;
}

void animation_recorder_tool::deactivate()
{
	g_animation_recorder_tool = NULL;
	m_current_task = NULL;
}

void animation_recorder_tool::render()
{
	if (m_selection_ticks)
	{
		real scale = game_ticks_to_seconds(m_selection_ticks) * 2.0f;

		m_selection_ticks--;

		long object_index = object_index_from_name_index(m_object_name_index);

		if (object_index != NONE)
		{
			real_point3d position;
			real radius;

			object_get_bounding_sphere(object_index, &position, &radius);
			radius *= scale;
			render_debug_sphere(true, &position, radius, global_real_argb_yellow);
		}
	}
}

void animation_recorder_tool::update_tick()
{
	bool stop = input_key_frames_down(_key_shift) > 0 && input_key_frames_down(_key_q) > 0;

	if (m_current_task)
	{
		if (!m_current_task->update(stop))
		{
			m_current_task->dispose();
			m_current_task = NULL;
		}

		if (stop && m_current_task)
		{
			m_current_task->dispose();
			m_current_task = NULL;
		}
	}
	else if (!stop)
	{
		std::deque<boost::shared_ptr<task> >::iterator iter = std::find_if(m_tasks.begin(), m_tasks.end(), boost::bind(&task::can_activate, _1));

		if (iter != m_tasks.end())
		{
			m_current_task = iter->get();
			m_current_task->initialize();
		}
	}

	if (stop)
	{
		real_euler_angles3d angles;
		real_matrix4x3 matrix;

		director_set_mode(_director_mode_editor);
		editor_release_game_focus();
		editor_process_keys(true);
		input_flush();
		player_set_unit_index(player_index_from_user_index(players_first_active_user()), NONE);
		matrix4x3_rotation_from_vectors(&matrix, &editor_render_camera.forward, &editor_render_camera.up);
		matrix4x3_rotation_to_angles(&matrix, &angles);
		editor_camera_set_focus(&editor_render_camera.position, (real_euler_angles2d *)&angles);
	}
}

void animation_recorder_tool::reset()
{
}

void animation_recorder_tool::on_kill_focus()
{
}

void animation_recorder_tool::on_left_button_down(point2d const &point)
{
	short name_index = name_index_from_screen_point(point, true);

	if (name_index != NONE)
	{
		m_object_name_index = name_index;
		m_selection_ticks = (short)game_seconds_to_ticks_round(0.5f);
	}
}

void animation_recorder_tool::on_key_down(int key)
{
	if (m_object_name_index != NONE && key == 'V' && editor_is_key_down(VK_SHIFT))
	{
		editor_process_keys(false);
		editor_set_game_focus();
		input_flush();
		player_set_unit_index(player_index_from_user_index(players_first_active_user()), object_index_from_name_index(m_object_name_index));
		player_input_enable(false);
		director_set_mode(_director_mode_game);
		editor_camera_set_unit_focus(NONE);
	}
}

/* Nothing calls these five, only cinema_tool_update: their names and types are guesses. */
bool cinema_tool_initialize(void)
{
	return true;
}

void cinema_tool_dispose(void)
{
}

void cinema_tool_update(void)
{
	if (g_animation_recorder_tool)
	{
		g_animation_recorder_tool->update_tick();
	}
}

LRESULT CALLBACK cinema_tool_window_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam, BOOL *handled)
{
	*handled = FALSE;

	return 0;
}

void cinema_tool_activate(void)
{
}

void cinema_tool_deactivate(void)
{
}
