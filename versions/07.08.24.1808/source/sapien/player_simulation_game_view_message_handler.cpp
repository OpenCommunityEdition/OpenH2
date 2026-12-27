/* ---------- headers */

#include "stdafx.h"

#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "game/players.h"
#include "input/input_xbox.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_message.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	PLAYER_SIMULATION_NODE_TAG = 'play'
};

/* ---------- prototypes */

void scenario_build_bsp_switch_triggers(long tag_index, bool for_editing);

/* ---------- classes */

/* Walks through the scenario as a player. */
class c_player_simulation_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		bool can_handle = global_editor_facade->get_current_node_tag() == PLAYER_SIMULATION_NODE_TAG;

		if (can_handle)
		{
			havok_editor_scenery_changed();
			if (editor_is_switching_structure_bsp)
			{
				m_unit_index = player_get_unit_index_from_user_index(players_first_active_user());
			}
			else
			{
				unknown4 = NONE;
				m_unit_index = NONE;
				scenario_build_bsp_switch_triggers(global_scenario_index, false);
			}
		}

		return can_handle;
	}

	virtual void cleanup_handler()
	{
		if (!editor_is_switching_structure_bsp)
		{
			long user_index = players_first_active_user();
			long unit_index = player_get_unit_index_from_user_index(user_index);

			player_set_unit_index(player_index_from_user_index(user_index), NONE);
			player_input_enable(false);
			director_set_mode(_director_mode_editor);
			if (unit_index != NONE && editor_map_is_loaded)
			{
				object_delete(unit_index);
			}
			unknown4 = NONE;
			m_unit_index = NONE;
		}
	}

	virtual void process_post(game_view_message const &message)
	{
		long user_index = players_first_active_user();
		long unit_index = user_index != NONE ? player_get_unit_index_from_user_index(user_index) : NONE;

		switch (message.type)
		{
		case _game_view_message_key_down:
			switch (message.key)
			{
			case VK_TAB:
				spawn_player();
				director_set_mode(_director_mode_game);
				player_input_enable(true);
				input_flush();
				editor_set_game_focus();
				m_frames_without_tab = 0;
				break;
			}
			break;

		case _game_view_message_right_button_down:
			spawn_player();
			unit_index = user_index != NONE ? player_get_unit_index_from_user_index(user_index) : NONE;
			if (unit_index != NONE)
			{
				long object_index = object_get_ultimate_parent(unit_index);
				s_editor_collision_result result;

				if (editor_collision_test_vector(&message.ray_origin, &message.ray_vector, 0, object_index, &result))
				{
					object_set_position(object_index, &result.point, NULL, NULL, &result.location);
				}
			}
			break;

		case _game_view_message_left_button_down:
		{
			s_editor_collision_result result;

			if (editor_collision_test_vector(&message.ray_origin, &message.ray_vector,
				FLAG(_editor_collision_ignore_collision_planes_bit) | FLAG(_editor_collision_test_return_objects_bit), NONE, &result))
			{
				if (result.object_index != NONE)
				{
					object_get_type(result.object_index);
				}
			}
			break;
		}

		case _game_view_message_render:
			if (!editor_has_focus())
			{
				m_frames_without_tab += !input_key_frames_down(VK_TAB);
				if ((m_frames_without_tab > 2 && input_key_frames_down(VK_TAB) > 2) ||
					(m_unit_index != NONE && player_get_unit_index_from_user_index(players_first_active_user()) == NONE))
				{
					real_euler_angles3d angles;
					real_matrix4x3 matrix;

					m_unit_index = NONE;
					editor_release_game_focus();
					player_input_enable(false);
					director_set_mode(_director_mode_editor);
					matrix4x3_rotation_from_vectors(&matrix, &editor_render_camera.forward, &editor_render_camera.up);
					matrix4x3_rotation_to_angles(&matrix, &angles);
					editor_camera_set_focus(&editor_render_camera.position, (real_euler_angles2d const *)&angles);
				}
			}
			break;
		}
	}

	void spawn_player()
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			m_unit_index = player_get_unit_index_from_user_index(user_index);
			if (m_unit_index == NONE)
			{
				player_spawn_in_editor(player_index_from_user_index(players_first_active_user()));
				m_unit_index = player_get_unit_index_from_user_index(players_first_active_user());
			}
		}
	}

	/* set, never read */
	long unknown4;

	long m_unit_index;
	long m_frames_without_tab;
};

/* ---------- globals */

static c_player_simulation_game_view_message_handler global_player_simulation_game_view_message_handler;
