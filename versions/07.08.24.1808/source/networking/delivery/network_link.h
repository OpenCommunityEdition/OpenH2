#ifndef __NETWORK_LINK_H__
#define __NETWORK_LINK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/delivery/network_simulation.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/transport/transport.h"

/* ---------- constants */

enum
{
	k_network_link_maximum_game_data_size = 1536,
	k_network_link_maximum_cleartext_game_data_size = 1536,
	k_network_link_maximum_voice_data_size = 512,
};

enum e_network_packet_mode
{
	_network_packet_mode_channel = 0,
	_network_packet_mode_loopback_client,
	_network_packet_mode_loopback_server,
	_network_packet_mode_out_of_band,
	k_network_packet_mode_count,
};

/* ---------- forward declarations */

class c_bitstream;
struct transport_endpoint;

/* ---------- types */

class c_network_out_of_band_consumer
{
public:
	virtual bool receive_out_of_band_packet(transport_address const *incoming_address, c_bitstream *packet) = 0;
};

class c_network_link
{
public:
	c_network_link()
	{
		m_initialized = false;
		m_next_channel_identifier = 0;
		m_endpoints_created = false;
		csmemset(m_endpoints, 0, sizeof(m_endpoints));
		csmemset(&m_simulation_parameters, 0, sizeof(m_simulation_parameters));
		c_network_simulation_queue::reset_simulation_state(&m_simulation_parameters, &m_simulation_state, network_time_get());
		m_channel_count = 0;
		m_out_of_band_consumer = NULL;
	}

	~c_network_link()
	{
		destroy_link();
	}

	bool initialize_link();
	void attach_out_of_band(c_network_out_of_band_consumer *consumer);
	void destroy_link();
	bool create_endpoints();
	void destroy_endpoints();
	bool physical_link_available() const;
	bool packet_has_voice(long packet_mode) const;
	void set_simulation_parameters(s_network_simulation_parameters const *parameters);
	void get_simulation_parameters(s_network_simulation_parameters *parameters) const;
	c_network_simulation_state const *get_simulation_state() const;
	static char const *get_packet_mode_string(long packet_mode);
	void get_link_status(
		unsigned __int64 *packets_transmitted,
		real *packets_transmitted_per_second,
		real *bytes_transmitted_per_second,
		unsigned __int64 *packets_received,
		real *packets_received_per_second,
		real *bytes_received_per_second,
		real *current_upstream_bits_per_second,
		real *current_downstream_bits_per_second);
	unsigned long generate_channel_identifier();
	bool add_channel(long channel_index, unsigned long channel_identifier, transport_address const *address);
	bool remove_channel(long channel_index);
	long get_associated_channel(long packet_mode, transport_address const *address) const;
	void destroy_all_channels();
	void process_incoming_packets();
	void process_all_channels();
	bool adjust_packet_size(bool out_of_band, long voice_data_length, long *game_data_length) const;
	void send_broadcast(c_bitstream const *game_data, long *out_bytes_on_wire);
	void send_out_of_band(c_bitstream const *game_data, transport_address const *address, long *out_bytes_on_wire);
	void send_channel(c_bitstream const *game_data, c_bitstream const *cleartext_game_data, long voice_data_length, byte const *voice_data, long channel_index, long *out_bytes_on_wire);
	void reset_simulation_state();
	void start_latency_spike();
	void start_loss_spike();

private:
	static long const k_network_link_maximum_channels = 17;
	static long const k_network_link_maximum_encoded_packet_size = 4096;
	static long const k_network_link_statistics_period = 2000;

	struct s_link_channel
	{
		long channel_index;
		unsigned long channel_identifier;
		bool destination_unreachable;
		transport_address remote_address;
	};

	struct s_link_packet
	{
		long packet_mode;
		bool simulate_packet;
		transport_address address;
		long game_data_length;
		byte game_data_buffer[k_network_link_maximum_game_data_size];
		long cleartext_game_data_length;
		byte cleartext_game_data_buffer[k_network_link_maximum_cleartext_game_data_size];
		long voice_data_length;
		byte voice_data_buffer[k_network_link_maximum_voice_data_size];
	};

	bool create_endpoint(long endpoint_type, long port, bool broadcast, transport_endpoint **out_endpoint);
	long get_associated_link_channel_index(long packet_mode, transport_address const *address) const;
	bool read_packet_internal(s_link_packet *packet);
	void send_packet_internal(s_link_packet const *packet);
	void process_packet_internal(s_link_packet const *packet);
	void encode_packet(s_link_packet const *packet, long *data_length, byte *data_buffer, long data_buffer_size) const;
	bool decode_packet(long data_length, byte const *data_buffer, s_link_packet *packet) const;
	long compute_size_on_wire(s_link_packet const *packet) const;
	bool read_data_immediate(long packet_mode, transport_address *address, long *packet_data_length, byte *packet_buffer, long packet_buffer_size);
	void send_data_immediate(long packet_mode, transport_address const *address, long packet_data_length, void const *packet_data);
	void send_pending_simulated_packets(unsigned long current_timestamp);
	void add_packet_to_simulation_queue(bool incoming_packet, unsigned long delivery_timestamp, long packet_mode, transport_address const *address, long packet_length, void const *packet_data);

	bool m_initialized;
	unsigned long m_next_channel_identifier;
	bool m_endpoints_created;
	transport_endpoint *m_endpoints[k_network_packet_mode_count];
	c_network_out_of_band_consumer *m_out_of_band_consumer;
	long m_channel_count;
	s_link_channel m_channels[k_network_link_maximum_channels];
	c_network_time_statistics m_packets_transmitted;
	c_network_time_statistics m_packets_received;
	c_network_time_statistics m_upstream_bandwidth;
	c_network_time_statistics m_downstream_bandwidth;
	s_network_simulation_parameters m_simulation_parameters;
	c_network_simulation_state m_simulation_state;
	c_network_simulation_queue m_incoming_queue;
	c_network_simulation_queue m_outgoing_queue;
};

#endif // __NETWORK_LINK_H__
