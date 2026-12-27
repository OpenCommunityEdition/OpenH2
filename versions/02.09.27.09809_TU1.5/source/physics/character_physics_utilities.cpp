/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_utilities.h"
#include "units/units.h"

/* ---------- globals */

static real const k_flying_stationary_velocity = 0.5f;
static real const k_flying_stationary_throttle = 0.01f;
static real const k_flying_turning_bank_requirement = 0.3f;
static real const k_degrees_to_radians = _pi / 180.0f;
static real k_flying_stationary_angular_velocity = k_degrees_to_radians * 2.0f;

/* ---------- public code */

bool character_physics_flying_update_turning(long object_index, s_character_physics_flying_definition const *flying, real_vector3d const *desired_facing_vector, real_vector3d const *throttle, real turning_threshold, real *bank)
{
	bool ignore_turning = false;
	object_datum *object = object_get(object_index);
	real_vector3d final_facing_vector;
	real_rectangle2d facing_bounds;

	if (magnitude_squared3d(&object->object.translational_velocity) < SQR(k_flying_stationary_velocity) &&
		magnitude_squared3d(&object->object.angular_velocity) < SQR(k_flying_stationary_angular_velocity) &&
		magnitude_squared3d(throttle) < SQR(k_flying_stationary_throttle))
	{
		ignore_turning = dot_product3d(desired_facing_vector, &object->object.forward) > turning_threshold;
	}

	if (ignore_turning)
	{
		final_facing_vector = object->object.forward;
	}
	else
	{
		real pitch = flying->flying_pitch_amount * throttle->k;

		final_facing_vector = *desired_facing_vector;
		if (pitch != 0.0f)
		{
			final_facing_vector.k += pitch;
			if (normalize3d(&final_facing_vector) == 0.0f)
			{
				final_facing_vector = *desired_facing_vector;
			}
		}
	}

	{
		real right_turn_amount;
		real desired_bank;
		real apply_amount;
		real bank_interp_time;
		real bank_interp_time_in_ticks;

		{
			real_vector3d right_vector;

			cross_product3d(&object->object.forward, &object->object.up, &right_vector);
			right_turn_amount = dot_product3d(&right_vector, desired_facing_vector) / k_flying_turning_bank_requirement;
		}

		desired_bank = -throttle->j + throttle->i * right_turn_amount;
		desired_bank = MIN(desired_bank, 1.5f) * flying->flying_bank_amount;

		if (desired_bank * *bank <= 0.0f)
		{
			apply_amount = 1.0f;
		}
		else if (ABS(desired_bank) > 0.001f)
		{
			apply_amount = 1.0f - MIN(*bank / desired_bank, 1.0f);
		}
		else
		{
			apply_amount = 0.0f;
		}

		bank_interp_time = apply_amount * flying->flying_bank_apply_time + (1.0f - apply_amount) * flying->flying_bank_decay_time;
		bank_interp_time_in_ticks = game_seconds_to_ticks_real(bank_interp_time);
		if (bank_interp_time_in_ticks > 0.0f)
		{
			*bank += (desired_bank - *bank) / bank_interp_time_in_ticks;
		}
		else
		{
			*bank = desired_bank;
		}
	}

	facing_bounds.x0 = -_pi;
	facing_bounds.x1 = _pi;
	facing_bounds.y0 = -0.5f * _pi;
	facing_bounds.y1 = 0.5f * _pi;

	if (flying->flying_angular_acceleration == 0.0f)
	{
		object->object.forward = final_facing_vector;
	}
	else
	{
		unit_euler_aiming_update(NULL, &object->object.forward, &final_facing_vector, game_tick_length(), &object->object.angular_velocity, &facing_bounds, flying->flying_angular_velocity, flying->flying_angular_acceleration);
	}

	return true;
}
