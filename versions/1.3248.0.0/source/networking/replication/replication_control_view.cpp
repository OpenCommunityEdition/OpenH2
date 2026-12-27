#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_control_view.cpp"

enum
{
	k_network_control_index_bits = 5
};

/* ---------- public code */

void c_replication_control_view::destroy()
{
	match_assert(THIS_FILE, 54, m_initialized);

	m_initialized = false;
	m_telemetry_provider = NULL;
}

bool c_replication_control_view::has_data_to_transmit()
{
	return m_motion_available_send != 0 || m_prediction_available_send != 0;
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

void c_replication_control_view::write_terminator_to_packet(
	long packet_sequence_number,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 323, packet);
	match_assert(THIS_FILE, 324, m_initialized);

	packet->write_bool("control-exists", false);
}
