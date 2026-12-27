#ifndef __LIFE_CYCLE_HANDLER_START_GAME_H__
#define __LIFE_CYCLE_HANDLER_START_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"

/* ---------- forward declarations */

class c_network_matchmaking_composition;
struct game_player_options;
struct s_game_variant;
struct s_machine_identifier;
struct s_network_session_player;

/* ---------- types */

class c_life_cycle_state_handler_start_game : public c_life_cycle_state_handler
{
	friend class c_life_cycle_state_handler_start_match;

public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);

	virtual char const *get_state_string()
	{
		return "start-game";
	}

private:
	void set_unique_game_parameters(c_network_session *session);
	static bool check_host(
		c_network_session *session,
		bool *require_random_delegation,
		bool *attempted_delegation,
		bool *host_migration_failed,
		bool check_team_connectivity,
		bool check_host_ban);
	static bool setup_initial_participants(c_network_session *session);
	static void build_player_options(
		s_network_session_player const *player,
		dword machine_valid_mask,
		s_machine_identifier const *machine_identifiers,
		s_game_variant const *game_variant,
		e_network_game_hopper hopper,
		c_network_matchmaking_composition const *matchmaking_composition,
		long player_index,
		game_player_options *player_options);

	bool m_attempted_delegation;
	bool m_require_random_delegation;
	bool m_host_migration_failed;
};

#endif // __LIFE_CYCLE_HANDLER_START_GAME_H__
