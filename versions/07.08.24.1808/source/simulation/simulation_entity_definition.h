#ifndef __SIMULATION_ENTITY_DEFINITION_H__
#define __SIMULATION_ENTITY_DEFINITION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_simulation_entity_maximum_update_flag_count = 32
};

/* ---------- forward declarations */

class c_bitstream;
struct s_simulation_entity;
struct s_simulation_view_telemetry_data;

/* ---------- types */

struct s_entity_update_data
{
	unsigned long update_mask;
	unsigned long update_timestamp;
	s_simulation_view_telemetry_data const *telemetry;
};

class c_simulation_entity_definition
{
public:
	virtual long entity_type() = 0;
	virtual char const *entity_type_name() = 0;
	virtual long state_data_size() = 0;
	virtual long creation_data_size() = 0;
	virtual long update_flag_count() = 0;
	virtual unsigned long initial_update_mask() = 0;
	virtual bool entity_replication_required_for_view_activation(s_simulation_entity const *entity) = 0;
	virtual bool entity_attached_to_object(s_simulation_entity const *entity) = 0;
	virtual bool entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data) = 0;
	virtual void creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits) = 0;
	virtual void write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer) = 0;
	virtual void update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits) = 0;
	virtual void write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer) = 0;
	virtual void entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet) = 0;
	virtual bool entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet) = 0;
	virtual bool entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits) = 0;
	virtual bool entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet) = 0;
	virtual bool entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size) = 0;
	virtual bool entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size) = 0;
	virtual void build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data) = 0;
	virtual bool build_baseline_state_data(long creation_data_size, void const *creation_data, long state_data_size, void *state_data) = 0;
	virtual bool build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long state_data_size, void *state_data) = 0;
	virtual void rotate_entity_indices(s_simulation_entity const *entity) = 0;
	virtual bool create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long update_mask, long state_data_size, void const *state_data) = 0;
	virtual bool update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long state_data_size, void const *state_data) = 0;
	virtual bool delete_game_entity(s_simulation_entity *entity) = 0;
	virtual bool promote_entity_to_authority(s_simulation_entity *entity) = 0;
};

class c_entity_update_encode_helper
{
public:
	c_entity_update_encode_helper()
	{
		m_bitstream = NULL;
	}

	~c_entity_update_encode_helper()
	{
	}

	bool make_room_for_update(c_bitstream *bitstream, long required_leave_space_bits, long update_component_first_index, long update_component_count, unsigned long update_mask);
	void finish_update(unsigned long *update_mask_written);
	bool write_component_header(long update_component_index, char const *update_component_name);
	void finish_component();
	void skip_component();

private:
	c_bitstream *m_bitstream;
	long m_update_component_first_index;
	long m_update_component_count;
	unsigned long m_update_mask;
	unsigned long m_update_considered_mask;
	unsigned long m_update_written_mask;
	unsigned long m_update_skipped_mask;
	unsigned long m_update_overflowed_mask;
	bool m_able_to_write_update;
	unsigned long m_current_update_component_index;
	char const *m_current_update_component_name;
	long m_required_leave_space_bits;
	long m_current_leave_space_bits;
};

#endif // __SIMULATION_ENTITY_DEFINITION_H__
