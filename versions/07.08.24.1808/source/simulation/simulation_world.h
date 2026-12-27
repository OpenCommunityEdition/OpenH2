#ifndef __SIMULATION_WORLD_H__
#define __SIMULATION_WORLD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_event_manager.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_players.h"

/* ---------- constants */

enum
{
	k_simulation_world_maximum_views = 16
};

enum e_simulation_world_type
{
	_simulation_world_type_none = 0,
	_simulation_world_type_local,
	_simulation_world_type_synchronous_authority,
	_simulation_world_type_synchronous_client,
	_simulation_world_type_distributed_authority,
	_simulation_world_type_distributed_client,
	k_simulation_world_type_count
};

enum e_simulation_world_state
{
	_simulation_world_state_none = 0,
	_simulation_world_state_dead,
	_simulation_world_state_disconnected,
	_simulation_world_state_joining,
	_simulation_world_state_active,
	_simulation_world_state_handoff,
	_simulation_world_state_leaving,
	k_simulation_world_state_count
};

/* ---------- forward declarations */

class c_simulation_type_collection;
class c_simulation_view;
class c_simulation_watcher;
struct s_simulation_queued_update;
struct simulation_update;

/* ---------- types */

struct s_simulation_world_view_iterator
{
	unsigned long view_type_mask;
	long next_world_view_index;
};

class c_simulation_distributed_world
{
public:
	void *operator new(unsigned int size, void *address)
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 388, size==sizeof(c_simulation_distributed_world));

		return address;
	}

	void operator delete(void *, void *)
	{
	}

	c_replication_entity_manager m_entity_manager;
	c_replication_event_manager m_event_manager;
	c_simulation_entity_database m_entity_database;
	c_simulation_event_handler m_event_handler;
};

class c_simulation_world
{
public:
	c_simulation_world()
	{
		m_world_type = _simulation_world_type_none;
	}

	bool exists() const
	{
		return m_world_type != _simulation_world_type_none;
	}

	bool is_local() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 432, exists());

		bool is_local = m_world_type == _simulation_world_type_local;

		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 440, !is_local || m_view_count==0);

		return is_local;
	}

	bool is_authority() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 449, exists());

		return m_world_type != _simulation_world_type_synchronous_client && m_world_type != _simulation_world_type_distributed_client;
	}

	bool is_playback() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 457, exists());

		return false;
	}

	bool is_connected() const
	{
		bool connected = false;

		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 471, exists());

		switch (m_world_state)
		{
		case _simulation_world_state_active:
		case _simulation_world_state_handoff:
		case _simulation_world_state_leaving:
			connected = true;
			break;
		}

		return connected;
	}

	bool is_joining() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 488, exists());

		return m_world_state == _simulation_world_state_joining;
	}

	bool is_active() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 496, exists());

		return m_world_state == _simulation_world_state_active;
	}

	bool is_dead() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 504, exists());

		return m_world_state == _simulation_world_state_dead;
	}

	bool runs_simulation() const
	{
		bool runs_simulation = true;

		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 515, exists());

		switch (m_world_type)
		{
		case _simulation_world_type_synchronous_client:
			runs_simulation = false;
			break;
		}

		return runs_simulation;
	}

	bool is_out_of_sync() const
	{
		bool out_of_sync = false;

		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 535, exists());

		if (!is_authority())
		{
			out_of_sync = m_out_of_sync;
		}

		return out_of_sync;
	}

	long get_world_type() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 548, exists());

		return m_world_type;
	}

	bool is_distributed() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 556, exists());

		return m_world_type == _simulation_world_type_distributed_authority || m_world_type == _simulation_world_type_distributed_client;
	}

	long get_next_update_number() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 565, exists());

		return m_next_update_number;
	}

	long get_time() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 573, exists());

		return game_time_get();
	}

	long get_state() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 581, exists());

		return m_world_state;
	}

	bool attached_to_map() const
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 589, exists());

		return m_attached_to_map;
	}

	bool time_running()
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 597, exists());

		return m_time_running;
	}

	c_replication_entity_manager *get_entity_manager()
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 604, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 605, is_distributed());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 606, m_distributed_world);

		return &m_distributed_world->m_entity_manager;
	}

	c_replication_event_manager *get_event_manager()
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 613, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 614, is_distributed());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 615, m_distributed_world);

		return &m_distributed_world->m_event_manager;
	}

	c_simulation_entity_database *get_entity_database()
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 622, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 623, is_distributed());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 624, m_distributed_world);

		return &m_distributed_world->m_entity_database;
	}

	c_simulation_event_handler *get_event_handler()
	{
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 631, exists());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 632, is_distributed());
		match_assert("e:\\h2v\\main\\source\\simulation\\simulation_world.h", 633, m_distributed_world);

		return &m_distributed_world->m_event_handler;
	}

	void initialize_world(c_simulation_type_collection *type_collection, c_simulation_watcher *watcher, c_simulation_distributed_world *distributed_world);
	void reset_world();
	void destroy_world();
	void update();
	void process_input(unsigned long user_action_mask, player_action const *user_actions);
	void process_actor_control(long simulation_actor_index, unit_control_data const *actor_control);
	void build_player_actions(struct simulation_update *update);
	void build_update(struct simulation_update *update);
	void process_pending_updates();
	void distribute_update(struct simulation_update const *update);
	void advance_update(struct simulation_update const *update);
	void go_out_of_sync();
	void notify_gamestate_flush();
	void attach_to_map();
	void detach_from_map();
	void time_start(long next_update_number);
	void time_stop();
	long time_get_available(bool *match_remote_time);
	void time_set_immediate_update(bool immediate_update);
	void get_machine_identifier(s_machine_identifier *identifier) const;
	void set_machine_identifier(s_machine_identifier const *identifier);
	long get_machine_index() const;
	void set_machine_index(long machine_index);
	long attach_view(c_simulation_view *view);
	void detach_view(c_simulation_view *view, long view_index);
	void remove_all_views();
	long get_view_count() const;
	void iterator_begin(s_simulation_world_view_iterator *iterator, unsigned long view_type_mask) const;
	bool iterator_next(s_simulation_world_view_iterator *iterator, c_simulation_view **view) const;
	void create_player(long player_index);
	void delete_player(long player_index);
	void mark_player_pending_deletion(long player_index);
	void deactivate_all_players();
	bool player_exists(long player_index, s_player_identifier *player_identifier) const;
	bool player_is_in_game(long player_index, s_player_identifier const *player_identifier) const;
	bool player_is_active(long player_index) const;
	unsigned long get_player_exists_mask() const;
	unsigned long get_player_in_game_mask() const;
	unsigned long get_player_active_mask() const;
	bool handle_playback_update(struct simulation_update const *update);
	bool handle_synchronous_update(struct simulation_update const *update);
	long control_stream_get_unit_index(long control_index) const;
#ifdef DEBUG
	void verify_player_activation() const;
#else
	void verify_player_activation() const {}
#endif
	bool view_has_acknowledged_active_players(c_simulation_view const *view) const;
	void get_player_machine(long player_index, s_machine_identifier *machine_identifier) const;
	c_simulation_player *find_player_by_machine(s_machine_identifier const *machine_identifier, long user_index);
	void delete_all_players();
	long create_actor(long simulation_actor_index, long unit_index);
	void delete_actor(long simulation_actor_index);
	bool actor_exists(long simulation_actor_index) const;
	void recreate_players();
	void handle_synchronous_client_actions(s_machine_identifier const *remote_machine_identifier, unsigned long valid_user_mask, player_action const *user_actions);
	bool synchronous_gamestate_write_in_progress() const;
	void synchronous_gamestate_flush();
	void synchronous_gamestate_read_begin(long *gamestate_size);
	void synchronous_gamestate_read(long gamestate_block_offset, long gamestate_block_size, void const **gamestate_data);
	void synchronous_gamestate_read_end();
	bool synchronous_gamestate_write_begin();
	bool synchronous_gamestate_write_compressed(long gamestate_block_offset, long gamestate_block_size, void const *gamestate_data);
	bool synchronous_gamestate_write_decompress(long compressed_size);
	void synchronous_gamestate_write_end();
	c_simulation_view *get_authority_view();
	c_simulation_view *get_client_view_by_machine_index(long remote_machine_index);
	c_simulation_view *get_client_view_by_machine_identifier(s_machine_identifier const *remote_machine_identifier);
	c_simulation_view *get_view_by_channel(long channel_index);
	c_simulation_view *get_view_by_observer(long observer_channel_index);
	long get_machine_index_by_identifier(s_machine_identifier const *remote_machine_identifier) const;
	bool relinquish_authority();
	bool claim_authority();
	void disconnect();
	void handle_view_establishment(c_simulation_view *view, bool established);
	void handle_view_activation(c_simulation_view *view, bool active);
	void change_state_internal(long new_state);
	void change_state_joining(unsigned long joining_client_machine_mask);
	void change_state_active();
	void change_state_disconnected();
	void change_state_dead();
	void change_state_handoff();
	void change_state_leaving();
	static char const *get_type_string(long world_type);
	static char const *get_state_string(long world_state);
	bool get_failure_status(long *failure_count, long *failure_timeout) const;
	void get_join_status(long *join_time_elapsed, long *join_time_to_abort, long *join_attempt_count, long *join_attempt_maximum, long *join_client_establishing_count, long *join_client_waiting_count, long *join_client_joining_count, long *join_client_complete_count, long *join_client_total_count, long *join_time_to_failure) const;
	void get_disconnected_status(long *disconnected_time_elapsed, long *disconnected_time_to_failure) const;
	void get_update_queue_status(long *next_update_dequeue, long *last_update_received) const;
	void get_synchronous_client_status(long *gamestate_write_progress) const;
	void debug_render();

private:
	long synchronous_authority_get_maximum_updates();
	void synchronous_authority_dispatch_update(struct simulation_update const *update);
	void distributed_authority_dispatch_player_actions(unsigned long player_valid_mask, player_action const *player_actions);
	void distributed_authority_dispatch_actor_control(unsigned long actor_valid_mask, unit_control_data const *actor_control);
	void update_authority_join_initiate();
	void update_authority_join_progress();
	void update_authority_active();
	void update_authority_handoff();
	void update_client_join_initiate();
	void update_client_join_progress();
	void update_client_failure();
	void update_client_disconnection();
	long update_joining_view(c_simulation_view *view);
	void update_establishing_view(c_simulation_view *view);
	void update_player_activation();
	bool join_timeout_expired() const; // the name is a guess
	unsigned long get_acknowledged_player_mask() const;
	void send_player_acknowledgements(bool force_acknowledgement);
	void delete_all_actors();
	void update_queue_reset();
	void update_queue_start(long next_update_number);
	void update_queue_stop();
	bool update_queue_handle_server_update(struct simulation_update const *update);
	void update_queue_retrieve_update(struct simulation_update *update);
	long update_queue_get_available_updates() const;
	long update_queue_get_next_expected_update_number() const;

	struct s_world_state_data_joining
	{
		unsigned long join_start_timestamp;
		unsigned long join_client_machine_mask;
	};

	struct s_world_state_data
	{
		union
		{
			unsigned long disconnected_timestamp;
			s_world_state_data_joining joining;
			unsigned long active_client_machine_mask;
		};
	};

	c_simulation_watcher *m_watcher;
	c_simulation_distributed_world *m_distributed_world;
	long m_world_type;
	bool m_local_machine_identifier_valid;
	s_machine_identifier m_local_machine_identifier;
	long m_local_machine_index;
	long m_world_state;
	s_world_state_data m_world_state_data;
	bool m_time_running;
	bool m_time_immediate_update;
	long m_next_update_number;
	bool m_out_of_sync;
	bool m_world_clean;
	bool m_gamestate_flushed;
	bool m_attached_to_map;
	long m_unsuccessful_join_attempts;
	unsigned long m_last_active_timestamp;
	long m_next_view_establishment_identifier;
	long m_total_join_time; // the name is a guess
	long m_view_count;
	c_simulation_view *m_views[k_simulation_world_maximum_views];
	c_simulation_player m_players[k_maximum_players];
	c_simulation_actor m_actors[k_network_maximum_actors_per_simulation];
	bool m_synchronous_gamestate_read_in_progress;
	long m_synchronous_gamestate_write_progress;
	void *m_synchronous_gamestate_write_buffer;
	unsigned long m_synchronous_catchup_initiation_failure_timestamp;
	long m_update_queue_next_update_number_to_dequeue;
	long m_update_queue_latest_update_number_received;
	long m_update_queue_length;
	s_simulation_queued_update *m_update_queue_head;
	s_simulation_queued_update *m_update_queue_tail;
};

#endif // __SIMULATION_WORLD_H__
