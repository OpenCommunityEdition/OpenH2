#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "networking/network_configuration.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_encoding.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_world.h"
#include "units/unit_control.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_actors.cpp"

/* ---------- public code */

void c_simulation_actor::destroy()
{
	match_assert(THIS_FILE, 60, exists());

	m_simulation_actor_index = NONE;
	m_unit_index = NONE;
	m_world = NULL;
}

bool c_simulation_actor::generate_control(
	long *control_unit_index,
	unit_control_data *control)
{
	bool control_valid = false;

	match_assert(THIS_FILE, 92, control_unit_index);
	match_assert(THIS_FILE, 93, control);
	match_assert(THIS_FILE, 94, exists());
	match_assert(THIS_FILE, 95, m_world);

	c_simulation_view *view = m_world->get_authority_view();
	if (view != NULL)
	{
		c_replication_control_view *control_view = view->get_control_view();
		if (control_view != NULL)
		{
			s_player_motion actor_motion;
			long control_index = get_control_index();
			if (control_view->retrieve_motion(control_index, &actor_motion))
			{
				unit_control_data actor_control;
				simulation_game_reconstruct_simulated_control(&actor_motion, &actor_control);
				unit_control_verify(&actor_control);
				m_current_control = actor_control;
				m_current_control_time = game_time_get();
			}
		}
	}

	if (m_current_control_time != NONE &&
		game_ticks_to_seconds((real)(game_time_get() - m_current_control_time)) < g_network_configuration.simulation.shared.action_persist_time)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(m_unit_index, _object_mask_unit);
		match_assert(THIS_FILE, 137, unit->unit.simulation_actor_index==m_simulation_actor_index);

		unit_control_verify(&m_current_control);
		*control_unit_index = m_unit_index;
		*control = m_current_control;
		control_valid = true;
	}

	return control_valid;
}

void c_simulation_actor::initialize(
	c_simulation_world *world,
	long simulation_actor_index,
	long unit_index)
{
	match_assert(THIS_FILE, 31, world);
	match_assert(THIS_FILE, 32, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);
	match_assert(THIS_FILE, 33, unit_index!=NONE);
	match_assert(THIS_FILE, 34, !exists());

	m_simulation_actor_index = simulation_actor_index;
	m_unit_index = unit_index;
	m_world = world;

	if (m_world->is_authority())
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		match_assert(THIS_FILE, 46, unit->unit.actor_index!=NONE);
	}

	m_current_control_time = NONE;
	unit_control_clear(&m_current_control);
}

void c_simulation_actor::handle_authority_control(unit_control_data const *control)
{
	match_assert(THIS_FILE, 73, exists());
	match_assert(THIS_FILE, 74, control);
	match_assert(THIS_FILE, 75, m_world);
	match_assert(THIS_FILE, 76, m_world->is_authority());

	m_current_control_time = game_time_get();
	m_current_control = *control;
}

bool c_simulation_actor::build_motion_data(
	unit_control_data const *control,
	s_player_motion *motion) const
{
	match_assert(THIS_FILE, 155, control);
	match_assert(THIS_FILE, 156, motion);
	unit_control_verify(control);
	match_assert(THIS_FILE, 159, exists());
	match_assert(THIS_FILE, 160, m_world);
	match_assert(THIS_FILE, 161, m_world->is_authority());
	match_assert(THIS_FILE, 162, m_unit_index!=NONE);

	simulation_game_build_motion_data_from_control(control, m_unit_index, motion);
	match_assert(THIS_FILE, 166, player_motion_valid(motion));

	return true;
}
