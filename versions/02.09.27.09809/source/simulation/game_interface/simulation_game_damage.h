#ifndef __SIMULATION_GAME_DAMAGE_H__
#define __SIMULATION_GAME_DAMAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"

/* ---------- constants */

enum
{
	_simulation_breakable_surface_group_update_bit = 0,
	k_simulation_breakable_surface_group_update_flag_count
};

static real const k_damage_aftermath_scale_minimum = 0.0f;
static real const k_damage_aftermath_scale_maximum = 2.0f;
static real const k_damage_aftermath_shield_damage_minimum = 0.0f;
static real const k_damage_aftermath_shield_damage_maximum = 3.0f;
static real const k_damage_aftermath_body_damage_minimum = 0.0f;
static real const k_damage_aftermath_body_damage_maximum = 9.0f;

/* ---------- types */

struct s_simulation_damage_aftermath_event_data
{
	long damage_definition_index;
	unsigned long flags;
	short damage_owner_player_absolute_index;
	bool direction_valid;
	real_vector3d direction;
	real scale;
	real shake_scale;
	unsigned long result_flags;
	real shield_damage;
	real body_damage;
	short body_part;
	short node_index;
	long ping_type;
	byte damage_reporting_info;
};

struct s_simulation_damage_section_response_data
{
	long damage_section_index;
	long response_index;
	long response_type;
};

struct s_simulation_breakable_surface_damage_event_data
{
	long instanced_geometry_instance_index;
	long breakable_surface_index;
	long seed_surface_index;
	location location;
	bool default_direction;
	real_vector3d direction;
	real_point3d epicenter;
	long damage_definition_index;
};

struct s_simulation_breakable_surface_group_creation_data
{
	short group_index;
};

struct s_simulation_breakable_surface_group_state_data
{
	unsigned long flags;
};

class c_simulation_damage_aftermath_event_definition :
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

class c_simulation_damage_section_response_event_definition :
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

class c_simulation_breakable_surface_damage_event_definition :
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

class c_simulation_breakable_surface_group_entity_definition :
	public c_simulation_entity_definition
{
public:
	~c_simulation_breakable_surface_group_entity_definition()
	{
	}

	virtual long entity_type();
	virtual char const *entity_type_name();
	virtual long state_data_size();
	virtual long creation_data_size();
	virtual long update_flag_count();
	virtual unsigned long initial_update_mask();
	virtual bool entity_replication_required_for_view_activation(s_simulation_entity const *entity);
	virtual bool entity_attached_to_object(s_simulation_entity const *entity);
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
	virtual void build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data);
	virtual bool build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data);
	virtual bool build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long update_state_data_size, void *update_state_data);
	virtual void rotate_entity_indices(s_simulation_entity const *entity);
	virtual bool create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long update_state_data_size, void const *update_state_data);
	virtual bool delete_game_entity(s_simulation_entity *entity);
	virtual bool promote_entity_to_authority(s_simulation_entity *entity);
};

/* ---------- globals */

extern c_simulation_damage_aftermath_event_definition g_simulation_damage_aftermath_event_definition;
extern c_simulation_damage_section_response_event_definition g_simulation_damage_section_response_event_definition;
extern c_simulation_breakable_surface_damage_event_definition g_simulation_breakable_surface_damage_event_definition;
extern c_simulation_breakable_surface_group_entity_definition g_simulation_breakable_surface_group_entity_definition;

#endif // __SIMULATION_GAME_DAMAGE_H__
