/* ---------- headers */

#include "stdafx.h"
#include "sapien/create_tool_move.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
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
#include "toolbox/tag_helpers.h"

#include <map>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\create_tool_move.cpp"

#define RESET_OBJECT_Z_OFFSET (1.0f / 4096.0f)

#define NUMBER_OF_AXES 3

/* ---------- types */

/* One object of a collection, which the functions below move. */
struct placement_datum
{
	placement_datum(visible_object_collection &collection) :
		index(NONE),
		collection(collection)
	{
	}

	void set_index(long new_index)
	{
		match_assert(THIS_FILE, 103, new_index>=0 && new_index<collection.size());
		index = new_index;
	}

	void move_and_snap_with_vector(real_vector3d const &vector, int axis);
	void reset_object_z(real z_range, e_reset_object_z_direction direction);
	void rotate_with_vector_and_angle(real_vector3d const &axis, real angle, real_quaternion const &basis);
	void snap_to_any_marker(void);
	void snap_to_normal(real_vector3d const &normal);
	void snap_to_surface_normal(void);

	long index;
	visible_object_collection &collection;
};

/* ---------- globals */

/* the markers of the structure in each of its leaves */
static std::map<long, dynamic_array_wrapper<short> > structure_markers;

/* ---------- code */

void initialize_structure_markers(void)
{
	tag_block_wrapper<structure_marker> markers(&global_structure_bsp_get()->markers);

	structure_markers.clear();

	for (long index = 0; index < markers.size(); index++)
	{
		structure_markers[scenario_leaf_index_from_point(&markers[index].position)].push_back((short)index);
	}
}

void correct_object_position(s_editor_collision_result const *result, real_point3d *position, real surface_offset)
{
	match_line_base(52);

	match_assert(THIS_FILE, __LINE__Var + 1, result);
	match_assert(THIS_FILE, __LINE__Var + 2, position);

	if (result->type != NONE)
	{
		point_from_line3d(&result->point, &result->plane.n, surface_offset, position);
	}
}

void render_structure_markers(void)
{
	match_line_base(62);

	if (marker_config.snap_to_markers)
	{
		long camera_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&render.camera.position));
		std::map<long, dynamic_array_wrapper<short> >::const_iterator iter;
		unsigned long *pvs = camera_cluster_index == NONE ? NULL : structure_bsp_get_cluster_pvs(global_structure_bsp_get(), camera_cluster_index);
		tag_block_wrapper<structure_marker> markers(&global_structure_bsp_get()->markers);

		for (iter = structure_markers.begin(); iter != structure_markers.end(); ++iter)
		{
			long cluster_index = scenario_cluster_index_from_leaf_index(iter->first);

			if (cluster_index == NONE || !pvs || BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, __LINE__Var + 12, pvs), cluster_index))
			{
				dynamic_array_wrapper<short> const &indices = iter->second;

				for (long index = 0; index < indices.size(); index++)
				{
					structure_marker const &marker = markers[indices[index]];

					render_debug_quaternion(true, &marker.position, &marker.rotation, 0.1f);
					render_debug_string_at_point(&marker.position, marker.name, global_real_argb_orange);
				}
			}
		}
	}
}

void placement_datum::move_and_snap_with_vector(real_vector3d const &vector, int axis)
{
	match_line_base(113);

	match_assert(THIS_FILE, __LINE__Var + 1, index!=NONE);

	s_editor_collision_result result;
	real distance = magnitude3d(&vector);
	real_point3d position;
	unsigned long flags = collection.get_collision_flags();

	result.type = NONE;

	if (collection.position_from_index(index, &position))
	{
		if (axis != _z && !collection.ignore_environment_for_placement())
		{
			if (marker_config.gravity)
			{
				real_point3d requested_point;
				real_vector3d direction = { 0.0f, 0.0f, 0.0f };

				if (!collision_test_sphere(0, &position, 0.01f, NONE, NONE))
				{
					direction.k = -1000.0f;

					if (editor_collision_test_vector(&position, &direction, flags, NONE, &result))
					{
						position = result.point;
					}
				}

				point_from_line3d(&position, &vector, 1.0f, &requested_point);
				direction.k = tangent(marker_config.maximum_nudge_slope_angle * k_degrees_to_radians) * magnitude3d(&vector);
				point_from_line3d(&requested_point, &direction, -1.0f, &requested_point);
				direction.k *= 2.0f;

				if (!editor_collision_test_vector(&requested_point, &direction, flags, NONE, &result))
				{
					editor_collision_test_vector(&requested_point, &direction, flags | FLAG(_editor_collision_back_facing_surfaces_bit), NONE, &result);
				}
			}
			else
			{
				real_point3d temp_position = position;
				real step = MAX(marker_config.collision_radius, fabs(distance)) * (distance > 0.0f ? 1 : -1);
				real_vector3d movement = vector;

				normalize3d(&movement);
				scale_vector3d(&movement, step * 3.0f, &movement);

				if (collision_test_sphere(0, &temp_position, marker_config.collision_radius, NONE, NONE))
				{
					point_from_line3d(&temp_position, &movement, -0.5f, &temp_position);
				}

				if (global_game_view->collide_vector(temp_position, movement, collection.get_collision_flags(), collection.get_ignored_object_index(index), &result))
				{
					if (axis != NONE)
					{
						normalize3d(&movement);
						point_from_line3d(&result.point, &movement, -collection.get_surface_offset(), &position);
						result.type = NONE;
					}
				}
				else
				{
					normalize3d(&movement);
					scale_vector3d(&movement, distance, &movement);
					point_from_line3d(&position, &movement, 1.0f, &position);
				}
			}
		}
		else
		{
			point_from_line3d(&position, &vector, 1.0f, &position);
		}

		snap_to_any_marker();

		if (result.type != NONE)
		{
			collection.set_item_position_with_collision(index, result);
		}
		else
		{
			collection.set_item_position(index, position);
		}

		editor_set_modified(NONE, true);
	}
}

void placement_datum::reset_object_z(real z_range, e_reset_object_z_direction direction)
{
	real_point3d position;

	if (collection.position_from_index(index, &position))
	{
		real_point3d new_up_position = position;
		real_point3d new_down_position = position;
		real new_z = position.z;
		unsigned long flags = collection.get_collision_flags();

		new_up_position.z = REAL_MAX;
		new_down_position.z = REAL_MIN;

		real_vector3d offsets[2] = { { 0.0f, 0.0f, z_range }, { 0.0f, 0.0f, -z_range } };
		s_editor_collision_result result;
		long ignored_object_index = collection.get_ignored_object_index(index);

		if (direction == _reset_object_z_both || direction == _reset_object_z_up)
		{
			if (editor_collision_test_vector(&position, &offsets[0], flags | FLAG(_editor_collision_back_facing_surfaces_bit), ignored_object_index, &result))
			{
				new_up_position = result.point;
				new_up_position.z += RESET_OBJECT_Z_OFFSET;
			}
		}

		if (direction == _reset_object_z_both || direction == _reset_object_z_down)
		{
			if (editor_collision_test_vector(&position, &offsets[1], flags, ignored_object_index, &result))
			{
				new_down_position = result.point;
				new_down_position.z += RESET_OBJECT_Z_OFFSET;
			}
		}

		if (fabs(new_down_position.z - new_z) <= fabs(new_up_position.z - new_z))
		{
			new_z = new_down_position.z;
		}
		else
		{
			new_z = new_up_position.z;
		}

		if (fabs(position.z - new_z) <= z_range)
		{
			position.z = new_z;
			collection.set_item_position(index, position);
		}
	}
}

void placement_datum::rotate_with_vector_and_angle(real_vector3d const &axis, real angle, real_quaternion const &basis)
{
	match_line_base(269);

	match_assert(THIS_FILE, __LINE__Var + 1, index!=NONE);

	real_vector3d normal = axis;
	real_quaternion q;
	game_object_orientation orient;

	quaternion_transform_point(&basis, (real_point3d const *)&normal, (real_point3d *)&normal);
	normalize3d(&normal);
	quaternion_from_angle_and_vector(&q, angle, &normal);

	collection.orientation_from_index(index, &orient);
	quaternion_transform_point(&q, (real_point3d const *)&orient.forward, (real_point3d *)&orient.forward);
	quaternion_transform_point(&q, (real_point3d const *)&orient.up, (real_point3d *)&orient.up);
	collection.set_item_orientation(index, orient);

	editor_set_modified(NONE, true);
}

void placement_datum::snap_to_any_marker(void)
{
	match_line_base(291);

	match_assert(THIS_FILE, __LINE__Var + 1, index!=NONE);

	if (marker_config.snap_to_markers)
	{
		real_point3d position;

		if (collection.position_from_index(index, &position))
		{
			tag_block_wrapper<structure_marker> markers(&global_structure_bsp_get()->markers);
			long leaf_index = scenario_leaf_index_from_point(&position);
			real closest_distance_squared = SQR(marker_config.marker_snap_distance);
			short closest_marker_index = NONE;

			for (short const *iter = structure_markers[leaf_index].begin(); iter != structure_markers[leaf_index].end(); ++iter)
			{
				structure_marker const &marker = markers[*iter];
				real distance_squared = distance_squared3d(&position, &marker.position);

				if (distance_squared < closest_distance_squared)
				{
					closest_distance_squared = distance_squared;
					closest_marker_index = *iter;
				}
			}

			if (closest_marker_index != NONE)
			{
				structure_marker const &marker = markers[closest_marker_index];
				real_matrix4x3 matrix;
				game_object_orientation orient;

				matrix4x3_rotation_from_quaternion(&matrix, &marker.rotation);
				orient.forward = matrix.forward;
				orient.up = matrix.up;
				collection.set_item_position(index, marker.position);
				collection.set_item_orientation(index, orient);
			}
		}
	}
}

void placement_datum::snap_to_normal(real_vector3d const &normal)
{
	match_line_base(338);

	match_assert(THIS_FILE, __LINE__Var + 1, index!=NONE);

	real_quaternion q;
	game_object_orientation orientation;

	collection.orientation_from_index(index, &orientation);

	/* the shortest rotation that takes the up vector to the normal; opposite vectors need an axis for the half turn */
	real s = sqrt(2.0f * (1.0f + dot_product3d(&normal, &orientation.up)));

	if (s >= 0.01)
	{
		cross_product3d(&orientation.up, &normal, &q.v);
		scale_vector3d(&q.v, 1.0f / s, &q.v);
		q.w = s / 2.0f;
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

		normalize3d_with_default(&orientation.forward, global_forward3d);
		normalize3d_with_default(&orientation.up, global_up3d);
		cross_product3d(&orientation.up, &orientation.forward, &left);
		normalize3d_with_default(&left, global_left3d);
		cross_product3d(&orientation.forward, &left, &orientation.up);

		if (!valid_real_vector3d_axes2(&orientation.forward, &orientation.up))
		{
			orientation.forward = *global_forward3d;
			orientation.up = *global_up3d;
		}
	}

	collection.set_item_orientation(index, orientation);

	editor_set_modified(NONE, true);
}

/* the normal of the surface at the position */
bool get_surface_normal(real_point3d const *position, real_vector3d *out_normal)
{
	match_line_base(389);

	match_assert(THIS_FILE, __LINE__Var + 1, out_normal);

	bool hit = false;
	real_vector3d dist = { 0.0f, 0.0f, 0.0f };
	collision_result result;

	if (collision_test_pill(_collision_test_environment_flags, position, &dist, 0.05f, NONE, NONE, &result))
	{
		*out_normal = result.plane.n;
		hit = true;
	}

	return hit;
}

void placement_datum::snap_to_surface_normal(void)
{
	real_point3d position;
	real_vector3d normal;

	if (collection.position_from_index(index, &position) && get_surface_normal(&position, &normal))
	{
		snap_to_normal(normal);
	}
}

void visible_object_collection::move_selected_objects_along_axis(real distance, int axis, real_quaternion const &basis, bit_vector const &selected_items)
{
	match_line_base(425);

	match_assert(THIS_FILE, __LINE__Var + 1, axis>=NONE && axis<NUMBER_OF_AXES);

	long index;
	long count = size();
	placement_datum datum(*this);
	real_vector3d movement = { 0.0f, 0.0f, 0.0f };

	movement.n[axis] = distance;
	quaternion_transform_point(&basis, (real_point3d const *)&movement, (real_point3d *)&movement);

	for (index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			datum.set_index(index);
			datum.move_and_snap_with_vector(movement, axis);
		}
	}
}

void visible_object_collection::move_selected_objects_to_position(real_point3d const &origin, real_vector3d const &direction, long focus_index, bit_vector const &selected_items)
{
	match_line_base(451);

	match_assert(THIS_FILE, __LINE__Var + 1, focus_index!=NONE);

	long ignored_object_index = get_ignored_object_index(focus_index);
	s_editor_collision_result result;

	if (global_game_view->collide_vector(origin, direction, get_collision_flags(), ignored_object_index, &result))
	{
		long index = focus_index;
		long count = size();
		placement_datum datum(*this);
		real_vector3d movement;
		real_point3d position;

		if (position_from_index(index, &position))
		{
			vector_from_points3d(&position, &result.point, &movement);
			set_item_position_with_collision(index, result);
			datum.set_index(index);
			datum.snap_to_any_marker();

			for (index = 0; index < count; index++)
			{
				if (selected_items[index] && index != focus_index)
				{
					datum.set_index(index);
					datum.move_and_snap_with_vector(movement, NONE);
				}
			}
		}
	}
}

void visible_object_collection::rotate_selected_objects_with_vector_and_angle(real_vector3d const &axis, real angle, bit_vector const &selected_items, bool world_axes)
{
	long index;
	long count = size();
	placement_datum datum(*this);

	for (index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			real_quaternion basis;

			datum.set_index(index);

			if (world_axes)
			{
				basis = *global_identity_quaternion;
			}
			else
			{
				active_basis_from_index(index, &basis);
			}

			datum.rotate_with_vector_and_angle(axis, angle, basis);
		}
	}
}

void visible_object_collection::snap_selected_objects_to_surface_normals(bit_vector const &selected_items)
{
	long index;
	long count = size();
	placement_datum datum(*this);

	for (index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			datum.set_index(index);
			datum.snap_to_surface_normal();
		}
	}
}

void visible_object_collection::reset_selected_objects_z(bit_vector const &selected_items, real z_range, e_reset_object_z_direction direction)
{
	long index;
	long count = size();
	placement_datum datum(*this);

	for (index = 0; index < count; index++)
	{
		if (selected_items[index])
		{
			datum.set_index(index);
			datum.reset_object_z(z_range, direction);
		}
	}
}
