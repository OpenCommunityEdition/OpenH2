#ifndef __SIMULATION_GAME_UNITS_H__
#define __SIMULATION_GAME_UNITS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation_event_definition.h"
#include "units/vehicles.h"

/* ---------- constants */

enum e_simulation_unit_pickup_type
{
	_simulation_unit_pickup_type_weapon = 0,
	_simulation_unit_pickup_type_ammo,
	_simulation_unit_pickup_type_grenade,
	_simulation_unit_pickup_type_powerup,
	_simulation_unit_pickup_type_teleporter_blocked,
	k_simulation_unit_pickup_type_count
};

/* ---------- forward declarations */

class c_bitstream;
class c_replication_outgoing_event;
struct s_simulation_entity;
struct s_simulation_view_telemetry_data;

/* ---------- types */

struct s_simulation_unit_enter_vehicle_event_data
{
	long parent_seat_index;
};

struct s_simulation_unit_exit_vehicle_event_data
{
	long parent_seat_index;
};

struct s_simulation_unit_board_vehicle_event_data
{
	long boarding_seat_index;
};

struct s_simulation_unit_grenade_initiate_event_data
{
	short grenade_type;
};

struct s_simulation_unit_grenade_release_event_data
{
	short grenade_type;
	real_point3d aiming_origin;
	real_vector3d aiming_vector;
};

struct s_simulation_unit_melee_damage_event_data
{
	long damage_definition_index;
	long breakable_surface_index;
	long instanced_geometry_instance_index;
	long surface_index;
	c_global_material_type global_material_type;
	real scale;
	byte damage_reporting_info;
};

struct s_simulation_unit_melee_initiate_event_data
{
	short player_melee_type;
};

struct s_simulation_vehicle_trick_event_data
{
	e_vehicle_trick_type vehicle_trick_type;
};

struct s_simulation_unit_pickup_event_data
{
	short pickup_type;
	long definition_index;
	short count;
};

class c_simulation_unit_entity_definition :
	public c_simulation_object_entity_definition
{
public:
	~c_simulation_unit_entity_definition()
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
	virtual void update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *out_minimum_required_bits);
	virtual void write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer);
	virtual void entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet);
	virtual bool entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet);
	virtual bool entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	virtual bool entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet);
	virtual bool entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size);
	virtual bool entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size);
	virtual bool build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data);
	virtual void rotate_entity_indices(s_simulation_entity const *entity);
	virtual void build_object_creation_data(long unit_index, long creation_data_size, void *creation_data);
	virtual unsigned long handle_object_update(long unit_index, unsigned long update_mask, long state_data_size, void *state_data);
	virtual bool object_required_to_join_game(long unit_index);
	virtual long create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool handle_delete_object(long unit_index);
	virtual void apply_object_update(long unit_index, unsigned long update_mask, long state_data_size, void const *state_data);
	virtual bool promote_object_to_authority(long unit_index);
	virtual bool ensure_object_position_update_quantization_inside_bsp();
	virtual bool get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out);
	virtual void set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data);
};

class c_simulation_unit_enter_vehicle_event_definition :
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

class c_simulation_unit_exit_vehicle_event_definition :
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

class c_simulation_unit_board_vehicle_event_definition :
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

class c_simulation_unit_grenade_initiate_event_definition :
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

class c_simulation_unit_grenade_release_event_definition :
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

class c_simulation_unit_melee_damage_event_definition :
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

class c_simulation_unit_melee_initiate_event_definition :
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

class c_simulation_vehicle_flip_event_definition :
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

class c_simulation_vehicle_trick_event_definition :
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

class c_simulation_unit_pickup_event_definition :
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

extern c_simulation_unit_entity_definition g_simulation_unit_entity_definition;
extern c_simulation_unit_enter_vehicle_event_definition g_simulation_unit_enter_vehicle_event_definition;
extern c_simulation_unit_exit_vehicle_event_definition g_simulation_unit_exit_vehicle_event_definition;
extern c_simulation_unit_board_vehicle_event_definition g_simulation_unit_board_vehicle_event_definition;
extern c_simulation_unit_grenade_initiate_event_definition g_simulation_unit_grenade_initiate_event_definition;
extern c_simulation_unit_grenade_release_event_definition g_simulation_unit_grenade_release_event_definition;
extern c_simulation_unit_melee_damage_event_definition g_simulation_unit_melee_damage_event_definition;
extern c_simulation_unit_melee_initiate_event_definition g_simulation_unit_melee_initiate_event_definition;
extern c_simulation_vehicle_flip_event_definition g_simulation_vehicle_flip_event_definition;
extern c_simulation_vehicle_trick_event_definition g_simulation_vehicle_trick_event_definition;
extern c_simulation_unit_pickup_event_definition g_simulation_unit_pickup_event_definition;

#endif // __SIMULATION_GAME_UNITS_H__
