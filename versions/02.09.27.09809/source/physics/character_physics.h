#ifndef __CHARACTER_PHYSICS_H__
#define __CHARACTER_PHYSICS_H__
#pragma once

/* ---------- headers */

#include "animations/animation_id.h"
#include "math/real_math.h"
#include "physics/character_physics_definitions.h"
#include "physics/havok_constants.h"

/* ---------- types */

class c_character_physics_mode_dead_datum;
class c_character_physics_mode_flying_datum;
class c_character_physics_mode_ground_datum;
class c_character_physics_mode_melee_datum;
class c_character_physics_mode_sentinel_datum;
struct s_character_physics_move_input_datum;
struct s_character_physics_move_output_datum;
struct s_character_physics_update_input_datum;
struct s_character_physics_update_output_datum;

class c_character_physics_component
{
public:
	enum e_mode
	{
		_mode_none = 0,
		_mode_ground,
		_mode_flying,
		_mode_dead,
		_mode_posture,
		_mode_climbing,
		_mode_melee,
		k_mode_count,

		_mode_first = _mode_ground,
		_mode_last = _mode_melee
	};

	void initialize(long object_index);
	void set_mode(e_mode mode);
	e_mode get_mode() const;
	bool is_sentinel_mode() const;
	void set_localized_physics_object_index(long object_index);
	long get_localized_physics_object_index() const;
	long get_localized_physics_object_in_use_index() const;
	void update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input);
	void snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input);
	void copy_localized_physics(c_character_physics_component const *source_physics_component);
	bool is_immune_to_collision_damage() const;
	c_character_physics_mode_ground_datum *get_mode_ground();
	c_character_physics_mode_flying_datum *get_mode_flying();
	c_character_physics_mode_dead_datum *get_mode_dead();
	c_character_physics_mode_sentinel_datum *get_mode_sentinel();
	c_character_physics_mode_melee_datum *get_mode_melee();

private:
	void update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void ping_collision_damage_immunity_counter();

	byte m_mode;
	byte m_collision_damage_immunity_counter;
	long m_object_index;
	long m_localized_physics_object_index;
	long m_localized_physics_object_in_use_index;
	unsigned long m_character_physics_mode_datum_buffer[30];
};

/* ---------- globals */

extern bool enable_animation_influenced_flight;
extern bool enable_flight_noise;

#endif // __CHARACTER_PHYSICS_H__
