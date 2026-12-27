#ifndef __NETWORK_SIMULATION_H__
#define __NETWORK_SIMULATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/ring_buffer.h"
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
};

struct s_network_simulation_state
{
	bool latency_spiking;
	bool loss_spiking;
	unsigned long latency_variation_period_timestamp;
	unsigned long latency_spike_end_timestamp;
	unsigned long loss_spike_end_timestamp;
	unsigned long last_spike_check_timestamp;
	bool last_incoming_packet_lost;
	bool last_outgoing_packet_lost;
	long last_incoming_packet_latency_msec;
	long last_outgoing_packet_latency_msec;
	long last_latency_variation_msec;
	long total_packet_received_count;
	long total_packet_sent_count;
	long total_packet_lost_count;
	long total_latency_packet_count;
	long total_latency_min_msec;
	long total_latency_max_msec;
	long total_latency_sum_msec;
};

class c_network_simulation_queue
{
public:
	c_network_simulation_queue() :
		m_packets(k_network_simulation_maximum_packets),
		m_payload(k_network_simulation_payload_buffer_size, m_payload_storage, true)
	{
	}

	~c_network_simulation_queue()
	{
	}

	static bool get_packet_delivery(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp, bool incoming_packet, unsigned long *delivery_timestamp);
	static void reset_simulation_state(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp);
	static void update_simulation_state(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp);
	static void start_latency_spike(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp);
	static void start_loss_spike(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp);
	long full_percentage() const;
	bool empty() const;
	bool could_add_packet(long packet_data_length) const;
	void queue_packet(unsigned long delivery_timestamp, long packet_mode, transport_address const *address, long packet_data_length, void const *packet_data);
	bool dequeue_packet(unsigned long current_timestamp, bool force_dequeue, long *packet_mode, transport_address *address, long *packet_data_length, byte *packet_buffer, long packet_buffer_size);

private:
	static long const k_network_simulation_maximum_packets = 1024;
	static long const k_network_simulation_payload_buffer_size = 0x10000;

	struct s_network_simulated_packet
	{
		unsigned long delivery_timestamp;
		long packet_mode;
		transport_address address;
		long payload_length;
		long payload_block_index;
	};

	c_ring_buffer m_packets;
	s_network_simulated_packet m_packet_storage[k_network_simulation_maximum_packets];
	c_ring_stream m_payload;
	byte m_payload_storage[k_network_simulation_payload_buffer_size];
};

#endif // __NETWORK_SIMULATION_H__
