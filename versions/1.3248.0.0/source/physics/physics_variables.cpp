#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/physics_variables.h"

/* ---------- prototypes */

/* ---------- public code */

void physics_variable_position_update(
	real *position,
	physics_variable_position const *definition,
	bool cyclical_position,
	real speed,
	real dt)
{
	*position += speed * dt;

	if (*position < definition->minimum_position)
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
		if (*speed <= desired_speed)
		{
			*speed = desired_speed;
		}
		else
		{
			success = false;
		}
	}
	else if (*speed < desired_speed)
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

/* ---------- private code */
