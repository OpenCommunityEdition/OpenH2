#ifndef __REPLICATION_CONTROL_VIEW_H__
#define __REPLICATION_CONTROL_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/replication/replication_encoding.h"
#include "networking/replication/replication_scheduler.h"

/* ---------- constants */

enum
{
	k_network_maximum_control_streams = 32
};

/* ---------- types */

class c_replication_control_view :
	public c_replication_scheduler_client
{
public:
	c_replication_control_view()
	{
		m_initialized = false;
	}

	~c_replication_control_view()
	{
	}

	void initialize(c_replication_telemetry_provider *telemetry_provider);
	void destroy();
	void send_motion(long control_index, s_player_motion const *motion);
	bool retrieve_motion(long control_index, s_player_motion *motion);
	void send_prediction(long control_index, s_player_prediction const *prediction);
	bool retrieve_prediction(long control_index, s_player_prediction *prediction);
	virtual bool has_data_to_transmit();
	virtual long build_outgoing_requests(void const *telemetry_data, long maximum_number_of_requests, s_replication_outgoing_request *requests);
	virtual void write_request_description_to_string(s_replication_outgoing_request const *request, void const *telemetry_data, long buffer_length, char *buffer);
	virtual long terminator_required_bits() const
	{
		return 1;
	}

	virtual void write_to_packet(long request_identifier, long request_type, void const *telemetry_data, long packet_sequence_number, c_bitstream *packet, long must_leave_space_bits);
	virtual void write_terminator_to_packet(long packet_sequence_number, c_bitstream *packet);
	virtual long read_from_packet(long packet_sequence_number, c_bitstream *packet, long maximum_number_of_requests, s_replication_incoming_request *requests, long *out_number_of_requests);
	virtual void process_incoming_request(s_replication_incoming_request *request);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);

private:
	bool m_initialized;
	c_replication_telemetry_provider *m_telemetry_provider;
	unsigned long m_motion_available_send;
	unsigned long m_motion_available_receive;
	s_player_motion m_motion[k_network_maximum_control_streams];
	unsigned long m_motion_timestamp[k_network_maximum_control_streams];
	unsigned long m_prediction_available_send;
	unsigned long m_prediction_available_receive;
	s_player_prediction m_prediction[k_network_maximum_control_streams];
};

#endif // __REPLICATION_CONTROL_VIEW_H__
