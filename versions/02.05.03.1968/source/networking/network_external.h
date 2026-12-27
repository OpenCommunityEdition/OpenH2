#ifndef __NETWORK_EXTERNAL_H__
#define __NETWORK_EXTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_network_join_refuse_reason
{
	_network_join_refuse_reason_none = 0,
	_network_join_refuse_reason_session_not_found,
	_network_join_refuse_reason_session_full,
	_network_join_refuse_reason_address_decode_failed,
	_network_join_refuse_reason_already_present,
	_network_join_refuse_reason_too_many_observers,
	k_network_join_refuse_reason_count
};

enum e_network_channel_closure_reason
{
	_network_channel_reason_none = 0,
	_network_channel_reason_link_destroyed,
	_network_channel_reason_link_refused_listening,
	_network_channel_reason_channel_deleted,
	_network_channel_reason_connect_request_timeout,
	_network_channel_reason_connect_refuse,
	_network_channel_reason_connection_overflowed,
	_network_channel_reason_message_queue_overflowed,
	_network_channel_reason_session_ended,
	_network_channel_reason_session_timeout,
	k_network_channel_reason_count
};

enum e_network_session_class
{
	_network_session_class_offline = 0,
	_network_session_class_system_link,
	_network_session_class_xbox_live,
	k_network_session_class_count
};

enum e_network_read_result
{
	_network_read_result_ok = 0,
	_network_read_result_discard,
	_network_read_result_corrupt,
	k_network_read_result_count
};

/* ---------- forward declarations */

class c_bitstream;

/* ---------- types */

class c_network_channel_client
{
public:
	virtual char const *get_client_name() const = 0;
	virtual bool connection_lost(long *channel_closure_reason) const = 0;
	virtual bool has_data_to_transmit() const = 0;
	virtual long space_required_bits(long packet_size_bits, long packet_remaining_bits) = 0;
	virtual void write_to_packet(long packet_sequence_number, c_bitstream *packet, long reserved_space_bits, long must_leave_space_bits) = 0;
	virtual long read_from_packet(long *packet_sequence_number, c_bitstream *packet) = 0;
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number) = 0;
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered) = 0;
};

#endif // __NETWORK_EXTERNAL_H__
