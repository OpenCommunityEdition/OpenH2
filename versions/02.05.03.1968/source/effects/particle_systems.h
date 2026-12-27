#ifndef __PARTICLE_SYSTEMS_H__
#define __PARTICLE_SYSTEMS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/old_particle_system_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_PARTICLE_SYSTEMS_PER_MAP = 64,
	MAXIMUM_NUMBER_OF_SYSTEM_PARTICLES_PER_MAP = 512,
	MAXIMUM_NUMBER_OF_PARTICLE_SYSTEM_CREATION_ATTEMPTS = 128
};

/* particle_system_datum.flags */
enum
{
	_particle_system_active_bit = 0,
	_particle_system_initializing_bit,
	NUMBER_OF_PARTICLE_SYSTEM_FLAGS
};

/* ---------- macros */

#define particle_system_get(index) (DATUM_GET(particle_systems, index, particle_system_datum))
#define system_particle_get(index) (DATUM_GET(system_particles, index, ps_particle_datum))

/* ---------- types */

struct default_system_physics_state
{
	long placeholder;
};

struct explosion_system_physics_state
{
	bool grounded;
};

struct jet_system_physics_state
{
	long placeholder;
};

union system_physics_state
{
	default_system_physics_state default_state;
	explosion_system_physics_state explosion_state;
	jet_system_physics_state jet_state;
};

struct particle_type
{
	short state_index;
	short transition_state_index;
	real time_left_in_state;
	real state_length;
	old_particle_system_type_state_interpolated_variables variables;
	real fractional_particle_count;
	bool states_moving_forward;
	byte pad;
	short particle_count;
	long first_particle_index;
};

struct particle_system_datum
{
	short identifier;
	unsigned long flags;
	long definition_index;
	long object_index;
	short attachment_index;
	short function_index;
	real scale;
	location location;
	real_point3d position;
	real_vector3d velocity;
	real_argb_color color;
	real_rgb_color lighting;
	system_physics_state physics_states;
	particle_type types[MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPES];
};

struct ps_particle_datum
{
	short identifier;
	bool states_moving_forward;
	bool valid;
	long next_particle_index;
	short state_index;
	short transition_state_index;
	real time_left_in_state;
	real state_length;
	location location;
	real_point3d position;
	real_vector3d velocity;
	real_vector3d axis;
	real rotation;
	real sprite_index;
	old_particle_system_type_particle_state_interpolated_randomized_variables randomized_variables;
	old_particle_system_type_particle_state_interpolated_randomized_variables transition_randomized_variables;
};

/* ---------- prototypes/PARTICLE_SYSTEMS.CPP */

void particle_systems_initialize(void);
void particle_systems_dispose(void);
void particle_systems_initialize_for_new_map(void);
void particle_systems_dispose_from_old_map(void);
void particle_systems_initialize_for_new_structure_bsp(void);
void particle_systems_dispose_from_old_structure_bsp(void);
long particle_system_new_unattached(long definition_index, real_point3d const *position, real_vector3d const *velocity, real_argb_color const *color, real scale);
long particle_system_new_attached(long definition_index, long object_index, short attachment_index);
void particle_system_orphan(long system_index);
void particle_systems_update(real dtime);
void particle_systems_render(void);

/* ---------- globals */

extern s_data_array *particle_systems;
extern s_data_array *system_particles;

#endif // __PARTICLE_SYSTEMS_H__
