/* ---------- headers */

#include "stdafx.h"
#include "sapien/trigger_volume_picker.h"

#include "math/real_math.h"
#include "render/old_render_debug.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_interface.h"
#include "sapien/create_tool_move_task.h"
#include "sapien/editor_save.h"
#include "sapien/game_view_interface.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/scenario_object_collection.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"

/* ---------- constants */

#define THIS_FILE "trigger_volume_picker.cpp"

enum
{
	NUMBER_OF_TRIGGER_VOLUME_SIDES = 6
};

/* ---------- types */

/* A trigger volume with its matrix and its extents in the world. */
class trigger_volume_picker_datum
{
public:
	trigger_volume_picker_datum(scenario_trigger_volume const &volume) :
		extents(volume.bounding_box.extents),
		world_extents(volume.bounding_box.extents)
	{
		matrix4x3_from_point_and_vectors(&matrix, &volume.bounding_box.position, &volume.bounding_box.forward, &volume.bounding_box.up);
		matrix4x3_transform_vector(&matrix, &extents, &world_extents);
	}

	bool get_point_on_side(int side, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point) const;

	real_matrix4x3 matrix;
	real_vector3d extents;
	real_vector3d world_extents;
};

/* Moves one side of a trigger volume along its axis. */
class trigger_volume_move_side_task : public create_tool_move_task
{
public:
	trigger_volume_move_side_task(scenario_object_collection &collection) :
		m_collection(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

	real_point3d m_hit_point;
	long m_side;
	scenario_object_collection &m_collection;
};

/* ---------- code */

trigger_volume_picker::trigger_volume_picker(scenario_object_collection &collection) :
	m_collection(collection),
	m_move_side_task(new trigger_volume_move_side_task(collection))
{
}

long trigger_volume_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;

	if (marker_config.custom)
	{
		trigger_volume_picker_datum datum(*(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));
		real_point3d hit_pt;

		for (long side = 0; side < NUMBER_OF_TRIGGER_VOLUME_SIDES; side++)
		{
			if (datum.get_point_on_side(side, origin, direction, &hit_pt))
			{
				update_selection_type(&selection_type, 0, side, origin, hit_pt, min_distsq);
			}
		}

		if (selection_type != NONE)
		{
			*hit_point = hit_pt;
		}
	}

	return selection_type;
}

create_tool_move_task *trigger_volume_picker::get_move_task(long selection_type) const
{
	match_assert(THIS_FILE, 117, is_valid_type(selection_type));

	m_move_side_task->m_side = selection_type;

	return m_move_side_task.get();
}

bool trigger_volume_picker::is_valid_type(long selection_type) const
{
	return selection_type >= 0 && selection_type < NUMBER_OF_TRIGGER_VOLUME_SIDES;
}

bool trigger_volume_picker::suppress_modifier_keys_for_selection() const
{
	return false;
}

bool trigger_volume_picker::ignore_sphere_center_for_culling() const
{
	return true;
}

void trigger_volume_picker::initialize_object(long object_index, collision_result const &collision) const
{
	m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block);
}

void trigger_volume_picker::position_object(long object_index, collision_result const &collision) const
{
}

void trigger_volume_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_assert(THIS_FILE, 158, position);
	match_assert(THIS_FILE, 159, radius);

	trigger_volume_picker_datum datum(*(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));

	*radius = magnitude3d(&datum.world_extents) * 0.5f;
	point_from_line3d(&datum.matrix.position, &datum.world_extents, 0.5f, position);
}

void trigger_volume_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	real_argb_color color = selected ? *global_real_argb_green : *global_real_argb_red;

	color.alpha = 0.2f;

	trigger_volume_picker_datum datum(*(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));
	real_vector3d camera_vector;

	vector_from_points3d(&camera_position, &datum.matrix.position, &camera_vector);

	for (long side = 0; side < NUMBER_OF_TRIGGER_VOLUME_SIDES; side++)
	{
		real_vector3d edges[2] = { 0.0f };
		real_point3d points[4];
		short far_side = side % 2;
		short axis = side / 2;

		if (far_side)
		{
			point_from_line3d(&datum.matrix.position, &datum.world_extents, 1.0f, &points[0]);
			edges[0].n[(axis + 1) % 3] = -datum.extents.n[(axis + 1) % 3];
			edges[1].n[(axis + 2) % 3] = -datum.extents.n[(axis + 2) % 3];
		}
		else
		{
			points[0] = datum.matrix.position;
			edges[0].n[(axis + 1) % 3] = datum.extents.n[(axis + 1) % 3];
			edges[1].n[(axis + 2) % 3] = datum.extents.n[(axis + 2) % 3];
		}

		matrix4x3_transform_vector(&datum.matrix, &edges[0], &edges[0]);
		matrix4x3_transform_vector(&datum.matrix, &edges[1], &edges[1]);
		point_from_line3d(&points[0], &edges[0], 1.0f, &points[1]);
		point_from_line3d(&points[1], &edges[1], 1.0f, &points[2]);
		point_from_line3d(&points[2], &edges[0], -1.0f, &points[3]);

		if ((selected || highlighted) && side == selected_type)
		{
			real_argb_color selected_color = *global_real_argb_red;

			selected_color.alpha = 0.4f;
			OLD_render_debug_polygon(points, 4, &selected_color);
		}
		else
		{
			real_vector3d local_normal;
			real_vector3d normal;

			OLD_render_debug_polygon(points, 4, &color);
			csmemset(&local_normal, 0, sizeof(local_normal));
			local_normal.n[axis] = (real)(far_side ? 1 : -1);
			matrix4x3_transform_vector(&datum.matrix, &local_normal, &normal);

			if (dot_product3d(&normal, &camera_vector) < 0.0f)
			{
				OLD_render_debug_polygon_edges(points, 4, selected ? global_real_argb_green : global_real_argb_red);
			}
		}
	}
}

long trigger_volume_picker::get_picker_count() const
{
	return NUMBER_OF_TRIGGER_VOLUME_SIDES;
}

bool trigger_volume_picker_datum::get_point_on_side(int side, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point) const
{
	match_assert(THIS_FILE, 258, hit_point);

	real_vector3d edges[2] = { 0.0f };
	real_point3d points[4];
	long axis = side / 2;
	long far_side = side % 2;
	real t;

	if (far_side)
	{
		point_from_line3d(&matrix.position, &world_extents, 1.0f, &points[0]);
		edges[0].n[(axis + 1) % 3] = -extents.n[(axis + 1) % 3];
		edges[1].n[(axis + 2) % 3] = -extents.n[(axis + 2) % 3];
	}
	else
	{
		points[0] = matrix.position;
		edges[0].n[(axis + 1) % 3] = extents.n[(axis + 1) % 3];
		edges[1].n[(axis + 2) % 3] = extents.n[(axis + 2) % 3];
	}

	matrix4x3_transform_vector(&matrix, &edges[0], &edges[0]);
	matrix4x3_transform_vector(&matrix, &edges[1], &edges[1]);
	point_from_line3d(&points[0], &edges[0], 1.0f, &points[1]);
	point_from_line3d(&points[1], &edges[1], 1.0f, &points[2]);
	point_from_line3d(&points[2], &edges[0], -1.0f, &points[3]);

	bool hit = vector_intersects_triangle3d(&origin, &direction, &points[0], &points[1], &points[2], &t, NULL, NULL) ||
		vector_intersects_triangle3d(&origin, &direction, &points[2], &points[3], &points[0], &t, NULL, NULL);

	if (hit)
	{
		point_from_line3d(&origin, &direction, t, hit_point);
	}

	return hit;
}

void trigger_volume_move_side_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	long object_index = tool->get_focus_index();
	trigger_volume_picker_datum datum(*(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));
	real_point3d world_pos;
	real_vector3d world_vec;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
	datum.get_point_on_side(m_side, world_pos, world_vec, &m_hit_point);
}

void trigger_volume_move_side_task::move_to(create_tool_interface *tool, point2d const &screen_point)
{
	long object_index = tool->get_focus_index();
	long axis = m_side / 2;
	long far_side = m_side % 2;
	real_point3d origin;
	real_vector3d direction;

	global_game_view->inverse_transform_screen_point(screen_point, &origin, &direction);

	scenario_trigger_volume *volume = (scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block);
	real_matrix4x3 matrix;
	real_vector3d local_normal;
	real_vector3d normal;

	matrix4x3_from_point_and_vectors(&matrix, &volume->bounding_box.position, &volume->bounding_box.forward, &volume->bounding_box.up);
	csmemset(&local_normal, 0, sizeof(local_normal));
	local_normal.n[axis] = (real)(far_side ? 1 : -1);
	matrix4x3_transform_vector(&matrix, &local_normal, &normal);

	real distance = find_closest_point_to_ray_from_ray(&m_hit_point, &normal, &origin, &direction);

	if (distance + volume->bounding_box.extents.n[axis] < marker_config.collision_radius)
	{
		distance = marker_config.collision_radius - volume->bounding_box.extents.n[axis];
	}

	volume->bounding_box.extents.n[axis] += distance;

	if (!far_side)
	{
		point_from_line3d(&volume->bounding_box.position, &normal, distance, &volume->bounding_box.position);
	}

	trigger_volume_picker_datum datum(*volume);

	datum.get_point_on_side(m_side, origin, direction, &m_hit_point);
	editor_set_modified(NONE, true);
}
