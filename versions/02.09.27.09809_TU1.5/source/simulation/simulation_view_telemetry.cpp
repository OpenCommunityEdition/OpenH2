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

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_view_telemetry.cpp"

/* ---------- public code */

void const *c_simulation_view_telemetry_provider::get_telemetry_for_for_view()
{
	match_assert(THIS_FILE, 25, m_view);

	s_machine_identifier machine_identifier;
	m_view->get_machine_identifier(&machine_identifier);
	c_simulation_world *world = m_view->get_world();
	match_assert(THIS_FILE, 29, world);

	m_telemetry_data.provider = this;
	m_telemetry_data.number_of_players = 0;

	if (m_view->is_client_view())
	{
		m_telemetry_data.joining = !m_view->active();
		m_telemetry_data.player_acknowledged_mask = m_view->get_acknowledged_player_mask();

		if (game_in_progress())
		{
			for (long user_index = 0; user_index < k_number_of_users; user_index++)
			{
				c_simulation_player *simulation_player = world->find_player_by_machine(&machine_identifier, user_index);
				if (simulation_player)
				{
					long player_index = simulation_player->get_player_index();
					player_datum *player = player_get(player_index);
					long unit_index = NONE;

					unit_index = player->unit_index;
					if (unit_index == NONE)
					{
						unit_index = player->dead_unit_index;
					}

					if (unit_index != NONE)
					{
						unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

						match_assert(THIS_FILE, 64, m_telemetry_data.number_of_players<k_number_of_users);
						m_telemetry_data.players[m_telemetry_data.number_of_players].controlled_entity_index = unit->object.simulation_entity_index;
						m_telemetry_data.players[m_telemetry_data.number_of_players].position = unit->object.relative_position;
						m_telemetry_data.players[m_telemetry_data.number_of_players].desired_aiming_vector = unit->unit.desired_aiming_vector;
						m_telemetry_data.players[m_telemetry_data.number_of_players].desired_zoom_level = unit->unit.desired_zoom_level;
						m_telemetry_data.players[m_telemetry_data.number_of_players++].absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
					}
				}
			}
		}
	}
	else
	{
		m_telemetry_data.joining = false;
		m_telemetry_data.player_acknowledged_mask = UNSIGNED_LONG_MAX;
	}

	return &m_telemetry_data;
}

void c_simulation_view_telemetry_provider::calculate_control_relevance(long control_index, void const *telemetry_data, real *relevance, long *transmission_period)
{
	match_assert(THIS_FILE, 95, m_view);
	match_assert(THIS_FILE, 96, m_view->is_distributed());
	match_assert(THIS_FILE, 97, relevance);
	match_assert(THIS_FILE, 98, transmission_period);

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
