/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/block_field_extractor_base.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_move.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\scenario_object_collection.cpp"

/* ---------- code */

/* the name is ours */
static bool editor_uses_local_axes()
{
	return marker_config.local_axes || editor_is_key_down(VK_TAB);
}

scenario_object_collection::scenario_object_collection() :
	active_helper(NULL),
	active_pickers(NULL)
{
}

void scenario_object_collection::set_block_information(field_information_extractor *new_extractor, tag_block_interface *new_block, scenario_object_collection_helper *new_helper, scenario_object_picker_container *new_pickers)
{
	match_line_base(39);
	match_assert(THIS_FILE, __LINE__Var + 1, new_block);
	match_assert(THIS_FILE, __LINE__Var + 2, new_helper);
	match_assert(THIS_FILE, __LINE__Var + 3, new_pickers);

	extractor = dynamic_cast<block_field_extractor_base *>(new_extractor);
	block = new_block;
	active_helper = new_helper;
	active_pickers = new_pickers;
}

void scenario_object_collection::reset()
{
	match_line_base(52);
	match_assert(THIS_FILE, __LINE__Var + 1, block);
	match_assert(THIS_FILE, __LINE__Var + 2, active_helper);
	match_assert(THIS_FILE, __LINE__Var + 3, active_pickers);
}

long scenario_object_collection::size()
{
	return block->count();
}

void scenario_object_collection::render(bit_vector const &selected_items, long focus_index, long hilight_index, long selection_type)
{
	real_point3d camera_pos;

	global_game_view->get_camera_position(&camera_pos);

	bool render_all = !marker_config.only_draw_selected_objects && (!marker_config.lock_selection || selected_items.first_set_flag() == NONE);
	long rendered_count = 0;
	long camera_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&camera_pos));

	for (long index = 0; index < block->count(); ++index)
	{
		bool selected = selected_items[index];
		bool hilighted = index == hilight_index;

		if (render_all || selected || !marker_config.lock_selection && hilighted)
		{
			real_point3d position;
			real radius;

			if (active_pickers->get_render_sphere(index, &position, &radius))
			{
				location location;

				scenario_location_from_point(&location, &position);

				if (selected || global_game_view->cluster_visible(location.cluster_index))
				{
					real_vector3d eye_vector;

					vector_from_points3d(&camera_pos, &position, &eye_vector);

					if (global_game_view->sphere_visible(position, radius))
					{
						s_editor_collision_result result;

						if (selected ||
							active_pickers->ignore_sphere_center_for_culling() ||
							camera_cluster_index == NONE ||
							!global_game_view->collide_vector(camera_pos, eye_vector, get_collision_flags() | FLAG(1), get_ignored_object_index(index), &result))
						{
							++rendered_count;
							active_pickers->render_object(index, camera_pos, selection_type, selected, hilighted);
						}
					}
				}
			}
		}
	}
}

create_tool_move_task *scenario_object_collection::get_move_task(long selection_type)
{
	match_line_base(125);
	match_assert(THIS_FILE, __LINE__Var + 1, active_pickers);
	match_assert(THIS_FILE, __LINE__Var + 2, active_pickers->is_valid_selection_type(selection_type));

	return block->can_edit() ? active_pickers->get_move_task(selection_type) : NULL;
}

/* With a locked selection only the selected objects can be hit, and those also through what stands before them. */
long scenario_object_collection::index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *selection_type, bit_vector const *selected_items)
{
	match_line_base(137);
	real min_distsq = REAL_MAX;
	long hit_index = NONE;

	match_assert(THIS_FILE, __LINE__Var + 4, active_pickers);
	match_assert(THIS_FILE, __LINE__Var + 5, selection_type);
	match_assert(THIS_FILE, __LINE__Var + 6, selected_items);

	*selection_type = NONE;

	real_vector3d unclipped_ray = direction;
	real_vector3d clipped_ray;
	s_editor_collision_result result;

	if (!active_pickers->dont_clip_selection_ray() && editor_collision_test_vector(&origin, &direction, active_pickers->get_collision_flags(), NONE, &result))
	{
		vector_from_points3d(&origin, &result.point, &clipped_ray);
		scale_vector3d(&clipped_ray, 1.05f, &clipped_ray);
	}
	else
	{
		clipped_ray = direction;
	}

	bool only_selected_items = marker_config.lock_selection && selected_items && selected_items->first_set_flag() != NONE;

	if (block->count() > selected_items->size())
	{
		return NONE;
	}

	for (long index = 0; index < block->count(); ++index)
	{
		if ((!extractor || extractor->can_display_element(index)) &&
			(!only_selected_items || !selected_items || selected_items->get_flag(index)))
		{
			real_point3d hit_point;
			long type = active_pickers->hit_test(index, origin, selected_items && selected_items->get_flag(index) ? unclipped_ray : clipped_ray, &hit_point, &min_distsq);

			if (type != NONE)
			{
				*selection_type = type;
				hit_index = index;
			}
		}
	}

	return hit_index;
}

long scenario_object_collection::position_item(long index, real_point3d const &origin, real_vector3d const &direction)
{
	match_line_base(213);
	match_assert(THIS_FILE, __LINE__Var + 3, block->can_edit());

	long ignored_object_index = get_ignored_object_index(index);
	s_editor_collision_result result;
	real_point3d new_position;

	global_game_view->collide_vector(origin, direction, get_collision_flags(), ignored_object_index, &result);
	correct_object_position(&result, &new_position, get_surface_offset());
	set_item_position(index, new_position);

	bool initialized = active_pickers->initialize_object(index, result);

	return initialized ? active_pickers->get_default_type() : NONE;
}

bool scenario_object_collection::position_from_index(long index, real_point3d *position)
{
	match_line_base(234);
	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, index>=0 && index<block->count());
	return (!extractor || extractor->can_display_element(index)) && active_helper->get_position(block, block->get_element(index), position);
}

bool scenario_object_collection::get_item_screen_position(long index, real_point2d *screen_position)
{
	match_line_base(244);
	match_assert(THIS_FILE, __LINE__Var + 1, index>=0 && index<size());
	match_assert(THIS_FILE, __LINE__Var + 2, screen_position);	bool visible = false;
	real_point3d position;
	real radius;

	if (active_pickers->get_render_sphere(index, &position, &radius))
	{
		location location;
		real_point3d camera_pos;

		scenario_location_from_point(&location, &position);
		global_game_view->get_camera_position(&camera_pos);

		long camera_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&camera_pos));
		real_vector3d eye_vector;

		vector_from_points3d(&camera_pos, &position, &eye_vector);

		if (global_game_view->cluster_visible(location.cluster_index) && global_game_view->sphere_visible(position, radius))
		{
			s_editor_collision_result result;

			if (active_pickers->ignore_sphere_center_for_culling() ||
				camera_cluster_index == NONE ||
				!global_game_view->collide_vector(camera_pos, eye_vector, get_collision_flags() | FLAG(1), get_ignored_object_index(index), &result))
			{
				visible = global_game_view->world_position_to_screen_point(position, screen_position);
			}
		}
	}

	return visible;
}

void scenario_object_collection::orientation_from_index(long index, game_object_orientation *orientation)
{
	match_line_base(282);
	match_assert(THIS_FILE, __LINE__Var + 1, orientation);
	match_assert(THIS_FILE, __LINE__Var + 2, index>=0 && index<block->count());
	active_helper->get_orientation(block, block->get_element(index), orientation);
}

void scenario_object_collection::active_basis_from_index(long index, real_quaternion *basis)
{
	match_line_base(294);
	match_assert(THIS_FILE, __LINE__Var + 1, basis);
	if (use_object_local_axes())
	{
		game_object_orientation orientation;
		real_matrix4x3 matrix;

		orientation_from_index(index, &orientation);
		matrix4x3_rotation_from_vectors(&matrix, &orientation.forward, &orientation.up);
		matrix4x3_rotation_to_quaternion(&matrix, basis);
	}
	else
	{
		csmemset(&basis->v, 0, sizeof(basis->v));
		basis->w = 1.0f;
	}
}

void scenario_object_collection::set_item_position(long index, real_point3d const &position)
{
	match_line_base(320);
	match_assert(THIS_FILE, __LINE__Var + 1, index>=0 && index<block->count());
	if (block->can_edit())
	{
		active_helper->set_position(block, block->get_element(index), position);
	}
}

void scenario_object_collection::set_item_position_with_collision(long index, s_editor_collision_result const &collision)
{
	match_line_base(333);
	match_assert(THIS_FILE, __LINE__Var + 1, index>=0 && index<block->count());
	if (block->can_edit())
	{
		real_point3d new_position;

		correct_object_position(&collision, &new_position, get_surface_offset());
		active_helper->set_position(block, block->get_element(index), new_position);
		active_pickers->position_object(index, collision);
	}
}

void scenario_object_collection::set_item_orientation(long index, game_object_orientation const &orientation)
{
	match_line_base(349);
	match_assert(THIS_FILE, __LINE__Var + 1, index>=0 && index<block->count());
	if (block->can_edit())
	{
		active_helper->set_orientation(block, block->get_element(index), orientation);
	}
}

bool scenario_object_collection::use_object_local_axes() const
{
	return editor_uses_local_axes() || active_helper->force_local_axes(block);
}

bool scenario_object_collection::ignore_environment_for_placement() const
{
	return active_helper->ignore_environment_for_placement(block);
}

unsigned long scenario_object_collection::get_collision_flags() const
{
	return active_pickers->get_collision_flags();
}

real scenario_object_collection::get_object_radius(long index) const
{
	real radius;
	real_point3d position;

	active_pickers->get_render_sphere(index, &position, &radius);

	return radius;
}

unsigned long scenario_object_collection::get_movement_flags(long index)
{
	match_line_base(390);
	match_assert(THIS_FILE, __LINE__Var + 1, index>=0 && index<block->count());
	return active_helper->get_movement_flags(block, block->get_element(index));
}

bool scenario_object_collection::collection_matches_block(tag_block_interface *other_block) const
{
	return other_block &&
		block->get_definition() == other_block->get_definition() &&
		other_block->count() == block->count() &&
		(!block->count() || block->get_element(0) == other_block->get_element(0));
}

tag_block_interface *scenario_object_collection::resolve_block_reference(tag_block_definition const *definition) const
{
	return block ? block->resolve_block_reference(definition) : NULL;
}

tag_block_interface *scenario_object_collection::get_block() const
{
	return block;
}

long scenario_object_collection::get_block_index(long index, tag_block_definition const *definition) const
{
	return block ? block->get_block_index(index, definition) : NONE;
}

bool scenario_object_collection::set_block_index(long index, tag_block_definition const *definition, long block_index) const
{
	return block ? block->set_block_index(index, definition, block_index) : false;
}

void *scenario_object_collection::get_element_direct_only_use_for_extreme_measures(long index, tag_block_definition *block_definition) const
{
	match_line_base(430);
	match_assert(THIS_FILE, __LINE__Var + 1, block);
	match_assert(THIS_FILE, __LINE__Var + 2, index>=0 && index<block->count());
	match_assert(THIS_FILE, __LINE__Var + 3, block_definition==block->get_definition());
	return block->get_element(index);
}

bool scenario_object_collection::is_visible(long index)
{
	return active_helper->is_visible(block, block->get_element(index), global_game_view);
}

long scenario_object_collection::get_ignored_object_index(long index)
{
	return active_helper->get_ignored_object_index(block, block->get_element(index));
}

real scenario_object_collection::get_surface_offset()
{
	return active_helper->get_surface_offset();
}

void scenario_object_collection::get_invalid_items(bit_vector const &items, bit_vector *invalid_items)
{
	invalid_items->resize(items.size());

	for (long index = items.first_set_flag(); index != NONE; index = items.next_set_flag(index))
	{
		invalid_items->set_flag(index, !active_helper->is_valid(block, block->get_element(index), global_game_view));
	}
}

void scenario_object_collection::get_element_name(long index, wchar_t *buffer, long buffer_size)
{
	match_line_base(462);
	match_assert(THIS_FILE, __LINE__Var + 1, block);
	block->get_element_name(index, buffer, buffer_size);
}

bool scenario_object_collection::suppress_modifier_keys_for_selection() const
{
	return active_pickers->suppress_modifier_keys_for_selection();
}
