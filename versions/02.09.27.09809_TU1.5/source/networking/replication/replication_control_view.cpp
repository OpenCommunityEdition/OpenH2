/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_encoding.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\replication\\replication_control_view.cpp"

enum
{
	k_network_control_index_bits = 5
};

/* ---------- public code */

void c_replication_control_view::initialize(
	c_replication_telemetry_provider *telemetry_provider)
{
	match_assert(THIS_FILE, 27, !m_initialized);
	match_assert(THIS_FILE, 28, telemetry_provider);

	m_initialized = true;
	m_telemetry_provider = telemetry_provider;
	m_motion_available_send = 0;
	m_motion_available_receive = 0;
	m_prediction_available_send = 0;
	m_prediction_available_receive = 0;

	for (long control_index = 0; control_index < k_network_maximum_control_streams; control_index++)
	{
		m_motion_timestamp[control_index] = 0;
	}
}

void c_replication_control_view::destroy()
{
	match_assert(THIS_FILE, 53, m_initialized);

	m_initialized = false;
	m_telemetry_provider = NULL;
}

void c_replication_control_view::send_motion(
	long control_index,
	s_player_motion const *motion)
{
	match_assert(THIS_FILE, 66, control_index>=0 && control_index<k_network_maximum_control_streams);
	match_assert(THIS_FILE, 67, motion);
	match_assert(THIS_FILE, 68, player_motion_valid(motion));

	m_motion[control_index] = *motion;
	SET_BIT(m_motion_available_send, control_index, true);
}

bool c_replication_control_view::retrieve_motion(
	long control_index,
	s_player_motion *motion)
{
	bool motion_retrieved = false;

	match_assert(THIS_FILE, 83, control_index>=0 && control_index<k_network_maximum_control_streams);
	match_assert(THIS_FILE, 84, motion);

	if (TEST_BIT(m_motion_available_receive, control_index))
	{
		*motion = m_motion[control_index];
		match_assert(THIS_FILE, 90, player_motion_valid(motion));
		SET_BIT(m_motion_available_receive, control_index, false);
		motion_retrieved = true;
	}

	return motion_retrieved;
}

void c_replication_control_view::send_prediction(
	long control_index,
	s_player_prediction const *prediction)
{
	match_assert(THIS_FILE, 104, control_index>=0 && control_index<k_network_maximum_control_streams);
	match_assert(THIS_FILE, 105, prediction);
	match_assert(THIS_FILE, 106, player_prediction_valid(prediction));

	m_prediction[control_index] = *prediction;
	SET_BIT(m_prediction_available_send, control_index, true);
}

bool c_replication_control_view::retrieve_prediction(
	long control_index,
	s_player_prediction *prediction)
{
	bool prediction_retrieved = false;

	match_assert(THIS_FILE, 121, control_index>=0 && control_index<k_network_maximum_control_streams);
	match_assert(THIS_FILE, 122, prediction);

	if (TEST_BIT(m_prediction_available_receive, control_index))
	{
		match_assert(THIS_FILE, 127, player_prediction_valid(&m_prediction[control_index]));
		*prediction = m_prediction[control_index];
		SET_BIT(m_prediction_available_receive, control_index, false);
		prediction_retrieved = true;
	}

	return prediction_retrieved;
}

bool c_replication_control_view::has_data_to_transmit()
{
	return m_motion_available_send != 0 || m_prediction_available_send != 0;
}

long c_replication_control_view::build_outgoing_requests(
	void const *telemetry_data,
	long maximum_number_of_requests,
	s_replication_outgoing_request *requests)
{
	long number_of_requests = 0;

	match_assert(THIS_FILE, 151, has_data_to_transmit());

	for (long control_index = 0; control_index < k_network_maximum_control_streams; control_index++)
	{
		bool send_player_motion = false;
		bool send_player_prediction = false;

		if (number_of_requests >= maximum_number_of_requests)
		{
			break;
		}

		send_player_motion = TEST_BIT(m_motion_available_send, control_index);
		send_player_prediction = TEST_BIT(m_prediction_available_send, control_index);
		if (send_player_motion || send_player_prediction)
		{
			s_replication_control_view const *replication_control_view = &g_network_configuration.replication.replication_control_view;
			s_replication_outgoing_request *request = &requests[number_of_requests++];

			match_assert(THIS_FILE, 174, number_of_requests<=maximum_number_of_requests);

			long minimum_bits_required = 1 + k_network_control_index_bits;
			minimum_bits_required++;
			if (send_player_motion)
			{
				minimum_bits_required += player_motion_minimum_required_bits();
			}
			minimum_bits_required++;
			if (send_player_prediction)
			{
				minimum_bits_required += player_prediction_minimum_required_bits();
			}

			request->client_index = m_client_index;

			real priority = replication_control_view->base_non_player_motion_priority;
			if (send_player_motion)
			{
				real relevance;
				long transmission_period;
				m_telemetry_provider->calculate_control_relevance(control_index, telemetry_data, &relevance, &transmission_period);

				long time_since_last_update = network_time_since(m_motion_timestamp[control_index]);
				if (time_since_last_update >= replication_control_view->max_priority_threshold)
				{
					priority = replication_control_view->max_priority;
				}
				else if (time_since_last_update >= transmission_period)
				{
					priority = relevance * replication_control_view->medium_priority_relevance_scale + replication_control_view->medium_priority_base;
				}
				else
				{
					priority = relevance * replication_control_view->min_priority_relevance_scale + replication_control_view->min_priority_base;
				}
			}

			request->priority = priority;
			request->request_identifier = control_index;
			request->request_type = NONE;
			request->minimum_bits_required = minimum_bits_required;
		}
	}

	return number_of_requests;
}

void c_replication_control_view::write_request_description_to_string(
	s_replication_outgoing_request const *request,
	void const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	long control_index = request->request_identifier;
	real relevance;
	long transmission_period;

	m_telemetry_provider->calculate_control_relevance(control_index, telemetry_data, &relevance, &transmission_period);
	csnzprintf(buffer, buffer_length, "player control: control_index=%d: relevance=%5.3f", control_index, relevance);
}

void c_replication_control_view::write_to_packet(
	long request_identifier,
	long request_type,
	void const *telemetry_data,
	long packet_sequence_number,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	long control_index = request_identifier;

	match_assert(THIS_FILE, 258, m_initialized);
	match_assert(THIS_FILE, 259, packet_sequence_number!=NONE);
	match_assert(THIS_FILE, 262, control_index>=0 && control_index<k_network_maximum_control_streams);
	match_assert(THIS_FILE, 264, TEST_BIT(m_motion_available_send, control_index) || TEST_BIT(m_prediction_available_send, control_index));

	packet->push_position();
	packet->write_bool("control-exists", true);
	packet->write_integer("control-index", control_index, k_network_control_index_bits);
	packet->write_bool("motion-exists", TEST_BIT(m_motion_available_send, control_index));
	if (TEST_BIT(m_motion_available_send, control_index))
	{
		player_motion_encode(packet, &m_motion[control_index]);
	}
	packet->write_bool("prediction-exists", TEST_BIT(m_prediction_available_send, control_index));
	if (TEST_BIT(m_prediction_available_send, control_index))
	{
		player_prediction_encode(packet, &m_prediction[control_index]);
	}

	if (packet->get_space_left_in_bits() < must_leave_space_bits)
	{
		packet->pop_position(true);
	}
	else
	{
		packet->pop_position(false);
		SET_BIT(m_motion_available_send, control_index, false);
		SET_BIT(m_prediction_available_send, control_index, false);
		m_motion_timestamp[control_index] = network_time_get();
	}
}

void c_replication_control_view::write_terminator_to_packet(
	long packet_sequence_number,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 311, packet);
	match_assert(THIS_FILE, 312, m_initialized);

	packet->write_bool("control-exists", false);
}

long c_replication_control_view::read_from_packet(
	long packet_sequence_number,
	c_bitstream *packet,
	long maximum_number_of_requests,
	s_replication_incoming_request *requests,
	long *out_number_of_requests)
{
	long result = _network_read_result_ok;
	long number_of_requests = 0;

	match_assert(THIS_FILE, 330, m_initialized);

	while (result == _network_read_result_ok)
	{
		if (packet->read_bool("control-exists"))
		{
			long control_index = packet->read_integer("control-index", k_network_control_index_bits);
			if (control_index >= 0 && control_index < k_network_maximum_control_streams)
			{
				if (number_of_requests >= maximum_number_of_requests)
				{
					NETWORK_EVENT(_network_event_level_error, ("replication:control:read_from_packet: ran out of requests"));
					result = _network_read_result_corrupt;
				}
				else
				{
					bool motion_exists;
					void *motion_block = NULL;
					bool prediction_exists;
					void *prediction_block = NULL;

					motion_exists = packet->read_bool("motion-exists");
					if (motion_exists)
					{
						motion_block = network_heap_allocate_block(
							THIS_FILE,
							356,
							_network_memory_block_replication_control_motion,
							sizeof(s_player_motion));
						if (motion_block != NULL)
						{
							s_player_motion *motion = (s_player_motion *)motion_block;
							if (player_motion_decode(packet, motion))
							{
								match_assert(THIS_FILE, 366, player_motion_valid(motion));
							}
							else
							{
								NETWORK_EVENT(_network_event_level_error, ("replication:control:read_from_packet:motion decode failed, packet is corrupt"));
								result = _network_read_result_corrupt;
							}
						}
						else
						{
							static c_network_event event;
							if (event.query(_network_event_level_error))
							{
								char heapbuf[1024];
								event.generate("replication:control: OUT OF MEMORY allocating incoming player motion [%s]", network_heap_describe(heapbuf, NUMBEROF(heapbuf)));
							}
							result = _network_read_result_discard;
						}
					}

					prediction_exists = packet->read_bool("prediction-exists");
					if (prediction_exists)
					{
						prediction_block = network_heap_allocate_block(
							THIS_FILE,
							390,
							_network_memory_block_replication_control_prediction,
							sizeof(s_player_prediction));
						if (prediction_block != NULL)
						{
							s_player_prediction *prediction = (s_player_prediction *)prediction_block;
							if (player_prediction_decode(packet, prediction))
							{
								match_assert(THIS_FILE, 400, player_prediction_valid(prediction));
							}
							else
							{
								NETWORK_EVENT(_network_event_level_error, ("replication:control:read_from_packet:prediction decode failed, packet is corrupt"));
								result = _network_read_result_corrupt;
							}
						}
						else
						{
							static c_network_event event;
							if (event.query(_network_event_level_error))
							{
								char heapbuf[1024];
								event.generate("replication:control: OUT OF MEMORY allocating incoming player prediction [%s]", network_heap_describe(heapbuf, NUMBEROF(heapbuf)));
							}
							result = _network_read_result_discard;
						}
					}

					if (result == _network_read_result_ok && !motion_exists && !prediction_exists)
					{
						NETWORK_EVENT(_network_event_level_error, ("replication:control:read_from_packet: neither motion or prediction for control index %d, packet is corrupt", control_index));
						result = _network_read_result_corrupt;
					}

					if (result == _network_read_result_ok)
					{
						s_replication_incoming_request *request = &requests[number_of_requests++];
						request->request_identifier = control_index;
						request->request_type = NONE;
						request->block_count = 2;
						request->blocks[0].block_type = _network_memory_block_replication_control_motion;
						request->blocks[0].block_size = motion_block != NULL ? sizeof(s_player_motion) : 0;
						request->blocks[0].block_data = motion_block;
						request->blocks[1].block_type = _network_memory_block_replication_control_prediction;
						request->blocks[1].block_size = prediction_block != NULL ? sizeof(s_player_prediction) : 0;
						request->blocks[1].block_data = prediction_block;
						motion_block = NULL;
						prediction_block = NULL;
					}
					else
					{
						if (motion_block != NULL)
						{
							network_heap_free_block(
								THIS_FILE,
								457,
								_network_memory_block_replication_control_motion,
								motion_block);
							motion_block = NULL;
						}
						if (prediction_block != NULL)
						{
							network_heap_free_block(
								THIS_FILE,
								463,
								_network_memory_block_replication_control_prediction,
								prediction_block);
							prediction_block = NULL;
						}
					}
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("replication:control:read_from_packet:invalid control index, packet is corrupt"));
				result = _network_read_result_corrupt;
			}
		}
		else
		{
			break;
		}
	}

	*out_number_of_requests = number_of_requests;
	return result;
}

void c_replication_control_view::process_incoming_request(
	s_replication_incoming_request *request)
{
	long control_index = request->request_identifier;

	match_assert(THIS_FILE, 493, control_index>=0 && control_index<k_network_maximum_control_streams);
	match_assert(THIS_FILE, 494, request->block_count==2);

	match_assert(THIS_FILE, 497, request->blocks[0].block_type==_network_memory_block_replication_control_motion);
	if (request->blocks[0].block_data != NULL)
	{
		match_assert(THIS_FILE, 500, request->blocks[0].block_size==sizeof(s_player_motion));
		match_assert(THIS_FILE, 501, player_motion_valid((const s_player_motion *) request->blocks[0].block_data));
		csmemcpy(&m_motion[control_index], request->blocks[0].block_data, sizeof(s_player_motion));
		SET_BIT(m_motion_available_receive, control_index, true);
	}

	match_assert(THIS_FILE, 508, request->blocks[1].block_type==_network_memory_block_replication_control_prediction);
	if (request->blocks[1].block_data != NULL)
	{
		match_assert(THIS_FILE, 511, request->blocks[1].block_size==sizeof(s_player_prediction));
		match_assert(THIS_FILE, 512, player_prediction_valid((const s_player_prediction *) request->blocks[1].block_data));
		csmemcpy(&m_prediction[control_index], request->blocks[1].block_data, sizeof(s_player_prediction));
		SET_BIT(m_prediction_available_receive, control_index, true);
	}
}

void c_replication_control_view::notify_packet_acknowledged(
	long outgoing_packet_sequence_number)
{
}

void c_replication_control_view::notify_packet_retired(
	long outgoing_packet_sequence_number,
	bool delivered)
{
}
