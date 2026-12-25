#ifndef __PHYSICS_CONSTANTS_H__
#define __PHYSICS_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_vector3d;

/* ---------- types */

struct s_physics_constants
{
	real gravity;
	real water_density;
	real air_density;
	real_vector3d velocity_frame;
	long character_ground_adhesion_forces_enable_time;
};

/* ---------- prototypes */

real_vector3d const *global_physics_velocity_frame_get(void);
void physics_constants_initialize(void);
void physics_constants_dispose(void);
void physics_constants_initialize_for_new_map(void);
void physics_constants_dispose_from_old_map(void);
void physics_constants_reset(void);
void physics_constants_set_gravity_halo_relative(real halo_relative_scale);
void global_physics_velocity_frame_set(real i, real j, real k);
void disable_character_ground_adhesion_forces(real seconds);
bool character_ground_adhesion_forces_disabled(void);

#ifdef DEBUG
real global_gravity_get(void);
real global_water_density_get(void);
real global_air_density_get(void);
#endif

/* ---------- globals */

extern s_physics_constants *g_physics_constants;

/* ---------- inline code */

#ifndef DEBUG
inline real global_gravity_get(void)
{
	return g_physics_constants->gravity;
}

inline real global_water_density_get(void)
{
	return g_physics_constants->water_density;
}

inline real global_air_density_get(void)
{
	return g_physics_constants->air_density;
}
#endif

#endif // __PHYSICS_CONSTANTS_H__
