#ifndef __PARTICLE_MOVEMENT_DEFINITIONS_H__
#define __PARTICLE_MOVEMENT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_property_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define PARTICLE_MOVEMENT_DEFINITION_TAG 'pmov'

/* ---------- forward declarations */

class c_particle_location;
class c_particle_system;

/* ---------- classes */

class c_particle_controller_parameter
{
public:
	c_particle_property const &get_property(void) const
	{
		return m_property;
	}

private:
	long m_parameter_id;
	c_particle_property m_property;
};

class c_particle_controller
{
public:
	enum e_type
	{
		_type_physics = 0,
		_type_collider,
		_type_flocking,
		_type_wind,
		k_type_count
	};

	unsigned short get_type(void) const
	{
		return m_type;
	}

	void update_particles(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time, unsigned long flags) const
	{
		switch (get_type())
		{
		case _type_physics:
			update_particles_physics(system, location, particle_list_head, delta_time);
			break;
		case _type_collider:
			update_particles_collider(system, location, particle_list_head, delta_time, flags);
			break;
		case _type_flocking:
			update_particles_flocking(system, location, particle_list_head, delta_time);
			break;
		case _type_wind:
			update_particles_wind(system, location, particle_list_head, delta_time);
			break;
		}
	}

private:
	c_particle_controller_parameter const *get_parameter_list(void) const;
	void update_particles_physics(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const;
	void update_particles_collider(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time, unsigned long flags) const;
	void update_particles_flocking(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const;
	void update_particles_wind(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const;
	void update_particles_debris(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const;

	unsigned short m_type;
	unsigned short m_pad;
	tag_block m_parameters;
	unsigned long m_constant_parameters;
	unsigned long m_used_particle_states;
};

class c_particle_movement_definition
{
public:
	enum e_flags
	{
		_flag_physics = 0,
		_flag_collide_with_structure,
		_flag_collide_with_media,
		_flag_collide_with_scenery,
		_flag_collide_with_vehicles,
		_flag_collide_with_bipeds,
		_flag_flocking,
		_flag_wind,
		k_flag_count
	};

	enum e_physics_parameter
	{
		_physics_parameter_gravity = 0,
		_physics_parameter_air_friction,
		_physics_parameter_rotational_friction,
		k_physics_parameter_count
	};

	enum e_collider_parameter
	{
		_collider_parameter_friction = 0,
		_collider_parameter_elasticity,
		k_collider_parameter_count
	};

	enum e_flocking_parameter
	{
		_flocking_parameter_separation_distance = 0,
		_flocking_parameter_separation_weight,
		_flocking_parameter_cohesion_distance,
		_flocking_parameter_cohesion_weight,
		_flocking_parameter_alignment_weight,
		_flocking_parameter_avoidance_distance,
		_flocking_parameter_minimum_velocity,
		_flocking_parameter_maximum_velocity,
		_flocking_parameter_maximum_acceleration,
		k_flocking_parameter_count
	};

	enum e_wind_parameter
	{
		_wind_parameter_wind_scale = 0,
		_wind_parameter_wind_spread,
		_wind_parameter_wind_angular_acceleration,
		k_wind_parameter_count
	};

	static c_particle_movement_definition const *get(long tag_index)
	{
		return (c_particle_movement_definition const *)tag_get(PARTICLE_MOVEMENT_DEFINITION_TAG, tag_index);
	}

	unsigned long get_flags(void) const
	{
		return m_flags;
	}

	void update_particles(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const;

private:
	c_particle_controller const *get_controller_by_index(long index) const;

	tag_reference m_template;
	unsigned long m_flags;
	tag_block m_controllers;
};

#endif // __PARTICLE_MOVEMENT_DEFINITIONS_H__
