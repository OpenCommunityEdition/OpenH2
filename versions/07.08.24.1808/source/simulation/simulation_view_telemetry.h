#ifndef __SIMULATION_VIEW_TELEMETRY_H__
#define __SIMULATION_VIEW_TELEMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "math/real_math.h"
#include "networking/replication/replication_scheduler.h"

/* ---------- constants */

#define SIMULATION_VIEW_TELEMETRY_H "e:\\h2v\\main\\source\\simulation\\simulation_view_telemetry.h"

/* ---------- forward declarations */

class c_simulation_view;
class c_simulation_view_telemetry_provider;

/* ---------- types */

struct s_simulation_view_player_telemetry_data
{
	long absolute_player_index;
	long controlled_entity_index;
	real_point3d position;
	real_vector3d desired_aiming_vector;
	char desired_zoom_level;
};

struct s_simulation_view_telemetry_data
{
	c_simulation_view_telemetry_provider const *provider;
	bool joining;
	unsigned long player_acknowledged_mask;
	long number_of_players;
	s_simulation_view_player_telemetry_data players[k_number_of_users];
};

class c_simulation_view_telemetry_provider :
	public c_replication_telemetry_provider
{
public:
	c_simulation_view_telemetry_provider() throw()
	{
	}

	void initialize(c_simulation_view *view)
	{
		match_assert(SIMULATION_VIEW_TELEMETRY_H, 68, view);
		m_view = view;
	}

	bool entity_is_active(long entity_index) const;
	bool entity_is_marked_for_deletion(long entity_index) const;

private:
	virtual void const *get_telemetry_for_for_view();
	virtual void calculate_control_relevance(long control_index, void const *telemetry_data, real *relevance, long *transmission_period);

	c_simulation_view *m_view;
	s_simulation_view_telemetry_data m_telemetry_data;
};

#endif // __SIMULATION_VIEW_TELEMETRY_H__
