/* ---------- headers */

#include "stdafx.h"
#include "sapien/ai_hint_well_picker.h"

#include "ai/ai.h"
#include "ai/ai_hint_definitions.h"
#include "ai/path.h"
#include "sapien/ai_hint_point_task.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/render_z_fail_primitives.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_POINTS_PER_WELL_HINT = 200,

	/* the numbers of the pickers: the task that draws new points, then one for each point */
	_well_hint_picker_draw = 0,
	_well_hint_picker_first_point,
	_well_hint_picker_last_point = MAXIMUM_POINTS_PER_WELL_HINT,
	NUMBER_OF_WELL_HINT_PICKERS
};

/* ---------- prototypes */

void render_well_hint(user_hint_well *well);

/* ---------- globals */

extern tag_block_definition user_hint_well_block;

/* ---------- classes */

template<> class c_ai_hint_traits<user_hint_well>
{
public:
	static ai_point3d *get_point(user_hint_well *hint, long point_index)
	{
		return &TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_well_point)->position;
	}
};

template<> inline user_hint_well *c_ai_hint_point_task<user_hint_well, c_ai_hint_traits<user_hint_well> >::get_hint(create_tool_interface *tool)
{
	return (user_hint_well *)m_collection.get_element_direct_only_use_for_extreme_measures(tool->get_focus_index(), &user_hint_well_block);
}

class c_ai_hint_well_point_task : public c_ai_hint_point_task<user_hint_well, c_ai_hint_traits<user_hint_well> >
{
public:
	c_ai_hint_well_point_task(scenario_object_collection &collection) :
		c_ai_hint_point_task<user_hint_well, c_ai_hint_traits<user_hint_well> >(collection)
	{
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		c_ai_hint_point_task<user_hint_well, c_ai_hint_traits<user_hint_well> >::move_to(tool, point, done);
		if (done)
		{
			simple_free_move_task *task = &m_free_move_task;
			editor_collision_result collision;

			task->get_collision_point(&collision);
			ai_handle_well_point_move((short)tool->get_focus_index(), (short)m_point_index, &collision.plane.n);
		}

		return this;
	}
};

class c_ai_hint_well_point_move_position_task : public c_ai_hint_well_point_task
{
public:
	c_ai_hint_well_point_move_position_task(scenario_object_collection &collection) :
		c_ai_hint_well_point_task(collection)
	{
	}

	virtual interaction_task<create_tool_interface> *move_to(create_tool_interface *tool, point2d const &point, bool done)
	{
		interaction_task<create_tool_interface> *task = c_ai_hint_well_point_task::move_to(tool, point, done);

		if (done)
		{
			task = NULL;
		}

		return task;
	}
};

/* The left button ends the hint, the right one adds another point to it. */
class c_ai_hint_well_point_draw_position_task : public c_ai_hint_well_point_task
{
public:
	c_ai_hint_well_point_draw_position_task(scenario_object_collection &collection) :
		c_ai_hint_well_point_task(collection)
	{
	}

	virtual interaction_task<create_tool_interface> *on_left_button_down(create_tool_interface *user_interface, point2d const &point)
	{
		return move_to(user_interface, point, false);
	}

	virtual interaction_task<create_tool_interface> *on_right_button_down(create_tool_interface *user_interface, point2d const &point)
	{
		return move_to(user_interface, point, false);
	}

	virtual interaction_task<create_tool_interface> *on_left_button_up(create_tool_interface *user_interface, point2d const &point)
	{
		move_to(user_interface, point, true);

		return NULL;
	}

	virtual interaction_task<create_tool_interface> *on_right_button_up(create_tool_interface *user_interface, point2d const &point)
	{
		interaction_task<create_tool_interface> *task = move_to(user_interface, point, true);

		m_point_index = tag_block_duplicate_element(&get_hint(user_interface)->points, m_point_index);

		return task;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &point)
	{
		set_point_index(0);
		c_ai_hint_well_point_task::initialize(tool, point);
	}
};

/* ---------- code */

user_hint_well *c_ai_hint_well_picker::get_hint(long object_index) const
{
	return (user_hint_well *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &user_hint_well_block);
}

bool c_ai_hint_well_picker::is_valid_selection_type(long type) const
{
	return value_in_range<long>(type, 0, NUMBER_OF_WELL_HINT_PICKERS - 1);
}

long c_ai_hint_well_picker::get_picker_count() const
{
	return NUMBER_OF_WELL_HINT_PICKERS;
}

long c_ai_hint_well_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selected_type = NONE;

	if (object_index != NONE)
	{
		user_hint_well *hint = get_hint(object_index);
		real best_distance = REAL_MAX;
		long best_point_index = 0;

		for (long point_index = 0; point_index < hint->points.count; point_index++)
		{
			real_point3d hint_point;
			real distance;

			convert(*c_ai_hint_traits<user_hint_well>::get_point(hint, point_index), &hint_point);
			distance = square_root(point_to_line_distance_squared3d(&hint_point, &origin, &direction));
			if (distance < best_distance)
			{
				best_distance = distance;
				best_point_index = point_index;
			}
		}

		real_point3d nearest_hint_point;

		convert(*c_ai_hint_traits<user_hint_well>::get_point(hint, best_point_index), &nearest_hint_point);

		bool hit = value_in_range<real>(fast_vector_intersection_with_sphere(&origin, &direction, &nearest_hint_point, editor_get_world_size(nearest_hint_point, 2.0f, 5.0f)), 0.0f, 1.05f);

		*hit_point = nearest_hint_point;
		*min_distsq = SQR(best_distance);

		selected_type = hit ? best_point_index + 1 : NONE;
	}

	return selected_type;
}

create_tool_move_task *c_ai_hint_well_picker::get_move_task(long selection_type) const
{
	if (selection_type == _well_hint_picker_draw)
	{
		return m_draw_position_task.get();
	}

	m_move_position_task->set_point_index(selection_type - _well_hint_picker_first_point);

	return m_move_position_task.get();
}

bool c_ai_hint_well_picker::initialize_object(long object_index, editor_collision_result const &collision) const
{
	if (object_index != NONE)
	{
		user_hint_well *hint = get_hint(object_index);

		tag_block_add_element(&hint->points);

		for (long point_index = 0; point_index < hint->points.count; point_index++)
		{
			convert_back(collision.point, &TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_well_point)->position);
		}
	}

	return object_index != NONE;
}

bool c_ai_hint_well_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	bool success = false;

	if (object_index != NONE)
	{
		user_hint_well *hint = get_hint(object_index);

		if (hint->points.count > 0)
		{
			real radius_squared = 0.0f;

			convert(TAG_BLOCK_GET_ELEMENT(&hint->points, 0, user_hint_well_point)->position, position);

			for (long point_index = 1; point_index < hint->points.count; point_index++)
			{
				real_point3d point;

				convert(TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_well_point)->position, &point);
				radius_squared = MAX(radius_squared, distance_squared3d(position, &point));
			}

			*radius = square_root(radius_squared);
			success = true;
		}
	}

	return success;
}

void c_ai_hint_well_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	if (object_index != NONE)
	{
		user_hint_well *hint = get_hint(object_index);

		if (highlighted || selected)
		{
			z_fail_transparent_marker_renderer renderer;

			if (value_in_range<long>(selected_type, _well_hint_picker_first_point, _well_hint_picker_last_point))
			{
				long point_index = selected_type - _well_hint_picker_first_point;

				if (PIN(point_index, 0, hint->points.count - 1) == point_index)
				{
					real_point3d point;

					convert(TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_well_point)->position, &point);
					renderer.render_handle(point, 2.0f, 5.0f, *global_real_argb_red, true);
				}
			}
		}

		render_well_hint(hint);
	}
}

c_ai_hint_well_picker::c_ai_hint_well_picker(scenario_object_collection &collection) :
	m_move_position_task(new c_ai_hint_well_point_move_position_task(collection)),
	m_draw_position_task(new c_ai_hint_well_point_draw_position_task(collection)),
	m_collection(collection)
{
}

c_ai_hint_well_picker::~c_ai_hint_well_picker()
{
}
