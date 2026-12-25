#ifndef __PHYSICS_VARIABLES_H__
#define __PHYSICS_VARIABLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct physics_variable_position
{
	real maximum_position;
	real minimum_position;
};

struct physics_variable_speed
{
	real maximum_forward_speed;
	real maximum_reverse_speed;
	real acceleration;
	real deceleration;
};

struct physics_variable
{
	physics_variable_position position;
	physics_variable_speed speed;
};

/* ---------- prototypes */

void physics_variable_position_update(real *position, physics_variable_position const *definition, bool cyclical_position, real speed, real dt);
bool physics_variable_position_update_seek(real *position, physics_variable_position const *definition, bool cyclical_position, real desired_position, real speed, real dt);
void physics_variable_speed_update(real *speed, physics_variable_speed const *definition, real magnitude, real dt);
bool physics_variable_speed_update_seek(real *speed, physics_variable_speed const *definition, real desired_speed, real magnitude, real dt);
void physics_variable_update(real *position, real *speed, physics_variable const *definition, bool cyclical_position, real magnitude, real dt);
bool physics_variable_update_seek(real *position, real *speed, physics_variable const *definition, bool cyclical_position, real desired_position, real magnitude, real dt);

/* ---------- inline code */

inline real physics_variable_speed_from_fraction(physics_variable_speed const *definition, real fraction)
{
	real maximum_speed;

	if (fraction < 0.0f)
	{
		maximum_speed = definition->maximum_reverse_speed;
	}
	else
	{
		maximum_speed = definition->maximum_forward_speed;
	}

	return fraction * maximum_speed;
}

inline bool physics_variable_position_update_seek_unit_conversion(real *position, physics_variable_position const *definition, real unit_conversion, bool cyclical_position, real desired_position, real speed, real delta_time)
{
	physics_variable_position converted_definition = *definition;

	converted_definition.minimum_position *= unit_conversion;
	converted_definition.maximum_position *= unit_conversion;

	return physics_variable_position_update_seek(position, &converted_definition, cyclical_position, desired_position, speed, delta_time);
}

#endif // __PHYSICS_VARIABLES_H__
