#ifndef __EMITTER_DEFINITIONS_H__
#define __EMITTER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_property_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

class c_particle;
class c_particle_system;

/* ---------- classes */

class c_emission_shape
{
public:
	enum
	{
		_emission_shape_sprayer = 0,
		_emission_shape_disc,
		_emission_shape_globe,
		_emission_shape_implode,
		_emission_shape_tube,
		k_emission_shape_count
	};

	void initialize_particle(c_particle_system const *system, c_particle *particle) const;

private:
	typedef void (*t_initialize_fn)(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle);

	static void initialize_particle_sprayer(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle);
	static void initialize_particle_disc(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle);
	static void initialize_particle_globe(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle);
	static void initialize_particle_implode(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle);
	static void initialize_particle_tube(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle);

	unsigned short m_type;
	unsigned short m_pad;
	c_particle_property m_radius;
	c_particle_property m_angle;

	static t_initialize_fn g_initialize_fn[k_emission_shape_count];
};

class c_particle_movement
{
public:
	enum
	{
		_movement_type_physics = 0,
		_movement_type_collider,
		k_movement_type_count
	};

	enum
	{
		_movement_collide_with_media_bit = 0,
		_movement_collide_with_vehicles_bit,
		_movement_collide_with_scenery_bit,
		_movement_collide_with_bipeds_bit,
		k_movement_flag_count
	};

	void update_particles(c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count) const;

private:
	typedef void (*t_movement_fn)(c_particle_movement const *movement, c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count);

	static void update_particles_physics(c_particle_movement const *movement, c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count);
	static void update_particles_collider(c_particle_movement const *movement, c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count);

	unsigned short m_type;
	unsigned short m_pad;
	c_particle_property m_gravity;
	unsigned long m_flags;
	c_particle_property m_friction;
	c_particle_property m_elasticity;
	c_particle_property m_air_friction;

	static t_movement_fn g_movement_fn[k_movement_type_count];
};

class c_emitter_definition
{
public:
	enum
	{
		k_emission_shape_count = 16,
		k_particle_movement_count = 16
	};

	static c_emitter_definition const *get(long definition_index)
	{
		return (c_emitter_definition const *)tag_get(EMITTER_DEFINITION_TAG, definition_index);
	}

	unsigned long get_max_particle_count(void) const
	{
		return m_max_particle_count;
	}

	unsigned long get_variable_count(void) const
	{
		return m_variables.count;
	}

	void update_variables(c_particle_system *system, c_particle const *particle) const;
	void initialize_particle(c_particle_system const *system, c_particle *particle) const;
	void update_particles(c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count) const;
	real calc_emission_rate(c_particle_system const *system) const;
	real calc_lifespan(c_particle_system const *system) const;
	void fire_event(c_particle_system *system, unsigned short event_index) const;

private:
	unsigned long m_max_particle_count;
	real m_lod_falloff_distance;
	real m_lod_cutoff_distance;
	tag_block m_variables;                        /* c_particle_variable_definition */
	c_particle_property m_lifespan;
	c_particle_property m_emission_rate;
	c_particle_property m_particle_velocity;
	tag_block m_emission_shapes;                  /* c_emission_shape */
	tag_block m_particle_movements;               /* c_particle_movement */
	tag_block m_events;                           /* c_particle_event_definition */
	tag_block m_particle_systems;                 /* c_particle_system_definition */
};

#endif // __EMITTER_DEFINITIONS_H__
