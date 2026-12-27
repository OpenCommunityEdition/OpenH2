/* ---------- headers */

#include "stdafx.h"
#include "math/color_math.h"
#include "decorators/decorator_brushes.h"
#include "decorators/decorators.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/decorator_brush_options.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"

/* ---------- constants */

enum
{
	PROJECTED_DECAL_NODE_TAG = 'prdc',
	DECORATOR_NODE_TAG = 'deco'
};

/* What the pressed buttons of the mouse do. The original names are not known. */
enum
{
	_decorator_paint_task_none = 0,
	_decorator_paint_task_brush,

	NUMBER_OF_DECORATOR_PAINT_TASKS
};

/* ---------- classes */

/* Updates the projected decals of the decorators when their fields are edited. */
class c_decorator_projected_decal_field_edit_message_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);

	virtual void cleanup_handler()
	{
	}
};

/* Paints decorators with the brushes of the two buttons of the mouse, and shows the brushes. */
class c_decorator_paint_game_view_message_handler :
	public self_registered_game_view_message_handler,
	public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);

	virtual void post_handler<game_view_message, game_view_message_descriptor>::cleanup_handler()
	{
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);

	virtual void post_handler<field_editing_message, field_editing_descriptor>::cleanup_handler()
	{
	}

	long task;
};

/* ---------- globals */

static c_decorator_projected_decal_field_edit_message_handler global_decorator_projected_decal_field_edit_message_handler;
static c_decorator_paint_game_view_message_handler global_decorator_paint_game_view_message_handler;

/* ---------- code */

bool c_decorator_projected_decal_field_edit_message_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == PROJECTED_DECAL_NODE_TAG;

	return can_handle;
}

void c_decorator_projected_decal_field_edit_message_handler::process_post(field_editing_message const &message)
{
	if (message.type == _field_editing_message_views_updated || message.type == _field_editing_message_data_changed)
	{
		c_decorator_placement_definition &placement = c_decorator_placement_definition::get_for_editing();

		for (long decal_index = message.items.last_set_flag(); decal_index != NONE; decal_index = message.items.prev_set_flag(decal_index))
		{
			placement.update_projected_decal(placement.get_projected_decal(decal_index), decal_index);
		}
	}
}

bool c_decorator_paint_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == DECORATOR_NODE_TAG;

	task = _decorator_paint_task_none;

	return can_handle;
}

void c_decorator_paint_game_view_message_handler::process_post(game_view_message const &message)
{
	if (message.mouse_in_view)
	{
		switch (message.type)
		{
		case _game_view_message_update:
			{
				long old_task = task;

				if (editor_is_key_down(VK_LBUTTON) || editor_is_key_down(VK_RBUTTON))
				{
					task = _decorator_paint_task_brush;
				}
				else
				{
					task = _decorator_paint_task_none;
				}

				if (old_task != task)
				{
					if (task == _decorator_paint_task_none)
					{
						decorator_brush_finish();
					}
					else if (task == _decorator_paint_task_brush)
					{
						decorator_brush_clear_undo();
						decorator_brush_set((byte)g_decorator_paint_options.decorator_set_index, (byte)g_decorator_paint_options.decorator_class_index, (char)g_decorator_paint_options.decorator_permutation_index);
					}
				}

				if (task > _decorator_paint_task_none && decorator_placements_can_be_edited())
				{
					s_editor_collision_result result;

					if (editor_collision_test_vector(&message.ray_origin, &message.ray_vector, 0, NONE, &result))
					{
						decorator_brush_apply(&result.point, &result.plane.n, editor_is_key_down(VK_LBUTTON), editor_is_key_down(VK_RBUTTON));
					}
				}
			}
			break;

		case _game_view_message_render:
			{
				s_editor_collision_result result;

				decorator_brush_set((byte)g_decorator_paint_options.decorator_set_index, (byte)g_decorator_paint_options.decorator_class_index, (char)g_decorator_paint_options.decorator_permutation_index);

				if (editor_collision_test_vector(&message.ray_origin, &message.ray_vector, 0, NONE, &result))
				{
					real left_radius = decorator_brush_get_radius(&g_decorator_paint_options.left_button_brush);

					if (decorator_brush_affects_all_decorators(&g_decorator_paint_options.left_button_brush))
					{
						decorator_brush_debug_render(&result.point, &result.plane.n, left_radius, global_real_argb_red, g_decorator_paint_options.left_button_brush.brush_type == _decorator_brush_eraser);
					}

					render_debug_circle(false, &result.point, &result.plane.n, left_radius, global_real_argb_red);

					real right_radius = decorator_brush_get_radius(&g_decorator_paint_options.right_button_brush);

					if (decorator_brush_affects_all_decorators(&g_decorator_paint_options.right_button_brush))
					{
						decorator_brush_debug_render(&result.point, &result.plane.n, right_radius, global_real_argb_purple, g_decorator_paint_options.right_button_brush.brush_type == _decorator_brush_eraser);
					}

					render_debug_circle(false, &result.point, &result.plane.n, right_radius, global_real_argb_purple);
				}
			}
			break;
		}
	}
}

bool c_decorator_paint_game_view_message_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == DECORATOR_NODE_TAG;

	return can_handle;
}

void c_decorator_paint_game_view_message_handler::process_post(field_editing_message const &message)
{
	if (message.type == _field_editing_message_undone)
	{
		decorator_brush_undo();
	}
}
