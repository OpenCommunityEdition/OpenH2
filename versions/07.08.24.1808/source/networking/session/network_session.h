#ifndef __NETWORK_SESSION_H__
#define __NETWORK_SESSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_external.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session_helpers.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters.h"
#include "networking/session/network_session_virtual_couch.h"
#include "networking/session/network_session_vote_state.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define NETWORK_SESSION_H "e:\\h2v\\main\\source\\networking\\session\\network_session.h"

enum
{
	k_network_maximum_sessions = 2,
	k_network_session_player_reservation_timeout_never = NONE,
	k_network_session_player_name_length = 32,
	k_network_session_name_length = 16,
	k_network_session_description_length = 32
};

enum e_network_session_type
{
	_network_session_type_none = 0,
	_network_session_type_squad,
	k_network_session_type_count
};

enum e_network_session_state
{
	_network_session_state_none = 0,
	_network_session_state_peer_joining,
	_network_session_state_peer_join_abort,
	_network_session_state_peer_established,
	_network_session_state_peer_leaving,
	_network_session_state_host_established,
	_network_session_state_host_disband,
	_network_session_state_host_handoff,
	_network_session_state_host_reestablish,
	_network_session_state_election,
	_network_session_state_dead,
	k_network_session_state_count
};

enum e_network_session_mode
{
	_network_session_mode_none = 0,
	_network_session_mode_idle,
	_network_session_mode_setup,
	_network_session_mode_ready,
	_network_session_mode_in_game,
	_network_session_mode_post_game,
	_network_session_mode_migration_start,
	_network_session_mode_migration_joining,
	_network_session_mode_migration_waiting,
	_network_session_mode_migration_disbanding,
	k_network_session_mode_count
};

enum e_network_session_death_reason
{
	_network_session_death_reason_none = 0,
	_network_session_death_reason_booted,
	k_network_session_death_reason_count
};

/* ---------- forward declarations */

class c_network_message_gateway;
class c_network_session_manager;
class c_network_text_chat_manager;
struct s_network_message_boot_machine;
struct s_network_message_countdown_timer;
struct s_network_message_delegate_leadership;
struct s_network_message_election;
struct s_network_message_election_refuse;
struct s_network_message_host_decline;
struct s_network_message_host_handoff;
struct s_network_message_host_reestablish;
struct s_network_message_host_transition;
struct s_network_message_join_request;
struct s_network_message_membership_update;
struct s_network_message_membership_update_peer_properties;
struct s_network_message_mode_acknowledge;
struct s_network_message_parameters_request;
struct s_network_message_parameters_update;
struct s_network_message_peer_establish;
struct s_network_message_peer_handoff;
struct s_network_message_peer_properties;
struct s_network_message_peer_reestablish;
struct s_network_message_player_add;
struct s_network_message_player_properties;
struct s_network_message_player_refuse;
struct s_network_message_player_remove;
struct s_network_message_session_boot;
struct s_network_message_session_disband;
struct s_network_message_text_chat;
struct s_network_message_time_synchronize;
struct s_network_message_virtual_couch_request;
struct s_network_message_virtual_couch_update;
struct s_network_message_vote_update;
struct s_network_text_chat_message;
struct s_ballot_custom_match;
struct s_ballot_match_names;

/* ---------- types */

struct s_network_session_join_request
{
	long joining_player_count;
	s_player_identifier joining_player_ids[k_network_maximum_players_per_session];
	wchar_t joining_player_names[k_network_maximum_players_per_session][k_network_session_player_name_length];
	long joining_player_skill_levels[k_network_maximum_players_per_session];
	long joining_player_experiences[k_network_maximum_players_per_session];
	s_transport_secure_nonce party_nonce;
	bool unknown50C;                                /* nothing sets or sends it */
	bool create_player_reservations;
	long player_reservation_timeout_msec;
	s_transport_secure_nonce join_nonce;
	s_transport_secure_address joining_machine_address;
};

struct s_network_session_player_reservation
{
	bool reservation_valid;
	bool reservation_filled;
	s_transport_secure_nonce party_nonce;
	s_player_identifier player_identifier;
	long player_skill_level;
	dword reservation_timestamp;
	dword reservation_timeout_msec;
};

/* decides who may join, for a session that has more rules than the number of players */
class c_network_session_request_handler
{
public:
	virtual void handle_join_request(transport_address const *incoming_address, s_network_session_join_request const *join_request) = 0;
	virtual void peer_leave_notification(s_transport_secure_nonce const *party_nonce) = 0;
	virtual void disconnect_notification() = 0;
	virtual bool can_add_player(s_player_identifier const *player_identifier) const = 0;
};

class c_network_session : public c_network_channel_owner
{
public:
	c_network_session()
	{
		m_session_type = _network_session_type_none;
		m_message_gateway = NULL;
		m_session_class = NONE;
		m_local_state = NONE;
		csmemset(&m_session_id, 0, sizeof(m_session_id));
		m_secure_key_active = false;
	}

	~c_network_session()
	{
	}

	long session_index() const
	{
		match_assert(NETWORK_SESSION_H, 1271, m_session_index>=0 && m_session_index<k_network_maximum_sessions);
		return m_session_index;
	}

	e_network_observer_owner observer_owner() const
	{
		match_assert(NETWORK_SESSION_H, 1280, m_session_index>=0 && m_session_index<k_network_maximum_sessions);
		return (e_network_observer_owner)m_session_index;
	}

	e_network_session_type session_type() const
	{
		match_assert(NETWORK_SESSION_H, 1288, m_session_type>=0 && m_session_type<k_network_session_type_count);
		return m_session_type;
	}

	long session_class() const
	{
		match_assert(NETWORK_SESSION_H, 1296, m_session_class>=0 && m_session_class<k_network_session_class_count);
		return m_session_class;
	}

	long session_mode() const
	{
		match_assert(NETWORK_SESSION_H, 1304, m_session_parameters.session_mode>=0 && m_session_parameters.session_mode<k_network_session_mode_count);
		return m_session_parameters.session_mode;
	}

	long session_mode_time() const
	{
		return network_time_since(m_session_parameters.session_mode_timestamp);
	}

	long current_local_state() const
	{
		match_assert(NETWORK_SESSION_H, 1319, m_local_state>=0 && m_local_state<k_network_session_state_count);
		return m_local_state;
	}

	bool is_host() const
	{
		bool is_host = false;
		long local_state = current_local_state();

		if (local_state == _network_session_state_host_established ||
			local_state == _network_session_state_host_disband ||
			local_state == _network_session_state_host_handoff ||
			local_state == _network_session_state_host_reestablish)
		{
			is_host = true;
			match_assert(NETWORK_SESSION_H, 1339, m_local_peer_index==m_session_host_peer_index);
		}
		else if (established())
		{
			match_assert(NETWORK_SESSION_H, 1344, m_local_peer_index!=m_session_host_peer_index);
		}

		return is_host;
	}

	bool is_leader() const
	{
		bool result = false;

		if (established())
		{
			result = m_local_peer_index == m_session_membership.leader_peer_index;
		}

		return result;
	}

	bool established() const
	{
		bool established = false;

		switch (current_local_state())
		{
		case _network_session_state_none:
		case _network_session_state_peer_joining:
		case _network_session_state_peer_join_abort:
		case _network_session_state_election:
		case _network_session_state_dead:
			established = false;
			break;
		case _network_session_state_peer_established:
		case _network_session_state_peer_leaving:
		case _network_session_state_host_established:
		case _network_session_state_host_disband:
		case _network_session_state_host_handoff:
		case _network_session_state_host_reestablish:
			established = true;
			break;
		default:
			match_unreachable(NETWORK_SESSION_H, 1424);
			break;
		}

		return established;
	}

	bool host_established() const
	{
		return current_local_state() == _network_session_state_host_established;
	}

	/* name is ours */
	bool is_live_session() const
	{
		return session_class() == _network_session_class_xbox_live;
	}

	bool peer_joining() const
	{
		return current_local_state() == _network_session_state_peer_joining;
	}

	bool joining_session() const
	{
		bool result = false;
		if (m_local_state == _network_session_state_peer_joining)
		{
			result = true;
		}
		return result;
	}

	bool leaving_session() const
	{
		bool leaving = false;

		switch (m_local_state)
		{
		case _network_session_state_peer_join_abort:
		case _network_session_state_peer_leaving:
		case _network_session_state_host_disband:
			leaving = true;
			break;
		case _network_session_state_host_handoff:
			leaving = m_local_state_data.host_handoff.host_leaving;
			break;
		case _network_session_state_host_reestablish:
			leaving = m_local_state_data.host_reestablish.reestablish_host_leaving;
			break;
		case _network_session_state_peer_established:
		case _network_session_state_host_established:
			break;
		}

		return leaving;
	}

	bool delegating_host() const
	{
		bool delegating = false;
		if (m_local_state == _network_session_state_host_handoff && !m_local_state_data.host_handoff.host_leaving)
		{
			delegating = true;
		}
		return delegating;
	}

	bool disconnected() const
	{
		return current_local_state() == _network_session_state_none;
	}

	bool dead() const
	{
		return current_local_state() == _network_session_state_dead;
	}

	long get_connection_identifier() const
	{
		return m_local_connection_identifier;
	}

	long get_creation_time() const
	{
		return m_creation_time;
	}

	bool time_exists() const
	{
		return m_time_exists;
	}

	bool is_virtual_couch_host() const
	{
		bool result = false;

		if (established())
		{
			result = m_local_peer_index == m_session_membership.virtual_couch_host_peer_index;
		}

		return result;
	}

	bool is_dedicated() const
	{
		return m_session_parameters.server_hosted;
	}

	bool initialize_session(
		long session_index,
		e_network_session_type session_type,
		long managed_session_index,
		c_network_message_gateway *message_gateway,
		c_network_observer *observer,
		c_network_session_manager *session_manager,
		c_network_text_chat_manager *text_chat_manager);
	void destroy_session();
	bool create_session(
		long session_class,
		bool server_hosted,
		long secure_key_platform,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *session_key,
		wchar_t const *session_name,
		long player_count,
		s_player_identifier const *player_ids,
		long const *player_skill_levels,
		s_transport_secure_nonce const *party_nonce,
		long player_reservation_timeout_msec);
	bool join_remote_session(
		long session_class,
		long secure_key_platform,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *key,
		s_transport_secure_address const *remote_secure_address,
		long joining_player_count,
		s_player_identifier const *joining_player_ids,
		wchar_t const *const *joining_player_names,
		long const *joining_player_skill_levels,
		long const *joining_player_experiences,
		bool create_player_reservations,
		long player_reservation_timeout_msec,
		s_transport_secure_nonce const *party_nonce);
	void leave_session(bool disconnect_immediately);

	void leave_session()
	{
		leave_session(false);
	}

	void idle();
	void disconnect();
	e_network_session_death_reason death_reason() const;

	s_transport_secure_identifier const *get_session_id() const;
	bool get_secure_key(
		s_transport_secure_identifier *session_id,
		s_transport_secure_key *session_key,
		long *key_slot,
		long *key_platform) const;

	/* membership */
	s_network_session_membership const *get_session_membership(long *local_peer_index, long *host_peer_index) const;
	s_network_session_membership const *get_session_membership_unsafe(long *local_peer_index, long *host_peer_index) const;
	long get_session_membership_update_number() const;
	long get_local_session_membership_update_number() const;
	bool membership_is_locked() const;
	bool session_is_full(long joining_peer_count, long joining_player_count) const;
	bool player_space_is_available(
		long player_count,
		bool create_player_reservations,
		s_player_identifier const *player_ids) const;
	long get_player_space_available() const;
	bool peer_is_member(s_transport_secure_address const *secure_address) const;
	bool player_is_member(s_player_identifier const *player_identifier) const;
	bool all_players_are_present(c_network_session const *other_session);
	long find_peer_by_machine_identifier(s_machine_identifier const *machine_identifier) const;
	bool address_is_remote_peer(transport_address const *incoming_address) const;
	long get_peer_observer_channel(long peer_index) const;
	bool observing_channel(long observer_channel_index) const;
	bool observer_owns_channel(long channel_index) const;
	long get_local_peer_index() const;
	long get_peer_index_of_player(long player_index) const;
	long get_only_player_of_peer(long peer_index) const;
	long get_smallest_team(word available_team_mask) const;
	bool player_is_muted(long player_index) const;

	/* player reservations */
	long get_player_space_reserved() const;
	s_network_session_player_reservation const *iterate_player_reservations(s_network_session_player_reservation const *previous_reservation) const;
	bool find_reservation(s_player_identifier const *player_id, s_network_session_player_reservation const **out_reservation) const;
	bool find_reservation(s_player_identifier const *player_id, s_network_session_player_reservation **out_reservation);
	long remove_player_reservations(s_transport_secure_nonce const *party_nonce);

	/* parameters */
	long get_session_parameters_update_number() const;
	e_language get_language() const;
	long get_privacy_mode() const;
	long get_maximum_peer_count() const;
	long get_maximum_player_count() const;
	s_transport_secure_identifier const *get_gateway_session() const;
	s_network_ui_state const *get_ui_state() const;
	e_network_game_start_mode get_start_mode() const;
	long get_countdown_timer() const;
	bool countdown_timer_is_locked() const;
	e_network_game_countdown_delayed_reason get_countdown_delayed_reason() const;
	s_player_identifier const *get_countdown_delayed_culprit() const;
	bool get_end_game() const;
	bool get_round_id(s_online_arbitration_round_id *round_id) const;
	bool map_is_custom() const;
	bool get_custom_map_id(s_map_id const **out_map_id) const;
	bool get_map(e_campaign_id *campaign_id, e_map_id *map_id, wchar_t const **scenario_path) const;
	long get_next_games(s_network_game_description const **next_games) const;
	bool get_map_file_path(wchar_t *map_file_path, long maximum_length) const;
	unsigned __int64 get_game_instance() const;
	dword get_random_seed() const;
	long get_simulation_protocol() const;
	s_game_variant const *get_game_variant() const;
	bool get_initial_participants(game_machine_options const **out_machines, game_player_options const **out_players) const;
	short get_campaign_difficulty() const;
	bool get_remote_session_join_data(s_network_session_remote_session_join_data *remote_join_data);
	bool remote_session_join_data_valid(s_network_session_remote_session_join_data const *remote_join_data) const;
	long get_voice_repeater_peer_index() const;
	wchar_t const *get_session_name() const;
	void get_session_description(wchar_t *out_description, unsigned long character_count) const;
	void set_session_description(wchar_t const *description, unsigned long character_count);
	s_network_session_vote_state const *get_vote_state() const;

	/* text chat and votes */
	bool send_text_chat(s_network_text_chat_message *message) const;
	bool receive_text_chat(s_network_text_chat_message *message) const;
	void send_text_chat_to_peer(long peer_index, s_network_text_chat_message const *message, bool allow_muted, bool direct);
	void send_text_chat_to_server(s_network_text_chat_message *message);
	void handle_text_chat(s_network_message_text_chat const *message);
	s_ballot_match_names const *get_pending_custom_match() const;
	void provide_custom_match(s_ballot_custom_match const *custom_match);
	bool get_passed_ballot(e_ballot_type *ballot_type, long *boot_player_index, s_ballot_custom_match const **custom_match) const;
	void finish_passed_ballot();

	/* the virtual couch */
	bool get_xsession_info(s_xsession_info const **xsession_info) const;
	bool get_xuids(long *xuid_count, unsigned __int64 const **xuids) const;
	bool couch_host_request_set_xsession_info(s_xsession_info const *xsession_info);
	bool couch_host_request_set_xuids(long xuid_count, unsigned __int64 const *xuids);

	/* what every peer may ask for */
	bool peer_request_properties_update(s_network_session_peer_properties const *peer_properties);
	bool peer_request_player_add(
		long user_index,
		s_player_identifier const *player_identifier,
		e_controller_index controller_index,
		s_player_configuration const *desired_player_data,
		dword player_voice_settings,
		dword player_text_chat,
		bool multiplayer_allowed);
	bool peer_request_player_add_status(long user_index, s_player_identifier const *player_identifier);
	bool peer_request_player_desired_properties_update(
		long user_index,
		e_controller_index controller_index,
		s_player_configuration const *desired_player_data,
		dword player_voice_settings,
		dword player_text_chat);
	bool peer_request_player_remove(long user_index);

	/* what the leader may ask for */
	bool leader_request_delegate_leadership(s_transport_secure_address const *leader_address);
	bool leader_request_boot_machine(s_transport_secure_address const *boot_peer_address);
	bool leader_request_mode_transition(long session_mode);
	bool leader_request_parameters_set_language(e_language language);
	bool leader_request_parameters_set_privacy_mode(long privacy_mode);
	bool leader_request_parameters_set_ui_state(s_network_ui_state const *ui_state);
	bool leader_request_parameters_set_start_mode(e_network_game_start_mode start_mode);
	bool leader_request_parameters_set_countdown_timer(
		bool countdown_running,
		long countdown_timer,
		bool countdown_locked,
		e_network_game_countdown_delayed_reason delayed_reason,
		s_player_identifier const *responsible_player);
	bool leader_request_parameters_set_end_game();
	bool leader_request_parameters_set_custom_map(s_map_id const *map_id);
	bool leader_request_parameters_set_map(e_campaign_id campaign_id, e_map_id map_id, wchar_t const *scenario_path);
	bool leader_request_parameters_set_next_games(char const *scenario_path, s_network_game_description const *next_game, long next_game_count);
	bool leader_request_parameters_set_simulation_protocol(long simulation_protocol);
	bool leader_request_parameters_set_variant(s_game_variant const *game_variant);
	bool leader_request_parameters_set_campaign_difficulty(short campaign_difficulty);
	bool leader_request_parameters_set_remote_join_data(s_network_session_remote_session_join_data const *remote_join_data);

	/* what the host decides */
	bool host_boot_machine(long peer_index, bool notify_peer);
	bool host_assume_leadership();
	bool host_delegate_host(long peer_index, bool require_random_peer);
	bool host_set_player_current_properties(long player_index, s_player_configuration const *current_player_data);
	bool host_parameters_set_maximum_peer_count(long maximum_peer_count);
	bool host_parameters_set_maximum_player_count(long maximum_player_count);
	bool host_parameters_set_gateway_session(s_transport_secure_identifier const *gateway_session_id);
	bool host_parameters_stop_countdown_timer();
	bool host_parameters_clear_end_game();
	bool host_parameters_set_round_id(s_online_arbitration_round_id const *round_id);
	bool host_parameters_set_game_instance(unsigned __int64 game_instance);
	bool host_parameters_set_random_seed(dword random_seed);
	bool host_parameters_set_initial_participants(game_machine_options const *machines, game_player_options const *players);
	bool host_parameters_set_remote_join_data(s_network_session_remote_session_join_data const *remote_join_data);
	bool host_parameters_set_voice_repeater_index(long voice_repeater_peer_index);
	bool host_parameters_set_text_chat_repeater_index(long text_chat_repeater_peer_index);
	bool host_set_vote_state(s_network_session_vote_state const *vote_state);

	void session_mode_transition(long session_mode);
	bool session_mode_transition_pending(long *new_mode, dword *timestamp) const;
	void session_mode_transition_handle_removed_peers();
	void session_mode_transition_complete();

	/* joining and leaving */
	void register_request_handler(c_network_session_request_handler *request_handler);
	void deregister_request_handler(c_network_session_request_handler *request_handler);
	bool join_allowed_by_privacy() const;
	long can_accept_join_request(s_network_session_join_request const *join_request) const;
	bool acknowledge_join_request(
		transport_address const *incoming_address,
		s_network_session_join_request const *join_request,
		long refuse_reason);
	bool join_accept(
		s_transport_secure_nonce const *join_nonce,
		s_transport_secure_address const *joining_machine_address,
		long joining_player_count,
		s_player_identifier const *joining_player_ids,
		long const *joining_player_skill_levels,
		bool create_player_reservations,
		long player_reservation_timeout_msec,
		s_transport_secure_nonce const *party_nonce,
		long *refuse_reason);
	bool join_abort(transport_address const *incoming_address, s_transport_secure_nonce const *join_nonce);
	bool join_abort_in_progress(transport_address const *incoming_address) const;
	void join_abort_successful(transport_address const *incoming_address);
	bool waiting_for_host_connection(transport_address const *incoming_address) const;
	void host_connection_refused(transport_address const *incoming_address);
	bool waiting_for_initial_update() const;
	bool force_disconnect_peer(s_transport_secure_address const *secure_address);

	/* messages */
	bool handle_join_request(transport_address const *incoming_address, s_network_message_join_request const *message);
	bool handle_leave_internal(long peer_index);
	bool handle_leave_request(transport_address const *incoming_address);
	void handle_leave_acknowledgement(transport_address const *incoming_address);
	bool handle_session_disband(transport_address const *incoming_address, s_network_message_session_disband const *message);
	bool handle_session_boot(transport_address const *incoming_address, s_network_message_session_boot const *message);
	bool handle_host_handoff(s_network_message_host_handoff const *message);
	bool handle_peer_handoff(long channel_index, s_network_message_peer_handoff const *message);
	bool handle_host_transition(s_network_message_host_transition const *message);
	bool handle_host_reestablish(transport_address const *incoming_address, s_network_message_host_reestablish const *message);
	bool handle_host_decline(long channel_index, s_network_message_host_decline const *message);
	bool handle_peer_reestablish(long channel_index, s_network_message_peer_reestablish const *message);
	bool handle_peer_establish(long channel_index, s_network_message_peer_establish const *message);
	bool handle_election(
		transport_address const *incoming_address,
		s_network_message_election const *message,
		long *refuse_reason,
		bool *alternate_host_valid,
		s_transport_secure_address *alternate_host_address);
	bool handle_election_refuse(transport_address const *incoming_address, s_network_message_election_refuse const *message);
	bool handle_time_synchronize(transport_address const *incoming_address, s_network_message_time_synchronize const *message);
	bool handle_membership_update(s_network_message_membership_update const *message);
	bool handle_peer_properties(long channel_index, s_network_message_peer_properties const *message);
	bool handle_delegate_leadership(long channel_index, s_network_message_delegate_leadership const *message);
	bool handle_boot_machine(long channel_index, s_network_message_boot_machine const *message);
	bool handle_player_add(long channel_index, s_network_message_player_add const *message);
	bool handle_player_refuse(long channel_index, s_network_message_player_refuse const *message);
	bool handle_player_remove(long channel_index, s_network_message_player_remove const *message);
	bool handle_player_properties(long channel_index, s_network_message_player_properties const *message);
	bool preflight_parameters_update(
		s_network_message_parameters_update const *message,
		s_network_session_parameters *parameters) const;
	bool handle_parameters_update(s_network_message_parameters_update const *message);
	bool handle_virtual_couch_update(s_network_message_virtual_couch_update const *message);
	bool handle_virtual_couch_request(long channel_index, s_network_message_virtual_couch_request const *message);
	bool handle_vote_update(s_network_message_vote_update const *message);
	bool handle_parameters_request(long channel_index, s_network_message_parameters_request const *message);
	bool handle_countdown_timer(long channel_index, s_network_message_countdown_timer const *message);
	bool apply_countdown_timer(
		long peer_index,
		bool countdown_running,
		long countdown_timer,
		bool countdown_locked,
		e_network_game_countdown_delayed_reason delayed_reason,
		s_player_identifier const *responsible_player);
	bool handle_mode_acknowledge(long channel_index, s_network_message_mode_acknowledge const *message);

	virtual bool desire_channel_heartbeat(long observer_index) const;
	virtual bool channel_is_load_bearing(long observer_index) const;
	virtual bool attempt_channel_reconnection(long observer_index, bool ever_connected) const;
	virtual void notify_channel_connection(long observer_index, unsigned long connection_identifier, bool connected);
	virtual void notify_channel_died(long observer_index);
	virtual long get_peer_index(long observer_index);
	long find_channel(long channel_index);
	bool channel_is_authoritative(long channel_index);

	dword time_get() const;

	static char const *get_type_string(long session_type);
	static char const *get_class_string(long session_class);
	char const *get_state_string() const;
	char const *get_mode_string() const;
	char const *get_death_reason_string() const;
	char const *get_peer_description(long peer_index) const;
	void describe_status(char *buffer, long buffer_length) const;

private:
#ifndef TAG_BUILD
	/* voice_engine.cpp looks up players by index and by identifier */
	friend class c_voice_engine;
#endif
	enum e_session_message_transmission_type
	{
		_session_message_reliable = 0,
		_session_message_out_of_band,
		_session_message_fastest,
		k_session_message_transmission_type_count
	};

	struct s_local_session_peer
	{
		bool peer_valid;
		bool is_remote_peer;
		bool mode_transition_pending;
		bool peer_needs_reestablishment;
		long observer_channel_index;
		long membership_update_number;
		long parameters_update_number;
		long virtual_couch_update_number;
		long vote_state_update_number;
		dword last_message_timestamp;
	};

	struct s_local_user_player_add
	{
		bool player_add_refused;
		s_player_identifier player_identifier;
	};

	struct s_local_state_data_peer_joining
	{
		long observer_channel_index;
		s_transport_secure_address join_remote_address;
		transport_address join_usable_address;
		s_network_session_join_request join_request;
		dword join_initiated_timestamp;
		dword join_secure_connection_timestamp;
		long join_attempt_count;
		dword last_join_attempt_timestamp;
	};

	struct s_local_state_data_peer_join_abort
	{
		s_transport_secure_address join_remote_address;
		transport_address join_usable_address;
		s_transport_secure_address joining_local_address;
		s_transport_secure_nonce join_nonce;
		dword join_initiated_timestamp;
		dword join_abort_initiated_timestamp;
		dword last_join_abort_timestamp;
	};

	struct s_local_state_data_peer_established
	{
		dword established_timestamp;
	};

	struct s_local_state_data_peer_leaving
	{
		dword leave_initiated_timestamp;
		dword last_leave_attempt_timestamp;
	};

	struct s_local_state_data_host_handoff
	{
		bool host_leaving;
		dword handoff_eligable_peer_mask;
		dword handoff_selection_timestamp;
		long handoff_peer_index;
		bool handoff_random;                        /* name is a guess */
		bool handoff_initiated;
		dword handoff_initiated_timestamp;
		dword handoff_initiate_acknowledged_peer_mask;
		bool handoff_transition_sent;
		dword handoff_transition_timestamp;
	};

	struct s_local_state_data_host_reestablish
	{
		bool reestablish_host_leaving;
		bool reestablish_handoff_upon_establishment;
		long resestablish_original_host_peer_index;
		dword reestablish_timestamp;
		dword reestablish_sent_peer_mask;
		dword reestablish_acknowledged_peer_mask;
		dword reestablish_leaving_peer_mask;
	};

	struct s_local_state_data_election
	{
		dword initiate_timestamp;
		dword last_election_message_timestamp;
		dword last_election_change_timestamp;
		long current_decision_peer_index;
		s_network_election_decision current_decision;
		dword participating_peer_mask;
		dword refusing_peer_mask;
		dword peer_decision_receive_timestamps[k_network_maximum_machines_per_session];
	};

	struct s_local_state_data_dead
	{
		e_network_session_death_reason death_reason;
	};

	union u_local_state_data
	{
		s_local_state_data_peer_joining peer_joining;
		s_local_state_data_peer_join_abort peer_join_abort;
		s_local_state_data_peer_established peer_established;
		s_local_state_data_peer_leaving peer_leaving;
		s_local_state_data_host_handoff host_handoff;
		s_local_state_data_host_reestablish host_reestablish;
		s_local_state_data_election election;
		s_local_state_data_dead dead;
	};

	void update_virtual_couch_host();
	void handle_disconnection();
	void reset_connection_state();
	void reset_local_host_state(bool clear_parameters);

	/* the state of this machine in the session */
#ifdef DEBUG
	void verify_local_state() const;
#else
	void verify_local_state() const {}
#endif
	void change_local_state_internal(long new_state, long state_data_size, void const *state_data);
	void change_local_state_peer_joining(
		long observer_channel_index,
		s_transport_secure_address const *join_address,
		transport_address const *join_usable_address,
		s_network_session_join_request const *join_request);
	void change_local_state_peer_join_abort();
	void change_local_state_peer_established();
	void change_local_state_peer_leaving();
	void change_local_state_host_established();
	void change_local_state_host_disband();
	void change_local_state_host_handoff(bool host_leaving, long new_host_peer_index, bool require_random_peer);
	void change_local_state_host_reestablish(bool handoff_upon_establishment);
	void change_local_state_election();
	void change_local_state_dead(e_network_session_death_reason death_reason);
	void idle_peer_joining();
	void idle_peer_join_abort();
	void idle_peer_established();
	void idle_peer_leaving();
	void idle_host_disband();
	void idle_host_handoff();
	void idle_host_reestablish();
	void idle_election();
	void idle_observer_state();
	void handoff_remove_peer_from_consideration(long peer_index);
	void reestablish_remove_peer_from_reestablishment(long peer_index);
	long election_generate_initial_decision(s_network_election_decision *decision) const;
	bool election_update_decision_connectivity(
		s_network_election_decision *decision,
		s_transport_secure_address const *peer1_address,
		s_transport_secure_address const *peer2_address) const;
	bool election_update_decision_agreement(
		s_network_election_decision *decision,
		s_transport_secure_address const *peer_address,
		bool agreeing) const;

	/* the key of the session */
	bool session_key_create(long secure_key_platform, long session_class);
	bool session_key_register(
		long secure_key_platform,
		long session_class,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *session_key);
	void session_key_store(
		long secure_key_platform,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *session_key);
	void session_key_discard();

	/* peers and players */
#ifdef DEBUG
	void verify_membership() const;
#else
	void verify_membership() const {}
#endif
	void membership_updated() const;
	s_network_session_peer const *get_peer(long peer_index) const;
	s_network_session_peer *get_peer(long peer_index);
	s_local_session_peer const *get_local_peer(long peer_index) const;
	s_local_session_peer *get_local_peer(long peer_index);
	s_network_session_player const *get_player(long player_index) const;
	s_network_session_player *get_player(long player_index);
	long get_peer_from_observer_channel(long observer_channel_index) const;
	long get_peer_from_incoming_address(transport_address const *incoming_address) const;
	long get_peer_from_unique_identifier(s_transport_unique_identifier const *unique_identifier) const;
	long get_peer_from_secure_address(s_transport_secure_address const *secure_address) const;
	long get_player_from_identifier(s_player_identifier const *player_identifier) const;
	bool host_exists_at_incoming_address(transport_address const *incoming_address) const;
	void create_local_peer(long peer_index, bool remote_peer, long observer_channel_index);
	void disconnect_local_peer(long peer_index);
	void session_membership_add_peer(
		long peer_index,
		s_transport_secure_address const *secure_address,
		bool remote_peer,
		long observer_channel_index,
		s_transport_secure_nonce const *party_nonce);
	void session_membership_boot_peer(long peer_index, bool notify_peer);
	void session_membership_disband_peer(long peer_index);
	void session_membership_remove_peer_internal(long peer_index);
	long find_or_add_player(long peer_index, long user_index, s_player_identifier const *player_identifier, word player_flags);
	void session_membership_add_player_authoritative(
		long player_index,
		long peer_index,
		long user_index,
		s_player_identifier const *player_identifier,
		word player_flags);
	void session_membership_add_player_internal(
		long player_index,
		long peer_index,
		long user_index,
		s_player_identifier const *player_identifier,
		word player_flags);
	void session_membership_remove_player_authoritative(long player_index);
	void session_membership_remove_player_internal(long player_index);
	void apply_peer_properties_update(
		s_network_session_peer_properties *properties,
		s_network_message_membership_update_peer_properties const *update_data) const;

	void update_reservations();
	bool add_player_reservations(
		long player_count,
		long reservation_timeout_msec,
		s_player_identifier const *player_ids,
		long const *player_skill_levels,
		s_transport_secure_nonce const *party_nonce);
	bool add_player_reservation(
		long reservation_timeout_msec,
		s_player_identifier const *player_id,
		long player_skill_level,
		s_transport_secure_nonce const *party_nonce);
	void remove_player_reservation(s_player_identifier const *player_id);

	/* sending */
	void build_peer_properties_update(
		s_network_session_peer_properties const *properties,
		s_network_session_peer_properties const *previous_properties,
		s_network_message_membership_update_peer_properties *update_data) const;
	void build_membership_update(
		s_network_session_membership const *membership,
		s_network_session_membership const *baseline_membership,
		s_network_message_membership_update *message) const;
	void build_parameters_update(
		s_network_session_parameters const *parameters,
		s_network_session_parameters const *baseline_parameters,
		s_network_message_parameters_update *message) const;
	void build_virtual_couch_update(
		s_network_session_virtual_couch const *virtual_couch,
		s_network_session_virtual_couch const *baseline_virtual_couch,
		s_network_message_virtual_couch_update *message) const;
	void build_vote_state_update(
		s_network_session_vote_state const *vote_state,
		s_network_session_vote_state const *baseline_vote_state,
		s_network_message_vote_update *message) const;
	void send_message_to_peer(
		long transmission_type,
		long peer_index,
		long message_type,
		long message_size,
		void const *message_data) const;
	void send_message_to_all_peers(long transmission_type, long message_type, long message_size, void const *message_data) const;
	void check_to_send_peer_join_request();
	void check_to_send_peer_join_abort();
	void check_to_send_peer_leave_request();
	void check_to_send_host_reestablish();
	void check_to_send_membership_update();
	void check_to_send_parameters_update();
	void check_to_send_virtual_couch_update();
	void check_to_send_vote_state_update();
	void check_to_send_time_synchronization();
	void send_text_chat_message(s_network_message_text_chat const *message, long peer_index) const;
	void route_text_chat(s_network_message_text_chat const *message) const;
	bool encode_text_chat(s_network_text_chat_message const *message, s_network_message_text_chat *encoded_message) const;
	bool decode_text_chat(s_network_message_text_chat const *message, s_network_text_chat_message *decoded_message) const;

	void time_set(long time_offset);
	void time_release();

	c_network_message_gateway *m_message_gateway;
	c_network_observer *m_observer;
	c_network_session_manager *m_session_manager;
	c_network_text_chat_manager *m_text_chat_manager;
	long m_session_index;
	e_network_session_type m_session_type;
	long m_session_class;
	s_transport_secure_identifier m_session_id;
	wchar_t m_session_name[k_network_session_name_length];  /* name is a guess */
	bool m_secure_key_active;
	s_transport_secure_key m_session_key;
	long m_managed_session_index;
	long m_secure_key_platform;
	long m_session_host_peer_index;
	long m_session_host_transition_peer_index;
	bool m_session_membership_invalid;
	s_network_session_membership m_session_membership;
	s_network_session_membership m_session_transmitted_membership;
	s_network_session_virtual_couch m_virtual_couch;
	s_network_session_virtual_couch m_transmitted_virtual_couch;
	s_network_session_vote_state m_vote_state;
	s_network_session_vote_state m_transmitted_vote_state;
	wchar_t m_session_description[k_network_session_description_length];
	s_network_session_parameters m_session_parameters;
	s_network_session_parameters m_session_transmitted_parameters;
	long m_local_peer_index;
	s_local_session_peer m_local_peer_state[k_network_maximum_machines_per_session];
	long m_local_state;
	u_local_state_data m_local_state_data;
	long m_local_session_membership_update_number;
	long m_local_virtual_couch_update_number;
	long m_local_vote_state_update_number;
	s_local_user_player_add m_local_user_player_add[k_number_of_users];
	long m_local_connection_identifier;
	dword m_local_last_time_synchronize_success_timestamp;
	dword m_local_last_time_synchronize_sent_timestamp;
	bool m_local_pending_mode_transition;
	long m_local_pending_mode_transition_mode;
	dword m_local_pending_mode_transition_timestamp;
	s_network_session_player_reservation m_player_reservations[k_network_maximum_players_per_session];
	c_network_session_request_handler *m_request_handler;
	bool m_time_exists;
	long m_time_offset;
	long m_creation_time;
};

#endif // __NETWORK_SESSION_H__
