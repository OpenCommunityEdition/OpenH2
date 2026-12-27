#include "mcc/vista.h"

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
#include "physics/havok_constants.h"
#include "physics/physics_constants.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\character_physics_mode_dead.cpp"

/* ---------- globals */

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

bool c_character_physics_mode_dead_datum::can_relax() const
{
	return on_relaxable_surface() && (m_on_restable_slope_ticks != 0 && m_relaxation_ticks != 0 || m_near_zero_velocity_ticks > game_seconds_to_ticks_round(k_minimum_low_velocity_to_reset_time));
}

bool c_character_physics_mode_dead_datum::on_relaxable_surface() const
{
	return m_on_fixed_surface && !m_on_conveyor_belt;
}

void c_character_physics_mode_dead_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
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

void c_character_physics_mode_dead_datum::notify_off_ground()
{
	m_contact_with_ground_ticks = 0;
	m_on_restable_slope_ticks = 0;
}

real_vector3d const *c_character_physics_mode_dead_datum::get_resting_surface_normal() const
{
	return m_contact_with_ground_ticks ? &m_resting_surface_normal : global_up3d;
}

long c_character_physics_mode_dead_datum::get_dead_size() const
{
	match_assert(THIS_FILE, 645, IN_RANGE(m_dead_size, s_character_physics_definition::_dead_size_first, s_character_physics_definition::_dead_size_last));

	return m_dead_size;
}

void c_character_physics_mode_dead_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	if (!TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_physically_controlled_rotation_bit))
	{
		real cos_rotation = dot_product3d(&physics_input->up, &physics_input->dead.resting_surface_normal);
		cos_rotation = PIN(cos_rotation, -1.0f, 1.0f);

		if (!((real)fabs(cos_rotation - 1.0f) < k_real_epsilon))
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
