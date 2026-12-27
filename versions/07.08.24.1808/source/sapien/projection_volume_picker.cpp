/* ---------- headers */

#include "stdafx.h"
#include "sapien/projection_volume_picker.h"

#include "decorators/decorator_projected_decals.h"
#include "decorators/decorators.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_interface.h"
#include "sapien/create_tool_move.h"
#include "sapien/editor_facade.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/oriented_bounding_box_helpers.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "sapien/utility_wrappers.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\projection_volume_picker.cpp"

enum
{
	/* use the usual handle that moves an object freely */
	_projection_volume_generic_free_move_bit = 0
};

/* ---------- globals */

extern tag_block_definition decorator_projected_decal_block;

static tag_block_definition *projection_volume_block = &decorator_projected_decal_block;
static unsigned long projection_volume_flags;

/* ---------- code */

/* The names of these two are ours. */
static void projection_volume_get_extent(real_vector3d *extent, s_decorator_projected_decal const *volume)
{
	match_line_base(25);
	match_assert(THIS_FILE, __LINE__Var + 1, extent);

	*extent = volume->extents;
}

static void projection_volume_set_extent(real_vector3d const &extent, s_decorator_projected_decal *volume)
{
	match_line_base(32);
	match_assert(THIS_FILE, __LINE__Var + 1, volume);

	volume->extents = extent;
}

/* ---------- classes */

/* Moves the selected boxes and turns each of them as much as the surface below it changes. */
class c_projection_volume_surface_move_task : public generic_free_move_task
{
public:
	c_projection_volume_surface_move_task(scenario_object_collection &collection) :
		generic_free_move_task(collection)
	{
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		array_template<real_vector3d> m_surface_normals;

		{
			set_flag_iterator<bit_vector> selected_items(tool->get_selected_items());

			m_surface_normals.resize(tool->get_selected_items().set_flag_count());

			selected_items.reset();

			long normal_index = 0;

			while (selected_items.next())
			{
				real_point3d position;

				get_collection().position_from_index(selected_items.get_index(), &position);

				if (!get_surface_normal(&position, m_surface_normals.get_element(normal_index)))
				{
					m_surface_normals.element(normal_index) = *global_up3d;
				}

				normal_index++;
			}
		}

		generic_free_move_task::move_to(tool, screen_point);

		{
			set_flag_iterator<bit_vector> selected_items(tool->get_selected_items());

			selected_items.reset();

			long normal_index = 0;

			while (selected_items.next())
			{
				real_point3d position;
				real_vector3d new_normal;
				game_object_orientation orientation;
				real_matrix4x3 normal_transform;

				get_collection().position_from_index(selected_items.get_index(), &position);

				if (!get_surface_normal(&position, &new_normal))
				{
					new_normal = *global_up3d;
				}

				get_collection().orientation_from_index(selected_items.get_index(), &orientation);
				matrix4x3_rotation_between_vectors(&normal_transform, m_surface_normals.get_element(normal_index), &new_normal);
				matrix4x3_transform_normal(&normal_transform, &orientation.forward, &orientation.forward);
				matrix4x3_transform_normal(&normal_transform, &orientation.up, &orientation.up);
				get_collection().set_item_orientation(selected_items.get_index(), orientation);
				m_surface_normals.element(normal_index) = new_normal;
				normal_index++;
			}
		}
	}
};

/* Moves one side of the box: the extent along its axis changes. */
class c_projection_volume_scale_task : public create_tool_default_move_task
{
public:
	c_projection_volume_scale_task(scenario_object_collection &collection) :
		m_collection(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		long focus_index = tool->get_focus_index();
		s_decorator_projected_decal *decal = (s_decorator_projected_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(focus_index, projection_volume_block);
		real_point3d position = decal->position;
		real_matrix4x3 transform;
		real_rectangle3d unused_bounds;

		decorator_build_decal_bounding_volume(*decal, &transform, &unused_bounds);

		real_vector3d axis = transform.basis[m_axis];

		scale_vector3d(&axis, (real)m_direction, &axis);
		/* The code shows that the extent is no plain variable here, probably the last part of a comma expression; what stood before it left no code. */
		point_from_line3d(&position, &axis, ((void)0, decal->extents.n[m_axis]), &position);
		m_translate_task.set_axis(transform.basis[m_axis]);
		m_translate_task.set_position(position);
		m_translate_task.initialize(screen_point);

		bit_vector const &selected_items = tool->get_selected_items();

		m_initial_extents.resize(selected_items.set_flag_count());

		for (long index = selected_items.first_set_flag(), extent_index = 0; index != NONE; index = selected_items.next_set_flag(index), extent_index++)
		{
			s_decorator_projected_decal const *selected_decal = (s_decorator_projected_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(focus_index, projection_volume_block);
			real_vector3d extent;

			projection_volume_get_extent(&extent, selected_decal);
			m_initial_extents.element(extent_index) = extent.n[m_axis];
		}

		m_offset = 0.0f;
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		m_translate_task.move_to(screen_point);
		m_offset += m_direction * m_translate_task.get_offset();

		bit_vector const &selected_items = tool->get_selected_items();

		for (long index = selected_items.first_set_flag(), extent_index = 0; index != NONE; index = selected_items.next_set_flag(index), extent_index++)
		{
			s_decorator_projected_decal *decal = (s_decorator_projected_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(index, projection_volume_block);
			real_vector3d extent;

			projection_volume_get_extent(&extent, decal);
			extent.n[m_axis] = FLOOR(m_initial_extents.element(extent_index) + m_offset, 0.0f);
			projection_volume_set_extent(extent, decal);
		}
	}

	void set_side(long face)
	{
		match_assert(THIS_FILE, 142, IN_RANGE(face, 0, k_number_of_bounding_box_faces-1));

		m_axis = face / 2;
		m_direction = face % 2 ? 1 : -1;
	}

private:
	array_template<real> m_initial_extents;
	simple_axis_translate_task m_translate_task;
	real m_offset;
	long m_axis;
	long m_direction;
	scenario_object_collection &m_collection;
};

/* ---------- code */

c_projection_volume_picker::c_projection_volume_picker(scenario_object_collection &collection) :
	m_collection(collection),
	m_scale_task(new c_projection_volume_scale_task(collection))
{
}

long c_projection_volume_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;

	if (is_scaling())
	{
		s_decorator_projected_decal const *decal = (s_decorator_projected_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, projection_volume_block);
		real_matrix4x3 matrix;
		real_rectangle3d bounds;
		real_point3d hit_pt;

		decorator_build_decal_bounding_volume(*decal, &matrix, &bounds);

		for (long face_index = 0; face_index < k_number_of_bounding_box_faces; face_index++)
		{
			if (vector_intersects_bounding_box_face(&origin, &direction, &matrix, &bounds, face_index, &hit_pt))
			{
				update_selection_type(&selection_type, 0, face_index, origin, hit_pt, min_distsq);
			}
		}

		if (selection_type != NONE)
		{
			*hit_point = hit_pt;
		}
	}

	return selection_type;
}

create_tool_move_task *c_projection_volume_picker::get_move_task(long selection_type) const
{
	create_tool_move_task *task = NULL;

	if (is_valid_selection_type(selection_type))
	{
		m_scale_task->set_side(selection_type);
		task = m_scale_task.get();
	}

	return task;
}

bool c_projection_volume_picker::is_valid_selection_type(long type) const
{
	return IN_RANGE(type, 0, k_number_of_bounding_box_faces - 1);
}

long c_projection_volume_picker::get_picker_count() const
{
	return k_number_of_bounding_box_faces;
}

bool c_projection_volume_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	s_decorator_projected_decal *decal = (s_decorator_projected_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, projection_volume_block);
	game_object_orientation orientation;

	orientation.up = collision.plane.n;
	perpendicular3d(&orientation.up, &orientation.forward);
	m_collection.set_item_orientation(object_index, orientation);

	if (decal->extents.i <= 0.0f)
	{
		decal->extents.i = 1.0f;
	}

	if (decal->extents.j <= 0.0f)
	{
		decal->extents.j = 1.0f;
	}

	if (decal->extents.k <= 0.0f)
	{
		decal->extents.k = 1.0f;
	}

	c_decorator_placement_definition &placement = c_decorator_placement_definition::get_for_editing();

	placement.set_projected_decal(placement.get_projected_decal(object_index), object_index);

	return true;
}

bool c_projection_volume_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_line_base(344);
	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, radius);

	s_decorator_projected_decal const *decal = (s_decorator_projected_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, projection_volume_block);
	real_vector3d extent;

	projection_volume_get_extent(&extent, decal);
	*radius = magnitude3d(&extent);
	*position = decal->position;

	return true;
}

bool c_projection_volume_picker::is_scaling() const
{
	return TEST_FLAG(editor_get_modifier_keys(), _editor_modifier_key_control_bit);
}

void c_projection_volume_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	s_decorator_projected_decal const *decal = (s_decorator_projected_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, projection_volume_block);
	real_matrix4x3 matrix;
	real_rectangle3d bounds;

	decorator_build_decal_bounding_volume(*decal, &matrix, &bounds);

	if (is_scaling())
	{
		s_decorator_projected_decal const *side_decal = (s_decorator_projected_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, projection_volume_block);
		real_matrix4x3 local_matrix;
		real_rectangle3d local_bounds;

		decorator_build_decal_bounding_volume(*side_decal, &local_matrix, &local_bounds);
		render_bounding_box_faces(&local_matrix, &local_bounds, selected_type, selected, highlighted);
	}
	else
	{
		render_debug_box_outline_oriented(true, &bounds, &matrix, global_real_argb_blue);
	}
}

c_projection_volume_default_picker::c_projection_volume_default_picker(scenario_object_collection &collection, bool ignore_marker_options) :
	generic_scenario_object_picker_container(collection, ignore_marker_options),
	m_surface_move_task(new c_projection_volume_surface_move_task(collection))
{
}

create_tool_move_task *c_projection_volume_default_picker::get_move_task(long selection_type) const
{
	create_tool_move_task *task = NULL;

	if (selection_type == 0 && !TEST_FLAG(projection_volume_flags, _projection_volume_generic_free_move_bit))
	{
		task = m_surface_move_task.get();
	}
	else
	{
		task = generic_scenario_object_picker_container::get_move_task(selection_type);
	}

	return task;
}
