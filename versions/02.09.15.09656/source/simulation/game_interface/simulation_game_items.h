#ifndef __SIMULATION_GAME_ITEMS_H__
#define __SIMULATION_GAME_ITEMS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "simulation/game_interface/simulation_game_objects.h"

/* ---------- types */

struct s_simulation_item_creation_data
{
	s_simulation_object_creation_data object_creation;
};

struct s_simulation_item_state_data
{
	s_simulation_object_state_data object_state;
	bool at_rest;
};

class c_simulation_item_entity_definition :
	public c_simulation_object_entity_definition
{
public:
	~c_simulation_item_entity_definition()
	{
	}

	virtual long entity_type();
	virtual char const *entity_type_name();
	virtual long state_data_size();
	virtual long creation_data_size();
	virtual long update_flag_count();
	virtual unsigned long initial_update_mask();
	virtual bool entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits);
	virtual void write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer);
	virtual void update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits);
	virtual void write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer);
	virtual void entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet);
	virtual bool entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet);
	virtual bool entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	virtual bool entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet);
	virtual bool entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size);
	virtual bool entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size);
	virtual bool build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data);
	virtual void rotate_entity_indices(s_simulation_entity const *entity);
	virtual void build_object_creation_data(long item_index, long creation_data_size, void *creation_data);
	virtual unsigned long handle_object_update(long item_index, unsigned long update_mask, long state_data_size, void *state_data);
	virtual bool object_required_to_join_game(long item_index);
	virtual long create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool handle_delete_object(long item_index);
	virtual void apply_object_update(long item_index, unsigned long update_mask, long state_data_size, void const *state_data);
	virtual bool promote_object_to_authority(long item_index);
	virtual bool ensure_object_position_update_quantization_inside_bsp();
	virtual bool get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out);
	virtual void set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data);

protected:
	bool item_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, s_simulation_item_state_data const *item_state_data, c_bitstream *packet, long must_leave_space_bits);
	bool item_update_decode(bool initial_update, unsigned long *update_mask, s_simulation_item_state_data *item_state_data, c_bitstream *packet);
};

/* ---------- globals */

extern c_simulation_item_entity_definition g_simulation_item_entity_definition;

#endif // __SIMULATION_GAME_ITEMS_H__
