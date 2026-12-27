/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "physics/havok_utilities.h"
#include "physics/physics_constants.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\character_physics_mode_dead.cpp"

/* ---------- globals */

static real const k_conveyor_belt_velocity_divisor = 2.5f;
static real const k_minimum_contact_time_to_localize = 0.15f;
static real const k_minimum_low_velocity_to_reset_time = 0.2f;
static real const k_ragdoll_transition_period = 1.25f;
static real const k_ragdoll_z_offset_transition_period = 0.15f;

/* ---------- public code */

void c_character_physics_mode_dead_datum::initialize()
{
	m_resting_surface_normal = *global_up3d;
	m_contact_with_ground_ticks = 0;
	m_on_restable_slope_ticks = 0;
	m_relaxation_ticks = 0;
	m_active_ticks = 0;
	m_near_zero_velocity_ticks = 0;
	m_on_fixed_surface = false;
	m_dead_size = 0;
	m_localized_resting_physics_object_index = NONE;
	m_localized_resting_physics_node_index = NONE;
	m_local_physics_last_velocity = *global_zero_vector3d;
	m_on_conveyor_belt = false;
	m_time_of_death_node_acceleration = NONE;
	m_death_node_index = NONE;
	m_death_node_acceleration = *global_zero_vector3d;
	m_z_transition_start_time = NONE;
}

void c_character_physics_mode_dead_datum::notify_entered_ragdoll()
{
	m_z_transition_start_time = game_time_get();
}

real c_character_physics_mode_dead_datum::get_ragdoll_transition_fraction()
{
	real fraction = 1.0f;

	if (m_z_transition_start_time != NONE)
	{
		long time_difference_in_ticks = game_time_get() - m_z_transition_start_time;
		real time_difference = game_ticks_to_seconds((real)time_difference_in_ticks);

		fraction = time_difference / k_ragdoll_transition_period;
		fraction = PIN(fraction, 0.0f, 1.0f);
	}

	return fraction;
}

real c_character_physics_mode_dead_datum::get_ragdoll_z_offset_fraction()
{
	real fraction = 0.0f;

	if (m_z_transition_start_time != NONE)
	{
		long time_difference_in_ticks = game_time_get() - m_z_transition_start_time;
		real time_difference = game_ticks_to_seconds((real)time_difference_in_ticks);

		fraction = time_difference / k_ragdoll_z_offset_transition_period;
		fraction = PIN(1.0f - fraction, 0.0f, 1.0f);
	}

	return fraction;
}

void c_character_physics_mode_dead_datum::dispose()
{
}

void c_character_physics_mode_dead_datum::update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	bool has_local_frame_acceleration = false;
	real_vector3d local_frame_acceleration;
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	bool const on_conveyor = havok_component->get_rigid_body_conveyor_belt_state(0) != c_havok_component::_conveyor_belt_state_none;
	real_vector3d conveyor_belt_velocity;

	physics_output->new_velocity = physics_input->velocity;

	if (on_conveyor)
	{
		havok_component->get_rigid_body_conveyor_belt_velocity(0, &conveyor_belt_velocity);
		scale_vector3d(&conveyor_belt_velocity, 1.0f / k_conveyor_belt_velocity_divisor, &conveyor_belt_velocity);
		subtract_vectors3d(&physics_output->new_velocity, &conveyor_belt_velocity, &physics_output->new_velocity);
	}

	if (m_localized_resting_physics_object_index != NONE)
	{
		if (!object_try_and_get_and_verify_type(m_localized_resting_physics_object_index, _object_mask_all))
		{
			exit_localized_resting_physics(havok_component_get(physics_input->havok_component_index)->get_object_index());
		}
	}
	else if (physics_input->localized_physics_object_index != NONE)
	{
		object_datum *localized_physics_object = object_get(physics_input->localized_physics_object_index);
		c_havok_component *local_physics_havok_component = havok_component_get(localized_physics_object->object.havok_component_index);

		if (local_physics_havok_component->get_object_postion_controlling_rigid_body_index() != NONE)
		{
			real_vector3d current_rigid_body_linear_veloctiy;

			local_physics_havok_component->get_rigid_body_linear_velocity_at_point(local_physics_havok_component->get_object_postion_controlling_rigid_body_index(), &current_rigid_body_linear_veloctiy, &physics_input->position);
			subtract_vectors3d(&current_rigid_body_linear_veloctiy, &m_local_physics_last_velocity, &local_frame_acceleration);
			has_local_frame_acceleration = magnitude_squared3d(&m_local_physics_last_velocity) > 0.0f;
			m_local_physics_last_velocity = current_rigid_body_linear_veloctiy;
		}
	}
	else
	{
		m_local_physics_last_velocity = *global_zero_vector3d;
	}

	if (m_on_restable_slope_ticks != 0 && (physics_output->new_velocity.k < 0.01f || physics_input->velocity.k < 0.01f))
	{
		real xy_magnitude = square_root(SQR(physics_output->new_velocity.i) + SQR(physics_output->new_velocity.j));
		real k_deceleration = 2.0f * game_tick_length();

		match_assert(THIS_FILE, 146, k_deceleration>=_valid_real_epsilon);

		if (xy_magnitude > k_deceleration)
		{
			real deceleration_scale = 1.0f - k_deceleration / xy_magnitude;

			physics_output->new_velocity.i *= deceleration_scale;
			physics_output->new_velocity.j *= deceleration_scale;
		}
		else
		{
			physics_output->new_velocity.i = 0.0f;
			physics_output->new_velocity.j = 0.0f;
		}
	}

	if (magnitude_squared3d(&physics_input->desired_movement_speed) > _real_epsilon * _real_epsilon)
	{
		SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_slipping_bit, TEST_BIT(physics_output->flags, s_character_physics_update_output_datum::_slipping_bit));

		real_vector2d desired_velocity_delta;
		real_vector2d desired_velocity;

		desired_velocity.i = physics_input->desired_movement_speed.i * physics_input->forward.i - physics_input->desired_movement_speed.j * physics_input->forward.j;
		desired_velocity.j = physics_input->desired_movement_speed.i * physics_input->forward.j + physics_input->desired_movement_speed.j * physics_input->forward.i;

		vector_from_points2d((real_point2d const *)&physics_input->velocity, (real_point2d const *)&desired_velocity, &desired_velocity_delta);

		real velocity_delta_magnitude = magnitude2d(&desired_velocity_delta);
		real acceleration_maximum = TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit) ? physics_input->airborne_acceleration_maximum : physics_input->acceleration_maximum;
		real velocity_delta_maximum = game_tick_length() * acceleration_maximum;

		if (velocity_delta_magnitude > velocity_delta_maximum)
		{
			scale_vector2d(&desired_velocity_delta, velocity_delta_maximum / velocity_delta_magnitude, &desired_velocity_delta);
		}

		physics_output->new_velocity.i += desired_velocity_delta.i;
		physics_output->new_velocity.j += desired_velocity_delta.j;
	}

	real const k_relaxation_speed = 1.5f;

	if (TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_at_rest_bit) || magnitude_squared3d(&physics_output->new_velocity) < k_relaxation_speed * k_relaxation_speed)
	{
		m_relaxation_ticks = MIN(m_relaxation_ticks + 1, UNSIGNED_CHAR_MAX - 1);
		m_active_ticks = 0;
	}
	else
	{
		m_relaxation_ticks = 0;
		m_active_ticks = MIN(m_active_ticks + 1, UNSIGNED_CHAR_MAX - 1);
	}

	if (physics_input->dead.in_relaxation_state)
	{
		m_dead_size = s_character_physics_definition::_dead_size_first;
	}
	else if (physics_input->dead.update_size && get_dead_size() < s_character_physics_definition::_dead_size_last)
	{
		real radius_inset = get_havok_constants()->havok_collision_tolerance + _valid_real_epsilon;
		long best_dead_size = NONE;
		hkTransform transform;

		transform.getRotation().setIdentity();

		for (long test_shape_index = m_dead_size + 1; test_shape_index < s_character_physics_definition::k_dead_size_count; test_shape_index++)
		{
			s_physics_model_sphere const *physics_model_sphere = TAG_BLOCK_GET_ELEMENT(&physics_input->character_physics_definition->dead_spheres, test_shape_index, s_physics_model_sphere);
			hkSphereShape sphere_shape(_tmpl_FLOOR<real>(physics_model_sphere->sphere_shape.getRadius() - radius_inset, get_havok_constants()->havok_collision_tolerance));
			real_matrix4x3 matrix;

			hkVector4_from_real_point3d(&transform.getTranslation(), &physics_input->position);
			transform.getTranslation().add4(physics_model_sphere->transform_shape.getTransform().getTranslation());
			matrix4x3_from_hkTransform(&matrix, &transform);

			if (!havok_world_shape_collides(&sphere_shape, physics_input->havok_component_index, &matrix, physics_input->havok_group))
			{
				best_dead_size = test_shape_index;
			}
		}

		if (best_dead_size != NONE)
		{
			c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);

			m_dead_size = (byte)best_dead_size;
			havok_object_rebuild(havok_component->get_object_index());
		}
	}

	if (havok_component->get_contact_point_count() != 0)
	{
		long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();
		bool invalid_resting_surface = false;

		for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);

			if (contact_point->get_contact_havok_component_index() != NONE && contact_point->get_contact_point_object_index() != physics_input->localized_physics_object_index)
			{
				invalid_resting_surface = true;
				break;
			}
		}

		if (!invalid_resting_surface && rigid_body_index != NONE)
		{
			real const k_motionless_velocity = 0.05f;

			if (IN_RANGE(physics_output->new_velocity.i, -k_motionless_velocity, k_motionless_velocity) &&
				IN_RANGE(physics_output->new_velocity.j, -k_motionless_velocity, k_motionless_velocity) &&
				_tmpl_IN_RANGE<real>(physics_output->new_velocity.k, -global_gravity_get() - k_motionless_velocity, k_motionless_velocity))
			{
				m_near_zero_velocity_ticks = MIN(m_near_zero_velocity_ticks + 1, UNSIGNED_CHAR_MAX - 1);
			}
		}
		else
		{
			m_near_zero_velocity_ticks = 0;
		}
	}
	else
	{
		m_near_zero_velocity_ticks = 0;
	}

	if (has_local_frame_acceleration)
	{
		add_vectors3d(&physics_output->new_velocity, &local_frame_acceleration, &physics_output->new_velocity);
	}

	if (on_conveyor)
	{
		add_vectors3d(&physics_output->new_velocity, &conveyor_belt_velocity, &physics_output->new_velocity);
	}
}

bool c_character_physics_mode_dead_datum::can_relax() const
{
	return on_relaxable_surface() && (m_on_restable_slope_ticks != 0 && m_relaxation_ticks != 0 || m_near_zero_velocity_ticks > game_seconds_to_ticks_round(k_minimum_low_velocity_to_reset_time));
}

bool c_character_physics_mode_dead_datum::on_relaxable_surface() const
{
	return m_on_fixed_surface && !m_on_conveyor_belt;
}

void c_character_physics_mode_dead_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	if (!TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_physically_controlled_rotation_bit))
	{
		real cos_rotation = dot_product3d(&physics_input->up, &physics_input->dead.resting_surface_normal);
		cos_rotation = PIN(cos_rotation, -1.0f, 1.0f);

		if (!realcmp(cos_rotation, 1.0f))
		{
			real rotation = arccosine(cos_rotation);

			if (rotation != 0.0f)
			{
				real_vector3d rotation_axis;

				cross_product3d(&physics_input->up, &physics_input->dead.resting_surface_normal, &rotation_axis);

				if (normalize3d(&rotation_axis) != 0.0f)
				{
					*up = physics_input->up;
					*forward = physics_input->forward;

					rotate_vector_about_axis(up, &rotation_axis, sine(rotation), cosine(rotation));
					rotate_vector_about_axis(forward, &rotation_axis, sine(rotation), cosine(rotation));

					normalize3d(up);
					normalize3d(forward);
				}
			}
		}
	}
	else
	{
		*forward = physics_input->forward;
		*up = physics_input->up;
	}
}

void c_character_physics_mode_dead_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
}

void c_character_physics_mode_dead_datum::exit_localized_resting_physics(long object_index)
{
	object_datum *object = object_get(object_index);

	m_localized_resting_physics_object_index = NONE;
	m_localized_resting_physics_node_index = NONE;

	if (!object->object.physics_flags.test(_object_connected_to_physics_bit))
	{
		c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
		real_vector3d local_space_velocity;

		if (object_get_early_mover_local_space_velcotiy(object_index, &local_space_velocity, false))
		{
			object_set_velocities(object_index, &local_space_velocity, NULL);
		}

		object_reconnect_to_physics(object_index);
		havok_component->force_activate();
	}
}

long c_character_physics_mode_dead_datum::get_localized_resting_physics_object()
{
	return m_localized_resting_physics_node_index;
}

void c_character_physics_mode_dead_datum::set_death_node_acceleration(long death_node_index, real_vector3d const *death_node_acceleration)
{
	m_death_node_index = death_node_index;
	m_time_of_death_node_acceleration = game_time_get();
	m_death_node_acceleration = *death_node_acceleration;
}

bool c_character_physics_mode_dead_datum::get_death_node_acceleration(long *node_index, real_vector3d *death_node_acceleration)
{
	bool result = false;
	real const k_maximum_death_acceleration_persistance = 0.1f;

	if (m_time_of_death_node_acceleration != NONE && game_time_get() - m_time_of_death_node_acceleration <= game_seconds_to_ticks_round(k_maximum_death_acceleration_persistance))
	{
		*node_index = m_death_node_index;
		*death_node_acceleration = m_death_node_acceleration;
		result = true;
	}

	return result;
}

void c_character_physics_mode_dead_datum::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input)
{
	bool on_ground = false;
	long best_contact_point_index = NONE;
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	bool const on_conveyor = havok_component->get_rigid_body_conveyor_belt_state(0) != c_havok_component::_conveyor_belt_state_none;

	m_on_fixed_surface = false;

	if (m_localized_resting_physics_object_index != NONE && !object_try_and_get_and_verify_type(m_localized_resting_physics_object_index, _object_mask_all))
	{
		exit_localized_resting_physics(havok_component_get(physics_input->havok_component_index)->get_object_index());
	}

	if (m_localized_resting_physics_object_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
		long object_index = havok_component->get_object_index();
		object_datum *object = object_get(object_index);

		if (object->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			exit_localized_resting_physics(object_index);
		}
		else
		{
			real_matrix4x3 *node_matrix = object_get_node_matrix(m_localized_resting_physics_object_index, m_localized_resting_physics_node_index);
			real_matrix4x3 world_matrix;

			matrix4x3_multiply(node_matrix, &m_localized_resting_physics_matrix, &world_matrix);

			real slope_dot_up = dot_product3d(global_up3d, &world_matrix.up);
			m_on_restable_slope_ticks = slope_dot_up > 0.5f ? MIN(m_on_restable_slope_ticks + 1, UNSIGNED_CHAR_MAX - 1) : 0;

			if (m_on_restable_slope_ticks == 0)
			{
				exit_localized_resting_physics(object_index);
			}
			else
			{
				real_vector3d forward_up_component;

				scale_vector3d(&world_matrix.up, dot_product3d(&world_matrix.up, &world_matrix.forward), &forward_up_component);
				subtract_vectors3d(&world_matrix.forward, &forward_up_component, &world_matrix.forward);

				if (normalize3d(&world_matrix.up) == 0.0f)
				{
					world_matrix.up = *global_up3d;
				}

				if (normalize3d(&world_matrix.forward) != 0.0f)
				{
					object_set_position(object_index, &world_matrix.position, &world_matrix.forward, &world_matrix.up, NULL);
					m_resting_surface_normal = world_matrix.up;
				}
				else
				{
					exit_localized_resting_physics(object_index);
				}
			}
		}
	}

	if (m_localized_resting_physics_object_index == NONE)
	{
		/* a flag of the update input: the move input has no such flag, so this is always true */
		if (!TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_physically_controlled_rotation_bit))
		{
			c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
			real best_k = k_real_min;

			for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
				real_vector3d const *normal = contact_point->get_normal();

				if (normal->k > 0.70710677f && normal->k > best_k)
				{
					best_contact_point_index = contact_point_index;
					best_k = normal->k;
				}
			}

			if (best_contact_point_index != NONE)
			{
				c_havok_contact_point *contact_point = havok_component->get_contact_point(best_contact_point_index);

				if (TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit))
				{
					m_resting_surface_normal = *contact_point->get_normal();
				}
				else
				{
					add_vectors3d(&m_resting_surface_normal, contact_point->get_normal(), &m_resting_surface_normal);
				}

				normalize3d_with_default(&m_resting_surface_normal, global_up3d);
				on_ground = true;
				m_on_fixed_surface = contact_point->get_contact_havok_component_index() == NONE;
			}
			else
			{
				m_resting_surface_normal = *global_up3d;
				on_ground = false;
			}

			if (!havok_component->is_active())
			{
				on_ground = true;
			}
		}

		if (on_ground)
		{
			if (TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_at_rest_bit))
			{
				m_on_restable_slope_ticks = MIN(m_on_restable_slope_ticks + 1, UNSIGNED_CHAR_MAX - 1);
			}
			else
			{
				real slope_dot_up = dot_product3d(global_up3d, &m_resting_surface_normal);
				m_on_restable_slope_ticks = slope_dot_up > 0.5f ? MIN(m_on_restable_slope_ticks + 1, UNSIGNED_CHAR_MAX - 1) : 0;

				if (m_on_restable_slope_ticks != 0)
				{
					if (m_contact_with_ground_ticks >= game_seconds_to_ticks_round(k_minimum_contact_time_to_localize) &&
						physics_input->local_physics_space_object_index != NONE &&
						best_contact_point_index != NONE)
					{
						c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
						c_havok_contact_point *contact_point = havok_component->get_contact_point(best_contact_point_index);

						if (contact_point->get_contact_point_object_index() == physics_input->local_physics_space_object_index)
						{
							long object_index = havok_component->get_object_index();
							object_datum *object = object_get(object_index);

							if (object->object.parent_object_index == NONE)
							{
								object_datum *local_physics_object = object_get(physics_input->local_physics_space_object_index);
								object_definition *local_physics_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, local_physics_object->definition_index);

								if (local_physics_object_definition->object.flags.test(_object_early_mover_bit) &&
									!local_physics_object_definition->object.flags.test(_object_dead_bipeds_cannot_localize_bit) &&
									local_physics_object->object.havok_component_index != NONE)
								{
									c_havok_component *local_physics_component = havok_component_get(local_physics_object->object.havok_component_index);
									long node_index = local_physics_component->get_object_postion_controlling_node_index();

									if (node_index != NONE && local_physics_component->get_object_postion_controlling_rigid_body_index() == contact_point->get_rigid_body_index_b())
									{
										real_matrix4x3 *node_matrix = object_get_node_matrix(physics_input->local_physics_space_object_index, node_index);
										real_matrix4x3 child_matrix;
										real_matrix4x3 inverted_matrix;
										real_vector3d forward_up_component;

										m_resting_surface_normal = *contact_point->get_normal();
										normalize3d_with_default(&m_resting_surface_normal, global_up3d);

										object_get_world_matrix(object_index, &child_matrix);
										child_matrix.up = m_resting_surface_normal;
										scale_vector3d(&child_matrix.up, dot_product3d(&child_matrix.up, &child_matrix.forward), &forward_up_component);
										/* subtracts the up vector itself, not up_component */
										subtract_vectors3d(&child_matrix.forward, &child_matrix.up, &child_matrix.forward);

										if (normalize3d(&child_matrix.forward) != 0.0f)
										{
											cross_product3d(&child_matrix.up, &child_matrix.forward, &child_matrix.left);
											matrix4x3_inverse(node_matrix, &inverted_matrix);
											matrix4x3_multiply(&inverted_matrix, &child_matrix, &m_localized_resting_physics_matrix);

											m_localized_resting_physics_object_index = physics_input->local_physics_space_object_index;
											m_localized_resting_physics_node_index = node_index;
											object_disconnect_from_physics(object_index);
										}
									}
								}
							}
						}
					}
				}
			}

			m_contact_with_ground_ticks = MIN(m_contact_with_ground_ticks + 1, UNSIGNED_CHAR_MAX - 1);
		}
		else
		{
			m_on_restable_slope_ticks = 0;
			m_contact_with_ground_ticks = 0;
		}
	}

	m_on_conveyor_belt = on_conveyor;

	SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, m_on_restable_slope_ticks == 0 && m_near_zero_velocity_ticks <= game_seconds_to_ticks_round(k_minimum_low_velocity_to_reset_time));
}

void c_character_physics_mode_dead_datum::notify_off_ground()
{
	m_contact_with_ground_ticks = 0;
	m_on_restable_slope_ticks = 0;
}

long c_character_physics_mode_dead_datum::get_dead_size() const
{
	match_assert(THIS_FILE, 635, IN_RANGE(m_dead_size, s_character_physics_definition::_dead_size_first, s_character_physics_definition::_dead_size_last));

	return m_dead_size;
}

real_vector3d const *c_character_physics_mode_dead_datum::get_resting_surface_normal() const
{
	return m_contact_with_ground_ticks ? &m_resting_surface_normal : global_up3d;
}
