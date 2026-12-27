/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_object_placement_picker.h"
#include "cseries/cseries.h"
#include "math/color_math.h"
#include "memory/array.h"
#include "memory/crc.h" /* Declaration count determines the /ZI temporary layout in unchecked_uninitialized_fill_n. */
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_interface.h"
#include "sapien/editor_facade.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_object_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_scenery.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\scenario_object_placement_picker.cpp"

#define MINIMUM_OBJECT_SCALE 0.001f

/* the picker of c_scenario_sound_scenery_picker */
enum
{
	_picker_sound_scenery_height = 0
};

/* the picker of c_scenario_placement_object_picker */
enum
{
	_picker_object_scale = 0
};

/* ---------- prototypes */

bool scenario_object_get_bounding_center(scenario *scenario, s_scenario_object const *scenario_object, real_point3d *center);

/* ---------- classes */

class c_scenario_object_scale_picker : public c_scenario_object_picker
{
public:
	virtual bool hit_test(s_picker_object_reference const &object, s_picker_ray const &ray, long type, real_point3d *hit_point)
	{
		bool hit = false;
		tag_block_interface *block = object.collection->get_block();
		s_scenario_object const *scenario_object = (s_scenario_object const *)block->get_element(object.object_index);
		real_point3d bounding_sphere_center;
		object_definition const *definition = scenario_object_get_object_definition(global_scenario_get(), scenario_object);

		if (definition && scenario_object_get_bounding_center(global_scenario_get(), scenario_object, &bounding_sphere_center))
		{
			real radius = scenario_object_get_scale(scenario_object) * definition->object.bounding_radius;
			real t = fast_vector_intersection_with_sphere(&ray.origin, &ray.direction, &bounding_sphere_center, radius);

			hit = PIN(t, 0.0f, 1.05f) == t;

			if (hit)
			{
				point_from_line3d(&ray.origin, &ray.direction, t, hit_point);
			}
		}

		return hit;
	}
};

class c_sound_scenery_height_picker : public c_scenario_object_picker
{
public:
	virtual bool hit_test(s_picker_object_reference const &object, s_picker_ray const &ray, long type, real_point3d *hit_point)
	{
		bool hit = false;

		if (TEST_BIT(editor_get_modifier_keys(), 2))
		{
			tag_block_interface *block = object.collection->get_block();

			if (block)
			{
				s_scenario_sound_scenery const *sound_scenery = (s_scenario_sound_scenery const *)block->get_element(object.object_index);
				sound_scenery_definition const *definition = (sound_scenery_definition const *)scenario_object_get_object_definition(global_scenario_get(), (s_scenario_object const *)sound_scenery);

				if (sound_scenery->sound_scenery.volume_type == _sound_volume_cylinder && definition)
				{
					real_plane3d height_plane;
					real_point3d height_point = sound_scenery->object.position;

					height_point.z += sound_scenery->sound_scenery.height;
					plane3d_from_point_and_normal(&height_plane, &height_point, global_up3d);

					real t = vector_intersect_plane3d(&ray.origin, &ray.direction, &height_plane);

					if (t <= 1.0f)
					{
						real_point3d plane_point;

						point_from_line3d(&ray.origin, &ray.direction, t, &plane_point);

						if (point_in_circle((real_point2d const *)&plane_point, (real_point2d const *)&height_point, definition->sound_scenery.runtime_maximum_distance))
						{
							*hit_point = plane_point;
							hit = true;
						}
					}
				}
			}
		}

		return hit;
	}
};

class c_sound_scenery_height_move_task : public create_tool_default_move_task
{
public:
	c_sound_scenery_height_move_task(scenario_object_collection *collection) :
		m_collection(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		tag_block_interface *sound_scenery_block = m_collection->get_block();

		match_assert(THIS_FILE, 232, sound_scenery_block->get_definition()==&scenario_sound_scenery_block);

		s_scenario_sound_scenery const *focus_sound_scenery = (s_scenario_sound_scenery const *)sound_scenery_block->get_element(tool->get_focus_index());
		real_point3d world_pos;
		real_vector3d world_ray;
		real_plane3d z_plane;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
		z_plane.n = *global_up3d;
		z_plane.d = focus_sound_scenery->object.position.z + focus_sound_scenery->sound_scenery.height;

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
			s_scenario_sound_scenery const *sound_scenery = (s_scenario_sound_scenery const *)sound_scenery_block->get_element(index);

			m_initial_heights.element(selected_index) = sound_scenery->sound_scenery.height;
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		m_translate_task.move_to(screen_point);
		m_offset += m_translate_task.get_offset();

		bit_vector const &selected_items = tool->get_selected_items();
		tag_block_interface *sound_scenery_block = m_collection->get_block();

		match_assert(THIS_FILE, 280, sound_scenery_block->get_definition()==&scenario_sound_scenery_block);

		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_scenario_sound_scenery *sound_scenery = (s_scenario_sound_scenery *)sound_scenery_block->get_element(index);

			sound_scenery->sound_scenery.height = FLOOR(m_initial_heights.element(selected_index) + m_offset, 0.0f);
		}
	}

private:
	scenario_object_collection *m_collection;
	simple_axis_translate_task m_translate_task;
	real m_offset;
	array_template<real> m_initial_heights;
};

class c_scenario_object_scale_move_task : public create_tool_default_move_task
{
public:
	c_scenario_object_scale_move_task(scenario_object_collection *collection) :
		m_collection(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		m_initial_distance = get_distance_from_center(tool, screen_point);
		m_initial_distance = MAX(m_initial_distance, MINIMUM_OBJECT_SCALE);

		tag_block_interface *block = m_collection->get_block();
		bit_vector const &selected_items = tool->get_selected_items();

		m_initial_scales.resize(selected_items.set_flag_count());

		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_scenario_object const *scenario_object = (s_scenario_object const *)block->get_element(index);

			m_initial_scales.element(selected_index) = scenario_object_get_scale(scenario_object);
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		real distance = get_distance_from_center(tool, screen_point);
		real scale = distance / m_initial_distance;
		bit_vector const &selected_items = tool->get_selected_items();
		tag_block_interface *block = m_collection->get_block();
		for (long index = selected_items.first_set_flag(), selected_index = 0; index != NONE; index = selected_items.next_set_flag(index), selected_index++)
		{
			s_scenario_object *scenario_object = (s_scenario_object *)block->get_element(index);

			scenario_object->object.scale = FLOOR(m_initial_scales.element(selected_index) * scale, MINIMUM_OBJECT_SCALE);
		}
	}

private:
	real get_distance_from_center(create_tool_interface *tool, point2d const &screen_point) const
	{
		tag_block_interface *block = m_collection->get_block();
		s_scenario_object const *focus_object = (s_scenario_object const *)block->get_element(tool->get_focus_index());
		real_point3d world_pos;
		real_vector3d world_ray;
		real_point3d bounding_sphere_center;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
		scenario_object_get_bounding_center(global_scenario_get(), focus_object, &bounding_sphere_center);

		return point_to_line_distance3d(&bounding_sphere_center, &world_pos, &world_ray);
	}

	scenario_object_collection *m_collection;
	array_template<real> m_initial_scales;
	real m_initial_distance;
};

/* ---------- code */

long c_scenario_object_picker_container_base::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	match_line_base(32);
	scenario_object_collection *collection = &get_collection();

	match_assert(THIS_FILE, __LINE__Var + 2, collection);
	match_assert(THIS_FILE, __LINE__Var + 3, hit_point);

	long selection_type = NONE;
	real_point3d hit_pt;
	s_picker_object_reference datum;
	s_picker_ray selection_ray;

	datum.collection = collection;
	datum.object_index = object_index;
	selection_ray.origin = origin;
	selection_ray.direction = direction;

	unsigned long active_picker_flags = get_active_picker_flags();

	for (long type = 0, picker_count = get_picker_count(); type < picker_count; type++)
	{
		if (TEST_BIT(active_picker_flags, type))
		{
			c_scenario_object_picker *picker = get_picker(type);

			if (picker && picker->hit_test(datum, selection_ray, type, &hit_pt))
			{
				update_selection_type(&selection_type, 0, type, origin, hit_pt, min_distsq);
			}
		}
	}

	if (selection_type != NONE)
	{
		*hit_point = hit_pt;
	}

	return selection_type;
}

create_tool_move_task *c_scenario_object_picker_container_base::get_move_task(long selection_type) const
{
	return get_picker_move_task(selection_type);
}

bool c_scenario_object_picker_container_base::is_valid_selection_type(long type) const
{
	match_line_base(91);
	match_assert(THIS_FILE, __LINE__Var + 1, get_picker_count()==get_move_task_count());

	return IN_RANGE(type, 0, get_picker_count() - 1);
}

long c_scenario_object_picker_container_base::get_picker_count() const
{
	return m_pickers.size();
}

void c_scenario_object_picker_container_base::set_picker(long picker_task_index, c_scenario_object_picker *picker, create_tool_move_task *move_task)
{
	match_line_base(106);
	match_assert(THIS_FILE, __LINE__Var + 1, picker_task_index>=get_picker_count() || m_pickers.at(picker_task_index).get()==NULL);
	match_assert(THIS_FILE, __LINE__Var + 2, picker_task_index>=get_move_task_count() || m_tasks.at(picker_task_index).get()==NULL);

	if (picker_task_index >= get_picker_count())
	{
		m_pickers.resize(picker_task_index + 1);
	}

	if (picker_task_index >= get_move_task_count())
	{
		m_tasks.resize(picker_task_index + 1);
	}

	m_pickers.at(picker_task_index).reset(picker);
	m_tasks.at(picker_task_index).reset(move_task);
}

long c_scenario_object_picker_container_base::get_move_task_count() const
{
	return m_tasks.size();
}

c_scenario_object_picker *c_scenario_object_picker_container_base::get_picker(long picker_index) const
{
	match_line_base(133);
	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(picker_index, 0, (long)m_pickers.size()-1));

	return m_pickers.at(picker_index).get();
}

create_tool_move_task *c_scenario_object_picker_container_base::get_picker_move_task(long move_task_index) const
{
	match_line_base(140);
	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(move_task_index, 0, (long)m_tasks.size()-1));

	return m_tasks.at(move_task_index).get();
}

bool scenario_object_get_bounding_center(scenario *scenario, s_scenario_object const *scenario_object, real_point3d *center)
{
	object_definition const *definition = scenario_object_get_object_definition(scenario, scenario_object);

	if (definition)
	{
		real_matrix4x3 matrix;

		matrix4x3_rotation_from_angles(&matrix, scenario_object->object.rotation.yaw, scenario_object->object.rotation.pitch, scenario_object->object.rotation.roll);
		matrix.position = scenario_object->object.position;
		matrix4x3_transform_point(&matrix, &definition->object.bounding_offset, center);
	}

	return definition != NULL;
}

c_scenario_sound_scenery_picker::c_scenario_sound_scenery_picker(scenario_object_collection &collection) :
	m_collection(collection)
{
	set_picker(_picker_sound_scenery_height, new c_sound_scenery_height_picker, new c_sound_scenery_height_move_task(&collection));
}

bool c_scenario_object_picker_container_base::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	return true;
}

bool c_scenario_sound_scenery_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	return false;
}

void c_scenario_sound_scenery_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	match_line_base(324);
	tag_block_interface *sound_scenery_block = m_collection.get_block();

	match_assert(THIS_FILE, __LINE__Var + 2, sound_scenery_block->get_definition()==&scenario_sound_scenery_block);

	s_scenario_sound_scenery const *sound_scenery = (s_scenario_sound_scenery const *)sound_scenery_block->get_element(object_index);
	sound_scenery_definition const *definition = (sound_scenery_definition const *)scenario_object_get_object_definition(global_scenario_get(), (s_scenario_object const *)sound_scenery);

	if (definition)
	{
		real minimum_distance = sound_scenery->sound_scenery.override_minimum_distance > 0.0f ? sound_scenery->sound_scenery.override_minimum_distance : definition->sound_scenery.runtime_minimum_distance;
		real maximum_distance = sound_scenery->sound_scenery.override_maximum_distance > 0.0f ? sound_scenery->sound_scenery.override_maximum_distance : definition->sound_scenery.runtime_maximum_distance;
		real inner_cone_angle = sound_scenery->sound_scenery.override_inner_cone_angle > 0.0f ? sound_scenery->sound_scenery.override_inner_cone_angle : definition->sound_scenery.runtime_inner_cone_angle;
		real outer_cone_angle = sound_scenery->sound_scenery.override_outer_cone_angle > 0.0f ? sound_scenery->sound_scenery.override_outer_cone_angle : definition->sound_scenery.runtime_outer_cone_angle;
		game_object_orientation orientation;

		m_collection.orientation_from_index(object_index, &orientation);

		real_argb_color const *minimum_color = NULL;
		real_argb_color const *maximum_color = NULL;

		switch (sound_scenery->sound_scenery.volume_type)
		{
			case _sound_volume_sphere:
				if (selected || highlighted)
				{
					minimum_color = global_real_argb_orange;
					maximum_color = global_real_argb_red;
				}
				break;

			case _sound_volume_cylinder:
				if (selected_type == _picker_sound_scenery_height && (selected || highlighted))
				{
					minimum_color = global_real_argb_orange;
					maximum_color = global_real_argb_red;
				}
				else if (TEST_BIT(editor_get_modifier_keys(), 2))
				{
					minimum_color = global_real_argb_lightblue;
					maximum_color = global_real_argb_blue;
				}
				break;
		}

		render_debug_sound_at_point(
			sound_scenery->sound_scenery.volume_type,
			&sound_scenery->object.position,
			&orientation.forward,
			sound_scenery->sound_scenery.height,
			minimum_distance,
			maximum_distance,
			inner_cone_angle,
			outer_cone_angle,
			minimum_color,
			maximum_color);
	}
}

unsigned long c_scenario_sound_scenery_picker::get_active_picker_flags() const
{
	return TEST_BIT(editor_get_modifier_keys(), 2) ? FLAG(_picker_sound_scenery_height) : 0;
}

c_scenario_placement_object_picker::c_scenario_placement_object_picker(scenario_object_collection &collection) :
	m_collection(collection)
{
	set_picker(_picker_object_scale, new c_scenario_object_scale_picker, new c_scenario_object_scale_move_task(&collection));
}

unsigned long c_scenario_placement_object_picker::get_active_picker_flags() const
{
	return TEST_BIT(editor_get_modifier_keys(), 2) ? FLAG(_picker_object_scale) : 0;
}

bool c_scenario_placement_object_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	tag_block_interface *block = m_collection.get_block();
	s_scenario_object const *scenario_object = (s_scenario_object const *)block->get_element(object_index);
	object_definition const *definition = scenario_object_get_object_definition(global_scenario_get(), scenario_object);

	if (definition)
	{
		*position = scenario_object->object.position;
		*radius = scenario_object_get_scale(scenario_object) * definition->object.bounding_radius;
	}

	return definition != NULL;
}

void c_scenario_placement_object_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	tag_block_interface *block = m_collection.get_block();
	s_scenario_object const *scenario_object = (s_scenario_object const *)block->get_element(object_index);
	object_definition const *definition = scenario_object_get_object_definition(global_scenario_get(), scenario_object);

	if (definition)
	{
		real_argb_color const *color;

		if (selected || highlighted)
		{
			color = global_real_argb_red;
		}
		else
		{
			color = global_real_argb_darkgreen;
		}

		if (((selected || highlighted) && selected_type != NONE) || get_active_picker_flags())
		{
			real_point3d center;

			if (scenario_object_get_bounding_center(global_scenario_get(), scenario_object, &center))
			{
				render_debug_sphere(false, &center, scenario_object_get_scale(scenario_object) * definition->object.bounding_radius, color);
			}
		}
	}
}
