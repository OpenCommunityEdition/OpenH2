/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_simulation.h"
#include "networking/network_time.h"

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\networking\\delivery\\network_simulation.cpp"

/* ---------- public code */

bool c_network_simulation_queue::get_packet_delivery(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp, bool incoming_packet, unsigned long *delivery_timestamp)
{
	long latency_msec;
	long latency_variation_msec;
	long loss_chance;
	bool packet_lost;

	match_assert(THIS_FILE, 30, parameters);
	match_assert(THIS_FILE, 31, state);

	if (state->latency_spiking)
	{
		latency_msec = parameters->latency_spike_amount_msec;
	}
	else
	{
		latency_msec = parameters->latency_base_msec;
	}

	if (parameters->latency_variation_magnitude_msec > 0 && parameters->latency_variation_period_msec > 0)
	{
		long variation_msec = network_time_difference_msec(state->latency_variation_period_timestamp, current_timestamp) % parameters->latency_variation_period_msec;
		latency_variation_msec = real_to_long_round((real)parameters->latency_variation_magnitude_msec *
			sin((real)variation_msec * (2.0f * _pi) / (real)parameters->latency_variation_period_msec));
	}
	else
	{
		latency_variation_msec = 0;
	}
	latency_msec += latency_variation_msec;

	if (parameters->latency_random_msec > 0)
	{
		latency_msec += _random_range(
			get_global_local_random_seed_address(),
			THIS_FILE,
			64,
			(short)-parameters->latency_random_msec,
			(short)parameters->latency_random_msec);
	}

	latency_msec /= 2;

	loss_chance = state->loss_spiking ? parameters->loss_spike_amount_ppt : parameters->loss_base_amount_ppt;

	*delivery_timestamp = current_timestamp + latency_msec;
	packet_lost = !incoming_packet && _real_random(get_global_local_random_seed_address(), THIS_FILE, 75) < (real)loss_chance / 1000.0f;

	state->last_latency_variation_msec = latency_variation_msec;

	if (incoming_packet)
	{
		state->last_incoming_packet_lost = packet_lost;
		state->last_incoming_packet_latency_msec = latency_msec;
	}
	else
	{
		state->last_outgoing_packet_lost = packet_lost;
		state->last_outgoing_packet_latency_msec = latency_msec;
	}

	if (packet_lost)
	{
		state->total_packet_lost_count++;
	}
	else
	{
		state->total_latency_packet_count++;
		state->total_latency_sum_msec += latency_msec;
		state->total_latency_min_msec = MIN(latency_msec, state->total_latency_min_msec);
		state->total_latency_max_msec = MAX(latency_msec, state->total_latency_max_msec);
		if (incoming_packet)
		{
			state->total_packet_received_count++;
		}
		else
		{
			state->total_packet_sent_count++;
		}
	}

	return !packet_lost;
}

void c_network_simulation_queue::reset_simulation_state(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp)
{
	csmemset(state, 0, sizeof(s_network_simulation_state));
	state->latency_variation_period_timestamp = current_timestamp;
	state->latency_spike_end_timestamp = current_timestamp;
	state->loss_spike_end_timestamp = current_timestamp;
	state->last_spike_check_timestamp = current_timestamp;
	state->total_latency_min_msec = 9999;
}

void c_network_simulation_queue::update_simulation_state(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 136, parameters);
	match_assert(THIS_FILE, 137, state);

	if (parameters->enabled)
	{
		if (state->latency_spiking && network_time_difference_msec(current_timestamp, state->latency_spike_end_timestamp) <= 0)
		{
			state->latency_spiking = false;
		}
		if (state->loss_spiking && network_time_difference_msec(current_timestamp, state->loss_spike_end_timestamp) <= 0)
		{
			state->loss_spiking = false;
		}

		if (network_time_difference_msec(state->last_spike_check_timestamp, current_timestamp) >= 1000)
		{
			if (!state->latency_spiking && parameters->latency_spike_duration_msec > 0)
			{
				if (_real_random(
						get_global_local_random_seed_address(),
						THIS_FILE,
						159) < (real)parameters->latency_spike_chance_ppt / 1000.0f)
				{
					state->latency_spiking = true;
					state->latency_spike_end_timestamp = current_timestamp + parameters->latency_spike_duration_msec;
				}
			}
			if (!state->loss_spiking && parameters->loss_spike_duration_msec > 0)
			{
				if (_real_random(
						get_global_local_random_seed_address(),
						THIS_FILE,
						167) < (real)parameters->loss_spike_chance_ppt / 1000.0f)
				{
					state->loss_spiking = true;
					state->loss_spike_end_timestamp = current_timestamp + parameters->loss_spike_duration_msec;
				}
			}
			state->last_spike_check_timestamp = current_timestamp;
		}

		if (parameters->latency_variation_period_msec > 0 &&
			network_time_difference_msec(state->latency_variation_period_timestamp, current_timestamp) >= parameters->latency_variation_period_msec)
		{
			state->latency_variation_period_timestamp += parameters->latency_variation_period_msec;
		}
	}
}

void c_network_simulation_queue::start_latency_spike(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 194, parameters);
	match_assert(THIS_FILE, 195, state);

	state->latency_spiking = true;
	state->latency_spike_end_timestamp = current_timestamp + parameters->latency_spike_duration_msec;
	state->last_spike_check_timestamp = current_timestamp;
}

void c_network_simulation_queue::start_loss_spike(s_network_simulation_parameters const *parameters, s_network_simulation_state *state, unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 210, parameters);
	match_assert(THIS_FILE, 211, state);

	state->loss_spiking = true;
	state->loss_spike_end_timestamp = current_timestamp + parameters->loss_spike_duration_msec;
	state->last_spike_check_timestamp = current_timestamp;
}

long c_network_simulation_queue::full_percentage() const
{
	long packet_percentage = (100 * m_packets.count()) / m_packets.size();
	long payload_percentage = (100 * m_payload.current_size()) / m_payload.size();

	return MAX(packet_percentage, payload_percentage);
}

bool c_network_simulation_queue::empty() const
{
	return m_packets.empty();
}

bool c_network_simulation_queue::could_add_packet(long packet_data_length) const
{
	return !m_packets.full() && m_payload.can_add_block(packet_data_length);
}

void c_network_simulation_queue::queue_packet(unsigned long delivery_timestamp, long packet_mode, transport_address const *address, long packet_data_length, void const *packet_data)
{
	match_assert(THIS_FILE, 254, address);
	match_assert(THIS_FILE, 255, packet_data_length>0);
	match_assert(THIS_FILE, 256, packet_data);

	if (could_add_packet(packet_data_length))
	{
		long packet_index = m_packets.add_element();
		match_assert(THIS_FILE, 263, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);
		m_packet_storage[packet_index].delivery_timestamp = delivery_timestamp;
		m_packet_storage[packet_index].packet_mode = packet_mode;
		m_packet_storage[packet_index].address = *address;
		m_packet_storage[packet_index].payload_length = packet_data_length;
		m_payload.add_block(packet_data_length, packet_data);
	}
	else
	{
		match_vwarn(THIS_FILE, 275, false, "network simulation queue overflowed, dropping packets");
	}
}

bool c_network_simulation_queue::dequeue_packet(unsigned long current_timestamp, bool force_dequeue, long *packet_mode, transport_address *address, long *packet_data_length, byte *packet_buffer, long packet_buffer_size)
{
	bool packet_dequeued = false;

	match_assert(THIS_FILE, 292, address);
	match_assert(THIS_FILE, 293, packet_data_length);
	match_assert(THIS_FILE, 294, packet_buffer);

	if (!m_packets.empty())
	{
		long packet_index = m_packets.first_element();
		match_assert(THIS_FILE, 301, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);

		long time_to_delivery = network_time_difference_msec(current_timestamp, m_packet_storage[packet_index].delivery_timestamp);
		if (force_dequeue || time_to_delivery <= 0)
		{
			long payload_length = m_packet_storage[packet_index].payload_length;
			match_assert(THIS_FILE, 309, packet_buffer_size>=payload_length);
			*packet_mode = m_packet_storage[packet_index].packet_mode;
			*address = m_packet_storage[packet_index].address;
			*packet_data_length = payload_length;
			m_packets.remove_element();
			m_payload.remove_block(payload_length, packet_buffer);
			packet_dequeued = true;
		}
	}

	return packet_dequeued;
}
