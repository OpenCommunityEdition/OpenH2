#ifndef __PARTICLE_SYSTEM_H__
#define __PARTICLE_SYSTEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- forward declarations */

enum string_id;
struct real_matrix4x3;
class c_particle;
class c_particle_definition_interface;
class c_particle_location;
class c_particle_state_list;
class c_particle_system_definition;

/* ---------- types */

/* Filled in by pulse_start. Every call of pulse or pulse_location takes the next location. */
struct s_particle_system_pulse
{
	real start_time;
	real delta_time;
	long location_index;
};

struct s_particle_system_iterator
{
	long particle_index;
	long location_index;
	long emitter_index;
	c_particle *particle;
};

/* ---------- classes */

class c_particle_system
{
public:
	enum
	{
		k_random_seed_count_per_particle_system = 2,
		k_max_allowed = 128
	};

	enum
	{
		_system_enabled_bit = 0,
		_system_update_particles_bit = 3,
		_system_glow_bit,
		_system_cinematics_bit,
		_system_looping_particle_bit,
		_system_pulsed_bit = 8,
		_system_was_pulsed_bit,
		_system_in_sky_bit,
		_system_was_pulsed_before_bit // the name is a guess
	};

	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();
	static void initialize_for_new_structure_bsp();
	static void dispose_from_old_structure_bsp();

	static long create(c_particle_system_definition const *definition, long effect_index, long tag_definition_index, unsigned long definition_index, long event_index);
	static void destroy(long particle_system_index);

	static c_particle_system *get(long particle_system_index)
	{
		return DATUM_GET(g_particle_system_data_array, particle_system_index, c_particle_system);
	}

	static real shader_context_function(long user_data, string_id function_name);
	static void submit_systems(bool first_person);
	static void submit(long particle_system_index, bool first_person, bool in_camera_space, bool always_visible);
	static void update_all(real delta_time);

	bool update(real delta_time);
	void render(c_particle_location const *location, long layer_index, long pass_index) const;

	bool particle_iterator_new(s_particle_system_iterator *iterator);
	bool particle_iterator_next_particle(s_particle_system_iterator *iterator);

	void add_to_list(long *head, long *tail);
	void remove_from_list(long *head, long *tail);
	void add_attached_system(long particle_system_index);
	void attach_to_particle(c_particle_system const *parent_system, long parent_particle_index);

	location const *get_location() const;
	void set_location(location const *location_ptr);

	c_particle_system_definition const *get_particle_system_definition() const;
	c_particle_definition_interface const *get_particle_definition_interface() const;
	long get_particle_definition_index() const;
	real get_exported_function(unsigned long index) const;
	long get_active_particle_count() const;
	real get_scale() const;

	bool validate();
	void restart(real duration);
	void pulse_start(real start_time, real delta_time, unsigned long lightmap_color, unsigned long diffuse_color, s_particle_system_pulse *pulse);
	void pulse_stop(s_particle_system_pulse *pulse);
	void pulse(s_particle_system_pulse *pulse, real_matrix4x3 const *matrix, bool first_person);
	void pulse_location(s_particle_system_pulse *pulse, real_matrix4x3 const *matrix, bool first_person);
	void add_particle(real_point3d const &position, real_vector3d const &velocity);

	void enable()
	{
		SET_FLAG(m_flags, _system_enabled_bit, true);
	}

	void disable()
	{
		SET_FLAG(m_flags, _system_enabled_bit, false);
	}

	bool get_enabled() const
	{
		return TEST_FLAG(m_flags, _system_enabled_bit);
	}

	bool get_update_particles() const
	{
		return TEST_FLAG(m_flags, _system_update_particles_bit);
	}

	void set_update_particles(bool update_particles)
	{
		SET_FLAG(m_flags, _system_update_particles_bit, update_particles);
	}

	bool get_looping_particle() const
	{
		return TEST_FLAG(m_flags, _system_looping_particle_bit);
	}

	bool get_was_pulsed() const
	{
		return TEST_FLAG(m_flags, _system_was_pulsed_bit) || TEST_FLAG(m_flags, _system_was_pulsed_before_bit);
	}

	bool get_in_sky() const
	{
		return TEST_FLAG(m_flags, _system_in_sky_bit);
	}

	bool get_active() const
	{
		return get_active_particle_count() > 0 && get_update_particles()
			|| get_enabled()
			|| m_first_attached_system_index != NONE
			|| get_was_pulsed();
	}

	real get_age() const
	{
		return m_age;
	}

	real get_random_seed(unsigned long index) const
	{
		match_assert("e:\\h2v\\main\\source\\effects\\particle_system.h", 282, index < k_random_seed_count_per_particle_system);

		return m_random_seeds[index];
	}

	long get_tag_definition_index() const
	{
		return m_tag_definition_index;
	}

	long get_event_index() const
	{
		return m_event_index;
	}

	long get_effect_index() const
	{
		return m_effect_index;
	}

	/* Which of the effect's locations the system belongs to. */
	void set_location_index(long location_index)
	{
		m_location_index = location_index;
	}

	long get_first_location_index() const
	{
		return m_first_location_index;
	}

	long get_next_sibling() const
	{
		return m_next_sibling_index;
	}

	long get_previous_sibling() const
	{
		return m_previous_sibling_index;
	}

	unsigned long get_tint_color() const
	{
		return m_tint_color;
	}

private:
	void auto_start();
	void release_particles();
	void update_tint_color(bool lightmap_lit, bool tint_from_diffuse_texture, unsigned long lightmap_color, unsigned long diffuse_color);

	short m_identifier;
	real m_age;
	real m_inverse_duration;
	unsigned short m_flags;
	unsigned short m_definition_index;
	long m_tag_definition_index;
	long m_event_index;
	long m_effect_index;
	location m_location;
	long m_location_index;
	real m_random_seeds[k_random_seed_count_per_particle_system];
	long m_first_location_index;
	long m_last_location_index;
	long m_next_sibling_index;
	long m_previous_sibling_index;
	long m_first_attached_system_index;
	long m_last_attached_system_index;
	c_particle_system const *m_parent_particle_system;
	long m_parent_particle_index;
	pixel32 m_tint_color;

	static s_data_array *g_particle_system_data_array;
};

/* ---------- prototypes */

void render_particles(c_particle_system const *system, c_particle_location const *location, c_particle_state_list *particle_states, void (*callback)(c_particle const *, c_particle_state_list *, real_point3d const &, real_vector3d const &, real, real_argb_color const &, void *), void *user_data);

/* ---------- globals */

extern bool render_debug_emitters;
extern bool render_debug_locations;
extern bool render_debug_particles;
extern bool render_particles_render_bounding_sphere;
extern bool render_particles_use_visibility;

#endif // __PARTICLE_SYSTEM_H__
