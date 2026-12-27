#ifndef __SIMULATION_PLAYERS_H__
#define __SIMULATION_PLAYERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"

/* ---------- constants */

enum e_simulation_player_type
{
	_simulation_player_type_local_authoritative = 0,
	_simulation_player_type_local_predicted,
	_simulation_player_type_local_zombie,
	_simulation_player_type_remote_synchronous,
	_simulation_player_type_remote_predicted,
	_simulation_player_type_remote_replicated,
	k_simulation_player_type_count
};

/* ---------- forward declarations */

class c_simulation_world;
struct s_player_motion;
struct s_player_prediction;
struct simulation_player_update;

/* ---------- types */

struct s_player_collection_player
{
	s_player_identifier identifier;
	bool left_game;
	long left_game_time;
	s_machine_identifier machine_identifier;
	long user_index;
	e_controller_index controller_index;
	s_player_configuration configuration_data;
};

struct s_player_collection
{
	unsigned long player_valid_mask;
	s_player_collection_player players[k_maximum_players];
};

class c_simulation_player
{
public:
	c_simulation_player()
	{
		m_player_index = NONE;
		m_player_datum_index = NONE;
		m_player_type = NONE;
		csmemset(&m_player_identifier, 0, sizeof(m_player_identifier));
		m_world = NULL;
		m_active = false;
		m_pending_deletion = false;
	}

	void initialize(c_simulation_world *world, long player_index, long player_datum_index, long player_type, s_player_identifier const *player_identifier, s_machine_identifier const *player_machine_identifier);
	void destroy();
	void set_active(bool active);
	void set_pending_deletion(bool pending_deletion);
	void handle_local_input(player_action const *action);
	void handle_remote_synchronous_input(player_action const *action);
	bool generate_action(player_action *action);
	bool generate_prediction(s_player_prediction *prediction);
	bool build_motion_data(player_action const *action, bool sending_to_authority, s_player_motion *motion) const;

	bool exists() const
	{
		return m_player_index != NONE;
	}

	bool is_local() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 213, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 214, m_player_type>=0 && m_player_type<k_simulation_player_type_count);

		return m_player_type == _simulation_player_type_local_authoritative ||
			m_player_type == _simulation_player_type_local_predicted ||
			m_player_type == _simulation_player_type_local_zombie;
	}

	bool is_predictive() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 225, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 226, m_player_type>=0 && m_player_type<k_simulation_player_type_count);

		return m_player_type == _simulation_player_type_remote_predicted;
	}

	bool active() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 235, exists());

		return m_active;
	}

	bool pending_deletion() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 243, exists());

		return m_pending_deletion;
	}

	long get_control_index() const
	{
		return m_player_index;
	}

	long get_player_index() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 259, exists());

		return m_player_datum_index;
	}

	void get_identifier(s_player_identifier *player_identifier) const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 267, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 268, player_identifier);

		*player_identifier = m_player_identifier;
	}

	void get_machine_identifier(s_machine_identifier *player_machine_identifier) const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 278, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_players.h", 279, player_machine_identifier);

		*player_machine_identifier = m_player_machine_identifier;
	}

private:
	long m_player_index;
	long m_player_datum_index;
	long m_player_type;
	s_player_identifier m_player_identifier;
	s_machine_identifier m_player_machine_identifier;
	c_simulation_world *m_world;
	bool m_pending_deletion;
	bool m_active;
	long m_current_action_time;
	player_action m_current_action;
};

/* ---------- prototypes */

bool simulation_players_apply_update(simulation_player_update const *player_update);
void simulation_player_collection_clear(s_player_collection *collection);
void simulation_player_collection_build(s_player_collection *collection);
void simulation_player_collection_verify(s_player_collection const *collection);
unsigned long simulation_player_collection_get_in_game_mask(s_player_collection const *collection);
void simulation_player_update_generate_left_game(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier);
void simulation_player_update_generate_swap(simulation_player_update *player_update, s_player_collection *players, long player_index, long swap_player_index);
void simulation_player_update_generate_remove(simulation_player_update *player_update, s_player_collection *players, long player_index);
void simulation_player_update_generate_add(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier, s_machine_identifier const *machine_identifier, long machine_user_index, e_controller_index machine_controller_index, s_player_configuration const *plyr_data);
void simulation_player_update_generate_configuration(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier, s_player_configuration const *local_player_data);

#endif // __SIMULATION_PLAYERS_H__
