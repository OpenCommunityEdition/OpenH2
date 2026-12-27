#ifndef __SIMULATION_VIEW_H__
#define __SIMULATION_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_results.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_channel.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_session_membership.h"
#include "simulation/simulation_view_telemetry.h"

/* ---------- constants */

#define SIMULATION_VIEW_H "e:\\h2v\\main\\source\\simulation\\simulation_view.h"

enum e_simulation_view_type
{
	_simulation_view_type_none = 0,
	_simulation_view_type_synchronous_to_remote_authority,
	_simulation_view_type_synchronous_to_remote_client,
	_simulation_view_type_distributed_to_remote_authority,
	_simulation_view_type_distributed_to_remote_client,
	k_simulation_view_type_count
};

enum
{
	k_simulation_view_mask_authority = FLAG(_simulation_view_type_synchronous_to_remote_authority) | FLAG(_simulation_view_type_distributed_to_remote_authority),
	k_simulation_view_mask_client = FLAG(_simulation_view_type_synchronous_to_remote_client) | FLAG(_simulation_view_type_distributed_to_remote_client)
};

enum e_simulation_view_reason
{
	_simulation_view_reason_none = 0,
	_simulation_view_reason_channel_disconnect,
	_simulation_view_reason_out_of_sync,
	_simulation_view_reason_failed_to_join,
	_simulation_view_reason_synchronous_block,
	_simulation_view_reason_synchronous_catchup_fail,
	_simulation_view_reason_remote_ended,
	_simulation_view_reason_mode_error,
	_simulation_view_reason_player_activation_error,
	_simulation_view_reason_replication_entity_error,
	_simulation_view_reason_replication_event_error,
	_simulation_view_reason_replication_game_results_error,
	_simulation_view_reason_no_longer_authority,
	k_simulation_view_reason_count
};

enum e_simulation_view_establishment_mode
{
	_simulation_view_establishment_mode_none = 0,
	_simulation_view_establishment_mode_connected,
	_simulation_view_establishment_mode_established,
	_simulation_view_establishment_mode_ready,
	_simulation_view_establishment_mode_joining,
	_simulation_view_establishment_mode_active,
	k_simulation_view_establishment_mode_count,
	k_simulation_view_establishment_mode_bits = 3
};

/* ---------- forward declarations */

class c_network_observer;
class c_simulation_view;
class c_simulation_world;
struct player_action;
struct s_transport_secure_address;
struct simulation_update;

/* ---------- types */

struct s_simulation_view_statistics
{
	s_replication_entity_manager_view_statistics entity;
	s_replication_event_manager_view_statistics event;
};

class c_game_results_replicator
{
public:
	void initialize(c_simulation_view *view);
	void destroy();
	void update();
	bool handle_update(long update_number, s_game_results_incremental_update const *incremental_update);
	void handle_view_establishment(bool simulation_established);

	bool has_fatal_error()
	{
		return m_fatal_error;
	}

private:
	void start_sending_updates();
	void stop_sending_updates();
	void start_receiving_updates();
	void stop_receiving_updates();
	void send_game_results_update();

	c_simulation_view *m_view;
	bool m_fatal_error;
	bool m_sending_updates;
	bool m_receiving_updates;
	long m_update_number;
	s_game_results_incremental m_game_results_incremental;
	unsigned long m_update_timestamp;
};

class c_simulation_distributed_view
{
public:
	void *operator new(unsigned int size, void *address)
	{
		match_assert(SIMULATION_VIEW_H, 332, size==sizeof(c_simulation_distributed_view));
		return address;
	}

	void operator delete(void *, void *)
	{
	}

	c_simulation_distributed_view()
	{
	}

	~c_simulation_distributed_view()
	{
	}

	short identifier;
	c_replication_scheduler m_replication_scheduler;
	c_replication_entity_manager_view m_entity_view;
	c_replication_event_manager_view m_event_view;
	c_replication_control_view m_control_view;
	c_simulation_view_telemetry_provider m_telemetry_provider;
	c_game_results_replicator m_game_results_replicator;
};

class c_simulation_view
{
public:
	void *operator new(unsigned int size, void *address)
	{
		match_assert(SIMULATION_VIEW_H, 141, size==sizeof(c_simulation_view));
		return address;
	}

	void operator delete(void *, void *)
	{
	}

	c_simulation_view()
	{
	}

	~c_simulation_view()
	{
	}

	void initialize_view(long view_datum_index, long view_type, c_simulation_distributed_view *distributed_view, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name);
	void destroy_view();
	char const *get_view_description() const;
	void attach_to_world(c_simulation_world *world);
	void detach_from_world();
	void attach_observer_channel(c_network_observer *observer, long observer_channel_index, s_transport_secure_address const *remote_address);
	void detach_observer_channel();
	bool observer_channel_backlogged() const;
	void observer_channel_waiting_on_backlog(long message_type);
	bool get_bandwidth_events(long bandwidth_event_type_count, long *bandwidth_event_counters) const;
	void send_message(long message_type, long message_size, void const *message_payload) const;
#ifdef DEBUG
	void no_longer_authority();
#endif
	void go_out_of_sync();
	static char const *get_death_reason_string(long death_reason);
	static char const *get_type_string(long view_type);
	void failed_to_join();
	void update();
	void set_view_establishment(long establishment_mode, long establishment_identifier);
	bool handle_remote_establishment(long establishment_mode, long establishment_identifier);
	void notify_closed();
	bool client_join_is_finished() const;
	unsigned long get_acknowledged_player_mask() const;
	void force_unacknowledge_player(long player_index);
	bool handle_player_acknowledge(unsigned long player_valid_mask, unsigned long player_in_game_mask, s_player_identifier const *player_identifiers);
	bool handle_synchronous_update(struct simulation_update const *update);
	bool handle_synchronous_join(long next_update_number);
	bool handle_distributed_game_results(long establishment_identifier, long update_number, s_game_results_incremental_update const *incremental_update);
	bool handle_synchronous_gamestate(long gamestate_chunk_offset, long gamestate_chunk_size, void const *gamestate_chunk_data);
	bool handle_synchronous_actions(long action_number, long client_update_number, bool out_of_sync, unsigned long valid_user_mask, player_action const *user_actions);
	void dispatch_synchronous_actions(unsigned long valid_user_mask, player_action const *user_actions);
	void dispatch_synchronous_update(struct simulation_update const *update);
	long synchronous_client_get_acknowledged_update_number();
	void synchronous_client_block(bool blocked);
	bool synchronous_catchup_in_progress() const;
	long synchronous_catchup_attempt_count() const;
	bool synchronous_catchup_initiate();
	void synchronous_catchup_complete();
	long synchronous_catchup_items_to_send() const;
	bool distributed_join_initiate();
	bool distributed_join_in_progress() const;
	void distributed_join_complete();
	void distributed_join_terminate();
	c_replication_control_view *get_control_view();
	void get_statistics(s_simulation_view_statistics *statistics);

	bool exists() const
	{
		return m_view_type != _simulation_view_type_none;
	}

	long view_datum_index() const
	{
		return m_view_datum_index;
	}

	c_simulation_distributed_view *get_distributed_view()
	{
		return m_distributed_view;
	}

	c_simulation_world *get_world() const
	{
		match_assert(SIMULATION_VIEW_H, 379, exists());

		return m_world;
	}

	long get_world_view_index() const
	{
		match_assert(SIMULATION_VIEW_H, 390, exists());

		return m_world_view_index;
	}

	long view_type() const
	{
		match_assert(SIMULATION_VIEW_H, 398, exists());

		return m_view_type;
	}

	bool is_client_view() const
	{
		match_assert(SIMULATION_VIEW_H, 406, exists());

		return TEST_BIT(k_simulation_view_mask_client, m_view_type);
	}

	bool is_distributed() const
	{
		match_assert(SIMULATION_VIEW_H, 414, exists());

		return m_view_type == _simulation_view_type_distributed_to_remote_authority || m_view_type == _simulation_view_type_distributed_to_remote_client;
	}

	long get_channel() const
	{
		match_assert(SIMULATION_VIEW_H, 439, exists());

		return m_channel_index;
	}

	unsigned long get_connection_identifier() const
	{
		match_assert(SIMULATION_VIEW_H, 447, exists());

		return m_channel_connection_identifier;
	}

	long get_observer_channel() const
	{
		match_assert(SIMULATION_VIEW_H, 455, exists());

		return m_observer_channel_index;
	}

	long get_view_establishment_mode() const
	{
		match_assert(SIMULATION_VIEW_H, 463, exists());
		match_assert(SIMULATION_VIEW_H, 464, m_view_establishment_mode>=0 && m_view_establishment_mode<k_simulation_view_establishment_mode_count);

		return m_view_establishment_mode;
	}

	long get_view_establishment_identifier() const
	{
		match_assert(SIMULATION_VIEW_H, 473, exists());
		match_assert(SIMULATION_VIEW_H, 474, m_view_establishment_identifier==NONE || m_view_establishment_identifier>=0);

		return m_view_establishment_identifier;
	}

	long get_remote_establishment_mode() const
	{
		match_assert(SIMULATION_VIEW_H, 483, exists());
		match_assert(SIMULATION_VIEW_H, 484, m_remote_establishment_mode>=0 && m_remote_establishment_mode<k_simulation_view_establishment_mode_count);

		return m_remote_establishment_mode;
	}

	long get_remote_establishment_identifier() const
	{
		match_assert(SIMULATION_VIEW_H, 493, exists());
		match_assert(SIMULATION_VIEW_H, 494, m_remote_establishment_identifier==NONE || m_remote_establishment_identifier>=0);

		return m_remote_establishment_identifier;
	}

	bool is_dead(long *death_reason) const
	{
		match_assert(SIMULATION_VIEW_H, 503, exists());
		match_assert(SIMULATION_VIEW_H, 504, m_view_death_reason>=0 && m_view_death_reason<k_simulation_view_reason_count);

		if (death_reason)
		{
			*death_reason = m_view_death_reason;
		}

		return m_view_death_reason != _simulation_view_reason_none;
	}

	bool ready_to_establish() const
	{
		match_assert(SIMULATION_VIEW_H, 515, exists());

		return m_view_establishment_mode == _simulation_view_establishment_mode_connected && m_remote_establishment_mode == _simulation_view_establishment_mode_connected;
	}

	bool client_in_game() const
	{
		bool in_game = true;

		match_assert(SIMULATION_VIEW_H, 525, exists());
		match_assert(SIMULATION_VIEW_H, 526, is_client_view());

		if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
		{
			in_game = m_view_establishment_mode >= _simulation_view_establishment_mode_active;
		}
		else if (m_view_type == _simulation_view_type_distributed_to_remote_client)
		{
			in_game = m_view_establishment_mode >= _simulation_view_establishment_mode_ready;
		}
		else
		{
			match_unreachable(SIMULATION_VIEW_H, 542);
		}

		return in_game;
	}

	bool established() const
	{
		bool established = false;

		match_assert(SIMULATION_VIEW_H, 555, exists());

		if (m_channel_index != NONE)
		{
			established = m_channel_interface.established();
		}

		return established;
	}

	bool active() const
	{
		match_assert(SIMULATION_VIEW_H, 568, exists());

		return m_simulation_active;
	}

	void get_machine_identifier(s_machine_identifier *identifier) const
	{
		match_assert(SIMULATION_VIEW_H, 576, identifier);
		match_assert(SIMULATION_VIEW_H, 577, exists());

		*identifier = m_remote_machine_identifier;
	}

	long get_machine_index() const
	{
		match_assert(SIMULATION_VIEW_H, 587, exists());
		match_assert(SIMULATION_VIEW_H, 588, m_remote_machine_index!=NONE);

		return m_remote_machine_index;
	}

	void set_machine_index(long new_machine_index)
	{
		match_assert(SIMULATION_VIEW_H, 596, exists());
		match_assert(SIMULATION_VIEW_H, 597, new_machine_index>=0 && new_machine_index<k_network_maximum_machines_per_session);

		m_remote_machine_index = new_machine_index;
	}

	void set_machine_name(char const *machine_name)
	{
		match_assert(SIMULATION_VIEW_H, 619, exists());

		csstrnzcpy(m_remote_machine_name, machine_name, sizeof(m_remote_machine_name));
	}

private:
	void update_view_activation_state();
	void kill_view(long death_reason);
	void synchronous_catchup_terminate();
	void synchronous_catchup_send_data();
	bool synchronous_catchup_submit_gamestate(long gamestate_size, void *temporary_buffer, long temporary_buffer_size, void *scratch_buffer, long scratch_buffer_size);
	bool synchronous_catchup_submit_simulation_update(struct simulation_update const *update);
	void synchronous_catchup_buffer_deallocated(void *buffer);
	static void synchronous_catchup_buffer_deallocated_callback(void *buffer, void *user_data);

	short identifier;
	short m_view_type;
	long m_view_datum_index;
	c_simulation_distributed_view *m_distributed_view;
	c_simulation_world *m_world;
	long m_world_view_index;
	s_machine_identifier m_remote_machine_identifier;
	long m_remote_machine_index;
	char m_remote_machine_name[16];
	mutable char m_view_description[32];
	c_network_observer *m_observer;
	long m_observer_channel_index;
	long m_view_death_reason;
	long m_view_establishment_mode;
	long m_view_establishment_identifier;
	long m_remote_establishment_mode;
	long m_remote_establishment_identifier;
	long m_channel_index;
	unsigned long m_channel_connection_identifier;
	c_network_channel_simulation_interface m_channel_interface;
	bool m_simulation_active;
	unsigned long m_simulation_player_acknowledged_mask;
	long m_synchronous_received_action_number;
	long m_synchronous_acknowledged_update_number;
	bool m_synchronous_client_blocked;
	unsigned long m_synchronous_client_block_start_time;
	long m_synchronous_catchup_attempt_count;
	void *m_synchronous_catchup_buffer;
	long m_synchronous_catchup_buffer_size;
	c_ring_stream m_synchronous_catchup_stream;
	long m_synchronous_catchup_stream_items;
	long m_synchronous_next_action_number;
};

#endif // __SIMULATION_VIEW_H__
