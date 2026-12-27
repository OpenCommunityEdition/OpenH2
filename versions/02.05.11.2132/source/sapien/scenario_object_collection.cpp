/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_move.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"

/* ---------- code */

/* The rotation of matrix4x3_rotation_to_quaternion, without its assertions. */
void hack_matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->n[0][0] + matrix->n[1][1] + matrix->n[2][2];

	if (trace > 0.0f)
	{
		real s = square_root(trace + 1.0f);

		quaternion->w = s * 0.5f;
		s = 0.5f / s;
		quaternion->v.i = (matrix->n[2][1] - matrix->n[1][2]) * s;
		quaternion->v.j = (matrix->n[0][2] - matrix->n[2][0]) * s;
		quaternion->v.k = (matrix->n[1][0] - matrix->n[0][1]) * s;
	}
	else
	{
		static short next[3] = { 1, 2, 0 };
		real q[3];
		short i = 0;

		if (matrix->n[1][1] > matrix->n[0][0])
		{
			i = 1;
		}
		if (matrix->n[2][2] > matrix->n[i][i])
		{
			i = 2;
		}

		short j = next[i];
		short k = next[j];
		real s = square_root(matrix->n[i][i] - (matrix->n[j][j] + matrix->n[k][k]) + 1.0f);

		q[i] = s * 0.5f;
		if (s != 0.0f)
		{
			s = 0.5f / s;
		}
		q[j] = (matrix->n[i][j] + matrix->n[j][i]) * s;
		q[k] = (matrix->n[i][k] + matrix->n[k][i]) * s;
		quaternion->w = (matrix->n[k][j] - matrix->n[j][k]) * s;
		quaternion->v.i = q[0];
		quaternion->v.j = q[1];
		quaternion->v.k = q[2];
	}

	quaternion->v.i = -quaternion->v.i;
	quaternion->v.j = -quaternion->v.j;
	quaternion->v.k = -quaternion->v.k;
}

/* Inline here and not in the header: the other files call it. */
inline void scenario_object_collection::set_block_information(tag_block_interface *new_block, scenario_object_collection_helper *new_helper, scenario_object_picker_container *new_pickers)
{
	block = new_block;
	active_helper = new_helper;
	active_pickers = new_pickers;
}

scenario_object_collection::scenario_object_collection() :
	active_helper(NULL),
	active_pickers(NULL)
{
}

void scenario_object_collection::reset()
{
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

	for (long index = 0; index < block->count(); ++index)
	{
		bool selected = selected_items[index];
		bool hilighted = index == hilight_index;

		if (render_all || selected || !marker_config.lock_selection && hilighted)
		{
			real_point3d position;
			real radius;
			location location;

			active_pickers->get_render_sphere(index, &position, &radius);
			scenario_location_from_point(&location, &position);

			if (selected || global_game_view->cluster_visible(location.cluster_index))
			{
				real_vector3d eye_vector;

				vector_from_points3d(&camera_pos, &position, &eye_vector);

				if (selected || active_pickers->ignore_sphere_center_for_culling() || !global_game_view->ray_hits_structure(camera_pos, eye_vector, NULL))
				{
					if (global_game_view->sphere_visible(position, radius))
					{
						active_pickers->render_object(index, camera_pos, selection_type, selected, hilighted);
					}
				}
			}
		}
	}
}

create_tool_move_task *scenario_object_collection::get_move_task(long selection_type)
{
	if (block->can_edit())
	{
		return active_pickers->get_move_task(selection_type);
	}

	return NULL;
}

long scenario_object_collection::index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *selection_type, long focus_index)
{
	real_point3d hit_point;
	real_vector3d clipped_ray;
	collision_result collision;
	long result = NONE;
	real min_distsq = REAL_MAX;

	*selection_type = NONE;

	if (!active_pickers->dont_clip_selection_ray() && collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit), &origin, &direction, NONE, &collision))
	{
		vector_from_points3d(&origin, &collision.point, &clipped_ray);
		scale_vector3d(&clipped_ray, 1.05f, &clipped_ray);
	}
	else
	{
		clipped_ray = direction;
	}

	if (focus_index != NONE)
	{
		long type = active_pickers->hit_test(focus_index, origin, clipped_ray, &hit_point, &min_distsq);

		if (type != NONE)
		{
			*selection_type = type;
			result = focus_index;
		}
	}
	else
	{
		for (long index = 0; index < block->count(); ++index)
		{
			long type = active_pickers->hit_test(index, origin, clipped_ray, &hit_point, &min_distsq);

			if (type != NONE)
			{
				*selection_type = type;
				result = index;
			}
		}
	}

	return result;
}

long scenario_object_collection::position_item(long index, real_point3d const &origin, real_vector3d const &direction)
{
	collision_result result;
	real_point3d new_position;

	global_game_view->collide_vector(origin, direction, &result);
	correct_object_position(&result, &new_position);
	set_item_position(index, new_position);
	active_pickers->initialize_object(index, result);

	return 0;
}

void scenario_object_collection::position_from_index(long index, real_point3d *position)
{
	active_helper->get_position(block, block->get_element(index), position);
}

bool scenario_object_collection::get_item_screen_position(long index, real_point2d *screen_position)
{
	bool result = false;
	real_point3d item_position;
	location location;

	position_from_index(index, &item_position);
	scenario_location_from_point(&location, &item_position);

	if (global_game_view->cluster_visible(location.cluster_index))
	{
		real_point3d camera_pos;
		real_vector3d eye_vector;

		global_game_view->get_camera_position(&camera_pos);
		vector_from_points3d(&camera_pos, &item_position, &eye_vector);

		if (!global_game_view->ray_hits_structure(camera_pos, eye_vector, NULL))
		{
			result = global_game_view->world_position_to_screen_point(item_position, screen_position);
		}
	}

	return result;
}

void scenario_object_collection::orientation_from_index(long index, game_object_orientation *orientation)
{
	active_helper->get_orientation(block, block->get_element(index), orientation);
}

void scenario_object_collection::active_basis_from_index(long index, real_quaternion *basis)
{
	if (use_object_local_axes())
	{
		game_object_orientation orientation;
		real_matrix4x3 matrix;

		orientation_from_index(index, &orientation);
		matrix4x3_rotation_from_vectors(&matrix, &orientation.forward, &orientation.up);
		hack_matrix4x3_rotation_to_quaternion(&matrix, basis);
	}
	else
	{
		csmemset(&basis->v, 0, sizeof(basis->v));
		basis->w = 1.0f;
	}
}

void scenario_object_collection::set_item_position(long index, real_point3d const &position)
{
	if (block->can_edit())
	{
		active_helper->set_position(block, block->get_element(index), position);
	}
}

void scenario_object_collection::set_item_position_with_collision(long index, collision_result const &collision)
{
	if (block->can_edit())
	{
		real_point3d new_position;

		correct_object_position(&collision, &new_position);
		active_helper->set_position(block, block->get_element(index), new_position);
		active_pickers->position_object(index, collision);
	}
}

void scenario_object_collection::set_item_orientation(long index, game_object_orientation const &orientation)
{
	if (block->can_edit())
	{
		active_helper->set_orientation(block, block->get_element(index), orientation);
	}
}

bool scenario_object_collection::use_object_local_axes() const
{
	return marker_config.local_axes || editor_is_key_down(VK_TAB) || active_helper->force_local_axes(block);
}

bool scenario_object_collection::ignore_environment_for_placement() const
{
	return active_helper->ignore_environment_for_placement(block);
}

real scenario_object_collection::get_object_radius(long index) const
{
	real_point3d position;
	real radius;

	active_pickers->get_render_sphere(index, &position, &radius);

	return radius;
}

unsigned long scenario_object_collection::get_movement_flags(long index)
{
	return active_helper->get_movement_flags(block, block->get_element(index));
}

bool scenario_object_collection::collection_matches_block(tag_block_interface *other_block) const
{
	return other_block && block->get_definition() == other_block->get_definition();
}

void *scenario_object_collection::get_element_direct_only_use_for_extreme_measures(long index, tag_block_definition *block_definition) const
{
	return block->get_element(index);
}

void scenario_object_collection::get_invalid_items(bit_vector const &items, bit_vector *invalid_items)
{
	invalid_items->resize(items.size());

	for (long index = items.first_set_flag(); index != NONE; index = items.next_set_flag(index))
	{
		invalid_items->set_flag(index, !active_helper->is_valid(block, block->get_element(index), global_game_view));
	}
}

void scenario_object_collection::get_element_name(long index, char *buffer, long buffer_size)
{
	block->get_element_name(index, buffer, buffer_size);
}

bool scenario_object_collection::suppress_modifier_keys_for_selection() const
{
	return active_pickers->suppress_modifier_keys_for_selection();
}
