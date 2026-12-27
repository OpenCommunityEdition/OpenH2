#ifndef __PARTICLE_STATES_H__
#define __PARTICLE_STATES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_particle;
class c_particle_location;
class c_particle_system;

/* ---------- classes */

/* The values that the functions of a particle system's properties can take as their input. */
class c_particle_state
{
public:
	enum
	{
		_particle_age = 0,
		_particle_emit_time,
		_particle_random_seed_1,
		_particle_random_seed_2,
		_system_age,
		_system_random_seed_1,
		_system_random_seed_2,
		_location_lod,
		_game_time,
		_effect_scale_a,
		_effect_scale_b,
		_particle_rotation,
		_particle_rotation_dot_eye_forward,
		_particle_rotation_dot_eye_left,
		_particle_random_seed_3,
		_particle_random_seed_4,
		_location_random_seed,
		k_count
	};

	enum
	{
		k_all_states = MASK(k_count),
		k_particle_states = FLAG(_particle_age) | FLAG(_particle_emit_time)
			| FLAG(_particle_random_seed_1) | FLAG(_particle_random_seed_2)
			| FLAG(_particle_random_seed_3) | FLAG(_particle_random_seed_4)
			| FLAG(_particle_rotation) | FLAG(_particle_rotation_dot_eye_forward) | FLAG(_particle_rotation_dot_eye_left),
		k_system_states = FLAG(_system_age) | FLAG(_system_random_seed_1) | FLAG(_system_random_seed_2)
			| FLAG(_effect_scale_a) | FLAG(_effect_scale_b),
		k_location_states = FLAG(_location_lod) | FLAG(_location_random_seed)
			| FLAG(_particle_rotation_dot_eye_forward) | FLAG(_particle_rotation_dot_eye_left)
	};

#ifdef TAG_BUILD
	static bool same_for_all_particles(long state_index)
	{
		return !TEST_MASK(FLAG(state_index), k_particle_states);
	}
#endif

	static void update_state_list(unsigned long states, c_particle_system const *system, c_particle_location const *location, c_particle const *particle, real *state_values, unsigned long state_values_count)
	{
		unsigned long state_index = 0;

		while (states != 0)
		{
			__asm
			{
				bsf ecx, states
				mov state_index, ecx
			}

			SET_FLAG(states, state_index, false);
			match_assert("e:\\h2v\\main\\source\\effects\\particle_states.h", 98, state_index >= 0 && state_index < state_values_count);
			state_values[state_index] = calculate(state_index, system, location, particle);
		}
	}
	static void update_state_list(unsigned long states, c_particle_system const *system, c_particle_location const *location, c_particle const *particle, real *state_values)
	{
		update_state_list(states, system, location, particle, state_values, k_count);
	}


private:
	static real calculate(long state_index, c_particle_system const *system, c_particle_location const *location, c_particle const *particle);
};

/* Remembers which values are up to date, so that each is calculated once. */
class c_particle_state_list
{
public:
	c_particle_state_list()
	{
		m_updated_states = 0;
		m_particle_system = NULL;
		m_particle_location = NULL;
		m_particle = NULL;
	}

	real get_state_value(long state_index) const
	{
		match_assert("e:\\h2v\\main\\source\\effects\\particle_states.h", 123, state_index>=0 && state_index<c_particle_state::k_count);
		match_assert("e:\\h2v\\main\\source\\effects\\particle_states.h", 124, TEST_BIT(m_updated_states, state_index));

		return m_state_values[state_index];
	}

	void set_state_value(long state_index, real value)
	{
		match_assert("e:\\h2v\\main\\source\\effects\\particle_states.h", 133, state_index>=0 && state_index<c_particle_state::k_count);
		match_assert("e:\\h2v\\main\\source\\effects\\particle_states.h", 134, TEST_BIT(m_updated_states, state_index));

		m_state_values[state_index] = value;
	}

	void update_states(unsigned long states)
	{
		c_particle_state::update_state_list(states & ~m_updated_states, m_particle_system, m_particle_location, m_particle, m_state_values);
		m_updated_states |= states;
	}

	void set_particle_system(c_particle_system const *system)
	{
		if (system != m_particle_system)
		{
			m_particle_system = system;
			m_updated_states &= ~c_particle_state::k_system_states;
		}
	}

	void set_particle_location(c_particle_location const *location)
	{
		if (location != m_particle_location)
		{
			m_particle_location = location;
			m_updated_states &= ~c_particle_state::k_location_states;
		}
	}

	void set_particle(c_particle const *particle)
	{
		if (particle != m_particle)
		{
			m_particle = particle;
			m_updated_states &= ~c_particle_state::k_particle_states;
		}
	}

private:
	real m_state_values[c_particle_state::k_count];
	unsigned long m_updated_states;
	c_particle_system const *m_particle_system;
	c_particle_location const *m_particle_location;
	c_particle const *m_particle;
};

#endif // __PARTICLE_STATES_H__
