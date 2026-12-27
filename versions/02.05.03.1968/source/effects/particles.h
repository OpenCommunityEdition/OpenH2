#ifndef __PARTICLES_H__
#define __PARTICLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	MAXIMUM_PARTICLES_PER_MAP = 1024
};

/* old_particle_datum.flags */
enum
{
	_particle_animates_backwards_bit = 0,
	_particle_at_rest_bit,
	_particle_u_mirror_bit,
	_particle_v_mirror_bit,
	_particle_dont_draw_first_person_bit,
	_particle_dont_draw_third_person_bit,
	_particle_attached_to_local_player_bit,
	NUMBER_OF_PARTICLE_FLAGS
};

enum
{
	_particle_state_next_sequence_initial = 0,
	_particle_state_next_sequence_looping,
	_particle_state_still_looping,
	_particle_state_next_sequence_final,
	_particle_state_final_sequence,
	NUMBER_OF_PARTICLE_STATES
};

/* ---------- macros */

#define old_particle_get(index) (DATUM_GET(old_particle_data, index, old_particle_datum))

/* ---------- types */

struct new_old_particle_data
{
	long definition_index;
	long object_index;
	short node_index;
	long user_index;
	bool attached_to_local_player;
	bool dont_draw_first_person;
	bool dont_draw_third_person;
	real_point3d position;
	real_vector3d direction;
	real_vector3d velocity;
	real_vector3d initial_impulse;
	real rotation;
	real angular_velocity;
	real radius;
	real_argb_color color;
};

struct old_particle_datum
{
	short identifier;
	word flags;
	long definition_index;
	long object_index;
	short node_index;
	byte state;
	long user_index;
	long last_rendered_frame_index;
	real life_time;
	real life_span;
	real frame_time;
	real frame_span;
	short sequence_index;
	short frame_index;
	location location;
	real_point3d position;
	real_vector3d direction;
	real_vector3d translational_velocity;
	real rotation;
	real angular_velocity;
	real radius;
	real_argb_color color;
};

/* ---------- prototypes/PARTICLES.CPP */

void particles_initialize(void);
void particles_dispose(void);
void particles_initialize_for_new_map(void);
void particles_dispose_from_old_map(void);
void particles_initialize_for_new_structure_bsp(void);
void particles_dispose_from_old_structure_bsp(void);
void particle_new(new_old_particle_data const *data);
void particle_delete(long particle_index);
void particles_update(real dt);
void particles_stop_on_first_person_weapon(long user_index);
real particle_get_radius(long particle_index);

/* ---------- globals */

extern s_data_array *old_particle_data;

#endif // __PARTICLES_H__
