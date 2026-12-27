/* ---------- headers */

#include "stdafx.h"
#include "sapien/trigger_volume_picker.h"
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_interface.h"
#include "sapien/create_tool_move_task.h"
#include "sapien/create_tool_old_markers.h"
#include "sapien/editor_save.h"
#include "sapien/game_view_interface.h"
#include "sapien/oriented_bounding_box_helpers.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\trigger_volume_picker.cpp"

enum
{
	NUMBER_OF_TRIGGER_VOLUME_SIDES = 6
};

/* ---------- classes */

/* A trigger volume with its matrix and its extents in the world. */
class trigger_volume_picker_datum
{
public:
	trigger_volume_picker_datum(long trigger_volume_index, scenario_trigger_volume const &volume);

	real_matrix4x3 matrix;
	real_vector3d extents;
	real_vector3d world_extents;
	real_rectangle3d bounds;

	bool vector_intersects_side(long side, real_point3d const *point, real_vector3d const *vector, real_point3d *hit_point) const;
};

/* Moves one side of a trigger volume along its axis. */
class trigger_volume_move_side_task : public create_tool_default_move_task
{
public:
	trigger_volume_move_side_task(scenario_object_collection &collection) :
		m_collection(collection)
	{
	}

	void set_side(long side)
	{
		m_side = side;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

	simple_axis_translate_task m_translate_task;
	real_point3d m_hit_point;
	real_vector3d m_normal;
	long m_side;
	scenario_object_collection &m_collection;
};

/* ---------- globals */

extern tag_block_definition scenario_trigger_volume_block;

/* ---------- code */

trigger_volume_picker_datum::trigger_volume_picker_datum(long trigger_volume_index, scenario_trigger_volume const &volume) :
	extents(volume.extents),
	world_extents(volume.extents)
{
	bounds.x0 = 0.0f;
	bounds.y0 = 0.0f;
	bounds.z0 = 0.0f;
	bounds.x1 = extents.i;
	bounds.y1 = extents.j;
	bounds.z1 = extents.k;

	if (!scenario_trigger_volume_get_matrix(trigger_volume_index, &matrix))
	{
		matrix4x3_from_point_and_vectors(&matrix, &volume.position, &volume.forward, &volume.up);
	}

	matrix4x3_transform_vector(&matrix, &extents, &world_extents);
}

trigger_volume_picker::trigger_volume_picker(scenario_object_collection &collection) :
	m_collection(collection),
	m_move_side_task(new trigger_volume_move_side_task(collection))
{
}

static bool trigger_volume_side_hit_test(trigger_volume_picker_datum const &datum, long side, real_point3d const *point, real_vector3d const *vector, real_point3d *hit_point)
{
	return datum.vector_intersects_side(side, point, vector, hit_point);
}

bool trigger_volume_picker_datum::vector_intersects_side(long side, real_point3d const *point, real_vector3d const *vector, real_point3d *hit_point) const
{
	return vector_intersects_bounding_box_face(point, vector, &matrix, &bounds, side, hit_point);
}

long trigger_volume_picker::get_default_type() const
{
	return 0;
}

long trigger_volume_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;

	if (marker_config.custom)
	{
		trigger_volume_picker_datum datum(object_index, *(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));
		long side;
		real_point3d hit_pt;

		for (side = 0; side < 
NUMBER_OF_TRIGGER_VOLUME_SIDES; side++)
		{
			if (trigger_volume_side_hit_test(datum, side, &origin, &direction, &hit_pt))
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
	match_line_base(140);
	match_assert(THIS_FILE, __LINE__Var + 1, is_valid_selection_type(selection_type));

	m_move_side_task->set_side(selection_type);

	return m_move_side_task.get();
}

bool trigger_volume_picker::is_valid_selection_type(long selection_type) const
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

bool trigger_volume_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	return true;
}

void trigger_volume_picker::position_object(long object_index, s_editor_collision_result const &collision) const
{
}

bool trigger_volume_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_line_base(179);
	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, radius);

	trigger_volume_picker_datum datum(object_index, *(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));

	*radius = magnitude3d(&datum.world_extents) / 2.0;
	point_from_line3d(&datum.matrix.position, &datum.world_extents, 0.5f, position);

	return true;
}

void trigger_volume_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	trigger_volume_picker_datum datum(object_index, *(scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block));

	render_bounding_box_faces(&datum.matrix, &datum.bounds, selected_type, selected, highlighted);
}

long trigger_volume_picker::get_picker_count() const
{
	return NUMBER_OF_TRIGGER_VOLUME_SIDES;
}

void trigger_volume_move_side_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	long object_index = tool->get_focus_index();
	real_point3d world_pos;
	real_vector3d world_vec;
	scenario_trigger_volume *volume = (scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block);
	trigger_volume_picker_datum datum(object_index, *volume);

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
	datum.vector_intersects_side(m_side, &world_pos, &world_vec, &m_hit_point);

	long axis = m_side / 2;
	long far_side = m_side % 2;
	real_vector3d local_ray;

	csmemset(&local_ray, 0, sizeof(local_ray));
	local_ray.n[axis] = (real)(far_side ? 1 : -1);
	matrix4x3_transform_vector(&datum.matrix, &local_ray, &m_normal);

	m_translate_task.set_axis(m_normal);
	m_translate_task.set_position(m_hit_point);
	m_translate_task.initialize(screen_point);
}

void trigger_volume_move_side_task::move_to(create_tool_interface *tool, point2d const &screen_point)
{
	long object_index = tool->get_focus_index();
	long axis = m_side / 2;
	long far_side = m_side % 2;

	m_translate_task.move_to(screen_point);

	real distance = m_translate_task.get_offset();
	scenario_trigger_volume *volume = (scenario_trigger_volume *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_trigger_volume_block);

	if (volume->extents.n[axis] + distance < marker_config.collision_radius)
	{
		distance = marker_config.collision_radius - volume->extents.n[axis];
	}

	volume->extents.n[axis] += distance;

	if (!far_side)
	{
		trigger_volume_picker_datum datum(object_index, *volume);

		point_from_line3d(&volume->position, &datum.matrix.forward + axis, (-distance), &volume->position);
	}

	editor_set_modified(NONE, true);
}
