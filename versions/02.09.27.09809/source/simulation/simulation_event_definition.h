#ifndef __SIMULATION_EVENT_DEFINITION_H__
#define __SIMULATION_EVENT_DEFINITION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_simulation_event_maximum_payload_size = 512,
	k_simulation_event_maximum_entity_references = 2
};

/* ---------- forward declarations */

class c_bitstream;
class c_replication_outgoing_event;
struct s_simulation_view_telemetry_data;

/* ---------- types */

class c_simulation_event_definition
{
public:
	virtual long event_type() = 0;
	virtual char const *event_type_name() = 0;
	virtual long payload_size() = 0;
	virtual long number_of_entity_references() = 0;
	virtual bool reference_delays_entity_deletion() = 0;
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data) = 0;
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits) = 0;
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance) = 0;
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer) = 0;
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet) = 0;
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet) = 0;
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload) = 0;
};

#endif // __SIMULATION_EVENT_DEFINITION_H__
