#ifndef __PHYSICS_CONSTANTS_H__
#define __PHYSICS_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define EARTH_GRAVITY 9.78f
#define METERS_PER_WORLD_UNIT 3.048f
#define DEFAULT_GRAVITY (EARTH_GRAVITY / METERS_PER_WORLD_UNIT * (SECONDS_PER_TICK * SECONDS_PER_TICK))

/* ---------- globals */

extern real global_gravity;
extern real global_water_density;
extern real global_air_density;

#endif // __PHYSICS_CONSTANTS_H__
