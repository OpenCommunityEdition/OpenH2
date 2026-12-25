/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/physics_variables.h"

/* ---------- prototypes */

static real physics_variable_position_get_seek_direction( real position, physics_variable_position const *definition, bool cyclical_position, real desired_position);

/* ---------- public code */

void physics_variable_position_update(
	real *position,
	physics_variable_position const *definition,
	bool cyclical_position,
	real speed,
	real dt)
{
	*position += speed * dt;

	if (definition->minimum_position > *position)
	{
		if (cyclical_position)
		{
			*position += definition->maximum_position - definition->minimum_position;
		}
		else
		{
			*position = definition->minimum_position;
		}
	}
	else if (*position > definition->maximum_position)
	{
		if (cyclical_position)
		{
			*position -= definition->maximum_position - definition->minimum_position;
		}
		else
		{
			*position = definition->maximum_position;
		}
	}
}

bool physics_variable_position_update_seek(
	real *position,
	physics_variable_position const *definition,
	bool cyclical_position,
	real desired_position,
	real speed,
	real dt)
{
	bool success = true;
	real direction = physics_variable_position_get_seek_direction(*position, definition, cyclical_position, desired_position);

	if (direction != 0.0f)
	{
		physics_variable_position_update(position, definition, cyclical_position, direction * speed, dt);
		if (direction != physics_variable_position_get_seek_direction(*position, definition, cyclical_position, desired_position))
		{
			*position = desired_position;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

void physics_variable_speed_update(
	real *speed,
	physics_variable_speed const *definition,
	real magnitude,
	real dt)
{
	if (magnitude != 0.0f)
	{
		real absolute_magnitude = fabs(magnitude);
		real acceleration = absolute_magnitude * definition->acceleration * dt;
		real deceleration = absolute_magnitude * definition->deceleration * dt;

		if (magnitude > 0.0f)
		{
			if (-deceleration >= *speed)
			{
				*speed += deceleration;
			}
			else if (*speed >= 0.0f)
			{
				*speed += acceleration;
			}
			else
			{
				*speed = (*speed / deceleration + 1.0f) * acceleration;
			}
			*speed = MIN(*speed, definition->maximum_forward_speed);
		}
		else
		{
			if (*speed >= deceleration)
			{
				*speed -= deceleration;
			}
			else if (0.0f >= *speed)
			{
				*speed -= acceleration;
			}
			else
			{
				*speed = (*speed / deceleration - 1.0f) * acceleration;
			}
			*speed = MAX(*speed, -definition->maximum_reverse_speed);
		}
	}
}

bool physics_variable_speed_update_seek(
	real *speed,
	physics_variable_speed const *definition,
	real desired_speed,
	real magnitude,
	real dt)
{
	bool success = true;

	if (*speed > desired_speed)
	{
		physics_variable_speed_update(speed, definition, -magnitude, dt);
		if (desired_speed >= *speed)
		{
			*speed = desired_speed;
		}
		else
		{
			success = false;
		}
	}
	else if (desired_speed > *speed)
	{
		physics_variable_speed_update(speed, definition, magnitude, dt);
		if (*speed >= desired_speed)
		{
			*speed = desired_speed;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

void physics_variable_update(
	real *position,
	real *speed,
	physics_variable const *definition,
	bool cyclical_position,
	real magnitude,
	real dt)
{
	physics_variable_position const *position_definition = &definition->position;
	physics_variable_speed const *speed_definition = &definition->speed;

	physics_variable_speed_update(speed, speed_definition, magnitude, dt);
	physics_variable_position_update(position, position_definition, cyclical_position, *speed, dt);
}

bool physics_variable_update_seek(
	real *position,
	real *speed,
	physics_variable const *definition,
	bool cyclical_position,
	real desired_position,
	real magnitude,
	real dt)
{
	bool success = true;
	physics_variable_position const *position_definition = &definition->position;
	physics_variable_speed const *speed_definition = &definition->speed;
	real direction = physics_variable_position_get_seek_direction(*position, position_definition, cyclical_position, desired_position);

	if (direction != 0.0f)
	{
		physics_variable_speed_update(speed, speed_definition, direction * magnitude, dt);
		physics_variable_position_update(position, position_definition, cyclical_position, *speed, dt);
		if (direction != physics_variable_position_get_seek_direction(*position, position_definition, cyclical_position, desired_position))
		{
			*position = desired_position;
			*speed = 0.0f;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

/* ---------- private code */

static real physics_variable_position_get_seek_direction(
	real position,
	physics_variable_position const *definition,
	bool cyclical_position,
	real desired_position)
{
	real delta = desired_position - position;

	if (delta != 0.0f)
	{
		if (cyclical_position && fabs(delta) > (definition->maximum_position - definition->minimum_position) * 0.5f)
		{
			delta = -delta;
		}
		delta = delta > 0.0f ? 1.0f : -1.0f;
	}

	return delta;
}
