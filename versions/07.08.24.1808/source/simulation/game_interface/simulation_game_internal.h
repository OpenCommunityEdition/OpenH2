#ifndef __SIMULATION_GAME_INTERNAL_H__
#define __SIMULATION_GAME_INTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"

/* ---------- constants */

enum e_simulation_game_position_update_context
{
	_position_update_context_authoritative = 0,
	_position_update_context_correction,
	_position_update_context_predicted,
	k_position_update_context_count
};

enum e_simulation_game_position_update_result
{
	_position_update_result_ignore = 0,
	_position_update_result_warp,
	_position_update_result_velocity_adjustment,
	k_position_update_result_count
};

/* ---------- forward declarations */

class c_replication_outgoing_event;
class c_simulation_event_definition;
struct s_simulation_view_telemetry_data;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

long simulation_evaluate_position_update(long object_index, long update_context, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);
void simulation_apply_position_update(long object_index, long update_context, long update_result, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *linear_velocity, real_vector3d const *angular_velocity);
real simulation_calculate_event_relevance(c_simulation_event_definition *event_definition, c_replication_outgoing_event const *event, real zero_relevance_distance, s_simulation_view_telemetry_data const *telemetry_data, bool *out_player_in_set);
long simulation_definition_table_index_bits(void);
void simulation_write_definition_index(char const *description, c_bitstream *packet, long definition_index);
long simulation_read_definition_index(char const *description, c_bitstream *packet);
real simulation_calculate_position_relevance(real_point3d const *position, real zero_relevance_distance, s_simulation_view_telemetry_data const *telemetry_data);
real simulation_calculate_entity_relevance(long entity_count, long const *entity_indices, real zero_relevance_distance, s_simulation_view_telemetry_data const *telemetry_data, bool *out_player_in_set);

/* ---------- inline code */

#ifdef TAG_BUILD

/* only a cache file has the table of definitions, so the programs that load tags send the tag index itself */

inline long simulation_definition_index_bits(void)
{
	return LONG_BITS;
}

inline void simulation_definition_index_encode(char const *description, c_bitstream *packet, long definition_index)
{
	packet->write_integer(description, definition_index, LONG_BITS);
}

inline long simulation_definition_index_decode(char const *description, c_bitstream *packet)
{
	return packet->read_integer(description, LONG_BITS);
}

inline void simulation_definition_index_encode_raw(char const *description, c_bitstream *packet, long const *definition_index)
{
	packet->write_raw_data(description, definition_index, LONG_BITS);
}

inline void simulation_definition_index_decode_raw(char const *description, c_bitstream *packet, long *definition_index)
{
	packet->read_raw_data(description, definition_index, LONG_BITS);
}

#else

inline long simulation_definition_index_bits(void)
{
	return simulation_definition_table_index_bits();
}

inline void simulation_definition_index_encode(char const *description, c_bitstream *packet, long definition_index)
{
	simulation_write_definition_index(description, packet, definition_index);
}

inline long simulation_definition_index_decode(char const *description, c_bitstream *packet)
{
	return simulation_read_definition_index(description, packet);
}

inline void simulation_definition_index_encode_raw(char const *description, c_bitstream *packet, long const *definition_index)
{
	simulation_write_definition_index(description, packet, *definition_index);
}

inline void simulation_definition_index_decode_raw(char const *description, c_bitstream *packet, long *definition_index)
{
	*definition_index = simulation_read_definition_index(description, packet);
}

#endif

#endif // __SIMULATION_GAME_INTERNAL_H__
