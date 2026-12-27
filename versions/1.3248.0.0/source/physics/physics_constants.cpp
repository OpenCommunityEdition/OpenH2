#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "math/real_math.h"
#include "physics/physics_constants.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\physics_constants.cpp"

/* ---------- prototypes */

void physics_constants_reset(void);
void physics_constants_set_gravity_absolute(real meters_per_second_squared);
real global_standard_gravity_get(void);
s_physics_constants const *global_physics_constants_get(void);

/* ---------- globals */

s_physics_constants *g_physics_constants;

static real const k_standard_water_density = 1.0f;
static real const k_standard_air_density = 0.0011f;
static real const k_standard_gravity = 4.1712594f;
static real const k_physics_character_ground_adhesion_force_maximum_disable_time = 5.0f;

/* ---------- public code */

void physics_constants_initialize(void)
{
	match_assert(THIS_FILE, 33, g_physics_constants==NULL);

	g_physics_constants = (s_physics_constants *)game_state_malloc("physics constants", NULL, sizeof(s_physics_constants));
	match_malloc_assert(THIS_FILE, 35, g_physics_constants!=NULL);

	physics_constants_reset();
}

void physics_constants_dispose(void)
{
	match_assert(THIS_FILE, 45, g_physics_constants!=NULL);

	g_physics_constants = NULL;
}

void global_physics_velocity_frame_set(real i, real j, real k)
{
	match_assert(THIS_FILE, 118, g_physics_constants!=NULL);

	set_real_vector3d(&g_physics_constants->velocity_frame, i, j, k);
}

real_vector3d const *global_physics_velocity_frame_get(void)
{
	match_assert(THIS_FILE, 128, g_physics_constants!=NULL);

	return &g_physics_constants->velocity_frame;
}

void disable_character_ground_adhesion_forces(real seconds)
{
	real disabled_time = PIN(seconds, 0.0f, k_physics_character_ground_adhesion_force_maximum_disable_time);

	if (disabled_time != seconds)
	{
		error(_error_category_design, _error_silent, "time (%.3f) for disabling ground adhesion forces out of maximum range 0.0 to %f",
			seconds, k_physics_character_ground_adhesion_force_maximum_disable_time);
	}

	match_assert(THIS_FILE, 143, g_physics_constants!=NULL);

	g_physics_constants->character_ground_adhesion_forces_enable_time = game_time_get() + game_seconds_to_ticks_round(disabled_time);
}

bool character_ground_adhesion_forces_disabled(void)
{
	match_assert(THIS_FILE, 153, g_physics_constants!=NULL);
	match_assert(THIS_FILE, 154, g_physics_constants->character_ground_adhesion_forces_enable_time-game_time_get()<game_seconds_to_ticks_round(k_physics_character_ground_adhesion_force_maximum_disable_time)+1);

	return g_physics_constants->character_ground_adhesion_forces_enable_time - game_time_get() > 0;
}

s_physics_constants const *global_physics_constants_get(void)
{
	match_assert(THIS_FILE, 189, g_physics_constants);

	return g_physics_constants;
}

#ifdef DEBUG
real global_gravity_get(void)
{
	match_assert(THIS_FILE, 197, g_physics_constants);

	return g_physics_constants->gravity;
}

real global_water_density_get(void)
{
	match_assert(THIS_FILE, 205, g_physics_constants);

	return g_physics_constants->water_density;
}

real global_air_density_get(void)
{
	match_assert(THIS_FILE, 213, g_physics_constants);

	return g_physics_constants->air_density;
}
#endif

void physics_constants_set_gravity_halo_relative(real halo_relative_scale)
{
	match_assert(THIS_FILE, 100, g_physics_constants!=NULL);

	g_physics_constants->gravity = k_standard_gravity * halo_relative_scale;
}


// The jetpack update passes object_get_location's result. MCC currently uses
// the same gravity for every location.
struct location;
real global_gravity_get(location const *position)
{
	return g_physics_constants->gravity;
}

void physics_constants_reset(void)
{
	match_assert(THIS_FILE, 69, g_physics_constants!=NULL);

	real gravity = k_standard_gravity;
	if (current_game_engine())
	{
		current_game_engine()->unknown130(&gravity);
	}
	g_physics_constants->gravity = gravity;
	g_physics_constants->water_density = k_standard_water_density;
	g_physics_constants->air_density = k_standard_air_density;
	g_physics_constants->character_ground_adhesion_forces_enable_time = 0;
	g_physics_constants->velocity_frame = *global_zero_vector3d;
}

void physics_constants_initialize_for_new_map(void)
{
	physics_constants_reset();
}

void physics_constants_dispose_from_old_map(void)
{
}
