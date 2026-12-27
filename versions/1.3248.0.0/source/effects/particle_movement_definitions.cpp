#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_location.h"
#include "effects/particle_movement_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/wind.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_movement_definitions.cpp"

enum
{
	k_states_shared_by_particles = c_particle_state::k_all_states & ~c_particle_state::k_particle_states,

	/* Updates that a particle skips after a collision test that found nothing in its way. */
	k_collision_countdown_reset = 5
};

/* A collision test looks this many updates ahead, so that the skipped ones are safe. */
static real const k_collision_test_updates = 6.0f;
static real const k_collision_test_fraction_per_update = 1.0f / k_collision_test_updates;

/* ---------- code */

void c_particle_movement_definition::update_particles(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const
{
	for (long controller_index = 0; controller_index < m_controllers.count; controller_index++)
	{
		c_particle_controller const *controller = get_controller_by_index(controller_index);

		controller->update_particles(system, location, particle_list_head, delta_time, m_flags);
	}
}

c_particle_controller const *c_particle_movement_definition::get_controller_by_index(long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_controllers, index, c_particle_controller const);
}
