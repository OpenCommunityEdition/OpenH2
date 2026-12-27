#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/character_definitions.h"
#include "ai/pathfinding_utilities.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_moving_vehicle_nondirectional_flying.cpp"

/* ---------- globals */

char *g_nondirectional_flying_movement_mode_names[k_nondirectional_flying_mode_count] =
{
	"none",
	"stop and turn",
	"move and turn",
	"move and turn independant",
};

static real max_k = 0.5f;
static profile_section ai_moving_nondirectional_flying_section = { "ai_moving_nondirectional_flying", NONE, true };

__declspec(noinline) float normalize2d(union real_vector2d *v);

/* ---------- public code */

void steering_control(
	long actor_index,
	long unit_index,
	real_vector3d *desired_facing,
	real urgency,
	real_vector3d *current_facing,
	real_vector3d *output_facing)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);
	match_assert(THIS_FILE, 77, vehicle_properties);

	real_vector3d facing_vector = *desired_facing;
	facing_vector.k = 0.0f;
	real length2d = normalize3d(&facing_vector);

	real_vector2d facing2d;
	facing2d.i = current_facing->i;
	facing2d.j = current_facing->j;

	real_vector3d current_facing2d = *current_facing;
	current_facing2d.k = 0.0f;
	if (normalize3d(&current_facing2d) == 0.0f)
	{
		current_facing2d = *current_facing;
	}

	real yaw_angle;
	real pitch_angle;

	if (length2d > 0.0f && normalize2d(&facing2d) != 0.0f)
	{
		yaw_angle = signed_angle_between_vectors2d(&facing2d, (real_vector2d const *)&facing_vector);

		if (vehicle_properties->ai_oversteer_scale > 0.0f)
		{
			yaw_angle *= vehicle_properties->ai_oversteer_scale;
		}

		{
			real desired_absolute_pitch = angle_between_vectors3d(&facing_vector, desired_facing);
			if (desired_facing->k < 0.0f)
			{
				desired_absolute_pitch = -desired_absolute_pitch;
			}

			real current_absolute_pitch = angle_between_vectors3d(current_facing, &current_facing2d);
			if (current_facing->k < 0.0f)
			{
				current_absolute_pitch = -current_absolute_pitch;
			}

			pitch_angle = desired_absolute_pitch - current_absolute_pitch;
		}

		real steering_maximum_angle;
		if (vehicle_properties->ai_max_steering_trigger_angle > 0.0f)
		{
			steering_maximum_angle = k_degrees_to_radians * vehicle_properties->ai_max_steering_trigger_angle;
		}
		else
		{
			steering_maximum_angle = k_half_pi;
		}

		yaw_angle = PIN(yaw_angle, -steering_maximum_angle, steering_maximum_angle);
		pitch_angle = PIN(pitch_angle, -steering_maximum_angle, steering_maximum_angle);

		{
			real delta_angle = yaw_angle - actor->control.flying_turn.last_yaw_angle;
			real max_delta = 2.0f * _pi;
			if (vehicle_properties->ai_max_angle_delta > 0.0f)
			{
				max_delta = k_degrees_to_radians * vehicle_properties->ai_max_angle_delta;
			}

			if (delta_angle * actor->control.flying_turn.last_yaw_angle < 0.0f)
			{
				delta_angle = PIN(delta_angle, -max_delta, max_delta);
			}
			else
			{
				real pinned_delta = urgency * max_delta;
				delta_angle = PIN(delta_angle, -pinned_delta, pinned_delta);
			}

			yaw_angle = delta_angle + actor->control.flying_turn.last_yaw_angle;
		}

		{
			real delta_angle = pitch_angle - actor->control.flying_turn.last_pitch_angle;
			real max_delta = 2.0f * _pi;
			if (vehicle_properties->ai_max_angle_delta > 0.0f)
			{
				max_delta = k_degrees_to_radians * vehicle_properties->ai_max_angle_delta;
			}

			if (delta_angle * actor->control.flying_turn.last_pitch_angle < 0.0f)
			{
				delta_angle = PIN(delta_angle, -max_delta, max_delta);
			}
			else
			{
				real pinned_delta = urgency * max_delta;
				delta_angle = PIN(delta_angle, -pinned_delta, pinned_delta);
			}

			pitch_angle = delta_angle + actor->control.flying_turn.last_pitch_angle;
		}

		facing_vector = *current_facing;
		rotate_vector_about_axis(&facing_vector, global_up3d, sine(yaw_angle), cosine(yaw_angle));

		{
			real_vector3d right_vector;
			cross_product3d(&unit->object.forward, &unit->object.up, &right_vector);
			rotate_vector_about_axis(&facing_vector, &right_vector, sine(pitch_angle), cosine(pitch_angle));
		}
	}
	else
	{
		yaw_angle = 0.0f;
		pitch_angle = 0.0f;
		facing_vector = actor->input.facing_vector;
	}

	actor->control.flying_turn.current_yaw_angle = yaw_angle;
	actor->control.flying_turn.current_pitch_angle = pitch_angle;
	*output_facing = facing_vector;
}
