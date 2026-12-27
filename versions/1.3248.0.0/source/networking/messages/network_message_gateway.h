#ifndef __NETWORK_MESSAGE_GATEWAY_H__
#define __NETWORK_MESSAGE_GATEWAY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_link.h"
#include "networking/transport/transport.h"

/* ---------- forward declarations */

class c_network_link;
class c_network_message_handler;
class c_network_message_type_collection;

/* ---------- types */

class c_network_message_gateway : public c_network_out_of_band_consumer
{
public:
	c_network_message_gateway() :
		m_outgoing_packet(m_outgoing_packet_storage, sizeof(m_outgoing_packet_storage))
	{
		m_link = NULL;
		m_message_types = NULL;
		m_message_handler = NULL;
		m_initialized = false;
	}

	~c_network_message_gateway()
	{
		destroy_gateway();
	}

	bool initialize_gateway(c_network_link *link, c_network_message_type_collection const *message_types);
	void attach_handler(c_network_message_handler *message_handler);
	void destroy_gateway();
	virtual bool receive_out_of_band_packet(transport_address const *incoming_address, c_bitstream *packet);
	virtual unsigned long get_last_receive_time() const;
	bool send_message_broadcast(long message_type, long message_size, void const *message_data);
	bool send_message_directed(transport_address const *outgoing_address, long message_type, long message_size, void const *message_data);
	void send_all_pending_messages();
	void send_pending_messages_to_address(transport_address const *outgoing_address);

private:
	static bool read_packet_header(c_bitstream *packet);
	void write_packet_header();

	bool m_initialized;
	c_network_link *m_link;
	c_network_message_type_collection const *m_message_types;
	c_network_message_handler *m_message_handler;
	unsigned long m_last_receive_time;
	bool m_outgoing_packet_pending;
	byte m_outgoing_packet_storage[k_network_link_maximum_game_data_size];
	transport_address m_outgoing_packet_address;
	c_bitstream m_outgoing_packet;
};

#endif // __NETWORK_MESSAGE_GATEWAY_H__
