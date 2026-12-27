#ifndef __SIMULATION_WATCHER_H__
#define __SIMULATION_WATCHER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "simulation/simulation_players.h"

/* ---------- forward declarations */

class c_network_session;
class c_simulation_world;
struct s_network_session_peer;
struct s_network_session_player;
struct simulation_machine_update;
struct simulation_player_update;

/* ---------- types */

class c_simulation_watcher :
	public c_network_channel_owner
{
public:
	c_simulation_watcher()
	{
		m_world = NULL;
		m_session = NULL;
		m_observer = NULL;
	}

	~c_simulation_watcher()
	{
	}

	c_network_observer *get_observer() const
	{
		return m_observer;
	}

	void initialize_watcher(c_simulation_world *world);
	void destroy_watcher();
	void reset_tracking_arrays();
	void setup_connection();
	bool maintain_connection();
	void handle_new_gamestate(unsigned long game_state_proc_flags);
	void handle_player_creation();
	void handle_player_leave_game(long player_index);
	bool need_to_generate_updates() const;
	void generate_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update);
	void generate_player_updates(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates);
	bool get_pending_acknowledgement(bool force_acknowledgement, unsigned long *machine_valid_mask, s_machine_identifier *machine_identifiers, unsigned long *player_valid_mask, unsigned long *player_in_game_mask, s_player_identifier *player_identifiers);
	char const *get_acknowledgement_status(long buffer_length, char *buffer) const;
	long get_machine_index_by_identifier(s_machine_identifier const *remote_machine_identifier) const;
	unsigned long get_player_in_game_mask() const;
	unsigned long get_machine_valid_mask() const;
	bool boot_machine(s_machine_identifier const *machine_identifier, bool notify) const;
	void boot_machines(unsigned long machine_mask, bool notify) const; // the name is a guess
	bool in_online_networked_session() const;
	bool get_player_is_in_game(long player_index, s_player_identifier const *player_identifier) const;
	bool get_machine_is_host(s_machine_identifier const *machine_identifier) const;
	bool get_machine_connectivity(s_machine_identifier const *machine_identifier) const;
	void describe_status(char *buffer, long buffer_length) const;
	e_simulation_status describe_status_simple() const;

	virtual bool desire_channel_heartbeat(long observer_channel_index) const;
	virtual bool channel_is_load_bearing(long observer_channel_index) const;
	virtual bool attempt_channel_reconnection(long observer_channel_index, bool preexisting_connection) const;
	virtual void notify_channel_connection(long observer_channel_index, unsigned long connection_identifier, bool connected);
	virtual void notify_channel_died(long observer_channel_index);
	virtual long get_peer_index(long observer_channel_index);

private:
	simulation_player_update *player_update_allocate(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates) const;
	bool player_update_must_leave_game(long player_index, s_player_collection_player const *player, long network_machine_count, s_machine_identifier const *network_machine_identifiers, unsigned long valid_network_player_mask, s_network_session_player const *network_players) const;
	void player_update_find_swap_location(s_player_collection const *players, long add_player_index, s_player_identifier const *add_player_identifier, long *swap_player_index, bool *remove_existing_player) const;
	bool update_machines(s_transport_secure_address const *session_host_address, long session_local_update_number, long session_update_number, long session_peer_index, long session_peer_count, s_network_session_peer const *session_peers);
	void apply_machines_to_players();
	bool maintain_simulation_authority(c_network_session *session, long local_peer_index, long peer_count, s_network_session_peer const *peers);
	bool maintain_simulation_client(long session_host_peer_index);
	bool setup_view(long machine_index, s_network_session_peer const *session_peer, long observer_channel_index);

	c_simulation_world *m_world;
	c_network_observer *m_observer;
	c_network_session *m_session;
	long m_machine_last_local_membership_update_number;
	long m_machine_last_membership_update_number;
	long m_player_last_local_membership_update_number;
	unsigned long m_machine_valid_mask;
	long m_local_machine_index;
	s_machine_identifier m_machine_identifiers[k_maximum_machines];
	bool m_machine_update_pending;
	s_player_collection m_player_collection;
	unsigned long m_player_collection_machine_valid_mask;
	s_machine_identifier m_player_collection_machine_identifiers[k_maximum_machines];
	bool m_changes_pending_acknowledgement;
};

#endif // __SIMULATION_WATCHER_H__
