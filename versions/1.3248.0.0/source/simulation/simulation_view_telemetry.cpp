#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_view_telemetry.cpp"

/* ---------- public code */

void c_simulation_view_telemetry_provider::calculate_control_relevance(long control_index, void const *telemetry_data, real *relevance, long *transmission_period)
{
	match_assert(THIS_FILE, 102, m_view);
	match_assert(THIS_FILE, 103, m_view->is_distributed());
	match_assert(THIS_FILE, 104, relevance);
	match_assert(THIS_FILE, 105, transmission_period);

	*relevance = 0.0f;
	*transmission_period = 0;

	c_simulation_world *world = m_view->get_world();
	long unit_index = world->control_stream_get_unit_index(control_index);
	if (unit_index != NONE)
	{
		simulation_game_calculate_control_relevance(unit_index, (s_simulation_view_telemetry_data const *)telemetry_data, relevance, transmission_period);
	}
}

bool c_simulation_view_telemetry_provider::entity_is_active(long entity_index) const
{
	c_simulation_distributed_view *distributed_view = m_view->get_distributed_view();
	return distributed_view->m_entity_view.entity_is_active(entity_index);
}

bool c_simulation_view_telemetry_provider::entity_is_marked_for_deletion(long entity_index) const
{
	c_simulation_distributed_view *distributed_view = m_view->get_distributed_view();
	return distributed_view->m_entity_view.entity_is_marked_for_deletion(entity_index);
}
