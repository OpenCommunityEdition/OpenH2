#ifndef __SIMULATION_ACTORS_H__
#define __SIMULATION_ACTORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "units/unit_control.h"

/* ---------- constants */

enum
{
	k_network_maximum_actors_per_simulation = 16
};

/* ---------- forward declarations */

class c_simulation_world;
struct s_player_motion;

/* ---------- types */

class c_simulation_actor
{
public:
	c_simulation_actor()
	{
		m_simulation_actor_index = NONE;
		m_unit_index = NONE;
		m_world = NULL;
		m_exists = false;
	}

	~c_simulation_actor()
	{
	}

	void initialize(c_simulation_world *world, long simulation_actor_index, long unit_index);
	void destroy();
	void handle_authority_control(unit_control_data const *control);
	bool generate_control(long *control_unit_index, unit_control_data *control);
	bool build_motion_data(unit_control_data const *control, s_player_motion *motion) const;

	bool exists() const
	{
		return m_simulation_actor_index != NONE;
	}

	long get_control_index() const
	{
		match_assert("..\\..\\source\\simulation\\simulation_actors.h", 107, exists());

		return m_simulation_actor_index + k_maximum_players;
	}

	long get_unit_index() const
	{
		match_assert("..\\..\\source\\simulation\\simulation_actors.h", 115, exists());

		return m_unit_index;
	}

private:
	long m_simulation_actor_index;
	long m_unit_index;
	c_simulation_world *m_world;
	bool m_exists;
	long m_current_control_time;
	unit_control_data m_current_control;
};

#endif // __SIMULATION_ACTORS_H__
