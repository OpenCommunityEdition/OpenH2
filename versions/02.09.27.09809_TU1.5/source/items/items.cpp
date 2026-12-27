/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\items\\items.cpp"

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

static real const k_item_maximum_speed = 3.0f;
static real const k_minimum_item_scale = 0.5f;
static real const k_maximum_item_scale = 3.0f;
static real const k_item_drop_garbage_time = 30.0f;
static real const k_item_at_rest_garbage_time = 15.0f;

/* ---------- prototypes */

static void item_set_in_motion(long item_index);
static void item_adjust_for_angular_velocity_change(long item_index);
static void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position);
static void item_adjust_scale(long item_index);
static void item_translate(long item_index);
static void item_update_collsion_effects(long item_index, real_point3d const *new_position, real_vector3d const *new_velocity, collision_result const *collision);

/* ---------- globals */

static profile_section item_move_section = { "item_move", NONE, true };

/* ---------- code */

void items_initialize(void)
{
}

void items_initialize_for_new_map(void)
{
}

void item_initialize_for_new_structure_bsp(long item_index)
{
	item_datum *item = item_get(item_index);

	if (item->object.parent_object_index == NONE &&
		item->object.physics_flags.test(_object_at_rest_bit) &&
		item->item.flags.test(_item_on_structure_bit) &&
		item->item.bsp_index != global_structure_bsp_index_get())
	{
		collision_result collision;
		real_vector3d down;

		scale_vector3d(global_down3d, 0.1f, &down);

		if (collision_test_vector(
			_collision_test_for_items_flags,
			&item->object.relative_position,
			&down,
			item->item.ignore_object_index,
			NONE,
			&collision) &&
			(collision.type == _collision_result_structure || collision.type == _collision_result_instanced_geometry))
		{
			item->item.bsp_index = global_structure_bsp_index_get();
			item->item.rested_instanced_geometry_instance_index = (short)collision.instanced_geometry_instance_index;
			item->item.rested_surface_index = (short)collision.surface_index;
			item->item.rested_surface_flags = collision.flags;
			item->item.rested_breakable_surface_index = collision.breakable_surface_index;
		}
		else
		{
			item_set_in_motion(item_index);
		}
	}
}

void items_dispose_from_old_map(void)
{
}

void items_dispose(void)
{
}

bool item_new(long item_index, object_placement_data *data, bool *out_of_memory)
{
	item_datum *item = item_get(item_index);

	item->object.flags.set(_object_static_lighting_recompute_bit, true);
	item->item.ignore_object_index = NONE;
	item->item.inventory_unit_index = NONE;
	item->item.rotation_sine = 0.0f;
	item->item.rotation_cosine = 1.0f;
	item->item.rotation_axis = *global_up3d;
	item_mark_relevance(item_index);
	item_adjust_scale(item_index);

	return true;
}

void item_maintain_z_up(long item_index)
{
	item_datum *item = item_get(item_index);
	item_definition const *item_definition = item_definition_get(item->definition_index);

	if (item->object.parent_object_index == NONE &&
		!item->object.flags.test(_object_in_limbo_bit) &&
		item_definition->item.flags.test(_item_always_maintains_z_up_bit) &&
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

		object_set_position(
			item_index,
			&item->object.relative_position,
			&item->object.forward,
			&item->object.up,
			&item->object.location);
	}
}

bool item_update(long item_index)
{
	item_datum *item = item_get(item_index);
	item_definition const *item_definition = item_definition_get(item->definition_index);
	bool need_to_predict_bitmaps = false;
	bool awake = false;

	if (item->object.flags.test(_object_connected_to_map_bit))
	{
		match_assert(THIS_FILE, 253, item->object.parent_object_index==NONE);
		match_assert(THIS_FILE, 254, !TEST_FLAG(item->object.flags, _object_in_limbo_bit));

		if (item->object.physics_flags.test(_object_at_rest_bit))
		{
			if (item_definition->item.flags.test(_item_antigravity_bit))
			{
			}
			else if (item->item.flags.test(_item_on_structure_bit) &&
				item->item.bsp_index == global_structure_bsp_index_get())
			{
				if (TEST_BIT(item->item.rested_surface_flags, _collision_surface_breakable_bit))
				{
					if (!breakable_surface_extant(
						item->item.rested_instanced_geometry_instance_index,
						item->item.rested_breakable_surface_index))
					{
						real_vector3d gravity;

						item->item.flags.set(_item_on_structure_bit, false);
						real tick_length = game_tick_length();
						scale_vector3d(global_down3d, global_gravity_get() * tick_length, &gravity);
						item_accelerate(item_index, &gravity, false);
					}

					awake = true;
				}
			}
			else if (item->item.flags.test(_item_on_object_bit))
			{
				if (object_try_and_get_and_verify_type(item->item.item_on_rest_object_index, _object_mask_all))
				{
					real_matrix4x3 const *matrix = object_get_node_matrix(
						item->item.item_on_rest_object_index,
						item->item.item_on_rest_node_index);
					real_point3d origin;

					matrix4x3_transform_point(matrix, &item->item.item_rest_object_offset, &origin);
					item_align_to_normal_and_point(item_index, &item->item.rotation_axis, &origin, NULL);
				}
				else
				{
					real_vector3d gravity;
					real tick_length = game_tick_length();

					scale_vector3d(global_down3d, global_gravity_get() * tick_length, &gravity);
					item->item.flags.set(_item_on_object_bit, false);
					item_accelerate(item_index, &gravity, false);
				}

				awake = true;
			}

			if (item->item.flags.test(_item_has_nonzero_angular_velocity_bit))
			{
				scale_vector3d(&item->object.angular_velocity, 0.9f, &item->object.angular_velocity);
				item_adjust_for_angular_velocity_change(item_index);
				awake = true;
			}
		}

		if (!item->object.physics_flags.test(_object_at_rest_bit))
		{
			object_set_requires_motion(item_index);
			awake = true;
		}

		if (item->item.detonation_ticks > 0)
		{
			item->item.detonation_ticks -= 1;

			if (!game_is_predicted() && item->item.detonation_ticks == 0)
			{
				s_damage_owner damage_owner;

				object_get_damage_owner(item_index, &damage_owner);

				if (item_definition->item.detonation_damage_effect.index != NONE)
				{
					s_damage_data damage_data;
					real_point3d origin;

					object_get_origin(item_index, &origin);
					damage_data_new(&damage_data, item_definition->item.detonation_damage_effect.index);
					damage_data.damage_reporting_info = damage_reporting_info_build(
						_damage_reporting_type_explosion,
						_damage_reporting_modifier_none);
					damage_data.damage_owner = damage_owner;
					damage_data.scale = 1.0f;
					object_get_location(item_index, &damage_data.location);
					damage_data.epicenter = origin;
					damage_data.origin = damage_data.epicenter;
					area_of_effect_cause_damage(&damage_data, NONE);
				}

				effect_new_from_object(
					item_definition->item.detonation_effect.index,
					&damage_owner,
					item_index,
					0.0f,
					0.0f,
					NULL,
					NULL);
				object_delete(item_index);
			}

			awake = true;
		}

		if (item->object.owner_object_index != NONE &&
			item_definition->item.predicted_bitmaps.count > 0)
		{
			need_to_predict_bitmaps = true;
		}
	}
	else if (item->object.parent_object_index != NONE && item_definition->item.predicted_bitmaps.count > 0)
	{
		need_to_predict_bitmaps = true;
	}

	if (need_to_predict_bitmaps)
	{
		predicted_resources_predict_item_bitmaps(&item_definition->item.predicted_bitmaps);
	}

	item_translate(item_index);

	return awake;
}

static void item_translate(long item_index)
{
	item_datum *item = item_get(item_index);
	item_definition const *item_definition = item_definition_get(item->definition_index);

	profile_enter(item_move_section);
	collision_log_begin_user(THIS_FILE, 396, _collision_user_items);

	if (item->object.flags.test(_object_connected_to_map_bit))
	{
		match_assert(THIS_FILE, 401, item->object.parent_object_index==NONE);

		if (!object_node_orientations_frozen(item_index))
		{
			object_freeze_node_orientations(item_index, true);
		}

		item_maintain_z_up(item_index);

		if (!item->object.physics_flags.test(_object_at_rest_bit))
		{
			real dt = game_tick_length();
			bool item_moved = false;
			bool came_to_rest = false;
			real_vector3d unswept_velocity = item->object.translational_velocity;
			real_vector3d local_space_velocity;
			real_vector3d new_velocity;
			real_vector3d new_angular_velocity;
			real_point3d new_position;
			collision_result collision;
			bool has_local_space_velocity = object_move_in_early_mover_local_space(item_index, &local_space_velocity, &unswept_velocity, true);

			new_velocity = item->object.translational_velocity;
			new_angular_velocity = item->object.angular_velocity;

			if (!item_definition->item.flags.test(_item_antigravity_bit))
			{
				new_velocity.k -= global_gravity_get() * dt;
				unswept_velocity.k -= global_gravity_get() * dt;
			}

			point_from_line3d(&item->object.relative_position, &new_velocity, dt, &new_position);
			item_moved = true;

			if (collision_test_line(
				_collision_test_for_items_flags,
				&item->object.relative_position,
				&new_position,
				item->item.ignore_object_index,
				NONE,
				&collision))
			{
				bool surface_is_flat = collision.plane.n.k > 0.7071f ? true : false;
				bool moving_slowly = -dot_product3d(&collision.plane.n, &unswept_velocity) < 1.5f ? true : false;
				bool surface_can_be_rested_on = false;

				point_from_line3d(&new_position, &collision.plane.n, 0.05f, &new_position);
				item_update_collsion_effects(item_index, &new_position, &new_velocity, &collision);

				switch (collision.type)
				{
				case _collision_result_structure:
				case _collision_result_instanced_geometry:
					surface_can_be_rested_on = true;
					break;

				case _collision_result_object:
					if (FLAG(object_get_type(collision.object_index)) & (_object_mask_device | FLAG(_object_type_scenery)))
					{
						surface_can_be_rested_on = true;
					}
					else
					{
						object_datum const *collision_object = object_get(collision.object_index);
						object_definition const *collision_object_definition = (object_definition const *)tag_get(OBJECT_DEFINITION_TAG, collision_object->definition_index);

						surface_can_be_rested_on = collision_object_definition->object.flags.test(_object_early_mover_bit);
					}
					break;
				}

				if (((surface_can_be_rested_on && surface_is_flat && moving_slowly) ||
					(moving_slowly && item->item.slow_collision_count >= 4)) &&
					!TEST_BIT(collision.flags, _collision_surface_conveyor_bit))
				{
					item->item.slow_collision_count = 0;
					new_position = collision.point;
					item_align_to_normal_and_point(item_index, &collision.plane.n, &collision.point, &new_position);
					item_moved = false;
					new_velocity = *global_zero_vector3d;
					scale_vector3d(
						&collision.plane.n,
						dot_product3d(&collision.plane.n, &new_angular_velocity),
						&new_angular_velocity);
					item->item.rotation_axis = collision.plane.n;
					came_to_rest = true;
					object_set_at_rest(item_index, true);

					switch (collision.type)
					{
					case _collision_result_structure:
					case _collision_result_instanced_geometry:
						item->item.flags.set(_item_on_structure_bit, true);
						item->item.flags.set(_item_on_object_bit, false);
						item->item.bsp_index = global_structure_bsp_index_get();
						item->item.rested_instanced_geometry_instance_index = (short)collision.instanced_geometry_instance_index;
						item->item.rested_surface_index = (short)collision.surface_index;
						item->item.rested_surface_flags = collision.flags;
						item->item.rested_breakable_surface_index = collision.breakable_surface_index;
						break;

					case _collision_result_object:
					{
						real_matrix4x3 const *node_matrix = object_get_node_matrix(collision.object_index, collision.node_index);

						item->item.flags.set(_item_on_structure_bit, false);
						item->item.flags.set(_item_on_object_bit, true);
						item->item.item_on_rest_object_index = collision.object_index;
						item->item.item_on_rest_node_index = (byte)collision.node_index;
						matrix4x3_inverse_transform_point(node_matrix, &collision.point, &item->item.item_rest_object_offset);
						break;
					}

					default:
					{
						match_unreachable(THIS_FILE, 523);
						break;
					}
					}
				}
				else
				{
					real impact_speed;
					real bounce_speed;

					item->item.slow_collision_count = moving_slowly ? MIN(item->item.slow_collision_count + 1, 254) : 0;
					impact_speed = dot_product3d(&unswept_velocity, &collision.plane.n);

					if ((surface_can_be_rested_on && surface_is_flat) || -impact_speed > 1.0f)
					{
						bounce_speed = -impact_speed * 1.4f;
					}
					else
					{
						bounce_speed = -impact_speed * 1.8f;
					}

					if (collision.type != _collision_result_structure && collision.type != _collision_result_instanced_geometry && bounce_speed > 15.0f)
					{
						bounce_speed = 15.0f;
					}

					if (TEST_BIT(collision.flags, _collision_surface_conveyor_bit) && collision.type == _collision_result_structure && ABS(impact_speed) < 3.0f)
					{
						real_vector3d surface_velocity;

						if (calculate_conveyor_surface_velocity(
							TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, collision.surface_index, collision_surface)->material_index,
							&surface_velocity))
						{
							real conveyor_speed = normalize3d(&surface_velocity);

							if (conveyor_speed != 0.0f)
							{
								real const maximum_side_speed = 3.25f;
								real const surface_acceleration = 12.0f;
								real acceleration = game_tick_length() * surface_acceleration;
								real side_speed;
								real speed_along_conveyor;
								real_vector3d side_direction;

								cross_product3d(&collision.plane.n, &surface_velocity, &side_direction);
								side_speed = dot_product3d(&side_direction, &unswept_velocity);

								if (ABS(side_speed) < maximum_side_speed)
								{
									point_from_line3d(
										(real_point3d const *)&new_velocity,
										&side_direction,
										side_speed < 0.0f ? -acceleration : acceleration,
										(real_point3d *)&new_velocity);
								}

								speed_along_conveyor = dot_product3d(&surface_velocity, &new_velocity);

								if (speed_along_conveyor < conveyor_speed)
								{
									point_from_line3d(
										(real_point3d const *)&new_velocity,
										&surface_velocity,
										speed_along_conveyor < 0.0f ? -acceleration : acceleration,
										(real_point3d *)&new_velocity);
								}

								bounce_speed = FLOOR(-impact_speed, 1.5f) * 1.8f;
							}
						}
					}

					point_from_line3d((real_point3d const *)&new_velocity, &collision.plane.n, bounce_speed, (real_point3d *)&new_velocity);
					new_position = collision.point;

					if (collision_test_point(_collision_test_for_items_flags, &new_position, item_index, NONE))
					{
						point_from_line3d(&collision.point, &collision.plane.n, 0.05f, &new_position);
					}

					if (collision_test_point(_collision_test_for_items_flags, &new_position, item_index, NONE))
					{
						new_position = item->object.relative_position;
					}
				}

				item->item.ignore_object_index = NONE;
			}

			if (item_moved)
			{
				object_set_position(item_index, &new_position, NULL, NULL, &collision.location);
			}

			if (has_local_space_velocity)
			{
				add_vectors3d(&new_velocity, &local_space_velocity, &new_velocity);
			}

			object_set_velocities_direct(item_index, &new_velocity, &new_angular_velocity);

			if (came_to_rest)
			{
				item_adjust_for_angular_velocity_change(item_index);
			}

			if (item->object.flags.test(_object_garbage_bit))
			{
				object_set_garbage(item_index, true, game_seconds_to_ticks_round(k_item_at_rest_garbage_time));
			}
		}

		if (item->item.flags.test(_item_has_nonzero_angular_velocity_bit))
		{
			object_marker marker;

			if (item->object.physics_flags.test(_object_at_rest_bit) &&
				object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
			{
				real_matrix4x3 ground_point_matrix = marker.matrix;

				rotate_vector_about_axis(
					&ground_point_matrix.forward,
					&item->item.rotation_axis,
					item->item.rotation_sine,
					item->item.rotation_cosine);
				rotate_vector_about_axis(
					&ground_point_matrix.up,
					&item->item.rotation_axis,
					item->item.rotation_sine,
					item->item.rotation_cosine);
				cross_product3d(&ground_point_matrix.up, &ground_point_matrix.forward, &ground_point_matrix.left);
				cross_product3d(&ground_point_matrix.left, &ground_point_matrix.up, &ground_point_matrix.forward);
				normalize3d(&ground_point_matrix.forward);
				normalize3d(&ground_point_matrix.left);
				normalize3d(&ground_point_matrix.up);
				object_align_marker_to_matrix(item_index, &marker, &ground_point_matrix);
			}
			else
			{
				real_vector3d const *rotation_axis = &item->item.rotation_axis;

				rotate_vector_about_axis(
					&item->object.forward,
					rotation_axis,
					item->item.rotation_sine,
					item->item.rotation_cosine);
				rotate_vector_about_axis(
					&item->object.up,
					rotation_axis,
					item->item.rotation_sine,
					item->item.rotation_cosine);
			}

			{
				real_vector3d left;

				normalize3d(&item->object.up);
				cross_product3d(&item->object.up, &item->object.forward, &left);
				cross_product3d(&left, &item->object.up, &item->object.forward);
				normalize3d(&item->object.forward);
			}
		}
	}

	collision_log_end_user(THIS_FILE, 691);
	profile_exit(item_move_section);
}

static void item_set_in_motion(long item_index)
{
	item_datum *item = item_get(item_index);

	object_set_at_rest(item_index, false);
	item->item.slow_collision_count = 0;
	item->item.flags.set(_item_on_structure_bit, false);
}

static void item_update_collsion_effects(long item_index, real_point3d const *new_position, real_vector3d const *new_velocity, collision_result const *collision)
{
	item_datum const *item = item_get(item_index);
	item_definition const *item_definition = item_definition_get(item->definition_index);

	match_assert(THIS_FILE, 718, new_velocity!=NULL);
	match_assert(THIS_FILE, 719, collision!=NULL);
	match_assert(THIS_FILE, 720, new_position!=NULL);

	real_vector3d normalized_velocity = *new_velocity;
	real velocity_magnitude = normalize3d_with_default(&normalized_velocity, global_down3d);
	real scale = velocity_magnitude / k_item_maximum_speed;

	scale = PIN(scale, 0.0f, 1.0f);

	if (item_definition->object.material_effects.index != NONE)
	{
		long sweetener_size = item_definition->object.sweetener_size;

		if (collision->type == _collision_result_object)
		{
			object_datum const *collision_object = object_get(collision->object_index);
			object_definition const *collision_object_definition = (object_definition const *)tag_get(OBJECT_DEFINITION_TAG, collision_object->definition_index);

			sweetener_size = MIN(item_definition->object.sweetener_size, collision_object_definition->object.sweetener_size);
		}

		material_effect_new(
			item_definition->object.material_effects.index,
			item_index,
			get_collision_material_effect_type_from_sweetener_size(sweetener_size),
			(e_sweetener_size)sweetener_size,
			collision->global_material_type,
			&collision->point,
			&normalized_velocity,
			&collision->plane.n,
			&collision->location,
			scale);
	}

	if (item_definition->item.collision_sound.index != NONE)
	{
		s_sound_location location;

		location.position = *new_position;
		location.quantized_forward = game_sound_quantize_normal3d(&collision->plane.n);
		location.translational_velocity = *global_zero_vector3d;
		location.game_location = item->object.location;
		unattached_impulse_sound_new(item_definition->item.collision_sound.index, &location, scale);
	}
}

bool dangerous_items_near_player(long *dangerous_object_index)
{
	bool dangerous = false;
	c_object_iterator<item_datum> iterator;

	iterator.begin(_object_mask_item, FLAG(_object_header_active_bit));

	while (iterator.next())
	{
		item_datum const *item = iterator.get_datum();

		if (item->item.detonation_ticks > 0)
		{
			*dangerous_object_index = iterator.get_index();
			dangerous = true;
			break;
		}
	}

	return dangerous;
}

void item_in_unit_inventory(long item_index, long owner_unit_index)
{
	item_datum *item = item_get(item_index);

	if (owner_unit_index != NONE)
	{
		if (object_node_orientations_frozen(item_index))
		{
			object_freeze_node_orientations(item_index, false);
		}

		match_assert(THIS_FILE, 798, item->object.parent_object_index==NONE);
		match_assert(THIS_FILE, 799, !TEST_FLAG(item->object.flags, _object_in_limbo_bit));
		match_assert(THIS_FILE, 800, item->item.inventory_unit_index==NONE);
		match_assert(THIS_FILE, 801, !TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
		match_assert(THIS_FILE, 802, !TEST_FLAG(item->item.flags, _item_hidden_in_unit_inventory_bit));

		item->item.flags.set(_item_in_unit_inventory_bit, true);
		item->item.flags.set(_item_ever_in_unit_inventory_bit, true);
		item->item.inventory_unit_index = owner_unit_index;

		object_set_hidden(item_index, false);
		item->item.flags.set(_item_hidden_in_unit_inventory_bit, false);
		object_set_garbage(item_index, false, NONE);

		item->item.flags.set(_item_on_structure_bit, false);
		item->item.flags.set(_item_on_object_bit, false);
		item->item.flags.set(_item_does_not_accelerate_bit, false);
		scenario_location_clear(&item->object.location);

		item_adjust_scale(item_index);
		simulation_action_object_delete(item_index);

		if (FLAG(object_get_type(item_index)) & _object_mask_weapon)
		{
			weapon_datum const *weapon = (weapon_datum const *)item;

			if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
			{
				game_engine_multiplayer_weapon_picked_up(item_index, owner_unit_index);
			}

			weapon_precache_animations(item_index, owner_unit_index);
		}
	}
	else
	{
		long previous_unit_index = item->item.inventory_unit_index;

		match_assert(THIS_FILE, 849, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
		match_assert(THIS_FILE, 850, !TEST_FLAG(item->item.flags, _item_hidden_in_unit_inventory_bit));
		match_assert(THIS_FILE, 851, previous_unit_index!=NONE);

		if (game_is_campaign())
		{
			bool garbage = true;

			if (item->item.flags.test(_item_belongs_to_player_bit) && object_get_type(item_index) == _object_type_weapon)
			{
				if (!weapon_can_be_fired(item_index))
				{
					/* nobody will come back for an empty weapon */
				}
				else if (item->item.flags.test(_item_infinite_supply_bit))
				{
					/* there are more where this one came from */
				}
				else
				{
					garbage = false;
				}
			}

			object_set_garbage(item_index, garbage, game_seconds_to_ticks_round(k_item_drop_garbage_time));
		}

		item_mark_relevance(item_index);

		item->item.flags.set(_item_in_unit_inventory_bit, false);
		item->item.flags.set(_item_belongs_to_player_bit, false);
		item->item.inventory_unit_index = NONE;

		item_adjust_scale(item_index);
		simulation_action_object_create(item_index);

		if (FLAG(object_get_type(item_index)) & _object_mask_weapon)
		{
			weapon_datum const *weapon = (weapon_datum const *)item;

			if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
			{
				game_engine_multiplayer_weapon_dropped(item_index, previous_unit_index);
			}
		}
	}

	item_update_player_inventory(item_index);
}

void item_update_player_inventory(long item_index)
{
	item_datum *item = item_get(item_index);
	bool player_inventory = false;

	if (item->item.flags.test(_item_in_unit_inventory_bit))
	{
		unit_datum const *unit = unit_get(item->item.inventory_unit_index);

		player_inventory = unit->unit.player_index != NONE;
	}

	item->item.flags.set(_item_belongs_to_player_bit, player_inventory);

	if (FLAG(object_get_type(item_index)) & _object_mask_weapon)
	{
		weapon_datum const *weapon = (weapon_datum const *)item;

		if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
		{
			game_engine_multiplayer_weapon_handle_player_change(item_index);
		}
	}
}

void item_hide_inventory(long item_index)
{
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 948, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
	match_assert(THIS_FILE, 949, !TEST_FLAG(item->item.flags, _item_hidden_in_unit_inventory_bit));
	match_assert(THIS_FILE, 950, !TEST_FLAG(item->object.flags, _object_hidden_bit) || unit_does_not_show_readied_weapon(item->item.inventory_unit_index));

	if (item->object.parent_object_index != NONE)
	{
		object_detach(item_index);
	}

	item->item.flags.set(_item_hidden_in_unit_inventory_bit, true);
	object_set_hidden(item_index, true);
	object_set_in_limbo(item_index, true);
	object_activate(item_index);
}

void item_show_inventory_unattached(long item_index, long owner_unit_index)
{
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 978, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
	match_assert(THIS_FILE, 979, TEST_FLAG(item->item.flags, _item_hidden_in_unit_inventory_bit));
	match_assert(THIS_FILE, 980, TEST_FLAG(item->object.flags, _object_hidden_bit));
	match_assert(THIS_FILE, 981, item->object.parent_object_index==NONE);

	object_definition_predict_low(item->definition_index);

	item->item.flags.set(_item_hidden_in_unit_inventory_bit, false);
	object_set_in_limbo(item_index, false);
	object_set_hidden(item_index, false);
}

void item_show_inventory(long item_index, long owner_unit_index, string_id parent_marker_name, string_id child_marker_name)
{
	item_show_inventory_unattached(item_index, owner_unit_index);
	object_attach_to_marker(owner_unit_index, parent_marker_name, item_index, child_marker_name);

	if (unit_does_not_show_readied_weapon(owner_unit_index))
	{
		object_set_hidden(item_index, true);
	}
}

bool item_in_hand(long item_index)
{
	bool in_hand = false;
	item_datum const *item = item_get(item_index);

	if (item->item.flags.test(_item_in_unit_inventory_bit) && !item->item.flags.test(_item_hidden_in_unit_inventory_bit))
	{
		match_assert(THIS_FILE, 1021, item->item.inventory_unit_index!=NONE);
		match_assert(THIS_FILE, 1022, !TEST_FLAG(item->object.flags, _object_hidden_bit) || unit_does_not_show_readied_weapon(item->item.inventory_unit_index));

		in_hand = true;
	}

	return in_hand;
}

void item_clear_resting_surface(long item_index)
{
	item_datum *item = item_get(item_index);

	item->item.flags.set(_item_on_structure_bit, false);
	item->item.flags.set(_item_on_object_bit, false);
}

void item_accelerate(long item_index, real_vector3d const *acceleration, bool detonates_explosives)
{
	item_datum *item = item_get(item_index);
	item_definition const *item_definition = item_definition_get(item->definition_index);

	if (!item->item.flags.test(_item_does_not_accelerate_bit))
	{
		collision_log_begin_user(THIS_FILE, 1051, _collision_user_items);

		if (item->object.parent_object_index == NONE && !item->item.flags.test(_item_in_unit_inventory_bit))
		{
			real_vector3d angular_acceleration;

			if (detonates_explosives
				&& !game_is_multiplayer()
				&& item_definition->item.flags.test(_item_destroyed_by_explosions_bit))
			{
				item_detonate(item_index);
			}

			if (item->item.flags.test(_item_on_structure_bit))
			{
				if (magnitude_squared3d(acceleration) < _real_epsilon)
				{
					/* too weak to lift the item off the ground */
				}
				else
				{
					real_point3d new_position;

					if (item_get_position_above_ground(item_index, &new_position))
					{
						object_set_position(item_index, &new_position, NULL, NULL, NULL);
					}

					item_set_in_motion(item_index);
				}
			}
			else
			{
				item_set_in_motion(item_index);
			}

			if (item->item.ignore_object_index == NONE
				&& item->object.physics_flags.test(_object_at_rest_bit)
				&& (item->item.flags.test(_item_on_structure_bit) || item->item.flags.test(_item_on_object_bit)))
			{
				object_marker marker;
				real_vector3d up;

				if (object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
				{
					up = marker.matrix.up;
				}
				else
				{
					up = *global_up3d;
				}

				scale_vector3d(&up, _real_random_range(get_random_seed_address(), "item-spin", THIS_FILE, 1117, -0.5f * _pi, 0.5f * _pi), &angular_acceleration);
			}
			else
			{
				real magnitude = magnitude3d(acceleration);

				if (magnitude < _real_epsilon)
				{
					magnitude = _real_random(get_random_seed_address(), "item-rotation-magnitude", THIS_FILE, 1126);
				}

				cross_product3d(global_up3d, acceleration, &angular_acceleration);

				if (!(normalize3d(&angular_acceleration) > 0.0f))
				{
					_random_direction3d(get_random_seed_address(), "item-rotation-axis", THIS_FILE, 1132, &angular_acceleration);
				}

				scale_vector3d(&angular_acceleration, _real_random(get_random_seed_address(), "item-rotation-magnitude", THIS_FILE, 1135) * magnitude * (0.5f * _pi), &angular_acceleration);
			}

			{
				real_vector3d new_velocity;
				real_vector3d new_angular_velocity;

				add_vectors3d(&item->object.translational_velocity, acceleration, &new_velocity);
				add_vectors3d(&item->object.angular_velocity, &angular_acceleration, &new_angular_velocity);
				object_set_velocities(item_index, &new_velocity, &new_angular_velocity);
			}

			item_adjust_for_angular_velocity_change(item_index);
		}

		collision_log_end_user(THIS_FILE, 1152);
	}
}

void item_detonate(long item_index)
{
	item_datum *item = item_get(item_index);
	struct item_definition const *item_definition = item_definition_get(item->definition_index);
	s_damage_owner damage_owner;

	if (item->item.detonation_ticks == 0)
	{
		real detonation_time = _real_random_range(get_random_seed_address(), "item-detonation-time", THIS_FILE, 1167,
			item_definition->item.detonation_delay_timer_lower_bound, item_definition->item.detonation_delay_timer_upper_bound);

		object_get_damage_owner(item_index, &damage_owner);
		effect_new_from_object(item_definition->item.detonating_effect.index, &damage_owner, item_index, 0.0f, 0.0f, NULL, NULL);
		item->item.detonation_ticks = (short)game_seconds_to_ticks_round(detonation_time);
	}
}

static void item_adjust_for_angular_velocity_change(long item_index)
{
	item_datum *item = item_get(item_index);
	real_vector3d rotation_axis = item->object.angular_velocity;
	real angular_speed = normalize3d(&rotation_axis);

	if (angular_speed > 0.001f && !item->object.physics_flags.test(_object_at_rest_bit))
	{
		real theta = game_tick_length() * angular_speed;

		item->item.flags.set(_item_has_nonzero_angular_velocity_bit, true);
		item->item.rotation_axis = rotation_axis;
		item->item.rotation_sine = sine(theta);
		item->item.rotation_cosine = cosine(theta);
	}
	else
	{
		item->item.flags.set(_item_has_nonzero_angular_velocity_bit, false);
		item->item.rotation_sine = 0.0f;
		item->item.rotation_cosine = 1.0f;
	}
}

static void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position)
{
	item_datum *item = item_get(item_index);
	object_marker marker;

	match_assert(THIS_FILE, 1217, normal);

	if (item->object.parent_object_index == NONE
		&& !item->item.flags.test(_item_in_unit_inventory_bit)
		&& object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
	{
		real_matrix4x3 ground_point_matrix;
		real_vector3d forward;
		real scale_squared;

		if (!position)
		{
			position = &marker.matrix.position;
		}

		if (!new_position)
		{
			new_position = &marker.matrix.position;
		}

		scale_squared = (dot_product3d(normal, &marker.matrix.up) + 1.0f) * 2.0f;

		if (scale_squared > k_real_epsilon)
		{
			real scale = square_root(scale_squared);
			real_quaternion q;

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
		ground_point_matrix.scale = item->object.scale;
		match_assert_valid_real_matrix4x3(THIS_FILE, 1261, &ground_point_matrix);

		object_align_marker_to_matrix(item_index, &marker, &ground_point_matrix);
		*new_position = item->object.relative_position;
	}
}

void item_get_position_even_if_in_inventory(long item_index, real_point3d *position)
{
	item_datum const *item = item_get(item_index);

	if (item->item.flags.test(_item_in_unit_inventory_bit))
	{
		unit_get_head_position(item->item.inventory_unit_index, position);
	}
	else
	{
		object_get_origin(item_index, position);
	}
}

bool item_get_position_above_ground(long item_index, real_point3d *position)
{
	bool use_object_origin = true;
	item_datum const *item = item_get(item_index);
	object_marker marker;

	if (item->item.flags.test(_item_on_structure_bit) &&
		object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
	{
		real_plane3d collision_plane;

		if (item->item.rested_instanced_geometry_instance_index == NONE)
		{
			collision_bsp const *bsp = global_collision_bsp_get();
			collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, item->item.rested_surface_index, collision_surface);

			bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &collision_plane);
		}
		else
		{
			structure_bsp const *structure = global_structure_bsp_get();
			structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, item->item.rested_instanced_geometry_instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition const *geometry = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
			collision_bsp const *bsp = &geometry->bsp;
			collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, item->item.rested_surface_index, collision_surface);

			bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &collision_plane);
			matrix4x3_transform_plane(&instance->world_transform, &collision_plane, &collision_plane);
		}

		real distance = plane3d_distance_to_point(&collision_plane, &marker.matrix.position);
		point_from_line3d(&marker.matrix.position, &collision_plane.n, 0.05f - distance, position);
		use_object_origin = false;
	}
	else
	{
		object_get_origin(item_index, position);
	}

	return !use_object_origin;
}

void item_mark_relevance(long item_index)
{
	item_datum *item = item_get(item_index);

	item->item.last_relevant_time = game_time_get();
}

static void item_adjust_scale(long item_index)
{
	item_datum const *item = item_get(item_index);
	real scale = 1.0f;

	if (item->item.flags.test(_item_in_unit_inventory_bit))
	{
		/* held items are as large as their model */
	}
	else
	{
		struct item_definition const *item_definition = item_definition_get(item->definition_index);
		real item_scale = game_is_multiplayer() ? item_definition->item.multiplayer_scale : item_definition->item.campaign_scale;

		if (item_scale > 0.0f)
		{
			scale = PIN(item_scale, k_minimum_item_scale, k_maximum_item_scale);
		}
	}

	object_set_scale(item_index, scale, 0.0f);
}
