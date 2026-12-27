/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\items\\items.cpp"

enum
{
	_collision_test_item_flags =
		_collision_test_environment_flags |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_objects_bit) |
		(_collision_test_objects_all_types_flags & ~(FLAG(_collision_test_objects_weapons_bit) | FLAG(_collision_test_objects_equipment_bit))) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),

	_object_item_rest_type_mask = _object_mask_scenery | _object_mask_device
};

/* ---------- prototypes */

static void verify_item_location(long item_index);
static void item_adjust_for_angular_velocity_change(long object_index);
static void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position);

/* ---------- code */

void items_initialize(void)
{
}

void items_initialize_for_new_map(void)
{
}

void items_dispose_from_old_map(void)
{
}

void items_dispose(void)
{
}

bool item_new(long item_index)
{
	item_datum *item = item_get(item_index);

	SET_FLAG(item->object.flags, _object_static_lighting_recompute_bit, true);
	item->item.last_owned_time = game_time_get();
	item->item.ignore_object_index = NONE;

	return true;
}

void item_delete(long item_index)
{
}

static void verify_item_location(long item_index)
{
}

bool item_update(long item_index)
{
	static profile_section profile_section_item_update = { "item_update", NONE, true };

	static real const item_maximum_speed = 0.1f;
	item_datum *item = item_get(item_index);
	item_definition const *definition = item_definition_get(item->definition_index);

	profile_enter(profile_section_item_update);
	collision_log_begin_user(THIS_FILE, 152, _collision_user_items);

	if (TEST_FLAG(item->object.flags, _object_connected_to_map_bit) &&
		item->object.parent_object_index == NONE)
	{
		if (TEST_FLAG(definition->item.flags, _item_always_maintains_z_up_bit) &&
			!realcmp(item->object.up.k, 1.0f))
		{
			real_vector3d left;

			item->object.up = *global_up3d;
			cross_product3d(&item->object.up, &item->object.forward, &left);
			cross_product3d(&left, &item->object.up, &item->object.forward);

			if (normalize3d(&item->object.forward) == 0.0f)
			{
				item->object.forward = *global_forward3d;
			}
		}

		if (!TEST_FLAG(item->object.flags, _object_at_rest_bit))
		{
			real_vector3d new_velocity;
			real_point3d new_position;
			collision_result collision;

			new_velocity = item->object.translational_velocity;

			if (!TEST_FLAG(definition->item.flags, _item_antigravity_bit))
			{
				new_velocity.k -= global_gravity;
			}

			new_position.x = item->object.position.x + new_velocity.i;
			new_position.y = item->object.position.y + new_velocity.j;
			new_position.z = item->object.position.z + new_velocity.k;

			if (collision_test_line(
				_collision_test_item_flags,
				&item->object.position,
				&new_position,
				item->item.ignore_object_index,
				&collision))
			{
				real impact_scale;

				point_from_line3d(&new_position, &collision.plane.n, 0.05f, &new_position);
				impact_scale = magnitude3d(&new_velocity) / item_maximum_speed;
				impact_scale = PIN(impact_scale, 0.0f, 1.0f);

				if (definition->item.material_effects.index != NONE &&
					material_effect_visible(&collision.point))
				{
					material_effect_new(
						definition->item.material_effects.index,
						_material_effect_impact,
						global_material_index_get_old_material_type(collision.global_material_index),
						&collision.point,
						&collision.plane.n,
						&collision.location,
						impact_scale);
				}

				if (definition->item.collision_sound.index != NONE)
				{
					sound_location location;

					location.position = new_position;
					location.forward = collision.plane.n;
					location.translational_velocity = *global_zero_vector3d;
					location.game_location = item->object.location;
					unattached_impulse_sound_new(definition->item.collision_sound.index, &location, impact_scale);
				}

				if ((collision.type == _collision_result_structure ||
					(collision.type == _collision_result_object &&
					TEST_FLAG(_object_item_rest_type_mask, object_get_type(collision.object_index)))) &&
					collision.plane.n.k > 0.7071f &&
					-dot_product3d(&collision.plane.n, &new_velocity) < 0.05f)
				{
					new_position = collision.point;
					item_align_to_normal_and_point(item_index, &collision.plane.n, &collision.point, &new_position);
					new_velocity.i = new_velocity.j = new_velocity.k = 0.0f;
					scale_vector3d(&collision.plane.n, dot_product3d(&collision.plane.n, &item->object.angular_velocity), &item->object.angular_velocity);

					if (game_is_campaign() &&
						item->object.owner_player_index == NONE)
					{
						object_set_garbage(item_index, true);
					}

					SET_FLAG(item->object.flags, _object_at_rest_bit, true);

					switch (collision.type)
					{
					case _collision_result_structure:
						SET_FLAG(item->item.flags, _item_on_structure_bit, true);
						item->item.rested_surface_index = (short)collision.surface_index;
						item->item.bsp_index = global_structure_bsp_index_get();
						break;
					case _collision_result_object:
					{
						real_matrix4x3 const *node_matrix;

						SET_FLAG(item->item.flags, _item_on_object_bit, true);
						item->item.item_on_rest_object_index = collision.object_index;
						node_matrix = object_get_node_matrix(item->item.item_on_rest_object_index, 0);
						matrix4x3_inverse_transform_point(node_matrix, &collision.point, &item->item.item_rest_object_offset);
						break;
					}

					default:
						match_unreachable(THIS_FILE, 261);
						break;
					}

					item->item.rotation_axis = collision.plane.n;
					item_adjust_for_angular_velocity_change(item_index);
					item->item.ignore_object_index = NONE;
				}
				else
				{
					real bounce = -dot_product3d(&new_velocity, &collision.plane.n) * 1.4f;

					if (collision.type != _collision_result_structure)
					{
						bounce = MIN(1.5f, bounce);
					}

					point_from_line3d((real_point3d const *)&new_velocity, &collision.plane.n, bounce, (real_point3d *)&new_velocity);
					new_position = collision.point;

					if (collision_test_point(_collision_test_item_flags, &new_position, item_index))
					{
						point_from_line3d(&collision.point, &collision.plane.n, 0.05f, &new_position);
					}

					if (collision_test_point(_collision_test_item_flags, &new_position, item_index))
					{
					}

					verify_item_location(item_index);
				}
			}

			item->object.translational_velocity = new_velocity;
			object_translate(item_index, &new_position, &collision.location);
			verify_item_location(item_index);
		}
		else if (!TEST_FLAG(definition->item.flags, _item_antigravity_bit))
		{
			object_marker marker;
			real_point3d position;

			if (object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
			{
				point_from_line3d(&marker.matrix.position, &item->item.rotation_axis, 0.25f, &position);
			}
			else
			{
				position = item->object.position;
			}

			if (TEST_FLAG(item->item.flags, _item_on_structure_bit) &&
				item->item.rested_surface_index != NONE &&
				item->item.bsp_index == global_structure_bsp_index_get())
			{
				collision_bsp *bsp = global_collision_bsp_get();
				small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, item->item.rested_surface_index, small_collision_surface);

				if (TEST_FLAG(surface->flags, _collision_surface_breakable_bit) &&
					!breakable_surface_extant(surface->breakable_surface_index))
				{
					real_vector3d gravity;

					scale_vector3d(global_down3d, global_gravity, &gravity);
					SET_FLAG(item->item.flags, _item_on_structure_bit, false);
					item->item.rested_surface_index = NONE;
					item_accelerate(item_index, &gravity, false);
				}
			}
			else if (TEST_FLAG(item->item.flags, _item_on_object_bit))
			{
				if (object_try_and_get(item->item.item_on_rest_object_index))
				{
					real_point3d origin;
					real_matrix4x3 const *matrix = object_get_node_matrix(item->item.item_on_rest_object_index, 0);

					matrix4x3_transform_point(matrix, &item->item.item_rest_object_offset, &origin);
					item_align_to_normal_and_point(item_index, &item->item.rotation_axis, &origin, NULL);
				}
				else
				{
					real_vector3d gravity;

					scale_vector3d(global_down3d, global_gravity, &gravity);
					SET_FLAG(item->item.flags, _item_on_object_bit, false);
					item_accelerate(item_index, &gravity, false);
				}
			}

			scale_vector3d(&item->object.angular_velocity, 0.9f, &item->object.angular_velocity);
			item_adjust_for_angular_velocity_change(item_index);
		}

		if (TEST_FLAG(item->item.flags, _item_has_nonzero_angular_velocity_bit))
		{
			object_marker marker;
			real_matrix4x3 ground_point_matrix;
			real_vector3d left;

			if (TEST_FLAG(item->object.flags, _object_at_rest_bit) &&
				object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
			{
				ground_point_matrix = marker.matrix;
				rotate_vector_about_axis(&ground_point_matrix.forward, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
				rotate_vector_about_axis(&ground_point_matrix.up, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
				cross_product3d(&ground_point_matrix.up, &ground_point_matrix.forward, &ground_point_matrix.left);
				cross_product3d(&ground_point_matrix.left, &ground_point_matrix.up, &ground_point_matrix.forward);
				normalize3d(&ground_point_matrix.forward);
				normalize3d(&ground_point_matrix.left);
				normalize3d(&ground_point_matrix.up);
				object_align_marker_to_matrix(object_get(item_index), &marker, &ground_point_matrix);
			}
			else
			{
				rotate_vector_about_axis(&item->object.forward, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
				rotate_vector_about_axis(&item->object.up, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
				verify_item_location(item_index);
			}

			normalize3d(&item->object.up);
			cross_product3d(&item->object.up, &item->object.forward, &left);
			cross_product3d(&left, &item->object.up, &item->object.forward);
			normalize3d(&item->object.forward);
		}

		verify_item_location(item_index);
	}

	if (item->item.detonation_ticks > 0)
	{
		item->item.detonation_ticks -= 1;

		if (item->item.detonation_ticks == 0)
		{
			effect_new_from_object(definition->item.detonation_effect.index, item_index, item_index, 0.0f, 0.0f, NULL, NULL);
			object_delete(item_index);
		}
	}

	if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
	{
		item->item.last_owned_time = game_time_get();
	}

	collision_log_end_user(THIS_FILE, 446);
	profile_exit(profile_section_item_update);

	return true;
}

bool dangerous_items_near_player(void)
{
	c_object_iterator<item_datum> iterator;

	iterator.begin(_object_mask_item, FLAG(_object_header_active_bit));

	while (iterator.next())
	{
		item_datum const *item = iterator.get_datum();

		if (item->item.detonation_ticks > 0)
		{
			return true;
		}
	}

	return false;
}

void item_in_unit_inventory(long item_index, long owner_unit_index)
{
	item_datum *item = item_get(item_index);

	if (owner_unit_index != NONE)
	{
		unit_datum *unit = unit_get(owner_unit_index);

		SET_FLAG(item->item.flags, _item_in_unit_inventory_bit, true);
		SET_FLAG(item->item.flags, _item_belongs_to_player_bit, unit->unit.player_index != NONE);
		item->object.owner_player_index = unit->unit.player_index;
		object_set_garbage(item_index, false);
		SET_FLAG(item->item.flags, _item_on_structure_bit, false);
		SET_FLAG(item->item.flags, _item_does_not_accelerate_bit, false);
		item->object.location.leaf_index = NONE;
		item->object.location.cluster_index = NONE;
		scenario_location_award_bonus(&item->object.location);
	}
	else
	{
		SET_FLAG(item->item.flags, _item_in_unit_inventory_bit, false);
		SET_FLAG(item->item.flags, _item_belongs_to_player_bit, false);
	}
}

void item_hide_inventory(long item_index)
{
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 510, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
	match_assert(THIS_FILE, 511, !TEST_FLAG(item->object.flags, _object_hidden_bit));

	if (item->object.parent_object_index != NONE)
	{
		object_detach(item_index);
	}

	object_set_hidden(item_index, true);
	object_set_in_limbo(item_index, true);
	object_activate(item_index);
}

void item_show_inventory(long item_index, long owner_unit_index, string_id parent_marker_name, string_id child_marker_name)
{
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 536, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
	match_assert(THIS_FILE, 537, TEST_FLAG(item->object.flags, _object_hidden_bit));
	match_assert(THIS_FILE, 538, item->object.parent_object_index==NONE);

	object_set_in_limbo(item_index, false);
	object_set_hidden(item_index, false);
	object_attach_to_marker(owner_unit_index, parent_marker_name, item_index, child_marker_name);
}

void item_accelerate(long item_index, real_vector3d const *acceleration, bool detonates_explosives)
{
	item_datum *item = item_get(item_index);
	item_definition const *item_definition = item_definition_get(item->definition_index);

	if (!TEST_FLAG(item->item.flags, _item_does_not_accelerate_bit))
	{
		collision_log_begin_user(THIS_FILE, 558, _collision_user_items);

		if (item->object.parent_object_index == NONE)
		{
			if (detonates_explosives &&
				!game_is_multiplayer() &&
				TEST_FLAG(item_definition->item.flags, _item_destroyed_by_explosions_bit))
			{
				item_detonate(item_index);
			}

			if (TEST_FLAG(item->item.flags, _item_on_structure_bit))
			{
				if (magnitude_squared3d(acceleration) < _real_epsilon)
				{
				}
				else
				{
					object_marker marker;

					if (object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
					{
						collision_bsp *bsp = global_collision_bsp_get();
						small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, item->item.rested_surface_index, small_collision_surface);
						real_plane3d collision_plane;
						real_point3d new_point;
						real distance;

						small_bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &collision_plane);
						distance = plane3d_distance_to_point(&collision_plane, &marker.matrix.position);
						point_from_line3d(&marker.matrix.position, &collision_plane.n, (-distance + 0.05f), &new_point);
						object_translate(item_index, &new_point, NULL);
					}

					SET_FLAG(item->object.flags, _object_at_rest_bit, false);
					SET_FLAG(item->item.flags, _item_on_structure_bit, false);
				}
			}
			else
			{
				SET_FLAG(item->object.flags, _object_at_rest_bit, false);
			}

			add_vectors3d(&item->object.translational_velocity, acceleration, &item->object.translational_velocity);

			if (item->item.ignore_object_index == NONE &&
				TEST_FLAG(item->item.flags, _item_on_structure_bit) &&
				magnitude_squared3d(acceleration) < _real_epsilon)
			{
				object_marker marker;
				real_vector3d angular_acceleration;
				real_vector3d up;

				if (object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
				{
					up = marker.matrix.up;
				}
				else
				{
					up = *global_up3d;
				}

				scale_vector3d(&up, _real_random_range(get_global_random_seed_address(), THIS_FILE, 641, -_pi / 2, _pi / 2), &angular_acceleration);
				add_vectors3d(&item->object.angular_velocity, &angular_acceleration, &item->object.angular_velocity);
			}
			else
			{
				real_vector3d random_angular_velocity;
				real spin = magnitude3d(acceleration);

				if (spin < _real_epsilon)
				{
					spin = _real_random(get_global_random_seed_address(), THIS_FILE, 653);
				}

				cross_product3d(global_up3d, acceleration, &random_angular_velocity);

				if (!(normalize3d(&random_angular_velocity) > 0.0f))
				{
					_random_direction3d(get_global_random_seed_address(), THIS_FILE, 659, &random_angular_velocity);
				}

				scale_vector3d(
					&random_angular_velocity,
					_real_random(get_global_random_seed_address(), THIS_FILE, 662) * (_pi / 2) * spin,
					&random_angular_velocity);
				add_vectors3d(&item->object.angular_velocity, &random_angular_velocity, &item->object.angular_velocity);
				verify_item_location(item_index);
			}

			item_adjust_for_angular_velocity_change(item_index);
			verify_item_location(item_index);
			object_set_garbage(item_index, false);
		}

		collision_log_end_user(THIS_FILE, 672);
	}
}

void item_detonate(long item_index)
{
	item_datum *item = item_get(item_index);
	item_definition const *definition = item_definition_get(item->definition_index);

	if (!item->item.detonation_ticks)
	{
		effect_new_from_object(definition->item.detonating_effect.index, item_index, item_index, 0.0f, 0.0f, NULL, NULL);
		item->item.detonation_ticks = _real_random_range(get_global_random_seed_address(), THIS_FILE, 687, definition->item.detonation_delay_timer_lower_bound, definition->item.detonation_delay_timer_upper_bound) * TICKS_PER_SECOND;
	}
}

static void item_adjust_for_angular_velocity_change(long object_index)
{
	item_datum *item = item_get(object_index);
	real angular_speed = magnitude3d(&item->object.angular_velocity);

	if (angular_speed != 0.0f)
	{
		SET_FLAG(item->item.flags, _item_has_nonzero_angular_velocity_bit, true);

		if (!TEST_FLAG(item->object.flags, _object_at_rest_bit))
		{
			scale_vector3d(&item->object.angular_velocity, 1.0f / angular_speed, &item->item.rotation_axis);
		}

		item->item.rotation_sine = sine(angular_speed);
		item->item.rotation_cosine = cosine(angular_speed);
	}
	else
	{
		SET_FLAG(item->item.flags, _item_has_nonzero_angular_velocity_bit, false);
		item->item.rotation_sine = 0.0f;
		item->item.rotation_cosine = 1.0f;
	}
}

static void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position)
{
	object_marker marker;
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 734, normal);

	if (object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
	{
		real_matrix4x3 ground_point_matrix;

		if (!position)
		{
			position = &marker.matrix.position;
		}

		if (!new_position)
		{
			new_position = &marker.matrix.position;
		}

		{
			real scale = sqrt((dot_product3d(normal, &marker.matrix.up) + 1.0f) * 2.0f);
			real_vector3d forward;

			if (scale > 0.01)
			{
				real_quaternion q;

				match_assert(THIS_FILE, 753, scale>0);
				cross_product3d(&marker.matrix.up, normal, &q.v);
				scale_vector3d(&q.v, 1.0f / scale, &q.v);
				q.w = scale / 2.0f;
				quaternion_transform_point(&q, (real_point3d const *)&marker.matrix.forward, (real_point3d *)&forward);
			}
			else
			{
				real_vector3d left;

				cross_product3d(normal, &marker.matrix.forward, &left);
				cross_product3d(&left, normal, &forward);
			}

			normalize3d(&forward);
			matrix4x3_from_point_and_vectors(&ground_point_matrix, position, &forward, normal);
		}

		match_assert(THIS_FILE, 776, valid_real_matrix4x3(&ground_point_matrix));
		object_align_marker_to_matrix(object_get(item_index), &marker, &ground_point_matrix);
		*new_position = item->object.position;
	}
}

void item_get_position_even_if_in_inventory(long item_index, real_point3d *position)
{
	item_datum *item = item_try_and_get(item_index);

	position->x = 0.0f;
	position->y = 0.0f;
	position->z = 0.0f;

	if (item)
	{
		if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
		{
			if (item->object.owner_player_index != NONE)
			{
				player_datum *player = player_get(item->object.owner_player_index);

				if (player->unit_index != NONE)
				{
					unit_datum const *unit = unit_get(player->unit_index);

					*position = unit->object.bounding_sphere_center;
				}
			}
		}
		else
		{
			*position = item->object.bounding_sphere_center;
		}
	}
}
