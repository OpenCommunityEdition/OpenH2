/* ---------- headers */

/* The original of this file has no assertions, not even those of the inline functions that it uses. */
#undef ASSERTS_ENABLED

#include "stdafx.h"
#include "sapien/animation_recorder_tool.h"

#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animations.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/first_person_weapons.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "render/render_cameras.h"
#include "sapien/cinema_save_dialog.h"
#include "sapien/cinematic_toolbox.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_interface.h"
#include "sapien/recorded_animation_compress.h"
#include "sapien/resource.h"
#include "sapien/root_tag_block_interface.h"
#include "sapien/sapien_simple_dialog.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "shell/shell_xbox.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_control.h"
#include "units/units.h"

#include "boost/bind.hpp"

#include <algorithm>

/* ---------- constants */

enum
{
	MAXIMUM_INITIALIZATION_SCRIPT_LENGTH = 10240
};

/* ---------- structures */

/* Turns the controls of a unit into the event stream of a recorded animation. */
class unit_input_recorder
{
public:
	void start_recording(long unit_index)
	{
		m_unit_index = unit_index;
		update_control_stream();
		m_compressor.start_recording_stream(m_control_stream.back());
	}

	void update()
	{
		update_control_stream();
		m_compressor.update_frame(m_control_stream.back());
	}

	void stop_recording()
	{
		player_input_enable(false);
		save_current_animation();
		m_control_stream.clear();
	}

private:
	void update_control_stream()
	{
		unit_datum *unit = unit_get(m_unit_index);
		unit_control_data control;

		unit_control_clear(&control);
		control.throttle = unit->unit.throttle;
		control.weapon_set = unit->unit.desired_weapon_set;
		control.grenade_index = unit->unit.desired_grenade_index;
		control.zoom_level = unit->unit.desired_zoom_level;
		control.control_flags = unit->unit.control_flags;
		control.looking_vector = unit->unit.desired_looking_vector;
		control.aiming_vector = unit->unit.desired_aiming_vector;
		control.facing_vector = unit->unit.desired_facing_vector;
		control.animation_seat = _string_id_combat;
		control.aiming_speed = 0;
		csmemcpy(control.aim_assist_data, &unit->unit.aim_assist_data, sizeof(control.aim_assist_data));
		m_control_stream.push_back(control);
	}

	void save_current_animation()
	{
		m_compressor.end_recording();

		if (m_compressor.recording_successful())
		{
			editor_release_game_focus();

			CCinemaSaveDlg dialog;

			dialog.m_type = "animation";

			if (dialog.DoModal() == IDOK)
			{
				block_interface_wrapper<recorded_animation_definition> animations(global_scenario_index, &global_scenario_get()->recorded_animations);
				long index = global_game_view->add_item();

				if (index != NONE)
				{
					csstrnzcpy(animations[index].name, dialog.m_name, sizeof(animations[index].name));
					tag_data_resize(&animations[index].animation_data, m_compressor.stream_size());
					csmemcpy(animations[index].animation_data.address, m_compressor.stream(), m_compressor.stream_size());
					animations[index].version = RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION;
					animations[index].flags = 0;
					animations[index].ticks = m_control_stream.size();
					animations[index].unit_control_data_version = RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION;
					editor_set_modified(NONE, true);
					recorded_animation_verify(&animations[index]);
				}

				global_game_view->update(true);
			}

			editor_set_game_focus();
		}
	}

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
		return *m_object_name_index != NONE && input_key_frames_down(_key_caps_lock) > 0;
	}

	virtual void initialize()
	{
		if (*m_object_name_index != NONE)
		{
			m_recording = true;

			if (input_key_frames_down(_key_shift) > 0 || m_initialization_script.IsEmpty())
			{
				get_initialization_script();
			}

			start_recording(*m_object_name_index);
		}
		else
		{
			MessageBox(window_globals.hWnd, "You can't start a recording on an unnamed object.", "Oops...", MB_OK);
		}
	}

	virtual bool update(bool stop)
	{
		if (m_recording)
		{
			if (!stop && !(input_key_frames_down(_key_caps_lock) > 0))
			{
				m_input_recorder.update();
			}
			else
			{
				m_input_recorder.stop_recording();
				m_recording = false;
			}
		}

		return m_recording;
	}

	virtual void dispose()
	{
		player_set_unit_index(player_index_from_user_index(players_first_active_user()), NONE);
		player_input_enable(false);

		if (*m_object_name_index != NONE)
		{
			long unit_index = object_index_from_name_index(*m_object_name_index);

			unit_set_actively_controlled(unit_index, false);
		}
	}

private:
	void get_initialization_script()
	{
		struct foo
		{
			static void init_script_dlg(CWindow &dialog, CString &script)
			{
				CWindow edit = dialog.GetDlgItem(IDC_INITIALIZATION_SCRIPT);

				edit.SetWindowText(script);
			}

			static void ok_script_dlg(CWindow &dialog, CString &script)
			{
				CWindow edit = dialog.GetDlgItem(IDC_INITIALIZATION_SCRIPT);
				int length = edit.GetWindowTextLength();

				edit.GetWindowText(script.GetBufferSetLength(length + 1), length + 1);
				script.ReleaseBuffer();
			}
		};

		editor_release_game_focus();

		CSapienSimpleDialog<> dialog;

		dialog.DoModal(IDD_INITIALIZATION_SCRIPT, boost::bind(&foo::init_script_dlg, _1, boost::ref(m_initialization_script)), boost::bind(&foo::ok_script_dlg, _1, boost::ref(m_initialization_script)));
		editor_set_game_focus();
	}

	void start_recording(short object_name_index)
	{
		char script[MAXIMUM_INITIALIZATION_SCRIPT_LENGTH];
		long unit_index = object_index_from_name_index(object_name_index);

		player_set_unit_index(player_index_from_user_index(players_first_active_user()), NONE);
		player_input_enable(false);
		unit_set_actively_controlled(unit_index, false);

		csstrnzcpy(script, m_initialization_script, sizeof(script));

		for (char *line = script; line && *line; )
		{
			char *next_line = strchr(line, '\n');

			if (next_line)
			{
				*next_line++ = '\0';
			}

			hs_compile_and_evaluate(line, false);
			line = next_line;
		}

		m_unit_index = object_index_from_name_index(object_name_index);
		m_input_recorder.start_recording(m_unit_index);
		player_set_unit_index(player_index_from_user_index(players_first_active_user()), m_unit_index);
		unit_set_actively_controlled(m_unit_index, true);
		first_person_weapons_update();
		player_input_enable(true);
	}

	short const *m_object_name_index;
	bool m_recording;
	unit_input_recorder m_input_recorder;
	CString m_initialization_script;
	long m_unit_index;
};

/* ---------- globals */

static animation_recorder_tool *g_animation_recorder_tool;

/* ---------- code */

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

void cinema_tool_update(void)
{
	if (g_animation_recorder_tool)
	{
		g_animation_recorder_tool->update_tick();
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
		std::deque<boost::shared_ptr<task> >::iterator new_task = std::find_if(m_tasks.begin(), m_tasks.end(), boost::bind(&task::can_activate, _1));

		if (new_task != m_tasks.end())
		{
			m_current_task = new_task->get();
			m_current_task->initialize();
		}
	}

	if (stop)
	{
		real_matrix4x3 matrix;
		real_euler_angles3d angles;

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

animation_recorder_tool::animation_recorder_tool()
{
	m_tasks.push_back(boost::shared_ptr<task>(new recording_manager(&m_object_name_index)));
}

void animation_recorder_tool::reset()
{
}

void animation_recorder_tool::on_kill_focus()
{
}
