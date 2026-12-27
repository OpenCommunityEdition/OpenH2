/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "math/color_math.h"
#include "memory/array.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_interface.h"
#include "sapien/editor_facade.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "sapien/spawn_data_picker.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\spawn_data_picker.cpp"

#define MINIMUM_SPAWN_AREA_SIZE 0.001f

/* the pickers of c_spawn_area_picker */
enum
{
	_picker_lower_height = 0,
	_picker_upper_height,
	_picker_inner_radius,
	_picker_outer_radius
};

/* ---------- globals */

/* in scenario_definitions.cpp */
extern tag_block_definition static_spawn_zone_block;

/* ---------- structures */

/* one of the two heights or radii of a spawn zone; the other one limits it */
typedef real s_static_spawn_zone::*t_spawn_zone_value;
typedef real const s_static_spawn_zone::*t_spawn_zone_limit;

/* ---------- classes */

class c_spawn_area_radius_picker : public c_scenario_object_picker
{
public:
	c_spawn_area_radius_picker(t_spawn_zone_value radius) :
		m_radius(radius)
	{
	}

	virtual bool hit_test(s_picker_object_reference const &object, s_picker_ray const &ray, long type, real_point3d *hit_point)
	{
		bool hit = false;
		tag_block_interface *block = object.collection->get_block();

		if (block)
		{
			s_static_spawn_zone const *zone = (s_static_spawn_zone const *)block->get_element(object.object_index);
			real_point3d height_point = zone->position;

			height_point.z += zone->lower_height;

			if (zone->upper_height - zone->lower_height >= MINIMUM_SPAWN_AREA_SIZE)
			{
				real t = 0.0f;
				real_vector3d normal;

				hit = pill_test_vector3d(&height_point, zone->upper_height - zone->lower_height, FLOOR(zone->*m_radius, MINIMUM_SPAWN_AREA_SIZE), &ray.origin, &ray.direction, &t, &normal);

				if (hit)
				{
					/* the far side of the cylinder, when the ray leaves it again */
					real_point3d entry_point;

					point_from_line3d(&ray.origin, &ray.direction, (t + MINIMUM_SPAWN_AREA_SIZE), &entry_point);

					real exit_t = t;

					bool exit_hit = pill_test_vector3d(&height_point, zone->upper_height - zone->lower_height, FLOOR(zone->*m_radius, MINIMUM_SPAWN_AREA_SIZE), &entry_point, &ray.direction, &exit_t, &normal);

					if (exit_hit)
					{
						point_from_line3d(&ray.origin, &ray.direction, exit_t, hit_point);
					}
					else
					{
						point_from_line3d(&ray.origin, &ray.direction, t, hit_point);
					}
				}
			}
			else
			{
				real_plane3d height_plane;
				real_point3d local_height_point = zone->position;

				local_height_point.z += zone->lower_height;
				plane3d_from_point_and_normal(&height_plane, &local_height_point, global_up3d);

				real t = vector_intersect_plane3d(&ray.origin, &ray.direction, &height_plane);

				if (t <= 1.0f)
				{
					real_point3d plane_point;

					point_from_line3d(&ray.origin, &ray.direction, t, &plane_point);

					if (point_in_circle((real_point2d const *)&plane_point, (real_point2d const *)&height_point, FLOOR(zone->*m_radius, MINIMUM_SPAWN_AREA_SIZE)))
					{
						*hit_point = plane_point;
						hit = true;
					}
				}
			}
		}

		return hit;
	}

private:
	t_spawn_zone_value m_radius;
};

class c_spawn_area_height_picker : public c_scenario_object_picker
{
public:
	c_spawn_area_height_picker(t_spawn_zone_value height, t_spawn_zone_limit limit, bool upper) :
		m_height(height),
		m_limit(limit),
		m_upper(upper)
	{
	}

	virtual bool hit_test(s_picker_object_reference const &object, s_picker_ray const &ray, long type, real_point3d *hit_point)
	{
		bool hit = false;

		tag_block_interface *block = object.collection->get_block();

		if (block)
		{
			s_static_spawn_zone *zone = (s_static_spawn_zone *)block->get_element(object.object_index);

			if (zone && zone->outer_radius > 0.0f)
			{
				real_plane3d height_plane;
				real_point3d height_point = zone->position;

				height_point.z += m_upper ?
					MAX(zone->*m_height, zone->*m_limit + MINIMUM_SPAWN_AREA_SIZE) :
					MIN(zone->*m_height, zone->*m_limit - MINIMUM_SPAWN_AREA_SIZE);
				plane3d_from_point_and_normal(&height_plane, &height_point, global_up3d);

				real t = vector_intersect_plane3d(&ray.origin, &ray.direction, &height_plane);

				if (t <= 1.0f)
				{
					real_point3d plane_point;

					point_from_line3d(&ray.origin, &ray.direction, t, &plane_point);

					if (point_in_circle((real_point2d const *)&plane_point, (real_point2d const *)&height_point, zone->outer_radius))
					{
						*hit_point = plane_point;
						hit = true;
					}
				}
			}
		}

		return hit;
	}

private:
	real_point3d m_unused;
	t_spawn_zone_value m_height;
	t_spawn_zone_limit m_limit;
	bool m_upper;
};

class c_spawn_area_height_move_task : public create_tool_default_move_task
{
public:
	c_spawn_area_height_move_task(scenario_object_collection *collection, t_spawn_zone_value height, t_spawn_zone_limit limit, bool upper) :
		m_collection(collection),
		m_upper(upper),
		m_height(height),
		m_limit(limit)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		tag_block_interface *spawn_area_block = m_collection->get_block();

		match_assert(THIS_FILE, 118, spawn_area_block->get_definition()==&static_spawn_zone_block);

		s_static_spawn_zone const *focus_zone = (s_static_spawn_zone const *)spawn_area_block->get_element(tool->get_focus_index());
		real_point3d world_pos;
		real_vector3d world_ray;
		real_plane3d z_plane;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
		z_plane.n = *global_up3d;
		z_plane.d = focus_zone->position.z + focus_zone->*m_height;

		real t = vector_intersect_plane3d(&world_pos, &world_ray, &z_plane);
		real_point3d plane_point;

		point_from_line3d(&world_pos, &world_ray, t, &plane_point);
		m_translate_task.set_axis(*global_up3d);
		m_translate_task.set_position(plane_point);
		m_translate_task.initialize(screen_point);
		m_offset = 0.0f;

		bit_vector const &selected_items = tool->get_selected_items();

		m_initial_heights.resize(selected_items.set_flag_count());

		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_static_spawn_zone const *zone = (s_static_spawn_zone const *)spawn_area_block->get_element(index);

			m_initial_heights.element(selected_index) = zone->*m_height;
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		m_translate_task.move_to(screen_point);
		m_offset += m_translate_task.get_offset();

		bit_vector const &selected_items = tool->get_selected_items();
		tag_block_interface *spawn_area_block = m_collection->get_block();

		match_assert(THIS_FILE, 164, spawn_area_block->get_definition()==&static_spawn_zone_block);

		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_static_spawn_zone *zone = (s_static_spawn_zone *)spawn_area_block->get_element(index);

			zone->*m_height = m_upper ?
				MAX(zone->*m_limit, m_initial_heights.element(selected_index) + m_offset) :
				MIN(zone->*m_limit, m_initial_heights.element(selected_index) + m_offset);
		}
	}

private:
	scenario_object_collection *m_collection;
	simple_axis_translate_task m_translate_task;
	real m_offset;
	array_template<real> m_initial_heights;
	bool m_upper;
	t_spawn_zone_value m_height;
	t_spawn_zone_limit m_limit;
};

class c_spawn_area_radius_move_task : public create_tool_default_move_task
{
public:
	c_spawn_area_radius_move_task(scenario_object_collection *collection, t_spawn_zone_value radius, t_spawn_zone_limit limit, bool outer) :
		m_collection(collection),
		m_outer(outer),
		m_radius(radius),
		m_limit(limit)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		tag_block_interface *spawn_area_block = m_collection->get_block();

		match_assert(THIS_FILE, 324, spawn_area_block->get_definition()==&static_spawn_zone_block);

		s_static_spawn_zone const *focus_zone = (s_static_spawn_zone const *)spawn_area_block->get_element(tool->get_focus_index());

		m_plane.n = *global_up3d;
		m_plane.d = focus_zone->position.z + focus_zone->lower_height;
		m_center = focus_zone->position;
		m_center.z += focus_zone->lower_height;
		get_vector_to_center(tool, screen_point, &m_initial_vector);

		/* the scale of the radius is the dot product with this vector */
		scale_vector3d(&m_initial_vector, 1.0f / MAX(magnitude_squared3d(&m_initial_vector), MINIMUM_SPAWN_AREA_SIZE), &m_initial_vector);

		bit_vector const &selected_items = tool->get_selected_items();

		m_initial_radii.resize(selected_items.set_flag_count());

		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_static_spawn_zone const *zone = (s_static_spawn_zone const *)spawn_area_block->get_element(index);

			m_initial_radii.element(selected_index) = zone->*m_radius;
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		real_vector3d current_reference_vector;

		get_vector_to_center(tool, screen_point, &current_reference_vector);

		real scale = dot_product3d(&m_initial_vector, &current_reference_vector);

		scale = MAX(scale, 0.0f);

		bit_vector const &selected_items = tool->get_selected_items();
		tag_block_interface *spawn_area_block = m_collection->get_block();

		match_assert(THIS_FILE, 363, spawn_area_block->get_definition()==&static_spawn_zone_block);

		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_static_spawn_zone *zone = (s_static_spawn_zone *)spawn_area_block->get_element(index);

			zone->*m_radius = m_outer ?
				MAX(zone->*m_limit, m_initial_radii.element(selected_index) * scale) :
				MIN(zone->*m_limit, m_initial_radii.element(selected_index) * scale);
		}
	}

private:
	real_vector3d *get_vector_to_center(create_tool_interface *tool, point2d const &screen_point, real_vector3d *vector) const
	{
		real_point3d world_pos;
		real_vector3d world_ray;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);

		real t = vector_intersect_plane3d(&world_pos, &world_ray, &m_plane);
		real_point3d plane_point;

		point_from_line3d(&world_pos, &world_ray, t, &plane_point);

		return vector_from_points3d(&plane_point, &m_center, vector);
	}

	scenario_object_collection *m_collection;
	real_point3d m_center;
	real_vector3d m_initial_vector;
	real_plane3d m_plane;
	array_template<real> m_initial_radii;
	bool m_outer;
	t_spawn_zone_value m_radius;
	t_spawn_zone_limit m_limit;
};

/* ---------- code */

unsigned long c_spawn_area_picker::get_active_picker_flags() const
{
	return (TEST_BIT(editor_get_modifier_keys(), 2) ? FLAG(_picker_lower_height) | FLAG(_picker_upper_height) : 0) |
		(TEST_BIT(editor_get_modifier_keys(), 0) ? FLAG(_picker_inner_radius) | FLAG(_picker_outer_radius) : 0);
}

void c_spawn_area_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	match_line_base(436);
	tag_block_interface *spawn_area_block = m_collection.get_block();

	match_assert(THIS_FILE, __LINE__Var + 2, spawn_area_block->get_definition()==&static_spawn_zone_block);

	s_static_spawn_zone *zone = (s_static_spawn_zone *)spawn_area_block->get_element(object_index);
	real_point3d point;
	real_vector3d height;

	point_from_line3d(&zone->position, global_up3d, (zone->lower_height), &point);
	scale_vector3d(global_up3d, MAX(zone->upper_height - zone->lower_height, MINIMUM_SPAWN_AREA_SIZE), &height);

	real_argb_color const *color;

	if (selected_type == _picker_outer_radius && (selected || highlighted))
	{
		color = global_real_argb_cyan;
	}
	else
	{
		color = global_real_argb_darkgreen;
	}

	render_debug_cylinder(false, &point, &height, zone->outer_radius, color);

	if (selected_type == _picker_lower_height && (selected || highlighted))
	{
		real_plane3d plane;

		plane3d_from_point_and_normal(&plane, global_origin3d, global_up3d);
		render_debug_circle(false, &plane, _z, true, (real_point2d const *)&point, zone->outer_radius, global_real_argb_red, zone->position.z + zone->lower_height);
	}
	else if (selected_type == _picker_upper_height && (selected || highlighted))
	{
		real_plane3d plane;

		plane3d_from_point_and_normal(&plane, global_origin3d, global_up3d);
		render_debug_circle(false, &plane, _z, true, (real_point2d const *)&point, zone->outer_radius, global_real_argb_red, zone->position.z + zone->upper_height);
	}

	real_argb_color const *inner_color;

	if (selected_type == _picker_inner_radius && (selected || highlighted))
	{
		inner_color = global_real_argb_cyan;
	}
	else if (TEST_BIT(editor_get_modifier_keys(), 0))
	{
		inner_color = global_real_argb_blue;
	}
	else
	{
		inner_color = global_real_argb_black;
	}

	render_debug_cylinder(false, &point, &height, zone->inner_radius, inner_color);
}

bool c_spawn_area_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	match_line_base(534);
	tag_block_interface *spawn_area_block = m_collection.get_block();

	match_assert(THIS_FILE, __LINE__Var + 2, spawn_area_block->get_definition()==&static_spawn_zone_block);

	s_static_spawn_zone *zone = (s_static_spawn_zone *)spawn_area_block->get_element(object_index);

	if (realcmp(zone->outer_radius, 0.0f))
	{
		zone->outer_radius = 1.0f;
	}

	if (realcmp(zone->inner_radius, 0.0f))
	{
		zone->inner_radius = zone->outer_radius / 2.0f;
	}

	return true;
}

bool c_spawn_area_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	return false;
}

c_spawn_area_picker::c_spawn_area_picker(scenario_object_collection &collection) :
	m_collection(collection)
{
	set_picker(
		_picker_upper_height,
		new c_spawn_area_height_picker(&s_static_spawn_zone::upper_height, &s_static_spawn_zone::lower_height, true),
		new c_spawn_area_height_move_task(&collection, &s_static_spawn_zone::upper_height, &s_static_spawn_zone::lower_height, true));
	set_picker(
		_picker_lower_height,
		new c_spawn_area_height_picker(&s_static_spawn_zone::lower_height, &s_static_spawn_zone::upper_height, false),
		new c_spawn_area_height_move_task(&collection, &s_static_spawn_zone::lower_height, &s_static_spawn_zone::upper_height, false));
	set_picker(
		_picker_inner_radius,
		new c_spawn_area_radius_picker(&s_static_spawn_zone::inner_radius),
		new c_spawn_area_radius_move_task(&collection, &s_static_spawn_zone::inner_radius, &s_static_spawn_zone::outer_radius, false));
	set_picker(
		_picker_outer_radius,
		new c_spawn_area_radius_picker(&s_static_spawn_zone::outer_radius),
		new c_spawn_area_radius_move_task(&collection, &s_static_spawn_zone::outer_radius, &s_static_spawn_zone::inner_radius, true));
}
