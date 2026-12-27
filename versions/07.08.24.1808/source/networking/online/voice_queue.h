#ifndef __VOICE_QUEUE_H__
#define __VOICE_QUEUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"
#include "networking/online/voice_routing.h"

/* ---------- constants */

enum
{
	k_maximum_voice_packets_per_player = 16,
	k_voice_packet_size = 10
};

/* ---------- types */

struct s_player_voice_stream_header;

struct s_queued_voice_packet
{
	s_voice_route voice_route;
	s_voice_packet_header header;
	word pending_peer_mask;
	byte data[k_voice_packet_size];
};

class c_player_voice_queue
{
public:
	c_player_voice_queue();
	void initialize(long player_index);
	void dispose();
	void clear_voice_packet_queue();
	void add_packet(
		void const *data,
		long size,
		s_voice_route const *voice_route,
		s_voice_packet_header const *voice_packet_header);
	bool has_packets_to_transmit(long destination_peer_index);
	long get_peer_packet_count(long destination_peer_index);
	long get_player_voice_stream_size(long destination_peer_index, bool for_repeater);
	long encode_player_voice_stream(
		s_player_voice_stream_header *player_voice_stream_header,
		byte *data,
		long available_space,
		long destination_peer_index,
		bool for_repeater);
	long decode_player_voice_stream(
		s_player_voice_stream_header const *player_voice_stream_header,
		long available_space,
		bool for_repeater);
	void diagnostics(char *buffer, long size);

private:
	void compact_voice_packet_queue(word remaining_packets_mask);
	void rebuild_pending_peer_mask();

	bool m_initialized;
	long m_packet_count;
	word m_pending_peer_mask;
	long m_player_index;
	s_queued_voice_packet m_packets[k_maximum_voice_packets_per_player];
	long m_peer_packet_queue_count[k_maximum_voice_peers];
};

class c_voice_queue
{
public:
	c_voice_queue();
	void initialize();
	void dispose();
	void clear();
	void add_packet(
		long source_player_index,
		void const *data,
		long size,
		s_voice_route const *voice_route,
		s_voice_packet_header const *voice_packet_header);
	bool has_packets_to_transmit(long destination_peer_index);
	long get_peer_voice_stream_size(long destination_peer_index);
	long encode_peer_voice_stream(long destination_peer_index, byte *data, long available_space);
	void decode_peer_voice_stream(byte const *data, long available_space);
	void diagnostics(char *buffer, long size);

private:
	long get_queued_voice_packet_count(long destination_peer_index);

	bool m_initialized;
	c_player_voice_queue m_player_voice_queues[k_maximum_voice_players];
};

/* ---------- globals */

extern c_voice_queue g_voice_queue;

#endif // __VOICE_QUEUE_H__
