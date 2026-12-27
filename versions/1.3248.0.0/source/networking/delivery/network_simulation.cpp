#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_simulation.h"
#include "networking/network_event.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"

void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);

#undef memset

/* ---------- constants */

enum
{
	k_kilo = 1024,
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_simulation.cpp"

/* ---------- public code */

void c_network_simulation_queue::destroy_queue()
{
	if (m_payload.attached())
	{
		m_payload.detach();
	}
	if (m_packet_storage != NULL)
	{
		debug_free(m_packet_storage, THIS_FILE, 52);
		m_packet_storage = NULL;
	}
	if (m_payload_storage != NULL)
	{
		debug_free(m_payload_storage, THIS_FILE, 58);
		m_payload_storage = NULL;
	}
}

void c_network_simulation_queue::update_simulation_state(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 267, parameters);
	match_assert(THIS_FILE, 268, state);

	if (parameters->enabled)
	{
		if (state->m_latency_spiking && network_time_difference_msec(current_timestamp, state->m_latency_spike_end_timestamp) <= 0)
		{
			state->m_latency_spiking = false;
		}
		if (state->m_loss_spiking && network_time_difference_msec(current_timestamp, state->m_loss_spike_end_timestamp) <= 0)
		{
			state->m_loss_spiking = false;
		}

		if (network_time_difference_msec(state->m_last_spike_check_timestamp, current_timestamp) >= 1000)
		{
			if (!state->m_latency_spiking && parameters->latency_spike_duration_msec > 0)
			{
				if (_real_random(
						get_local_random_seed_address(),
						NULL,
						THIS_FILE,
						290) < (real)parameters->latency_spike_chance_ppt / 1000.0f)
				{
					state->m_latency_spiking = true;
					state->m_latency_spike_end_timestamp = current_timestamp + parameters->latency_spike_duration_msec;
				}
			}
			if (!state->m_loss_spiking && parameters->loss_spike_duration_msec > 0)
			{
				if (_real_random(
						get_local_random_seed_address(),
						NULL,
						THIS_FILE,
						298) < (real)parameters->loss_spike_chance_ppt / 1000.0f)
				{
					state->m_loss_spiking = true;
					state->m_loss_spike_end_timestamp = current_timestamp + parameters->loss_spike_duration_msec;
				}
			}
			state->m_last_spike_check_timestamp = current_timestamp;
		}

		if (parameters->latency_variation_period_msec > 0 &&
			network_time_difference_msec(state->m_latency_variation_period_timestamp, current_timestamp) >= parameters->latency_variation_period_msec)
		{
			state->m_latency_variation_period_timestamp += parameters->latency_variation_period_msec;
		}
	}
}

void c_network_simulation_queue::start_latency_spike(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 325, parameters);
	match_assert(THIS_FILE, 326, state);

	state->m_latency_spiking = true;
	state->m_latency_spike_end_timestamp = current_timestamp + parameters->latency_spike_duration_msec;
	state->m_last_spike_check_timestamp = current_timestamp;
}

void c_network_simulation_queue::start_loss_spike(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 341, parameters);
	match_assert(THIS_FILE, 342, state);

	state->m_loss_spiking = true;
	state->m_loss_spike_end_timestamp = current_timestamp + parameters->loss_spike_duration_msec;
	state->m_last_spike_check_timestamp = current_timestamp;
}

long c_network_simulation_queue::full_percentage() const
{
	long packet_percentage = (100 * m_packets.count()) / m_packets.size();
	long payload_percentage = (100 * m_payload.current_size()) / m_payload.size();

	return MAX(packet_percentage, payload_percentage);
}

bool c_network_simulation_queue::could_add_packet(
	long packet_data_length) const
{
	return !m_packets.full() && m_payload.can_add_block(packet_data_length);
}

bool c_network_simulation_queue::dequeue_packet(
	unsigned long current_timestamp,
	bool force_dequeue,
	long *packet_mode,
	transport_address *address,
	long *packet_data_length,
	byte *packet_buffer,
	long packet_buffer_size)
{
	bool packet_dequeued = false;

	match_assert(THIS_FILE, 424, address);
	match_assert(THIS_FILE, 425, packet_data_length);
	match_assert(THIS_FILE, 426, packet_buffer);

	if (!m_packets.empty())
	{
		long first_packet_index = m_packets.first_element();
		long packet_count = m_packets.count();
		long packet_num;
		for (packet_num = 0; packet_num < packet_count; packet_num++)
		{
			long packet_index = (first_packet_index + packet_num) % m_packets.size();
			s_network_simulated_packet *packet = &m_packet_storage[packet_index];
			match_assert(THIS_FILE, 439, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);
			if (!TEST_BIT(packet->packet_flags, _network_simulated_packet_delivered_bit))
			{
				long time_to_delivery = network_time_difference_msec(current_timestamp, packet->delivery_timestamp);
				if (force_dequeue || time_to_delivery <= 0)
				{
					match_assert(THIS_FILE, 448, packet_buffer_size>=packet->payload_length);
					*packet_mode = packet->packet_mode;
					*address = packet->address;
					*packet_data_length = packet->payload_length;
					m_payload.retrieve_block(packet->payload_block_index, packet->payload_length, packet_buffer);
					SET_FLAG(packet->packet_flags, _network_simulated_packet_delivered_bit, true);
					packet_dequeued = true;
					break;
				}
			}
		}

		while (!m_packets.empty())
		{
			long packet_index = m_packets.first_element();
			match_assert(THIS_FILE, 468, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);
			if (TEST_BIT(m_packet_storage[packet_index].packet_flags, _network_simulated_packet_delivered_bit))
			{
				m_payload.remove_block(m_packet_storage[packet_index].payload_length, NULL);
				m_packets.remove_element();
			}
			else
			{
				break;
			}
		}
	}

	return packet_dequeued;
}

bool c_network_simulation_queue::initialize_queue()
{
	bool success = true;

	m_packet_storage = (s_network_simulated_packet *)debug_malloc(
		k_network_simulation_maximum_packets * sizeof(s_network_simulated_packet),
		0,
		THIS_FILE,
		25,
		NULL,
		NULL,
		NULL);
	success = success && m_packet_storage != NULL;

	m_payload_storage = (byte *)debug_malloc(
		static_cast<size_t>(k_network_simulation_payload_buffer_size),
		0,
		THIS_FILE,
		28,
		NULL,
		NULL,
		NULL);
	success = success && m_payload_storage != NULL;

	if (success)
	{
		m_payload.set_enforcement(true);
		m_payload.attach(k_network_simulation_payload_buffer_size, m_payload_storage);
	}

	return success;
}

void c_network_simulation_queue::reset_simulation_state(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	memset(state, 0, sizeof(c_network_simulation_state));
	state->m_latency_variation_period_timestamp = current_timestamp;
	state->m_latency_spike_end_timestamp = current_timestamp;
	state->m_loss_spike_end_timestamp = current_timestamp;
	state->m_last_spike_check_timestamp = current_timestamp;
	state->m_total_latency_min_msec = 9999;
	state->m_bandwidth_incoming_stats.initialize(5000);
	state->m_bandwidth_outgoing_stats.initialize(5000);
	state->m_last_bandwidth_incoming_timestamp = current_timestamp;
	state->m_last_bandwidth_outgoing_timestamp = current_timestamp;
}

static __forceinline short simulation_random_range(
	unsigned long *seed,
	short lower_bound,
	short upper_bound)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\random_math.h", 170, seed);
	random_seed_debug(seed, "random_range", NULL, THIS_FILE, 168);
	return lower_bound + (((upper_bound - lower_bound) * (advance_random_seed(seed) >> 16)) >> 16);
}

bool c_network_simulation_queue::get_packet_delivery(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp,
	long packet_size_on_wire,
	bool incoming_packet,
	unsigned long *delivery_timestamp)
{
	long latency_variation_msec;
	bool packet_lost = false;
	long bandwidth_limit_kbps;
	long latency_msec;
	c_network_time_statistics *bandwidth_stats;
	long bandwidth_buffer_kbytes;
	long *bandwidth_buffer_size;
	unsigned long *bandwidth_update_timestamp;
	real *bandwidth_current_average_kbps;
	real current_bandwidth_kbps;

	match_assert(THIS_FILE, 85, parameters);
	match_assert(THIS_FILE, 86, state);

	if (state->m_latency_spiking)
	{
		latency_msec = parameters->latency_spike_amount_msec;
	}
	else
	{
		latency_msec = parameters->latency_base_msec;
	}

	if (incoming_packet)
	{
		bandwidth_limit_kbps = parameters->bandwidth_limit_incoming_kbps;
		bandwidth_buffer_kbytes = parameters->bandwidth_limit_incoming_buffer_kbytes;
		bandwidth_stats = &state->m_bandwidth_incoming_stats;
		bandwidth_buffer_size = &state->m_current_bandwidth_incoming_buffer_bytes;
		bandwidth_update_timestamp = &state->m_last_bandwidth_incoming_timestamp;
		bandwidth_current_average_kbps = &state->m_current_bandwidth_incoming_kbps;
	}
	else
	{
		bandwidth_limit_kbps = parameters->bandwidth_limit_outgoing_kbps;
		bandwidth_buffer_kbytes = parameters->bandwidth_limit_outgoing_buffer_kbytes;
		bandwidth_stats = &state->m_bandwidth_outgoing_stats;
		bandwidth_buffer_size = &state->m_current_bandwidth_outgoing_buffer_bytes;
		bandwidth_update_timestamp = &state->m_last_bandwidth_outgoing_timestamp;
		bandwidth_current_average_kbps = &state->m_current_bandwidth_outgoing_kbps;
	}

	if (bandwidth_limit_kbps > 0)
	{
		long bandwidth_drain_msec = network_time_difference_msec(*bandwidth_update_timestamp, current_timestamp);
		long bandwidth_drain_bytes = (bandwidth_drain_msec * bandwidth_limit_kbps * k_kilo) / 8000;
		bandwidth_drain_bytes = PIN(bandwidth_drain_bytes, 0, *bandwidth_buffer_size);
		*bandwidth_buffer_size -= bandwidth_drain_bytes;
		*bandwidth_update_timestamp = current_timestamp;

		if (*bandwidth_buffer_size + packet_size_on_wire < bandwidth_buffer_kbytes * k_kilo)
		{
			*bandwidth_buffer_size += packet_size_on_wire;
			latency_msec += (*bandwidth_buffer_size * 8 * 1000) / (bandwidth_limit_kbps * k_kilo);
		}
		else
		{
			packet_lost = true;
		}
	}

	if (parameters->latency_variation_magnitude_msec > 0 && parameters->latency_variation_period_msec > 0)
	{
		long variation_msec = network_time_difference_msec(state->m_latency_variation_period_timestamp, current_timestamp) % parameters->latency_variation_period_msec;
		latency_variation_msec = real_to_long_round((real)parameters->latency_variation_magnitude_msec *
			sinf((real)variation_msec * (2.0f * _pi) / (real)parameters->latency_variation_period_msec));
	}
	else
	{
		latency_variation_msec = 0;
	}
	latency_msec += latency_variation_msec;

	if (parameters->latency_random_msec > 0)
	{
		latency_msec += simulation_random_range(
			get_local_random_seed_address(),
			(short)-parameters->latency_random_msec,
			(short)parameters->latency_random_msec);
	}

	if (!incoming_packet)
	{
		long loss_chance = state->m_loss_spiking ? parameters->loss_spike_amount_ppt : parameters->loss_base_amount_ppt;
		if (_real_random(
				get_local_random_seed_address(),
				NULL,
				THIS_FILE,
				176) < (real)loss_chance / 1000.0f)
		{
			packet_lost = true;
		}
	}

	latency_msec /= 2;
	*delivery_timestamp = current_timestamp + latency_msec;

	bandwidth_stats->add_event(packet_size_on_wire);
	current_bandwidth_kbps = (bandwidth_stats->average_values_per_second() * 8.0f) / 1024.0f;
	if (incoming_packet)
	{
		state->m_current_bandwidth_incoming_kbps = current_bandwidth_kbps;
	}
	else
	{
		state->m_current_bandwidth_outgoing_kbps = current_bandwidth_kbps;
	}

	state->m_last_latency_variation_msec = latency_variation_msec;

	if (incoming_packet)
	{
		state->m_last_incoming_packet_lost = packet_lost;
		state->m_last_incoming_packet_latency_msec = latency_msec;
	}
	else
	{
		state->m_last_outgoing_packet_lost = packet_lost;
		state->m_last_outgoing_packet_latency_msec = latency_msec;
	}

	if (packet_lost)
	{
		state->m_total_packet_lost_count++;
	}
	else
	{
		state->m_total_latency_packet_count++;
		state->m_total_latency_sum_msec += latency_msec;
		state->m_total_latency_min_msec = MIN(latency_msec, state->m_total_latency_min_msec);
		state->m_total_latency_max_msec = MAX(latency_msec, state->m_total_latency_max_msec);
		if (incoming_packet)
		{
			state->m_total_packet_received_count++;
		}
		else
		{
			state->m_total_packet_sent_count++;
		}
	}

	return !packet_lost;
}

bool c_network_simulation_queue::empty() const
{
	return m_packets.empty();
}

void c_network_simulation_queue::queue_packet(
	unsigned long delivery_timestamp,
	long packet_mode,
	transport_address const *address,
	long packet_data_length,
	void const *packet_data)
{
	match_assert(THIS_FILE, 385, address);
	match_assert(THIS_FILE, 386, packet_data_length>0);
	match_assert(THIS_FILE, 387, packet_data);

	if (could_add_packet(packet_data_length))
	{
		long packet_index = m_packets.add_element();
		match_assert(THIS_FILE, 394, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);
		m_packet_storage[packet_index].delivery_timestamp = delivery_timestamp;
		m_packet_storage[packet_index].packet_mode = (short)packet_mode;
		m_packet_storage[packet_index].packet_flags = 0;
		m_packet_storage[packet_index].address = *address;
		m_packet_storage[packet_index].payload_length = packet_data_length;
		m_packet_storage[packet_index].payload_block_index = m_payload.add_block(packet_data_length, packet_data);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_critical, ("simulation: queue overflowed, dropping packets"));
	}
}
