#ifndef __CHARACTER_PHYSICS_MODE_FLYING_H__
#define __CHARACTER_PHYSICS_MODE_FLYING_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct s_character_physics_move_input_datum;
struct s_character_physics_move_output_datum;
struct s_character_physics_update_input_datum;
struct s_character_physics_update_output_datum;

/* ---------- types */

class c_character_physics_mode_flying_datum
{
public:
	void initialize();
	void dispose();
	void update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input);
	void update_animation(s_character_physics_update_output_datum *character_physics_update_output_datum, s_character_physics_update_input_datum const *character_physics_update_input_datum);
	void move(s_character_physics_move_output_datum *character_physics_move_output_datum, s_character_physics_move_input_datum const *character_physics_move_input_datum);
	void disable_turning();
	bool is_turning_disabled() const;

private:
	long m_turning_disabled_counter;
	real_vector3d m_uprighting_angular_velocity;
};

#endif // __CHARACTER_PHYSICS_MODE_FLYING_H__
