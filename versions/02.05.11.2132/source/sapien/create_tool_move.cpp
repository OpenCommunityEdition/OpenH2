/* ---------- headers */

#include <map>

#include "sapien/stdafx.h"

#include "sapien/create_tool_move.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/editor_save.h"
#include "sapien/game_view_interface.h"
#include "sapien/utility_wrappers.h"
#include "sapien/visible_object_collection.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define THIS_FILE "create_tool_move.cpp"

/* ---------- types */

/* One object of a collection, which the functions below move. */
struct placement_datum
{
	placement_datum(visible_object_collection *collection) :
		index(NONE),
		collection(collection)
	{
	}

	void get_position(real_point3d *position) const
	{
		collection->position_from_index(index, position);
	}

	void reset_object_z(real z_range, e_reset_object_z_direction direction);
	void rotate_with_vector_and_angle(real_vector3d const &axis, real angle, real_quaternion const &basis);
	void snap_to_normal(real_vector3d const &normal);
	void snap_to_any_marker(void);
	void move_and_snap_with_vector(real_vector3d const &vector, int axis);

	long index;
	visible_object_collection *collection;
};

/* ---------- globals */

/* the markers of the structure in each of its leaves */
static std::map<long, dynamic_array_wrapper<short> > structure_markers;

/* ---------- code */

void correct_object_position(collision_result const *result, real_point3d *position)
{
	if (result->surface_index != NONE)
	{
		point_from_line3d(&result->point, &result->plane.n, marker_config.surface_offset, position);
	}
}

void placement_datum::reset_object_z(real z_range, e_reset_object_z_direction direction)
{
	real_point3d position;

	get_position(&position);

	real original_z = position.z;
	real_point3d new_up_position;
	real_point3d new_down_position;

	new_up_position.z = REAL_MAX;
	new_down_position.z = REAL_MIN;

	real_vector3d offsets[2] = { { 0.0f, 0.0f, z_range }, { 0.0f, 0.0f, -z_range } };
	collision_result result;

	switch (direction)
	{
		case _reset_object_z_both:
			if (editor_collision_test_vector(&position, &offsets[0], FLAG(_editor_collision_back_facing_surfaces_bit), &result))
			{
				new_up_position = result.point;
			}

			if (editor_collision_test_vector(&position, &offsets[1], 0, &result))
			{
				new_down_position = result.point;
			}
			break;
		case _reset_object_z_up:
			if (editor_collision_test_vector(&position, &offsets[0], FLAG(_editor_collision_back_facing_surfaces_bit), &result))
			{
				new_up_position = result.point;
			}
			break;
		case _reset_object_z_down:
			if (editor_collision_test_vector(&position, &offsets[1], 0, &result))
			{
				new_down_position = result.point;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 249);
			break;
	}

	real new_z = fabs(new_down_position.z - original_z) <= fabs(new_up_position.z - original_z) ? new_down_position.z : new_up_position.z;

	if (fabs(position.z - new_z) <= z_range)
	{
		position.z = new_z;
		collection->set_item_position(index, position);
	}
}

void placement_datum::rotate_with_vector_and_angle(real_vector3d const &axis, real angle, real_quaternion const &basis)
{
	real_vector3d world_axis = axis;
	real_quaternion rotation;
	game_object_orientation orientation;

	quaternion_transform_point(&basis, (real_point3d const *)&world_axis, (real_point3d *)&world_axis);
	normalize3d(&world_axis);
	quaternion_from_angle_and_vector(&rotation, angle, &world_axis);

	collection->orientation_from_index(index, &orientation);
	quaternion_transform_point(&rotation, (real_point3d const *)&orientation.forward, (real_point3d *)&orientation.forward);
	quaternion_transform_point(&rotation, (real_point3d const *)&orientation.up, (real_point3d *)&orientation.up);
	collection->set_item_orientation(index, orientation);

	editor_set_modified(NONE, true);
}

void visible_object_collection::rotate_selected_objects_with_vector_and_angle(real_vector3d const &axis, real angle, bit_vector const &selected_items)
{
	long count = size();
	placement_datum datum(this);

	for (long index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			real_quaternion basis;

			datum.index = index;
			active_basis_from_index(index, &basis);
			datum.rotate_with_vector_and_angle(axis, angle, basis);
		}
	}
}

void visible_object_collection::reset_selected_objects_z(bit_vector const &selected_items, real z_range, e_reset_object_z_direction direction)
{
	long count = size();
	placement_datum datum(this);

	for (long index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			datum.index = index;
			datum.reset_object_z(z_range, direction);
		}
	}
}

void placement_datum::snap_to_normal(real_vector3d const &normal)
{
	game_object_orientation orientation;
	real_quaternion q;

	collection->orientation_from_index(index, &orientation);

	/* the shortest rotation that takes the up vector to the normal; opposite vectors need an axis for the half turn */
	real s = square_root((dot_product3d(&orientation.up, &normal) + 1.0f) * 2.0f);

	if (s >= 0.01)
	{
		cross_product3d(&orientation.up, &normal, &q.v);
		scale_vector3d(&q.v, 1.0f / s, &q.v);
		q.w = s * 0.5f;
	}
	else
	{
		q.v = orientation.forward;
		q.w = 0.0f;
	}

	quaternion_transform_point(&q, (real_point3d const *)&orientation.forward, (real_point3d *)&orientation.forward);
	orientation.up = normal;

	if (!valid_real_vector3d_axes2(&orientation.forward, &orientation.up))
	{
		real_vector3d left;

		cross_product3d(&orientation.up, &orientation.forward, &left);
		normalize3d(&left);
		cross_product3d(&orientation.forward, &left, &orientation.up);
	}

	collection->set_item_orientation(index, orientation);

	editor_set_modified(NONE, true);
}

void visible_object_collection::snap_selected_objects_to_surface_normals(bit_vector const &selected_items)
{
	long count = size();
	placement_datum datum(this);

	for (long index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			datum.index = index;

			real_vector3d vector = { 0.0f, 0.0f, 0.0f };
			real_point3d position;
			collision_result collision;

			datum.get_position(&position);

			if (collision_test_pill(_collision_test_environment_flags, &position, &vector, 0.05f, NONE, &collision))
			{
				datum.snap_to_normal(collision.plane.n);
			}
		}
	}
}

void render_structure_markers(void)
{
	if (marker_config.snap_to_markers)
	{
		long camera_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&render.camera.position));
		unsigned long const *pvs = camera_cluster_index == NONE ? NULL : structure_bsp_get_cluster_pvs(global_structure_bsp_get(), camera_cluster_index);
		tag_block const *markers = &global_structure_bsp_get()->markers;

		for (std::map<long, dynamic_array_wrapper<short> >::const_iterator iter = structure_markers.begin(); iter != structure_markers.end(); ++iter)
		{
			long cluster_index = scenario_cluster_index_from_leaf_index(iter->first);

			if (cluster_index == NONE || !pvs || BIT_VECTOR_TEST_FLAG(pvs, cluster_index))
			{
				dynamic_array_wrapper<short> const &indices = iter->second;

				for (long index = 0; index < indices.size(); index++)
				{
					long marker_index = indices[index];
					structure_marker const *marker = (structure_marker const *)tag_block_get_element(markers, marker_index);

					OLD_render_debug_quaternion(true, &marker->position, &marker->rotation, 0.1f);
					OLD_render_debug_string_at_point(&marker->position, marker->name, global_real_argb_orange);
				}
			}
		}
	}
}

void initialize_structure_markers(void)
{
	tag_block const *markers = &global_structure_bsp_get()->markers;

	structure_markers.clear();

	for (long index = 0; index < markers->count; index++)
	{
		structure_marker const *marker = (structure_marker const *)tag_block_get_element(markers, index);

		structure_markers[scenario_leaf_index_from_point(&marker->position)].push_back((short)index);
	}
}

void placement_datum::snap_to_any_marker(void)
{
	if (marker_config.snap_to_markers)
	{
		real_point3d position;

		get_position(&position);

		tag_block const *markers = &global_structure_bsp_get()->markers;
		long leaf_index = scenario_leaf_index_from_point(&position);
		real closest_distance_squared = SQR(marker_config.marker_snap_distance);
		short closest_marker_index = NONE;

		for (short const *iter = structure_markers[leaf_index].begin(); iter != structure_markers[leaf_index].end(); ++iter)
		{
			long marker_index = *iter;
			structure_marker const *marker = (structure_marker const *)tag_block_get_element(markers, marker_index);
			real distance_squared = distance_squared3d(&position, &marker->position);

			if (distance_squared < closest_distance_squared)
			{
				closest_distance_squared = distance_squared;
				closest_marker_index = *iter;
			}
		}

		if (closest_marker_index != NONE)
		{
			structure_marker const *marker = (structure_marker const *)tag_block_get_element(markers, closest_marker_index);
			real_matrix4x3 matrix;
			game_object_orientation orient;

			matrix4x3_rotation_from_quaternion(&matrix, &marker->rotation);
			orient.forward = matrix.forward;
			orient.up = matrix.up;
			collection->set_item_position(index, marker->position);
			collection->set_item_orientation(index, orient);
		}
	}
}

void placement_datum::move_and_snap_with_vector(real_vector3d const &vector, int axis)
{
	real distance = magnitude3d(&vector);
	real_point3d position;
	collision_result collision;

	get_position(&position);

	if (axis != _z && !collection->ignore_environment_for_placement())
	{
		if (marker_config.gravity)
		{
			real_point3d start;
			real_vector3d ray = { 0.0f, 0.0f, 0.0f };

			if (!collision_test_sphere(&position, 0.01f, NONE))
			{
				ray.k = -1000.0f;

				if (collision_test_vector(_collision_test_environment_flags, &position, &ray, NONE, &collision))
				{
					position = collision.point;
				}
			}

			point_from_line3d(&position, &vector, 1.0f, &start);
			ray.k = tangent(marker_config.maximum_nudge_slope_angle * (_pi / 180.0f)) * magnitude3d(&vector);
			start.x -= ray.i;
			start.y -= ray.j;
			start.z -= ray.k;
			ray.k *= 2.0f;

			if (collision_test_vector(_collision_test_environment_flags, &start, &ray, NONE, &collision)
				|| collision_test_vector(FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit), &start, &ray, NONE, &collision))
			{
				correct_object_position(&collision, &position);
			}
		}
		else
		{
			real_point3d start = position;
			double step = MAX(marker_config.collision_radius, fabs(distance));
			int sign = distance > 0.0f ? 1 : -1;
			real_vector3d ray = vector;
			collision_result collision;

			normalize3d(&ray);

			real scale = (real)(sign * step) * 3.0f;
			scale_vector3d(&ray, scale, &ray);

			if (collision_test_sphere(&start, marker_config.collision_radius, NONE))
			{
				point_from_line3d(&start, &ray, -0.5f, &start);
			}

			if (global_game_view->collide_vector(start, ray, &collision))
			{
				if (axis != NONE)
				{
					normalize3d(&ray);
					point_from_line3d(&collision.point, &ray, -marker_config.surface_offset, &position);
				}
				else
				{
					correct_object_position(&collision, &position);
				}
			}
			else
			{
				normalize3d(&ray);
				scale_vector3d(&ray, distance, &ray);
				position.x += ray.i;
				position.y = position.y + ray.j;
				position.z = position.z + ray.k;
			}
		}
	}
	else
	{
		position.x += vector.i;
		position.y += vector.j;
		position.z += vector.k;
	}

	snap_to_any_marker();
	collection->set_item_position(index, position);

	editor_set_modified(NONE, true);
}

void visible_object_collection::move_selected_objects_along_axis(real distance, int axis, real_quaternion const &basis, bit_vector const &selected_items)
{
	long count = size();
	placement_datum datum(this);
	real_vector3d movement = { 0.0f, 0.0f, 0.0f };

	movement.n[axis] = distance;
	quaternion_transform_point(&basis, (real_point3d const *)&movement, (real_point3d *)&movement);

	for (long index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			datum.index = index;
			datum.move_and_snap_with_vector(movement, axis);
		}
	}
}

void visible_object_collection::move_selected_objects_to_position(real_point3d const &origin, real_vector3d const &direction, long focus_index, bit_vector const &selected_items)
{
	collision_result result;

	if (global_game_view->collide_vector(origin, direction, &result))
	{
		long count = size();
		placement_datum datum(this);
		real_point3d focus_position;
		real_vector3d movement;

		position_from_index(focus_index, &focus_position);
		vector_from_points3d(&focus_position, &result.point, &movement);
		set_item_position_with_collision(focus_index, result);
		datum.index = focus_index;
		datum.snap_to_any_marker();

		for (long index = 0; index < count; index++)
		{
			if (selected_items[index] && index != focus_index)
			{
				datum.index = index;
				datum.move_and_snap_with_vector(movement, NONE);
			}
		}
	}
}
