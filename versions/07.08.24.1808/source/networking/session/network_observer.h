#ifndef __NETWORK_OBSERVER_H__
#define __NETWORK_OBSERVER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_statistics.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_network_maximum_observers = 16,
	k_network_observer_unlimited_bandwidth_bps = 1048576
};

enum e_network_observer_owner
{
	_network_observer_owner_squad_one = 0,
	_network_observer_owner_squad_two,
	_network_observer_owner_simulation,
	k_network_observer_owner_count,
	_network_observer_owner_none = NONE
};

enum e_observer_state
{
	_observer_state_none = 0,
	_observer_state_dead,
	_observer_state_idle,
	_observer_state_securing,
	_observer_state_waiting,
	_observer_state_connect_ready,
	_observer_state_connecting,
	_observer_state_connected,
	_observer_state_reconnecting,
	_observer_state_disconnected,
	k_observer_state_count
};

enum e_observer_stream_expansion_state
{
	_observer_stream_expansion_state_cautious = 0,
	_observer_stream_expansion_state_open,
	_observer_stream_expansion_state_growing,
	_observer_stream_expansion_state_accepted,
	k_observer_stream_expansion_state_count
};

/* the texts of the events call them n/d/i/c/l */
enum e_observer_bandwidth_event
{
	_observer_bandwidth_event_none = 0,
	_observer_bandwidth_event_disconnection,
	_observer_bandwidth_event_interruption,
	_observer_bandwidth_event_constriction,
	_observer_bandwidth_event_limitation,
	k_observer_bandwidth_event_count
};

/* ---------- forward declarations */

class c_network_link;
class c_network_message_gateway;
class c_network_message_type_collection;
struct s_network_message_connect_request;
struct s_observer_configuration;

/* ---------- types */

/* what a channel tells its observer */
class c_network_channel_observer_interface
{
public:
	c_network_channel_observer_interface()
	{
	}

	virtual void notify_channel_packet_sent(long channel_index, long bytes_on_wire, bool desired_more_bandwidth) = 0;
	virtual void notify_channel_packet_received(long channel_index, long bytes_on_wire) = 0;
	virtual void notify_channel_packet_acknowledged(long channel_index, long bytes_on_wire, long round_trip_msec) = 0;
	virtual void notify_channel_packet_delivered(long channel_index, bool delivered, bool warning) = 0;
	virtual void output_channel_state(long channel_index) = 0;
	virtual bool channel_should_send_packet(
		long channel_index,
		bool immediate_data_available,
		bool delay_safe_data_available,
		bool data_requires_acknowledgement,
		bool *out_send_sequenced_packet,
		bool *out_force_fill_packet,
		long *out_game_data_size_bytes,
		long *out_voice_data_size_bytes,
		long voice_data_buffer_size,
		void *voice_data_buffer) = 0;
};

/* somebody who requests observer channels: a session or the simulation */
class c_network_channel_owner
{
public:
	c_network_channel_owner()
	{
	}

	virtual bool desire_channel_heartbeat(long observer_index) const = 0;
	virtual bool channel_is_load_bearing(long observer_index) const = 0;
	virtual bool attempt_channel_reconnection(long observer_index, bool ever_connected) const = 0;
	virtual void notify_channel_connection(long observer_index, unsigned long connection_identifier, bool connected) = 0;
	virtual void notify_channel_died(long observer_index) = 0;
	virtual long get_peer_index(long observer_index) = 0;
};

class c_network_observer : public c_network_channel_observer_interface
{
private:
	enum e_observer_flags
	{
		_observer_initiate_connection_bit = 0,
		_observer_owners_connected_bit,
		_observer_ever_connected_bit,
		_observer_qos_complete_bit,
		_observer_qos_successful_bit,
		k_observer_flag_count
	};

	struct s_observer_owner
	{
		c_network_channel_owner *owner;
		long secure_key_slot;
		long address_platform;
		s_transport_secure_identifier key_id;
		s_transport_secure_key key;
	};

	struct s_stream_parameters
	{
		bool active;
		bool is_load_bearing;
		bool is_simulation;
		bool is_simulation_authority;
		bool is_simulation_client;
		long current_bandwidth_bps;
		long current_window_size_bytes;
		real current_packet_rate;
		bool current_packet_rate_limiting;
		bool period_bandwidth_restricted;
		bool period_window_restricted;
		long period_transmission_bytes;
		long period_throughput_bytes;
		long latency_average_msec;
		long current_rtt;
		long current_rtt_interval;
		long packet_loss_count;
		unsigned long packet_loss_history;
		bool throttled;
		unsigned long throttle_timestamp;
		long throttle_rtt;
		long throttle_restore_bps;
		long throttle_restore_window_size;
		real throttle_restore_packet_rate;
		long throttle_cookie_count;
		long expansion_state;
		unsigned long cautious_timestamp;
		unsigned long last_acknowledgement_timestamp;
		unsigned long last_growth_attempt_timestamp;
		long known_good_rtt_blocking_events;
		long known_good_rtt;
		bool growth_baseline_valid;
		long growth_baseline_bps;
		long growth_baseline_window_size;
		real growth_baseline_packet_rate;
		long growth_baseline_rtt;
		long growth_baseline_throughput_bps;
		bool ever_bandwidth_restricted;
		bool ever_packet_rate_limiting;
		bool ever_window_restricted;
		long recent_period_transmission_bps;
		long recent_period_throughput_bps;
		long limited_period_count;
		long unlimited_period_count;
	};

	struct s_channel_observer
	{
		s_channel_observer()
		{
		}

		long state;
		unsigned long state_entry_timestamp;
		byte flags;
		byte owner_flags;
		short connection_attempts;
		long network_channel_index;
		unsigned long owner_connection_identifier;
		s_transport_secure_address remote_secure_address;
		unsigned long secure_connection_discarded_owner_mask;
		long secure_connection_owner;
		long secure_connection_key_slot;
		s_transport_secure_identifier secure_connection_identifier;
		s_transport_secure_key secure_connection_key;
		transport_address secure_connection_address;
		long qos_attempt_index;
		s_transport_qos_result qos_result;
		unsigned long last_inactive_timestamp;
		unsigned long undesired_connection_timestamp;
		unsigned long undesired_connection_empty_timestamp;
		long unknownA0; /* no code of the game names it */
		c_network_time_statistics received_bytes_statistics;
		c_network_window_statistics packet_round_trip_statistics;
		c_network_time_statistics transmitted_bytes_statistics;
		c_network_time_statistics acknowledged_bytes_statistics;
		c_network_window_statistics packet_loss_statistics;
		c_network_window_statistics packet_warning_statistics;
		long bandwidth_event_period_count;
		long bandwidth_event_sample_count;
		long bandwidth_event_minimum_bps;
		long bandwidth_event_maximum_bps;
		long bandwidth_event_previous_maximum_bps;
		long bandwidth_event_counters[k_observer_bandwidth_event_count];
		unsigned long last_packet_slot_timestamp;
		__int64 last_packet_slot_absolute_time;
		long target_bandwidth_bps;
		real target_packet_rate;
		long target_packet_window_bytes;
		s_stream_parameters stream;
		unsigned __int64 message_backlog_mask;
	};

public:
	c_network_observer()
	{
		m_link = NULL;
		m_message_types = NULL;
		csmemset(m_owners, 0, sizeof(m_owners));
	}

	~c_network_observer()
	{
	}

	virtual void notify_channel_packet_sent(long channel_index, long bytes_on_wire, bool desired_more_bandwidth);
	virtual void notify_channel_packet_received(long channel_index, long bytes_on_wire);
	virtual void notify_channel_packet_acknowledged(long channel_index, long bytes_on_wire, long round_trip_msec);
	virtual void notify_channel_packet_delivered(long channel_index, bool delivered, bool warning);
	virtual void output_channel_state(long channel_index);
	virtual bool channel_should_send_packet(
		long channel_index,
		bool immediate_data_available,
		bool delay_safe_data_available,
		bool data_requires_acknowledgement,
		bool *out_send_sequenced_packet,
		bool *out_force_fill_packet,
		long *out_game_data_size_bytes,
		long *out_voice_data_size_bytes,
		long voice_data_buffer_size,
		void *voice_data_buffer);

	static char const *get_owner_type_string(e_network_observer_owner owner_type);
	static char const *get_expansion_state_string(long expansion_state);

	bool initialize_observer(
		c_network_link *link,
		c_network_message_type_collection *message_types,
		c_network_message_gateway *message_gateway,
		s_observer_configuration const *configuration);
	void destroy_observer();
	void register_owner(e_network_observer_owner owner_type, c_network_channel_owner *owner);
	void set_owner_secure_key(
		e_network_observer_owner owner_type,
		long secure_key_slot,
		long address_platform,
		s_transport_secure_identifier const *key_id,
		s_transport_secure_key const *key);
	void deregister_owner(e_network_observer_owner owner_type, c_network_channel_owner *owner);
	void set_online_network_environment(bool online_environment);
	void set_estimated_bandwidth(long bandwidth_estimate_bps, bool bandwidth_based_on_measurement);
	void reset_bandwidth();
	bool get_bandwidth_results(long *bandwidth_successful_bps, real *bandwidth_satiation_fraction, long *bandwidth_unsafe_bps) const;
	long observer_channel_request(e_network_observer_owner owner_type, s_transport_secure_address const *remote_secure_address);
	void observer_channel_get_secure_address(e_network_observer_owner owner_type, long observer_index, s_transport_secure_address *secure_address) const;
	long observer_channel_get_network_channel(e_network_observer_owner owner_type, long observer_index) const;
	long observer_channel_find_by_network_channel(e_network_observer_owner owner_type, long channel_index) const;
	long observer_channel_find_by_machine_identifier(e_network_observer_owner owner_type, s_transport_unique_identifier const *remote_identifier) const;
	bool owns_network_channel(long channel_index) const;
	void observer_channel_release(e_network_observer_owner owner_type, long observer_index);
	void monitor();
	long observer_channel_iterate(e_network_observer_owner owner_type, long observer_index) const;
	void observer_channel_reset(e_network_observer_owner owner_type, long observer_index);
	void observer_channel_send_message(
		e_network_observer_owner owner_type,
		long observer_index,
		bool out_of_band,
		long message_type,
		long message_size,
		void const *message_payload);
	void observer_channel_set_remote_host_name(e_network_observer_owner owner_type, long observer_index, char const *remote_host_name);
	bool voice_data_available(long observer_index, bool potentially_available, long *voice_bytes_available) const;
	long voice_data_build(long observer_index, long max_size, void *voice_data_buffer) const;
	bool observer_channel_backlogged(e_network_observer_owner owner_type, long observer_index, long message_type) const;
	void observer_channel_set_waiting_on_backlog(e_network_observer_owner owner_type, long observer_index, long message_type);
	bool observer_channel_get_waiting_on_backlog(e_network_observer_owner owner_type, long observer_index, long message_type);
	void observer_channel_get_bandwidth_events(e_network_observer_owner owner_type, long observer_index, long bandwidth_event_type_count, long *bandwidth_event_counters) const;
	bool observer_channel_currently_alive(e_network_observer_owner owner_type, long observer_index) const;
	bool observer_channel_get_last_receive_activity(e_network_observer_owner owner_type, long observer_index, unsigned long *last_receive_activity) const;
	void observer_channel_initiate_connection(e_network_observer_owner owner_type, long observer_index);
	bool observer_channel_secure_connection_established(e_network_observer_owner owner_type, long observer_index) const;
	void handle_connect_request(transport_address const *incoming_address, s_network_message_connect_request const *message);
	void destroy_channels();
	void recreate_channels();
	bool get_simple_status(long observer_index, long *current_rtt_msec, real *current_packet_rate, long *current_throughput_bps, long *current_packet_loss_percentage);
	bool get_global_status(long *estimated_bps, bool *estimated_bandwidth_reliable, long *maximum_throughput_bps, long *congestion_bps, real *transmission_rate, long *transmission_bps);
	bool get_observer_status(
		long observer_index,
		char const **channel_name,
		char const **state_string,
		char const **brief_state_string,
		real *target_packet_rate,
		long *target_bandwidth_bps,
		long *target_packet_window_bytes,
		real *packets_received_per_second,
		real *incoming_bandwidth_bps,
		real *packets_transmitted_per_second,
		real *outgoing_bandwidth_bps,
		long *outgoing_window_size_packets,
		long *outgoing_window_size_bytes,
		long *flood_window_size,
		real *flood_window_aperture_seconds,
		real *flood_window_loss_percentage,
		real *flood_window_latency_average_msec,
		real *flood_window_warning_fraction,
		char const **expansion_state_string,
		long *known_good_rtt,
		long *known_good_rtt_blocking_events,
		long *current_rtt,
		long *current_transmission_bps,
		long *current_throughput_bps,
		bool *throttled,
		long *throttle_restore_bps,
		long *throttle_restore_window_size,
		real *throttle_restore_packet_rate,
		long *throttle_cookie_count,
		bool *growing,
		bool *growth_baseline_valid,
		long *growth_baseline_bps,
		long *growth_baseline_window_size,
		real *growth_baseline_packet_rate,
		long *growth_baseline_rtt,
		long *growth_baseline_throughput_bps);
	bool format_observer_status(long observer_index, char *buffer, long buffer_size);
	char const *get_name(long observer_index) const;

	bool observer_channel_connected(e_network_observer_owner owner_type, long observer_index) const
	{
		s_channel_observer const *observer = get_observer(owner_type, observer_index);
		return observer->state == _observer_state_connected;
	}

	bool observer_channel_dead(e_network_observer_owner owner_type, long observer_index) const
	{
		s_channel_observer const *observer = get_observer(owner_type, observer_index);
		return observer->state == _observer_state_dead;
	}

	bool observer_channel_get_qos_result(e_network_observer_owner owner_type, long observer_index, s_transport_qos_result *qos_result) const
	{
		s_channel_observer const *channel_observer = get_observer(owner_type, observer_index);
		bool result = false;
		if (TEST_BIT(channel_observer->flags, _observer_qos_successful_bit))
		{
			*qos_result = channel_observer->qos_result;
			result = true;
		}
		return result;
	}

private:
	s_channel_observer *get_observer(e_network_observer_owner owner_type, long observer_index)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];

		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 580, observer_index>=0 && observer_index<k_network_maximum_observers);
		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 581, owner_type>=0 && owner_type<k_network_observer_owner_count);
		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 584, observer->state>_observer_state_none && observer->state<k_observer_state_count);
		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 585, TEST_BIT(observer->owner_flags, owner_type));

		return observer;
	}

	s_channel_observer const *get_observer(e_network_observer_owner owner_type, long observer_index) const
	{
		s_channel_observer const *observer = &m_channel_observers[observer_index];

		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 597, observer_index>=0 && observer_index<k_network_maximum_observers);
		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 598, owner_type>=0 && owner_type<k_network_observer_owner_count);
		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 601, observer->state>_observer_state_none && observer->state<k_observer_state_count);
		match_assert("e:\\h2v\\main\\source\\networking\\session\\network_observer.h", 602, TEST_BIT(observer->owner_flags, owner_type));

		return observer;
	}

	long allocate_observer(e_network_observer_owner owner_type, s_transport_secure_address const *remote_secure_address);
	void clear_observer(long observer_index);
	void release_observer(long observer_index);
	long find_observer_by_channel(long channel_index) const;
	bool update_observer_existence(long observer_index);
	void update_observer_secure_state(long observer_index);
	void update_observer_connection_state(long observer_index);
	void change_observer_state(long observer_index, long new_state);
	void update_observer_timeout(long observer_index);
	void update_observer_qos(long observer_index);
	bool update_undesired_connection_timers(long observer_index, long channel_closure_reason);
	void clear_undesired_connection_timers(long observer_index);
	void update_observer_connection_initiation(long observer_index);
	bool observer_desires_heartbeat(long observer_index) const;
	void adjust_bandwidth();
	void record_throughput_bandwidth(long throughput_bps, long stream_count, long satiated_stream_count, long period_duration_msec, char const *stream_description);
	void record_congestion_bandwidth(long bandwidth_bps, bool congested);
	real packet_rate_get_maximum_given_bandwidth_bps(long bandwidth_bps, bool is_simulation, bool is_client) const;
	long packet_rate_get_required_bandwidth_bps(real packet_rate, bool is_simulation) const;
	real packet_rate_maximum() const;
	bool packet_rate_is_limiting(real packet_rate, bool is_load_bearing, bool is_simulation, bool is_client) const;
	real packet_rate_increase(real packet_rate, bool is_client) const;
	long packet_window_get_ideal_size(long rtt_msec, long bandwidth_bps, real packet_rate, long *out_packet_count, long *out_packet_size) const;
	bool acquire_secure_connection(long observer_index);
	bool build_secure_connection(
		e_network_observer_owner owner_type,
		s_transport_secure_address const *remote_secure_address,
		long *secure_connection_key_slot,
		s_transport_secure_identifier *secure_connection_identifier,
		s_transport_secure_key *secure_connection_key,
		transport_address *secure_connection_address) const;
	void discard_secure_connection(long observer_index, bool connection_failed, long channel_closure_reason);
	long get_secure_connection_status(long observer_index) const;
	void stream_update();
	void stream_initialize(long observer_index);
	void stream_dispose(long observer_index);
	void stream_update_period();
	void stream_begin_new_period();
	void stream_end_current_period(bool abort_growth, bool congested);
	long stream_get_current_throughput_bps(long observer_index);
	long stream_get_current_transmission_bps(long observer_index);
	long stream_get_current_latency_threshold(long observer_index, bool growing);
	void stream_set_parameters(long observer_index, long bandwidth_bps, long window_size_bytes, real packet_rate);
	void stream_packet_bandwidth_restricted(long observer_index);
	void stream_packet_window_restricted(long observer_index);
	void stream_packet_sent(long observer_index, long bytes_on_wire);
	void stream_packet_acknowledged(long observer_index, long bytes_on_wire, long round_trip_msec, long latency_average_msec);
	void stream_packet_retired(long observer_index, bool delivered);
	void stream_throttle(long observer_index);
	void stream_congestion(long observer_index);
	void stream_backoff(long observer_index, bool cause_congestion);
	void stream_monitor(long observer_index);
	void stream_expansion_become_cautious(long observer_index);
	void stream_expansion_exit_cautious(long observer_index);
	bool stream_expansion_initiate_growth(long observer_index, bool *out_maximum_growth);
	void stream_expansion_abort_growth(long observer_index);
	void stream_expansion_blocked_by_rtt(long observer_index);
	long stream_expansion_evaluate_growth(long observer_index);
	void stream_expansion_accept_growth(long observer_index);
	real stream_expansion_calculate_desire(long observer_index);
	void stream_expansion_decide_state(long observer_index);
	void stream_expansion_finalize_state(long observer_index);
	void update_voice_repeater_use();
	void update_voice_channel_count();
	void stream_bandwidth_events_initialize(long observer_index);
	void stream_bandwidth_events_record_disconnection(long observer_index);
	void stream_bandwidth_events_record_period(long observer_index, long transmission_bps, long throughput_bps);

	c_network_link *m_link;
	c_network_message_gateway *m_message_gateway;
	c_network_message_type_collection *m_message_types;
	s_observer_configuration const *m_configuration;
	s_observer_owner m_owners[k_network_observer_owner_count];
	s_channel_observer m_channel_observers[k_network_maximum_observers];
	bool m_online_network_environment;
	bool m_bandwidth_estimate_reliable;
	long m_bandwidth_estimated_bps;
	long m_bandwidth_maximum_throughput_bps;
	long m_bandwidth_congestion_bps;
	unsigned long m_bandwidth_satiation_timestamp;
	bool m_bandwidth_satiation_setting;
	long m_bandwidth_satiation_count[2];
	long m_bandwidth_known_good_kbps;
	long m_bandwidth_known_bad_kbps;
	long m_bandwidth_target_kbps;
	c_network_time_statistics m_bandwidth_statistics;
	unsigned long m_bandwidth_adjust_timestamp;
	unsigned long m_bandwidth_flood_backoff_timestamp;
	long m_bandwidth_clear_check_count;
	long m_bandwidth_flood_check_count;
	bool m_allocated_packet_rate_limiting;
	long m_allocated_observer_count;
	long m_allocated_bandwidth_bps;
	real m_allocated_rate_authority;
	real m_allocated_rate_client;
	unsigned long m_stream_reset_timestamp;
	unsigned long m_stream_expansion_timestamp;
	unsigned long m_stream_congestion_offender_timestamp;
	unsigned long m_stream_period_start_timestamp;
	bool m_stream_period_restart_flag;
	bool m_stream_period_restart_abort_expansion_flag;
	bool m_stream_period_restart_record_congestion_flag;
	long m_stream_period_growth_initiated_count;
	long m_stream_period_growth_maximum_count;
};

#endif // __NETWORK_OBSERVER_H__
