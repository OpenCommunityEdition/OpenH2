/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_collision_plane_picker.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_interface.h"
#include "sapien/editor_collision_planes.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection_helper.h"
#include "sapien/visible_object_collection.h"
#include "tag_files/tag_groups.h"

/* ---------- classes */

/* A plane has no place of its own: it is moved up and down where the mouse is. */
class c_editor_collision_plane_helper : public scenario_object_collection_helper
{
public:
	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		return false;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		orientation->forward = *global_forward3d;
		orientation->up = *global_up3d;
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return FLAG(0);
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		return true;
	}

	virtual bool is_visible(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		return false;
	}

	virtual bool ignore_environment_for_placement(tag_block_interface *block) const
	{
		return false;
	}

	virtual long get_flags(tag_block_interface *block) const
	{
		return FLAG(_editor_collision_ignore_collision_planes_bit);
	}
};

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> editor_collision_plane_helper(new c_editor_collision_plane_helper());

/* ---------- code */

void c_editor_collision_plane_move_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);

	s_editor_collision_plane const *collision_plane = TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, tool->get_focus_index(), s_editor_collision_plane);

	real_plane3d z_plane;

	z_plane.n = *global_up3d;
	z_plane.d = collision_plane->z;

	real t = vector_intersect_plane3d(&world_pos, &world_ray, &z_plane);
	real_point3d plane_point;

	point_from_line3d(&world_pos, &world_ray, t, &plane_point);
	m_translate_task.set_axis(*global_up3d);
	m_translate_task.set_position(plane_point);
	m_translate_task.initialize(screen_point);
}

void c_editor_collision_plane_move_task::move_to(create_tool_interface *tool, point2d const &screen_point)
{
	m_translate_task.move_to(screen_point);

	real offset = m_translate_task.get_offset();
	bit_vector const &selected_items = tool->get_selected_items();

	for (long plane_index = selected_items.first_set_flag(); plane_index != NONE; plane_index = selected_items.next_set_flag(plane_index))
	{
		TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, plane_index, s_editor_collision_plane)->z += offset;
	}
}

long c_editor_collision_plane_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;

	if (!realcmp(dot_product3d(&direction, global_up3d), 0.0f))
	{
		s_editor_collision_plane const *collision_plane = TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, object_index, s_editor_collision_plane);
		real_plane3d z_plane;
		real t;

		z_plane.n = *global_up3d;
		z_plane.d = collision_plane->z;
		t = vector_intersect_plane3d(&origin, &direction, &z_plane);

		if (IN_RANGE(t, 0.0f, 1.0f))
		{
			real_point3d hit_pt;

			point_from_line3d(&origin, &direction, t, &hit_pt);
			update_selection_type(&selection_type, 0, 0, origin, hit_pt, min_distsq);

			if (selection_type != NONE)
			{
				*hit_point = hit_pt;
			}
		}
	}

	return selection_type;
}

create_tool_move_task *c_editor_collision_plane_picker::get_move_task(long selection_type) const
{
	return &m_move_task;
}

bool c_editor_collision_plane_picker::is_valid_selection_type(long type) const
{
	return type == 0;
}

bool c_editor_collision_plane_picker::suppress_modifier_keys_for_selection() const
{
	return false;
}

bool c_editor_collision_plane_picker::ignore_sphere_center_for_culling() const
{
	return true;
}

unsigned long c_editor_collision_plane_picker::get_collision_flags() const
{
	return FLAG(_editor_collision_ignore_collision_planes_bit);
}

long c_editor_collision_plane_picker::get_default_type() const
{
	return 0;
}

bool c_editor_collision_plane_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, object_index, s_editor_collision_plane)->z = collision.point.z;

	return true;
}

void c_editor_collision_plane_picker::position_object(long object_index, s_editor_collision_result const &collision) const
{
}

bool c_editor_collision_plane_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	return false;
}

void c_editor_collision_plane_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
}

long c_editor_collision_plane_picker::get_picker_count() const
{
	return 1;
}
