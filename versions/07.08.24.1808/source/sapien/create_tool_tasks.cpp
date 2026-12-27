/* ---------- headers */

#include "stdafx.h"
#include "sapien/create_tool_tasks.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "sapien/editor_facade.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_move_task.h"
#include "sapien/editor.h"
#include "sapien/game_view_interface.h"

/* ---------- constants */

enum
{
	k_rectangle_corner_count = 4
};

/* ---------- code */

no_selection_task::no_selection_task()
{
	m_bulk_selection_task = new bulk_selection_task;
}

no_selection_task::~no_selection_task()
{
	delete m_bulk_selection_task;
	m_bulk_selection_task = NULL;
}

interaction_task<create_tool_interface> *no_selection_task::on_left_button_down(create_tool_interface *user_interface, point2d const &point)
{
	real_point3d pos;
	real_vector3d ray;

	global_game_view->inverse_transform_screen_point(point, &pos, &ray);

	long current_selection_type = NONE;
	long item_index = user_interface->index_from_ray(pos, ray, &current_selection_type);
	interaction_task<create_tool_interface> *next_task = this;

	if (!marker_config.lock_selection || user_interface->get_focus_index() == NONE)
	{
		global_game_view->select_item(item_index, user_interface->suppress_modifier_keys_for_selection());

		if (!marker_config.lock_selection)
		{
			if (item_index != NONE && user_interface->get_focus_index() != NONE)
			{
				create_tool_move_task *move_task = user_interface->get_move_task(current_selection_type);

				if (move_task)
				{
					move_task->initialize(user_interface, point);
				}

				next_task = move_task;
			}
			else
			{
				next_task = m_bulk_selection_task;
				m_bulk_selection_task->initialize(user_interface, point, user_interface->get_selected_items().size());
			}
		}
	}
	else if (item_index != NONE && (item_index == user_interface->get_focus_index() || user_interface->get_selected_items().get_flag(item_index)))
	{
		create_tool_move_task *move_task = user_interface->get_move_task(current_selection_type);

		if (move_task)
		{
			move_task->initialize(user_interface, point);
		}

		next_task = move_task;
	}

	return next_task;
}

interaction_task<create_tool_interface> *no_selection_task::on_right_button_down(create_tool_interface *user_interface, point2d const &point)
{
	interaction_task<create_tool_interface> *next_task = NULL;
	real_point3d pos;
	real_vector3d ray;

	global_game_view->inverse_transform_screen_point(point, &pos, &ray);

	long item_index = NONE;
	long current_selection_type = NONE;

	if (TEST_FLAG(editor_get_modifier_keys(), _editor_modifier_key_control_bit))
	{
		item_index = user_interface->index_from_ray(pos, ray, &current_selection_type);
	}

	bool hit = item_index != NONE || global_game_view->ray_hits_structure(pos, ray, NULL);

	if (hit)
	{
		if (item_index != NONE)
		{
			/* the object under the cursor is copied */
			global_game_view->select_item(item_index, true);

			long new_index = global_game_view->add_item();

			if (new_index != NONE)
			{
				global_game_view->select_item(new_index, true);
				user_interface->set_selection_type(current_selection_type);

				create_tool_move_task *move_task = user_interface->get_move_task(current_selection_type);

				if (move_task)
				{
					move_task->initialize(user_interface, point);
				}

				next_task = move_task;
			}
		}
		else
		{
			long new_index = global_game_view->add_item();

			if (new_index != NONE)
			{
				global_game_view->select_item(new_index, user_interface->suppress_modifier_keys_for_selection());

				long new_selection_type = user_interface->position_item(new_index, pos, ray);

				if (new_selection_type != NONE)
				{
					user_interface->set_selection_type(new_selection_type);

					create_tool_move_task *move_task = user_interface->get_move_task(new_selection_type);

					if (move_task)
					{
						move_task->initialize(user_interface, point);
					}

					next_task = move_task;
				}
			}
		}
	}

	return next_task;
}

interaction_task<create_tool_interface> *no_selection_task::on_mouse_move(create_tool_interface *user_interface, point2d const &point)
{
	real_point3d pos;
	real_vector3d ray;
	long current_selection_type = NONE;

	global_game_view->inverse_transform_screen_point(point, &pos, &ray);

	long item_index = user_interface->index_from_ray(pos, ray, &current_selection_type);

	if (!marker_config.lock_selection
		|| item_index == user_interface->get_focus_index()
		|| user_interface->get_focus_index() == NONE
		|| item_index != NONE && user_interface->get_selected_items().get_flag(item_index))
	{
		user_interface->set_hilight_index(item_index);
		user_interface->set_selection_type(current_selection_type);
	}
	else
	{
		user_interface->set_selection_type(NONE);
	}

	return this;
}

interaction_task<create_tool_interface> *create_tool_default_move_task::on_mouse_move(create_tool_interface *user_interface, point2d const &point)
{
	move_to(user_interface, point);
	global_game_view->update(false);

	return this;
}

interaction_task<create_tool_interface> *create_tool_default_move_task::on_left_button_up(create_tool_interface *user_interface, point2d const &point)
{
	return NULL;
}

interaction_task<create_tool_interface> *create_tool_default_move_task::on_right_button_up(create_tool_interface *user_interface, point2d const &point)
{
	return NULL;
}

void create_tool_default_move_task::render(create_tool_interface *user_interface)
{
	debug_render();
}

void bulk_selection_task::initialize(create_tool_interface *user_interface, point2d const &point, long item_count)
{
	m_first_corner = point;
	m_last_corner = m_first_corner;
	m_selected_items.resize(item_count);
	m_item_positions.resize(item_count);
	m_visible_items.resize(item_count);
	m_visible_items.clear();

	for (long item_index = 0; item_index < item_count; item_index++)
	{
		m_visible_items[item_index] = user_interface->get_item_screen_position(item_index, &m_item_positions[item_index]);
	}
}

interaction_task<create_tool_interface> *bulk_selection_task::on_mouse_move(create_tool_interface *user_interface, point2d const &point)
{
	select_items(point, false);

	return this;
}

interaction_task<create_tool_interface> *bulk_selection_task::on_left_button_up(create_tool_interface *user_interface, point2d const &point)
{
	select_items(point, true);

	return NULL;
}

interaction_task<create_tool_interface> *bulk_selection_task::on_right_button_up(create_tool_interface *user_interface, point2d const &point)
{
	select_items(point, true);

	return NULL;
}

void bulk_selection_task::select_items(point2d const &point, bool finished)
{
	real_rectangle2d bounds;

	m_last_corner = point;
	m_selected_items.clear();
	bounds.x0 = MIN(m_first_corner.x, m_last_corner.x);
	bounds.x1 = MAX(m_first_corner.x, m_last_corner.x);
	bounds.y0 = MIN(m_first_corner.y, m_last_corner.y);
	bounds.y1 = MAX(m_first_corner.y, m_last_corner.y);

	long item_index = m_visible_items.next_set_flag(NONE);

	while (item_index != NONE)
	{
		m_selected_items[item_index] = point_in_rectangle2d(&m_item_positions[item_index], &bounds);
		item_index = m_visible_items.next_set_flag(item_index);
	}

	global_game_view->select_multiple_items(m_selected_items, finished, false);
}

void bulk_selection_task::render(create_tool_interface *user_interface)
{
	real_point3d pos[k_rectangle_corner_count];
	point2d cursor[k_rectangle_corner_count];
	long index;

	cursor[0].x = m_first_corner.x;
	cursor[0].y = m_first_corner.y;
	cursor[1].x = m_last_corner.x;
	cursor[1].y = m_first_corner.y;
	cursor[2].x = m_last_corner.x;
	cursor[2].y = m_last_corner.y;
	cursor[3].x = m_first_corner.x;
	cursor[3].y = m_last_corner.y;

	for (index = 0; index < k_rectangle_corner_count; index++)
	{
		real_vector3d vec;

		global_game_view->inverse_transform_screen_point(cursor[index], &pos[index], &vec);
		point_from_line3d(&pos[index], &vec, (editor_render_camera.z_near + 0.001f) / dot_product3d(&vec, &editor_render_camera.forward), &pos[index]);
	}

	for (index = 0; index < k_rectangle_corner_count; index++)
	{
		render_debug_line(true, &pos[index], &pos[(index + 1) % k_rectangle_corner_count], global_real_argb_yellow);
	}
}
