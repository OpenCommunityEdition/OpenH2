#ifndef __NETWORK_SIMULATION_H__
#define __NETWORK_SIMULATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/ring_buffer.h"
#include "networking/network_statistics.h"
#include "networking/transport/transport.h"

/* ---------- types */

struct s_network_simulation_parameters
{
	bool enabled;
	long latency_base_msec;
	long latency_variation_magnitude_msec;
	long latency_variation_period_msec;
	long latency_random_msec;
	long latency_spike_chance_ppt;
	long latency_spike_amount_msec;
	long latency_spike_duration_msec;
	long loss_base_amount_ppt;
	long loss_spike_chance_ppt;
	long loss_spike_amount_ppt;
	long loss_spike_duration_msec;
	long bandwidth_limit_incoming_kbps;
	long bandwidth_limit_incoming_buffer_kbytes;
	long bandwidth_limit_outgoing_kbps;
	long bandwidth_limit_outgoing_buffer_kbytes;
};

class c_network_simulation_state
{
public:
	c_network_simulation_state()
	{
	}

	~c_network_simulation_state()
	{
	}

	bool m_latency_spiking;
	bool m_loss_spiking;
	unsigned long m_latency_variation_period_timestamp;
	unsigned long m_latency_spike_end_timestamp;
	unsigned long m_loss_spike_end_timestamp;
	unsigned long m_last_spike_check_timestamp;
	bool m_last_incoming_packet_lost;
	bool m_last_outgoing_packet_lost;
	long m_last_incoming_packet_latency_msec;
	long m_last_outgoing_packet_latency_msec;
	long m_last_latency_variation_msec;
	long m_total_packet_received_count;
	long m_total_packet_sent_count;
	long m_total_packet_lost_count;
	long m_total_latency_packet_count;
	long m_total_latency_min_msec;
	long m_total_latency_max_msec;
	long m_total_latency_sum_msec;
	c_network_time_statistics m_bandwidth_incoming_stats;
	c_network_time_statistics m_bandwidth_outgoing_stats;
	real m_current_bandwidth_incoming_kbps;
	real m_current_bandwidth_outgoing_kbps;
	long m_current_bandwidth_incoming_buffer_bytes;
	long m_current_bandwidth_outgoing_buffer_bytes;
	unsigned long m_last_bandwidth_incoming_timestamp;
	unsigned long m_last_bandwidth_outgoing_timestamp;
};

class c_network_simulation_queue
{
public:
	c_network_simulation_queue() :
		m_packets(k_network_simulation_maximum_packets),
		m_packet_storage(NULL)
	{
		m_payload_storage = NULL;
	}

	~c_network_simulation_queue()
	{
	}

	bool initialize_queue();
	void destroy_queue();
	static bool get_packet_delivery(s_network_simulation_parameters const *parameters, c_network_simulation_state *state, unsigned long current_timestamp, long packet_size_on_wire, bool incoming_packet, unsigned long *delivery_timestamp);
	static void reset_simulation_state(s_network_simulation_parameters const *parameters, c_network_simulation_state *state, unsigned long current_timestamp);
	static void update_simulation_state(s_network_simulation_parameters const *parameters, c_network_simulation_state *state, unsigned long current_timestamp);
	static void start_latency_spike(s_network_simulation_parameters const *parameters, c_network_simulation_state *state, unsigned long current_timestamp);
	static void start_loss_spike(s_network_simulation_parameters const *parameters, c_network_simulation_state *state, unsigned long current_timestamp);
	long full_percentage() const;
	bool empty() const;
	bool could_add_packet(long packet_data_length) const;
	void queue_packet(unsigned long delivery_timestamp, long packet_mode, transport_address const *address, long packet_data_length, void const *packet_data);
	bool dequeue_packet(unsigned long current_timestamp, bool force_dequeue, long *packet_mode, transport_address *address, long *packet_data_length, byte *packet_buffer, long packet_buffer_size);

private:
	static long const k_network_simulation_maximum_packets = 1024;
	static long const k_network_simulation_payload_buffer_size = 0x10000;

	enum
	{
		_network_simulated_packet_delivered_bit = 0,
		k_network_simulated_packet_flag_count,
	};

	struct s_network_simulated_packet
	{
		unsigned long delivery_timestamp;
		short packet_mode;
		word packet_flags;
		transport_address address;
		long payload_length;
		long payload_block_index;
	};

	c_ring_buffer m_packets;
	s_network_simulated_packet *m_packet_storage;
	c_ring_stream m_payload;
	byte *m_payload_storage;
};

#endif // __NETWORK_SIMULATION_H__
