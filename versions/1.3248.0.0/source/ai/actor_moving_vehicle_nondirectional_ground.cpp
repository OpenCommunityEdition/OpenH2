#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/pathfinding_utilities.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_moving_vehicle_nondirectional_ground.cpp"

enum
{
	_ghost_mode_move_and_turn_independant = 0,
	_ghost_mode_direct_to_target,
	k_ghost_mode_count
};

/* ---------- globals */

char *g_ghost_mode_names[k_ghost_mode_count] =
{
	"move and turn independant",
	"direct to target",
};

static profile_section ai_moving_nondirectional_ground_section = { "ai_moving_nondirectional_ground", NONE, true };

static real const k_speed_error_scale = 4.02f;
static real const k_vehicle_maximum_speed = 6.0f;
static real const k_rad = 0.01745329238474369f;

/* ---------- public code */

void steering_control(
	long actor_index,
	long unit_index,
	real angle_bonus,
	real_vector2d *current_facing_vector,
	real_vector3d *desired_facing_vector,
	real_vector3d *output_facing_vector)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);

	match_assert(THIS_FILE, 55, vehicle_properties);

	real yaw_angle = signed_angle_between_vectors2d(current_facing_vector, (real_vector2d const *)desired_facing_vector);
	yaw_angle += angle_bonus;

	if (!actor->control.overcomes_oversteer && vehicle_properties->ai_oversteer_scale > 0.0f)
	{
		yaw_angle *= vehicle_properties->ai_oversteer_scale;
	}

	real steering_maximum_angle;
	if (vehicle_properties->ai_max_steering_trigger_angle > 0.0f)
	{
		steering_maximum_angle = k_rad * vehicle_properties->ai_max_steering_trigger_angle;
	}
	else
	{
		steering_maximum_angle = k_half_pi;
	}
	yaw_angle = PIN(yaw_angle, -steering_maximum_angle, steering_maximum_angle);

	real delta_angle = yaw_angle - actor->control.hovering_turn.last_yaw_angle;
	real max_delta = 2.0f * _pi;
	if (vehicle_properties->ai_max_angle_delta > 0.0f)
	{
		max_delta = k_rad * vehicle_properties->ai_max_angle_delta;
	}
	delta_angle = PIN(delta_angle, -max_delta, max_delta);

	yaw_angle = actor->control.hovering_turn.last_yaw_angle + delta_angle;

	real_vector3d facing_vector;
	facing_vector.i = current_facing_vector->i;
	facing_vector.j = current_facing_vector->j;
	facing_vector.k = 0.0f;
	rotate_vector_about_axis(&facing_vector, global_up3d, sine(yaw_angle), cosine(yaw_angle));

	actor->control.hovering_turn.current_yaw_angle = yaw_angle;
	*output_facing_vector = facing_vector;
}

void stationary_steering_control(
	long actor_index,
	long unit_index,
	real_vector2d *current_facing_vector,
	real_vector3d *output_facing_vector)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d facing_vector;

	if (actor->control.moving_forced_by_aiming)
	{
		facing_vector = actor->control.moving_forced_aim_direction;
		facing_vector.k = 0.0f;
		if (normalize3d(&facing_vector) == 0.0f)
		{
			facing_vector = actor->input.facing_vector;
		}
	}
	else
	{
		facing_vector = actor->input.facing_vector;
	}

	steering_control(actor_index, unit_index, 0.0f, current_facing_vector, &facing_vector, output_facing_vector);
}

void debug_nondirectional_ground_turn_info(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.root_vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);

		if (vehicle_properties != NULL)
		{
			real_point3d position;
			object_get_origin(actor->input.root_vehicle_index, &position);

			short movement_mode = actor->control.hovering_turn.last_mode;
			if (movement_mode >= 0 && movement_mode < k_ghost_mode_count)
			{
				csnzprintf(temporary, sizeof(temporary), "Yaw: %f", actor->control.hovering_turn.last_yaw_angle);
				render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
				render_debug_string_at_point(ai_debug_drawstack(), g_ghost_mode_names[movement_mode], global_real_argb_green);
			}

			render_debug_obstacles(&g_obstacles_cache, vehicle_properties->ai_pathfinding_radius);
			render_debug_vector(true, &position, &actor->control.moving_towards_vector, 1.0f, global_real_argb_white);

			if (valid_ideal_round_turn || valid_round_turn)
			{
				real_plane3d plane;
				plane.n.i = 0.0f;
				plane.n.j = 0.0f;
				plane.n.k = 1.0f;
				plane.d = round_turn_center.z;
				render_debug_circle(true, &plane, _z, true, (real_point2d const *)&round_turn_center, round_turn_radius, global_real_argb_blue, 0.015625f);
			}

			if (valid_ideal_round_turn)
			{
				render_debug_sphere(true, &ideal_round_aim_point, 0.5f, global_real_argb_blue);
			}

			if (valid_round_turn)
			{
				render_debug_sphere(true, &round_aim_point, 0.5f, global_real_argb_blue);
			}

			if (round_turn_collision_valid)
			{
				render_debug_sphere(true, &round_turn_collision_point, 0.5f, global_real_argb_red);
			}
		}
	}
}
