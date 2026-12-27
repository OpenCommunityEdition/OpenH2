/* ---------- headers */

#include "stdafx.h"

#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_script.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "math/real_math.h"
#include "objects/objects.h"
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

/* ---------- classes */

/* Lets the player play in the game view: the tab key takes and returns the controls, the right button moves the player,
   the left one selects an actor, or with the control key its squad, which the end key kills and the delete key erases. */
class c_player_simulation_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);
	virtual void cleanup_handler();

	void spawn_player();

	long selected_ai_index;
	long player_unit_index;
	long tab_key_up_count;
};

/* ---------- prototypes */

/* in havok.cpp, ai_debug.cpp and scenario.cpp; their headers lack them */
void havok_editor_scenery_changed(void);
long ai_debug_object_get_actor(long object_index);
long ai_debug_actor_get_squad(long actor_index);
void ai_debug_select_actor_by_object(long object_index);
void scenario_build_bsp_switch_triggers(long tag_index, bool for_editing);

/* ---------- globals */

static c_player_simulation_game_view_message_handler global_player_simulation_game_view_message_handler;

/* ---------- code */

bool c_player_simulation_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == PLAYER_SIMULATION_NODE_TAG;

	if (can_handle)
	{
		havok_editor_scenery_changed();

		if (editor_is_switching_structure_bsp)
		{
			player_unit_index = players_user_is_active(players_first_active_user()) ? player_get(player_index_from_user_index(players_first_active_user()))->unit_index : NONE;
		}
		else
		{
			selected_ai_index = NONE;
			player_unit_index = NONE;
			scenario_build_bsp_switch_triggers(global_scenario_index, false);
		}
	}

	return can_handle;
}

void c_player_simulation_game_view_message_handler::cleanup_handler()
{
	if (!editor_is_switching_structure_bsp)
	{
		long user_index = players_first_active_user();
		long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

		player_set_unit_index(player_index_from_user_index(user_index), NONE);
		player_input_enable(false);
		director_set_mode(_director_mode_editor);

		if (unit_index != NONE && editor_map_is_loaded)
		{
			object_delete(unit_index);
		}

		selected_ai_index = NONE;
		player_unit_index = NONE;
	}
}

void c_player_simulation_game_view_message_handler::process_post(game_view_message const &message)
{
	long user_index = players_first_active_user();

	if (user_index != NONE && players_user_is_active(user_index))
	{
		player_get(player_index_from_user_index(user_index));
	}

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
			tab_key_up_count = 0;
			break;

		case VK_END:
			if (selected_ai_index != NONE)
			{
				ai_scripting_kill(selected_ai_index);
				selected_ai_index = NONE;
			}
			break;

		case VK_DELETE:
			if (selected_ai_index != NONE)
			{
				ai_scripting_erase(selected_ai_index);
				selected_ai_index = NONE;
			}
			break;
		}
		break;

	case _game_view_message_right_button_down:
		spawn_player();

		if (user_index != NONE)
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

			if (unit_index != NONE)
			{
				long parent_index = object_get_ultimate_parent(unit_index);
				editor_collision_result result;

				if (editor_collision_test_vector(&message.ray_origin, &message.ray_vector, 0, parent_index, &result))
				{
					object_set_position(parent_index, &result.point, NULL, NULL, &result.location);
				}
			}
		}
		break;

	case _game_view_message_left_button_down:
		{
			editor_collision_result result;

			if (editor_collision_test_vector(&message.ray_origin, &message.ray_vector, 12, NONE, &result) &&
				result.object_index != NONE &&
				TEST_MASK(FLAG(object_header_get(result.object_index)->type), FLAG(_object_type_biped) | FLAG(_object_type_vehicle) | FLAG(_object_type_creature)))
			{
				long actor_index = ai_debug_object_get_actor(result.object_index);

				if (actor_index != NONE)
				{
					if (editor_is_key_down(VK_CONTROL))
					{
						long squad_index = ai_debug_actor_get_squad(actor_index);

						ai_debug_select_squad(squad_index);
						selected_ai_index = squad_index & 0xffff;
					}
					else
					{
						ai_debug_select_actor_by_object(result.object_index);
						selected_ai_index = (actor_index & 0xffff) | FLAG(31);
					}
				}
			}
		}
		break;

	case _game_view_message_render:
		if (!editor_has_focus())
		{
			tab_key_up_count += input_key_frames_down(_key_tab) == 0;

			if ((tab_key_up_count > 2 && input_key_frames_down(_key_tab) > 2) ||
				(player_unit_index != NONE && (players_user_is_active(players_first_active_user()) ? player_get(player_index_from_user_index(players_first_active_user()))->unit_index : NONE) == NONE))
			{
				real_matrix4x3 matrix;
				real_euler_angles3d angles;

				player_unit_index = NONE;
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

void c_player_simulation_game_view_message_handler::spawn_player()
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		player_unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

		if (player_unit_index == NONE)
		{
			player_spawn_in_editor(player_index_from_user_index(players_first_active_user()));
			player_unit_index = players_user_is_active(players_first_active_user()) ? player_get(player_index_from_user_index(players_first_active_user()))->unit_index : NONE;
		}
	}
}
