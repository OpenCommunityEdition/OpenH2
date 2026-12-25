#ifndef __SIMULATION_GAME_WEAPONS_H__
#define __SIMULATION_GAME_WEAPONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/replication/replication_encoding.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/simulation_event_definition.h"
#include "units/unit_control.h"
#include "units/units.h"

/* ---------- constants */

enum e_simulation_weapon_effect_type
{
	_simulation_weapon_effect_type_bomb_explode = 0,
	_simulation_weapon_effect_type_bomb_defuse,
	k_simulation_weapon_effect_type_count
};

/* ---------- forward declarations */

class c_bitstream;
class c_replication_outgoing_event;
struct s_simulation_entity;
struct s_simulation_view_telemetry_data;

/* ---------- types */

struct s_simulation_weapon_fire_event_data
{
	long unit_inventory_index;
	long weapon_definition_index;
	long barrel_index;
	bool projectile_impact_valid;
	short impact_node_index;
	real_point3d impact_position;
	real_vector3d aiming_vector;
	s_player_predicted_aim_assist predicted_aim_assist;
	bool tracked_projectile_data_valid;
	long tracked_entity_index;
	long tracked_model_target_index;
};

struct s_simulation_weapon_pickup_event_data
{
	s_unit_weapon_set current_weapon_set;
	e_weapon_addition_method unit_add_weapon_mode;
};

struct s_simulation_weapon_put_away_event_data
{
	short unit_weapon_set_index;
	short unit_inventory_index;
	long weapon_definition_index;
};

struct s_simulation_weapon_drop_event_data
{
	short unit_weapon_set_index;
	short unit_inventory_index;
	long weapon_definition_index;
};

struct s_simulation_weapon_effect_event_data
{
	unsigned long effect_type;
	real_point3d position;
};

class c_simulation_weapon_entity_definition :
	public c_simulation_item_entity_definition
{
public:
	~c_simulation_weapon_entity_definition()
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
	virtual void build_object_creation_data(long weapon_index, long creation_data_size, void *creation_data);
	virtual unsigned long handle_object_update(long weapon_index, unsigned long update_mask, long state_data_size, void *state_data);
	virtual bool object_required_to_join_game(long weapon_index);
	virtual long create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool handle_delete_object(long weapon_index);
	virtual void apply_object_update(long weapon_index, unsigned long update_mask, long state_data_size, void const *state_data);
	virtual bool promote_object_to_authority(long weapon_index);
	virtual bool get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out);
	virtual void set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data);
};

class c_simulation_weapon_fire_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

class c_simulation_weapon_reload_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

class c_simulation_weapon_pickup_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

class c_simulation_weapon_put_away_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

class c_simulation_weapon_drop_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

class c_simulation_weapon_effect_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

/* ---------- globals */

extern c_simulation_weapon_entity_definition g_simulation_weapon_entity_definition;
extern c_simulation_weapon_fire_event_definition g_simulation_weapon_fire_event_definition;
extern c_simulation_weapon_reload_event_definition g_simulation_weapon_reload_event_definition;
extern c_simulation_weapon_pickup_event_definition g_simulation_weapon_pickup_event_definition;
extern c_simulation_weapon_put_away_event_definition g_simulation_weapon_put_away_event_definition;
extern c_simulation_weapon_drop_event_definition g_simulation_weapon_drop_event_definition;
extern c_simulation_weapon_effect_event_definition g_simulation_weapon_effect_event_definition;

#endif // __SIMULATION_GAME_WEAPONS_H__
