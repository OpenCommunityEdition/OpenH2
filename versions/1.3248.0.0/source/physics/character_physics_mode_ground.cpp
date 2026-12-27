#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_component.h"
#include "physics/havok.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/physics_constants.h"
#include "units/vehicles.h"

/* ---------- constants */

/* ---------- prototypes */

bool calculate_localized_physics_space_linear_velocity(long localized_physics_havok_component_index, long localized_physics_rigid_body_index, real_point3d const *world_position, real_matrix4x3 const *last_support_havok_component_matrix, real_matrix4x3 *next_support_havok_component_matrix, real_vector3d *last_localized_physics_velocity, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation);

/* ---------- globals */

/* ---------- public code */

void c_character_physics_mode_ground_datum::initialize()
{
	m_last_time_animation_velocity = NONE;
	m_last_localized_physics_velocity = *global_zero_vector3d;
	m_ground_physics_update_ticks = 0;
	initialize_internal(true);
}

void c_character_physics_mode_ground_datum::initialize_internal(bool initialize_support_data)
{
	m_ground_plane = *global_up3d;
	m_ground_material_type = k_global_material_type_invalid;
	m_surface_index = NONE;
	m_landing_velocity = 0.0f;
	if (initialize_support_data)
	{
		m_support_object_index = NONE;
		m_support_havok_component_index = NONE;
		m_support_havok_component_rigid_body_index = NONE;
		m_support_havok_component_matrix = *global_identity4x3;
	}
}

void c_character_physics_mode_ground_datum::dispose()
{
}

void c_character_physics_mode_ground_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	if (physics_input->character_physics_definition->flags.test(s_character_physics_definition::_climb_any_surface_bit))
	{
		bool aligned = false;
		real_vector3d rotation_axis;
		real_vector3d new_up = *get_ground_plane();

		cross_product3d(&physics_input->up, &new_up, &rotation_axis);
		if (normalize3d(&rotation_axis) == 0.0f)
		{
			if (dot_product3d(&physics_input->up, &new_up) > 0.0f)
			{
				aligned = true;
			}
			else
			{
				rotation_axis = physics_input->up;
			}
		}

		if (!aligned)
		{
			real_vector3d rotated_up = physics_input->up;
			real_vector3d continuing_rotation_axis;
			real rotation_angle = (300.0f * k_degrees_to_radians) * game_tick_length();
			real sine_rotation_angle = sine(rotation_angle);
			real cosine_rotation_angle = cosine(rotation_angle);

			rotate_vector_about_axis(&rotated_up, &rotation_axis, sine_rotation_angle, cosine_rotation_angle);
			cross_product3d(&rotated_up, &new_up, &continuing_rotation_axis);
			if (dot_product3d(&rotation_axis, &continuing_rotation_axis) > 0.0f)
			{
				new_up = rotated_up;
			}
		}

		{
			real_vector3d new_right;
			real_vector3d new_forward;

			cross_product3d(&physics_input->forward, &new_up, &new_right);
			cross_product3d(&new_up, &new_right, &new_forward);
			if (normalize3d(&new_forward) == 0.0f)
			{
				cross_product3d(&new_up, &physics_input->up, &new_right);
				cross_product3d(&new_up, &new_right, &new_forward);
				if (normalize3d(&new_forward) == 0.0f)
				{
					new_up = *global_up3d;
					new_forward = *global_forward3d;
				}
			}

			*forward = new_forward;
			*up = new_up;
		}
	}
	else
	{
		*forward = physics_input->forward;
		*up = *global_up3d;
		forward->k = 0.0f;
		if (normalize3d(forward) == 0.0f)
		{
			*forward = *global_forward3d;
		}
	}
}

c_global_material_type c_character_physics_mode_ground_datum::get_ground_material_type() const
{
	return m_ground_material_type;
}

real_vector3d const *c_character_physics_mode_ground_datum::get_ground_plane() const
{
	return &m_ground_plane;
}

bool c_character_physics_mode_ground_datum::update_localized_physics_space_linear_velocity(s_character_physics_update_input_datum const *physics_input, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation)
{
	bool has_velocity = false;

	if (physics_input->localized_physics_in_use_object_index != NONE
		&& object_is_valid_early_mover(physics_input->localized_physics_in_use_object_index, false))
	{
		object_datum const *contact_object = object_get(physics_input->localized_physics_in_use_object_index);

		has_velocity = calculate_localized_physics_space_linear_velocity(
			contact_object->object.havok_component_index,
			m_support_havok_component_rigid_body_index,
			&physics_input->position,
			&physics_input->ground.last_support_havok_component_matrix,
			&m_support_havok_component_matrix,
			&m_last_localized_physics_velocity,
			linear_velocity,
			space_acceleration,
			rotation);
	}

	return has_velocity;
}

long c_character_physics_mode_ground_datum::get_support_havok_component_index() const
{
	return m_support_havok_component_index;
}

real c_character_physics_mode_ground_datum::get_landing_velocity()
{
	return m_landing_velocity;
}

/* ---------- private code */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\character_physics_mode_ground.cpp"
static real const k_minimum_contact_point_distance = -0.1f;
static real const k_minimum_localized_contact_point_distance = -0.25f;
static real const k_maximum_airborne_contact_point_distance = 0.1f;
static real const k_maximum_contact_point_distance = 0.2f;

bool contact_point_within_range(real_point3d const *position, real collision_radius, bool localized_physics, real_vector3d const *localized_physics_velocity, bool airborne, c_havok_contact_point const *havok_contact_point)
{
	match_assert(THIS_FILE, 1305, position!=NULL);
	match_assert(THIS_FILE, 1306, havok_contact_point!=NULL);
	match_assert(THIS_FILE, 1307, localized_physics_velocity!=NULL);

	real const collision_center_z = position->z + collision_radius;
	bool within_range;

	if (position->z < collision_center_z - k_valid_real_epsilon)
	{
		real_vector3d range_vector;
		real_point3d offset_position;
		real_point3d contact_point_position = *havok_contact_point->get_position();

		if (localized_physics)
		{
			point_from_line3d(&contact_point_position, localized_physics_velocity, (game_tick_length()), &contact_point_position);
		}

		set_real_point3d(&offset_position, position->x, position->y, position->z + collision_radius);
		vector_from_points3d(&offset_position, &contact_point_position, &range_vector);

		real distance = magnitude3d(&range_vector) - collision_radius;

		within_range = PIN(distance,
			localized_physics ? k_minimum_localized_contact_point_distance : k_minimum_contact_point_distance,
			airborne ? k_maximum_airborne_contact_point_distance : k_maximum_contact_point_distance) == distance;
	}
	else
	{
		within_range = _tmpl_IN_RANGE<real>(havok_contact_point->get_distance(), k_minimum_contact_point_distance, get_havok_constants()->havok_collision_tolerance);
	}

	return within_range;
}

bool c_character_physics_mode_ground_datum::update_ground_velocity(s_character_physics_update_input_datum const *physics_input, real_vector3d *linear_velocity, real_matrix3x3 *rotation)
{
	bool has_velocity = false;
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	real best_score = k_real_min;
	long best_contact_point_index = NONE;
	real const collision_center_z = physics_input->position.z + physics_input->character_physics_definition->collision_radius;

	match_assert(THIS_FILE, 799, linear_velocity!=NULL);
	match_assert(THIS_FILE, 800, rotation!=NULL);

	for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);
		real_point3d const *position = havok_contact_point->get_position();

		if (position->z < collision_center_z - k_valid_real_epsilon
			&& contact_point_within_range(&physics_input->position, physics_input->character_physics_definition->collision_radius, false, &m_last_localized_physics_velocity, TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit), havok_contact_point))
		{
			real dot_normal = dot_product3d(havok_contact_point->get_normal(), &physics_input->ground.ground_plane);

			if (dot_normal > 0.8660254f)
			{
				real const score = dot_normal;

				if (score > best_score)
				{
					best_score = score;
					best_contact_point_index = contact_point_index;
				}
			}
		}
	}

	if (best_contact_point_index != NONE)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(best_contact_point_index);
		long const contact_point_havok_component_index = havok_contact_point->get_contact_havok_component_index();

		if (contact_point_havok_component_index != NONE)
		{
			c_havok_component *contact_havok_component = havok_component_get(contact_point_havok_component_index);
			long const rigid_body_index = havok_contact_point->get_rigid_body_index_b();
			real_matrix4x3 current_transform;

			contact_havok_component->get_rigid_body_transform(rigid_body_index, &current_transform);

			if (contact_point_havok_component_index == physics_input->ground.last_support_havok_component_index)
			{
				if (havok_contact_point->get_contact_point_object_index() != NONE
					&& TEST_MASK(FLAG(object_get_type(havok_contact_point->get_contact_point_object_index())), _object_mask_vehicle)
					&& vehicle_is_stopped(havok_contact_point->get_contact_point_object_index()))
				{
					/* stopped vehicles do not carry us along */
				}
				else
				{
					real_matrix4x3 matrix_b_inverse;
					real_matrix4x3 translation_matrix;

					matrix4x3_inverse(&current_transform, &matrix_b_inverse);
					matrix4x3_multiply(&physics_input->ground.last_support_havok_component_matrix, &matrix_b_inverse, &translation_matrix);
					contact_havok_component->get_rigid_body_linear_velocity_at_point(havok_contact_point->get_rigid_body_index_b(), linear_velocity, &physics_input->position);
					matrix4x3_inverse(&translation_matrix, &translation_matrix);
					*rotation = translation_matrix.matrix3x3;
					has_velocity = true;
				}
			}

			m_support_havok_component_matrix = current_transform;
			m_support_havok_component_index = contact_point_havok_component_index;
			m_support_object_index = havok_contact_point->get_contact_point_object_index();
			m_support_havok_component_rigid_body_index = havok_contact_point->get_rigid_body_index_b();
		}
	}

	return has_velocity;
}

long c_character_physics_mode_ground_datum::get_support_object_index() const
{
	return m_support_object_index;
}

void c_character_physics_mode_ground_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	if (physics_input->throttle.i != 0.0f || physics_input->throttle.j != 0.0f || physics_input->throttle.k != 0.0f)
	{
		if ((real)fabs(physics_input->throttle.i) < (real)fabs(physics_input->throttle.j))
		{
			if (physics_input->throttle.j < 0.0f)
			{
				physics_output->animation_state = s_character_physics_update_output_datum::_state_move_right;
			}
			else
			{
				physics_output->animation_state = s_character_physics_update_output_datum::_state_move_left;
			}
		}
		else if (physics_input->throttle.i < 0.0f)
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_move_back;
		}
		else
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_move_front;
		}
	}
}

long c_character_physics_mode_ground_datum::get_support_rigid_body_index() const
{
	return m_support_havok_component_rigid_body_index;
}

real_matrix4x3 const *c_character_physics_mode_ground_datum::get_support_havok_component_matrix() const
{
	return &m_support_havok_component_matrix;
}

#undef realcmp
#define realcmp(x, y) ((real)fabs((x) - (y)) < k_real_epsilon)

void c_character_physics_mode_ground_datum::set_contact(long havok_component_index, long contact_point_index, real_vector3d const *ground_plane)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);

	m_ground_plane = *ground_plane;
	if (contact_point_index != NONE)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);

		m_ground_material_type = havok_contact_point->get_global_material_type_b();
	}
	else
	{
		m_ground_material_type = k_global_material_type_default;
	}

	match_assert(THIS_FILE, 752, realcmp(magnitude3d(&m_ground_plane), 1.0f));
}
