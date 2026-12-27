/* ---------- headers */

#include "stdafx.h"
#include "sapien/camera_point_game_view_message_handler.h"

#include "architect/h2alang/h2alang.h"
#include "camera/camera_scripting.h"
#include "camera/editor_flying_camera.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "sapien/cinema_save_dialog.h"
#include "sapien/cinematic_toolbox.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\camera_point_game_view_message_handler.cpp"

/* The texts are those of 2004: h2alang.dll, which has them now, is not at hand. */
enum
{
	_string_edit_selected_camera_point = 5005, /* "edit selected camera point" */
	_string_camera_point_none_selected, /* "<none selected>" */
	_string_camera_point_editing, /* "|n|nEditing camera point: %s|n" */
	_string_camera_point_relative_to, /* "Relative to: %s" */
	_string_camera_point_set, /* "camera point \"%s\" set!" */
	_string_camera_position, /* "camera position" */
	_string_camera_point_object_not_found /* "### WARNING couldn't find object '%s' to adjust camera placement for" */
};

enum
{
	/* scenario_cutscene_camera_point.flags */
	_scenario_cutscene_camera_point_relative_bit = 0,

	CAMERA_POINT_INTERPOLATION_TICKS = 10
};

/* ---------- globals */

extern tag_block_definition scenario_cutscene_camera_point_block;

static char const *camera_point_editing_flags_strings[NUMBER_OF_CAMERA_POINT_EDITING_FLAGS] =
{
	MAKEINTRESOURCEA(_string_edit_selected_camera_point)
};

flags_definition camera_point_editing_flags_definition = { NUMBER_OF_CAMERA_POINT_EDITING_FLAGS, camera_point_editing_flags_strings };
unsigned long global_camera_point_editing_flags_value = 0;

/* ---------- structures */

class camera_point_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.field_extractor->get_fields();
		bool can_handle = fields == scenario_cutscene_camera_point_block.current_field_set->field_ptr;

		if (can_handle)
		{
			old_use_roll = editor_camera_use_roll(true);
			relative_object_name_index = NONE;
			relative_object_render_ticks = 0;
		}

		return can_handle;
	}

	virtual void cleanup_handler()
	{
		relative_object_name_index = NONE;
		editor_camera_set_unit_focus(NONE);
		editor_camera_use_roll(old_use_roll);
	}

	virtual void process_post(game_view_message const &message)
	{
		bool update_view = true;
		tag_block_interface *block = message.field_extractor->get_tag_block();

		if (block)
		{
			block_interface_wrapper<scenario_cutscene_camera_point> camera_points(block);

			switch (message.type)
			{
			case _game_view_message_mouse_wheel:
				if (editor_is_key_down(VK_CONTROL))
				{
					long new_focus_index = PIN(message.focus_index - SGN(message.wheel_delta), NONE, block->count() - 1);

					message.view->select_item(new_focus_index, true);
				}
				break;
			case _game_view_message_set_selection:
				if (message.focus_index != NONE)
				{
					long object_index = object_index_from_name_index(relative_object_name_index);

					if (TEST_FLAG(camera_points[message.focus_index].flags, _scenario_cutscene_camera_point_relative_bit))
					{
						if (object_index != NONE)
						{
							editor_camera_set_unit_focus(object_index);
							editor_camera_set_position_and_roll(&camera_points[message.focus_index].position, &camera_points[message.focus_index].orientation);
							scripted_camera_set((short)message.focus_index, CAMERA_POINT_INTERPOLATION_TICKS, object_index);
						}
					}
					else
					{
						editor_camera_set_unit_focus(NONE);
						editor_camera_set_position_and_roll(&camera_points[message.focus_index].position, &camera_points[message.focus_index].orientation);
						scripted_camera_set((short)message.focus_index, CAMERA_POINT_INTERPOLATION_TICKS, NONE);
					}
				}
				update_view = false;
				break;
			case _game_view_message_render:
				render(message, camera_points);
				update_view = false;
				break;
			case _game_view_message_key_down:
				update_view = handle_key_press(message, camera_points);
				break;
			case _game_view_message_left_button_down:
			{
				short object_name_index = name_index_from_screen_point(message.mouse_position, true);

				if (object_name_index != NONE)
				{
					relative_object_name_index = object_name_index;
					relative_object_render_ticks = (short)game_seconds_to_ticks_round(0.5f);
					editor_camera_set_unit_focus(object_index_from_name_index(relative_object_name_index));
				}
				break;
			}
			case _game_view_message_right_button_down:
				relative_object_name_index = NONE;
				editor_camera_set_unit_focus(NONE);
				break;
			default:
				update_view = false;
				break;
			}
		}

		if (update_view)
		{
			message.view->update(true);
		}
	}

	void render(game_view_message const &message, block_interface_wrapper<scenario_cutscene_camera_point> &camera_points)
	{
		for (long index = 0; index < camera_points.size(); ++index)
		{
			long object_index = object_index_from_name_index(relative_object_name_index);
			object_datum *object = object_try_and_get(object_index);

			if (!TEST_FLAG(camera_points[index].flags, _scenario_cutscene_camera_point_relative_bit) || object)
			{
				real_matrix4x3 matrix;

				matrix4x3_rotation_from_angles(&matrix, camera_points[index].orientation.yaw, camera_points[index].orientation.pitch, camera_points[index].orientation.roll);
				matrix.position = camera_points[index].position;

				if (TEST_FLAG(camera_points[index].flags, _scenario_cutscene_camera_point_relative_bit))
				{
					real_matrix4x3 object_space;

					scripted_camera_get_relative_object_space(object_index, &object_space);
					matrix4x3_multiply(&object_space, &matrix, &matrix);
				}

				render_debug_matrix(true, &matrix, 0.5f);
				render_debug_string_at_point(&matrix.position, camera_points[index].name, global_real_argb_yellow);
			}
		}

		char const *camera_point_name = MAKEINTRESOURCEA(_string_camera_point_none_selected);

		if (message.focus_index != NONE)
		{
			camera_point_name = camera_points[message.focus_index].name;
		}

		if (relative_object_render_ticks)
		{
			real scale = game_ticks_to_seconds(relative_object_render_ticks) * 2.0f;

			relative_object_render_ticks = relative_object_render_ticks - 1;

			long object_index = object_index_from_name_index(relative_object_name_index);

			if (object_index != NONE)
			{
				real_point3d position;
				real radius;

				object_get_bounding_sphere(object_index, &position, &radius);
				radius *= scale;
				render_debug_sphere(true, &position, radius, global_real_argb_yellow);
			}
		}

		char temp[256];

		csnzprintf(temp, sizeof(temp), MAKEINTRESOURCEA(_string_camera_point_editing), camera_point_name);

		if (relative_object_name_index != NONE)
		{
			scenario_object_name const *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 230, global_scenario_get())->object_names, relative_object_name_index, scenario_object_name);

			csnzappendf(temp, sizeof(temp), MAKEINTRESOURCEA(_string_camera_point_relative_to), object_name->name);
		}

		render_debug_string(temp);
	}

	bool handle_key_press(game_view_message const &message, block_interface_wrapper<scenario_cutscene_camera_point> &camera_points)
	{
		bool handled = false;

		if (camera_points.can_edit())
		{
			handled = true;

			switch (message.key)
			{
			case VK_SPACE:
				if (message.focus_index != NONE && TEST_FLAG(global_camera_point_editing_flags_value, _camera_point_editing_edit_selected_bit))
				{
					scenario_cutscene_camera_point &camera_point = camera_points[message.focus_index];
					real_matrix4x3 matrix;

					camera_point.position = editor_render_camera.position;
					matrix4x3_rotation_from_vectors(&matrix, &editor_render_camera.forward, &editor_render_camera.up);
					matrix4x3_rotation_to_angles(&matrix, &camera_point.orientation);
					adjust_camera_placement(&camera_point);
					console_printf(MAKEINTRESOURCEA(_string_camera_point_set), camera_point.name);
					editor_set_modified(NONE, true);
				}
				else
				{
					CCinemaSaveDlg camera_save;

					camera_save.m_type = MAKEINTRESOURCEA(_string_camera_position);

					if (camera_save.DoModal() == IDOK)
					{
						long camera_point_index = message.view->add_item();

						if (camera_point_index != NONE)
						{
							scenario_cutscene_camera_point &camera_point = camera_points[camera_point_index];
							real_matrix4x3 matrix;

							csstrnzcpy(camera_point.name, c_string_converter(camera_save.m_name).get_utf8(), sizeof(camera_point.name));
							camera_point.position = editor_render_camera.position;
							matrix4x3_rotation_from_vectors(&matrix, &editor_render_camera.forward, &editor_render_camera.up);
							matrix4x3_rotation_to_angles(&matrix, &camera_point.orientation);
							message.view->select_item(camera_point_index, true);
							adjust_camera_placement(&camera_point);
						}
					}
				}
				break;
			default:
				handled = false;
				break;
			}
		}

		return handled;
	}

	void adjust_camera_placement(scenario_cutscene_camera_point *camera_point)
	{
		SET_FLAG(camera_point->flags, _scenario_cutscene_camera_point_relative_bit, relative_object_name_index != NONE);

		if (relative_object_name_index != NONE)
		{
			long object_index = object_index_from_name_index(relative_object_name_index);

			object_datum *object = object_try_and_get(object_index);

			if (object)
			{
				real_matrix4x3 object_space;
				real_matrix4x3 inverse_object_space;
				real_matrix4x3 camera_space;

				scripted_camera_get_relative_object_space(object_index, &object_space);
				matrix4x3_inverse(&object_space, &inverse_object_space);
				matrix4x3_rotation_from_angles(&camera_space, camera_point->orientation.yaw, camera_point->orientation.pitch, camera_point->orientation.roll);
				camera_space.position = camera_point->position;
				matrix4x3_multiply(&inverse_object_space, &camera_space, &camera_space);
				matrix4x3_rotation_to_angles(&camera_space, &camera_point->orientation);
				camera_point->position = camera_space.position;
			}
			else
			{
				scenario_object_name const *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 337, global_scenario_get())->object_names, relative_object_name_index, scenario_object_name);

				console_printf(MAKEINTRESOURCEA(_string_camera_point_object_not_found), object_name->name);
			}
		}
	}

	bool unknown_04;
	bool old_use_roll;
	short relative_object_name_index;
	short relative_object_render_ticks;
};

static camera_point_game_view_message_handler global_camera_point_game_view_message_handler;
