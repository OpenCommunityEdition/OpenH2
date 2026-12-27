#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/projectiles.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_projectiles.cpp"

/* ---------- types */

struct s_simulation_projectile_creation_data
{
	s_simulation_object_creation_data object_creation;
	long owner_player_absolute_index;
	long target_entity_index;
	long target_entity_model_target_index;
	bool tracer;
	bool disable_deceleration;
	byte unknown22[6];
};

struct s_simulation_projectile_state_data
{
	s_simulation_object_state_data object_state;
	bool at_rest;
};

/* ---------- globals */

c_simulation_projectile_entity_definition g_simulation_projectile_entity_definition;
c_simulation_projectile_attached_event_definition g_simulation_projectile_attached_event_definition;
c_simulation_projectile_effect_event_definition g_simulation_projectile_effect_event_definition;
c_simulation_projectile_impact_effect_event_definition g_simulation_projectile_impact_effect_event_definition;
c_simulation_projectile_object_impact_effect_event_definition g_simulation_projectile_object_impact_effect_event_definition;

static real const k_projectile_impact_effect_material_effect_min = 0.0f;
static real const k_projectile_impact_effect_material_effect_max = 1.0f;

/* ---------- public code */

long c_simulation_projectile_entity_definition::state_data_size()
{
	return sizeof(s_simulation_projectile_state_data);
}

bool c_simulation_projectile_entity_definition::handle_delete_object(long projectile_index)
{
	projectile_hide(projectile_index);

	return false;
}

void c_simulation_projectile_entity_definition::apply_object_update(
	long projectile_index,
	unsigned long update_mask,
	long state_data_size,
	void const *state_data)
{
	s_simulation_projectile_state_data const *projectile_state_data = (s_simulation_projectile_state_data const *)state_data;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 365, update_mask!=0);
	match_assert(THIS_FILE, 366, (update_mask & ~MASK(k_simulation_projectile_update_flag_count))==0);
	match_assert(THIS_FILE, 367, state_data_size==sizeof(struct s_simulation_projectile_state_data));
	match_assert(THIS_FILE, 368, state_data);

	if ((object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count)) != 0)
	{
		object_apply_update(projectile_index, object_update_mask, &projectile_state_data->object_state);
	}

	if (TEST_BIT(update_mask, _simulation_projectile_update_at_rest_bit))
	{
		object_set_at_rest(projectile_index, projectile_state_data->at_rest);
	}
}

bool c_simulation_projectile_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_projectile_state_data const *projectile_state_data = (s_simulation_projectile_state_data const *)state_data;

	match_assert(THIS_FILE, 406, state_data_size==sizeof(struct s_simulation_projectile_state_data));
	match_assert(THIS_FILE, 407, object_interpolation_data_out);

	*object_interpolation_data_out = projectile_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_projectile_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_projectile_state_data *projectile_state_data = (s_simulation_projectile_state_data *)state_data;

	match_assert(THIS_FILE, 421, state_data_size==sizeof(struct s_simulation_projectile_state_data));
	match_assert(THIS_FILE, 422, object_interpolation_data);

	projectile_state_data->object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_projectile_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 525, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "projectile creation: relevance=%5.3f", relevance);
}

void c_simulation_projectile_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 799, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "projectile update:%s relevance=%5.3f:period=%d", object_description, relevance, update_period);
}

bool c_simulation_projectile_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_projectile_state_data *projectile_state_data_a = (s_simulation_projectile_state_data *)state_data_a;
	s_simulation_projectile_state_data *projectile_state_data_b = (s_simulation_projectile_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 926, state_data_size==sizeof(struct s_simulation_projectile_state_data));

	result = object_state_compare(&projectile_state_data_a->object_state, &projectile_state_data_b->object_state);

	return result;
}

long c_simulation_projectile_attached_event_definition::payload_size()
{
	return sizeof(s_simulation_projectile_attached_event_data);
}

long c_simulation_projectile_attached_event_definition::number_of_entity_references()
{
	return 2;
}

void c_simulation_projectile_attached_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 985, out_minimum_required_bits);

	*out_minimum_required_bits = 111;
}

real c_simulation_projectile_attached_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1002, event);
	match_assert(THIS_FILE, 1003, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_projectile_attached_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_attached_event_data const *projectile_attached_data = (s_simulation_projectile_attached_event_data const *)payload;

	match_assert(THIS_FILE, 1049, payload_size==sizeof(struct s_simulation_projectile_attached_event_data));
	match_assert(THIS_FILE, 1050, payload);
	match_assert(THIS_FILE, 1051, packet);

	packet->write_bool("attached-to-object", projectile_attached_data->attached_to_object);
	if (projectile_attached_data->attached_to_object)
	{
		packet->write_integer("node-index", projectile_attached_data->parent_node_index, 8);
	}
	simulation_write_quantized_position(packet, &projectile_attached_data->position, 13, false);
	packet->write_raw_data("location", &projectile_attached_data->location, SIZEOF_BITS(projectile_attached_data->location));
}

bool c_simulation_projectile_attached_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_attached_event_data *projectile_attached_data = (s_simulation_projectile_attached_event_data *)payload;

	match_assert(THIS_FILE, 1073, payload_size==sizeof(struct s_simulation_projectile_attached_event_data));
	match_assert(THIS_FILE, 1074, payload);
	match_assert(THIS_FILE, 1075, packet);

	projectile_attached_data->attached_to_object = packet->read_bool("attached-to-object");
	if (projectile_attached_data->attached_to_object)
	{
		projectile_attached_data->parent_node_index = (short)packet->read_integer("node-index", 8);
	}
	else
	{
		projectile_attached_data->parent_node_index = NONE;
	}
	simulation_read_quantized_position(packet, &projectile_attached_data->position, 13);
	packet->read_raw_data("location", &projectile_attached_data->location, SIZEOF_BITS(projectile_attached_data->location));

	return true;
}

bool c_simulation_projectile_attached_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_projectile_attached_event_data const *projectile_attached_data = (s_simulation_projectile_attached_event_data const *)payload;
	bool handled = false;
	long projectile_index;
	long attached_object_index;

	match_assert(THIS_FILE, 1016, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 1017, entity_reference_indices);
	match_assert(THIS_FILE, 1114, payload_size==sizeof(struct s_simulation_projectile_attached_event_data));
	match_assert(THIS_FILE, 1115, payload);

	projectile_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	attached_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (projectile_index != NONE)
	{
		e_object_type object_type = object_get_type(projectile_index);

		if (object_type == _object_type_projectile)
		{
			projectile_datum *projectile = projectile_get(projectile_index);

			if (projectile->object.parent_object_index == NONE)
			{
				location const *attach_location = &projectile_attached_data->location;

				if (projectile_attached_data->location.cluster_index == NONE && projectile_attached_data->location.leaf_index == NONE)
				{
					attach_location = NULL;
				}

				if (projectile_attached_data->attached_to_object && projectile_attached_data->parent_node_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:event:projectile: projectile attach should have a valid object index, but does not"));
				}
				else if (!projectile_attached_data->attached_to_object && projectile_attached_data->parent_node_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:event:projectile: non-none node index for a non-object projectile attachment"));
				}
				else
				{
					projectile_attach(projectile_index, attached_object_index, projectile_attached_data->parent_node_index, &projectile_attached_data->position, attach_location);
					handled = true;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-attached event projectile entity 0x%08X is already attached to %s object", entity_reference_indices[0], projectile->object.parent_object_index == attached_object_index ? "same" : "different"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-attached event referred to entity 0x%08X that is a %s, not a projectile", entity_reference_indices[0], object_type_get_name(object_type)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-attached event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}

	return handled;
}

long c_simulation_projectile_effect_event_definition::payload_size()
{
	return sizeof(s_simulation_projectile_effect_event_data);
}

long c_simulation_projectile_effect_event_definition::number_of_entity_references()
{
	return 0;
}

void c_simulation_projectile_effect_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_projectile_effect_event_data const *projectile_effect_data = (s_simulation_projectile_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1226, out_minimum_required_bits);

	*out_minimum_required_bits = 53;
	*out_minimum_required_bits += simulation_definition_index_bits();
	if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_material_response_bit))
	{
		*out_minimum_required_bits += 29;
	}
}

real c_simulation_projectile_effect_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;
	s_simulation_projectile_effect_event_data const *projectile_effect_data = (s_simulation_projectile_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1170, event);
	match_assert(THIS_FILE, 1258, telemetry_data);

	relevance = simulation_calculate_position_relevance(&projectile_effect_data->position, zero_relevance_distance, telemetry_data);

	return relevance;
}

void c_simulation_projectile_effect_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_effect_event_data const *projectile_effect_data = (s_simulation_projectile_effect_event_data const *)payload;

	match_assert(THIS_FILE, 1319, payload_size==sizeof(struct s_simulation_projectile_effect_event_data));
	match_assert(THIS_FILE, 1320, payload);
	match_assert(THIS_FILE, 1321, packet);

	packet->write_integer("projectile-effect-flag", projectile_effect_data->projectile_effect_flags, k_simulation_projectile_effect_flag_bits);
	simulation_definition_index_encode_raw("projectile-definition-index", packet, &projectile_effect_data->projectile_definition_index);
	simulation_write_quantized_position(packet, &projectile_effect_data->position, 12, true);
	packet->write_unit_vector("forward", &projectile_effect_data->forward);
	if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_material_response_bit))
	{
		packet->write_raw_data("material-type", &projectile_effect_data->material_type, SIZEOF_BITS(projectile_effect_data->material_type));
		packet->write_unit_vector("material-normal", &projectile_effect_data->material_normal);
	}
}

bool c_simulation_projectile_effect_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_effect_event_data *projectile_effect_data = (s_simulation_projectile_effect_event_data *)payload;

	match_assert(THIS_FILE, 1356, payload_size==sizeof(struct s_simulation_projectile_effect_event_data));
	match_assert(THIS_FILE, 1357, payload);
	match_assert(THIS_FILE, 1358, packet);

	projectile_effect_data->projectile_effect_flags = packet->read_integer("projectile-effect-flag", k_simulation_projectile_effect_flag_bits);
	simulation_definition_index_decode_raw("projectile-definition-index", packet, &projectile_effect_data->projectile_definition_index);
	simulation_read_quantized_position(packet, &projectile_effect_data->position, 12);
	packet->read_unit_vector("forward", &projectile_effect_data->forward);
	if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_material_response_bit))
	{
		packet->read_raw_data("material-type", &projectile_effect_data->material_type, SIZEOF_BITS(projectile_effect_data->material_type));
		packet->read_unit_vector("material-normal", &projectile_effect_data->material_normal);
	}
	else
	{
		projectile_effect_data->material_type = k_global_material_type_invalid;
		projectile_effect_data->material_normal = *global_up3d;
	}

	return true;
}

bool c_simulation_projectile_effect_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_projectile_effect_event_data const *projectile_effect_data = (s_simulation_projectile_effect_event_data const *)payload;

	match_assert(THIS_FILE, 1404, payload_size==sizeof(struct s_simulation_projectile_effect_event_data));
	match_assert(THIS_FILE, 1405, payload);
	match_assert(THIS_FILE, 1406, entity_reference_count == 0);
	match_assert(THIS_FILE, 1407, entity_reference_indices == NULL);

	if (projectile_effect_data->projectile_effect_flags == 0)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile effect recv. with no flag set [0x%08X]", projectile_effect_data->projectile_definition_index));
	}
	else if (projectile_effect_data->projectile_definition_index == NONE || !tag_try_and_get_unsafe(PROJECTILE_DEFINITION_TAG, projectile_effect_data->projectile_definition_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile effect has bad projectile_definition_index [0x%08X]", projectile_effect_data->projectile_definition_index));
	}
	else
	{
		if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_detonation_bit) || TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_super_detonation_bit))
		{
			projectile_detonation_effect(projectile_effect_data->projectile_definition_index, &projectile_effect_data->position, &projectile_effect_data->forward, NULL, TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_super_detonation_bit), false);
		}

		if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_detonation_sound_bit))
		{
			projectile_sound_detonation_effect(projectile_effect_data->projectile_definition_index, &projectile_effect_data->position, &projectile_effect_data->forward);
		}

		if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_material_response_bit))
		{
			projectile_material_detonation_effect(projectile_effect_data->projectile_definition_index, &projectile_effect_data->position, &projectile_effect_data->forward, NULL, projectile_effect_data->material_type, &projectile_effect_data->material_normal);
		}
	}

	return true;
}

long c_simulation_projectile_impact_effect_event_definition::payload_size()
{
	return sizeof(s_simulation_projectile_impact_effect_event_data);
}

long c_simulation_projectile_impact_effect_event_definition::number_of_entity_references()
{
	return 0;
}

void c_simulation_projectile_impact_effect_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_projectile_impact_effect_event_data const *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1510, event);
	match_assert(THIS_FILE, 1511, out_minimum_required_bits);

	*out_minimum_required_bits = 68;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_projectile_impact_effect_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;
	s_simulation_projectile_impact_effect_event_data const *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1440, event);
	match_assert(THIS_FILE, 1539, telemetry_data);

	relevance = simulation_calculate_position_relevance(&projectile_impact_effect_data->collision_point, zero_relevance_distance, telemetry_data);

	return relevance;
}

void c_simulation_projectile_impact_effect_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_impact_effect_event_data const *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data const *)payload;

	match_assert(THIS_FILE, 1598, payload_size==sizeof(struct s_simulation_projectile_impact_effect_event_data));
	match_assert(THIS_FILE, 1599, payload);
	match_assert(THIS_FILE, 1600, packet);

	simulation_definition_index_encode_raw("projectile-definition-index", packet, &projectile_impact_effect_data->projectile_definition_index);
	packet->write_quantized_real("material-effect-scale", projectile_impact_effect_data->material_effect_scale, k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	packet->write_quantized_real("material-effect-error", projectile_impact_effect_data->material_effect_error, k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	packet->write_unit_vector("impact-direction-normal", &projectile_impact_effect_data->impact_direction_normal);
	simulation_write_quantized_position(packet, &projectile_impact_effect_data->collision_point, 12, true);
	packet->write_unit_vector("collision-plane-normal", &projectile_impact_effect_data->collision_plane_normal);
	packet->write_raw_data("material-type", &projectile_impact_effect_data->material_type, SIZEOF_BITS(projectile_impact_effect_data->material_type));
}

bool c_simulation_projectile_impact_effect_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_impact_effect_event_data *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data *)payload;

	match_assert(THIS_FILE, 1632, payload_size==sizeof(struct s_simulation_projectile_impact_effect_event_data));
	match_assert(THIS_FILE, 1633, payload);
	match_assert(THIS_FILE, 1634, packet);

	simulation_definition_index_decode_raw("projectile-definition-index", packet, &projectile_impact_effect_data->projectile_definition_index);
	projectile_impact_effect_data->material_effect_scale = packet->read_quantized_real("material-effect-scale", k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	projectile_impact_effect_data->material_effect_error = packet->read_quantized_real("material-effect-error", k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	packet->read_unit_vector("impact-direction-normal", &projectile_impact_effect_data->impact_direction_normal);
	simulation_read_quantized_position(packet, &projectile_impact_effect_data->collision_point, 12);
	packet->read_unit_vector("collision-plane-normal", &projectile_impact_effect_data->collision_plane_normal);
	packet->read_raw_data("material-type", &projectile_impact_effect_data->material_type, SIZEOF_BITS(projectile_impact_effect_data->material_type));

	return true;
}

bool c_simulation_projectile_impact_effect_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_projectile_impact_effect_event_data const *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data const *)payload;

	match_assert(THIS_FILE, 1671, payload_size==sizeof(struct s_simulation_projectile_impact_effect_event_data));
	match_assert(THIS_FILE, 1672, payload);
	match_assert(THIS_FILE, 1673, entity_reference_count == number_of_entity_references());

	if (projectile_impact_effect_data->projectile_definition_index == NONE || !tag_try_and_get_unsafe(PROJECTILE_DEFINITION_TAG, projectile_impact_effect_data->projectile_definition_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-impact-effect event projectile impact has invalid projectile definition index"));
	}
	else if (projectile_impact_effect_data->material_effect_scale < k_projectile_impact_effect_material_effect_min || projectile_impact_effect_data->material_effect_scale > k_projectile_impact_effect_material_effect_max)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-impact-effect event projectile impact material effect scale is jacked (%f)", projectile_impact_effect_data->material_effect_scale));
	}
	else if (projectile_impact_effect_data->material_effect_error < k_projectile_impact_effect_material_effect_min || projectile_impact_effect_data->material_effect_error > k_projectile_impact_effect_material_effect_max)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-impact-effect event projectile impact material effect error is jacked (%f)", projectile_impact_effect_data->material_effect_error));
	}
	else
	{
		projectile_impact_detonation_effect(
			projectile_impact_effect_data->projectile_definition_index,
			projectile_impact_effect_data->material_effect_scale,
			projectile_impact_effect_data->material_effect_error,
			&projectile_impact_effect_data->impact_direction_normal,
			&projectile_impact_effect_data->collision_point,
			&projectile_impact_effect_data->collision_plane_normal,
			projectile_impact_effect_data->material_type,
			false,
			NONE,
			NONE,
			false);
	}

	return true;
}

long c_simulation_projectile_object_impact_effect_event_definition::payload_size()
{
	return sizeof(s_simulation_projectile_object_impact_effect_event_data);
}

long c_simulation_projectile_object_impact_effect_event_definition::number_of_entity_references()
{
	return 1;
}

void c_simulation_projectile_object_impact_effect_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_projectile_object_impact_effect_event_data const *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1761, event);
	match_assert(THIS_FILE, 1762, telemetry_data);
	match_assert(THIS_FILE, 1763, out_minimum_required_bits);

	*out_minimum_required_bits = 76;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_projectile_object_impact_effect_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;
	s_simulation_projectile_object_impact_effect_event_data const *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1682, event);
	match_assert(THIS_FILE, 1792, telemetry_data);

	relevance = simulation_calculate_position_relevance(&projectile_object_impact_effect_data->impact_effect_event_data.collision_point, zero_relevance_distance, telemetry_data);

	return relevance;
}

void c_simulation_projectile_object_impact_effect_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_object_impact_effect_event_data const *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data const *)payload;

	match_assert(THIS_FILE, 1852, payload_size==sizeof(struct s_simulation_projectile_object_impact_effect_event_data));
	match_assert(THIS_FILE, 1853, payload);
	match_assert(THIS_FILE, 1854, packet);

	simulation_definition_index_encode_raw("projectile-definition-index", packet, &projectile_object_impact_effect_data->impact_effect_event_data.projectile_definition_index);
	packet->write_quantized_real("material-effect-scale", projectile_object_impact_effect_data->impact_effect_event_data.material_effect_scale, k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	packet->write_quantized_real("material-effect-error", projectile_object_impact_effect_data->impact_effect_event_data.material_effect_error, k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	packet->write_unit_vector("impact-direction-normal", &projectile_object_impact_effect_data->impact_effect_event_data.impact_direction_normal);
	simulation_write_quantized_position(packet, &projectile_object_impact_effect_data->impact_effect_event_data.collision_point, 12, true);
	packet->write_unit_vector("collision-plane-normal", &projectile_object_impact_effect_data->impact_effect_event_data.collision_plane_normal);
	packet->write_raw_data("material-type", &projectile_object_impact_effect_data->impact_effect_event_data.material_type, SIZEOF_BITS(projectile_object_impact_effect_data->impact_effect_event_data.material_type));
	packet->write_integer("collision_node_index", projectile_object_impact_effect_data->collision_node_index, 8);
	packet->write_bool("detonation-timer-started", projectile_object_impact_effect_data->detonation_timer_started);
}

bool c_simulation_projectile_object_impact_effect_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_projectile_object_impact_effect_event_data *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data *)payload;

	match_assert(THIS_FILE, 1889, payload_size==sizeof(struct s_simulation_projectile_object_impact_effect_event_data));
	match_assert(THIS_FILE, 1890, payload);
	match_assert(THIS_FILE, 1891, packet);

	simulation_definition_index_decode_raw("projectile-definition-index", packet, &projectile_object_impact_effect_data->impact_effect_event_data.projectile_definition_index);
	projectile_object_impact_effect_data->impact_effect_event_data.material_effect_scale = packet->read_quantized_real("material-effect-scale", k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	projectile_object_impact_effect_data->impact_effect_event_data.material_effect_error = packet->read_quantized_real("material-effect-error", k_projectile_impact_effect_material_effect_min, k_projectile_impact_effect_material_effect_max, 7, true);
	packet->read_unit_vector("impact-direction-normal", &projectile_object_impact_effect_data->impact_effect_event_data.impact_direction_normal);
	simulation_read_quantized_position(packet, &projectile_object_impact_effect_data->impact_effect_event_data.collision_point, 12);
	packet->read_unit_vector("collision-plane-normal", &projectile_object_impact_effect_data->impact_effect_event_data.collision_plane_normal);
	packet->read_raw_data("material-type", &projectile_object_impact_effect_data->impact_effect_event_data.material_type, SIZEOF_BITS(projectile_object_impact_effect_data->impact_effect_event_data.material_type));
	projectile_object_impact_effect_data->collision_node_index = packet->read_integer("collision_node_index", 8);
	projectile_object_impact_effect_data->detonation_timer_started = packet->read_bool("detonation-timer-started");

	return true;
}

bool c_simulation_projectile_object_impact_effect_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_projectile_object_impact_effect_event_data const *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data const *)payload;
	long collision_object_index = NONE;

	match_assert(THIS_FILE, 1933, payload_size==sizeof(struct s_simulation_projectile_object_impact_effect_event_data));
	match_assert(THIS_FILE, 1934, payload);
	match_assert(THIS_FILE, 1816, entity_reference_count == number_of_entity_references());
	match_assert(THIS_FILE, 1817, entity_reference_indices);

	collision_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (collision_object_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-object-impact-effect event projectile impact with object has invalid object index (entity index 0x%08X)", entity_reference_indices[0]));
	}
	else if (projectile_object_impact_effect_data->impact_effect_event_data.projectile_definition_index == NONE || !tag_try_and_get_unsafe(PROJECTILE_DEFINITION_TAG, projectile_object_impact_effect_data->impact_effect_event_data.projectile_definition_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-object-impact-effect event projectile impact has invalid projectile definition index"));
	}
	else if (projectile_object_impact_effect_data->impact_effect_event_data.material_effect_scale < k_projectile_impact_effect_material_effect_min || projectile_object_impact_effect_data->impact_effect_event_data.material_effect_scale > k_projectile_impact_effect_material_effect_max)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-object-impact-effect event projectile impact material effect scale is jacked (%f)", projectile_object_impact_effect_data->impact_effect_event_data.material_effect_scale));
	}
	else if (projectile_object_impact_effect_data->impact_effect_event_data.material_effect_error < k_projectile_impact_effect_material_effect_min || projectile_object_impact_effect_data->impact_effect_event_data.material_effect_error > k_projectile_impact_effect_material_effect_max)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: projectile-object-impact-effect event projectile impact material effect error is jacked (%f)", projectile_object_impact_effect_data->impact_effect_event_data.material_effect_error));
	}
	else
	{
		projectile_impact_detonation_effect(
			projectile_object_impact_effect_data->impact_effect_event_data.projectile_definition_index,
			projectile_object_impact_effect_data->impact_effect_event_data.material_effect_scale,
			projectile_object_impact_effect_data->impact_effect_event_data.material_effect_error,
			&projectile_object_impact_effect_data->impact_effect_event_data.impact_direction_normal,
			&projectile_object_impact_effect_data->impact_effect_event_data.collision_point,
			&projectile_object_impact_effect_data->impact_effect_event_data.collision_plane_normal,
			projectile_object_impact_effect_data->impact_effect_event_data.material_type,
			true,
			collision_object_index,
			projectile_object_impact_effect_data->collision_node_index,
			projectile_object_impact_effect_data->detonation_timer_started);
	}

	return true;
}

char const *c_simulation_projectile_entity_definition::entity_type_name()
{
	return "projectile";
}

long c_simulation_projectile_entity_definition::update_flag_count()
{
	return k_simulation_projectile_update_flag_count;
}

unsigned long c_simulation_projectile_entity_definition::initial_update_mask()
{
	return FLAG(_simulation_object_update_dead_bit) |
		FLAG(_simulation_object_update_position_bit) |
		FLAG(_simulation_object_update_forward_and_up_bit) |
		FLAG(_simulation_object_update_scale_bit) |
		FLAG(_simulation_object_update_translational_velocity_bit) |
		FLAG(_simulation_object_update_angular_velocity_bit) |
		FLAG(_simulation_projectile_update_at_rest_bit);
}

bool c_simulation_projectile_entity_definition::object_required_to_join_game(long projectile_index)
{
	return false;
}

bool c_simulation_projectile_entity_definition::promote_object_to_authority(long projectile_index)
{
	return true;
}

bool c_simulation_projectile_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return true;
}

void c_simulation_projectile_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *out_minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits;

	object_calculate_update_requirements(entity, update_data, &minimum_required_bits);
	minimum_required_bits += 1;

	if (TEST_BIT(update_mask, _simulation_projectile_update_at_rest_bit))
	{
		long required_bits = 12;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	*out_minimum_required_bits = minimum_required_bits;
}

long c_simulation_projectile_attached_event_definition::event_type()
{
	return _simulation_event_type_projectile_attached;
}

char const *c_simulation_projectile_attached_event_definition::event_type_name()
{
	return "projectile-attached";
}

bool c_simulation_projectile_attached_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_projectile_attached_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_projectile_attached_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "projectile attached: relevance=%5.3f", relevance);
}

long c_simulation_projectile_effect_event_definition::event_type()
{
	return _simulation_event_type_projectile_effect;
}

char const *c_simulation_projectile_effect_event_definition::event_type_name()
{
	return "projectile-effect";
}

bool c_simulation_projectile_effect_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_projectile_effect_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_projectile_effect_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "projectile effect: relevance=%5.3f", relevance);
}

long c_simulation_projectile_impact_effect_event_definition::event_type()
{
	return _simulation_event_type_projectile_impact_effect;
}

char const *c_simulation_projectile_impact_effect_event_definition::event_type_name()
{
	return "projectile-impact-effect";
}

bool c_simulation_projectile_impact_effect_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_projectile_impact_effect_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_projectile_impact_effect_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "projectile impact effect: relevance=%5.3f", relevance);
}

long c_simulation_projectile_object_impact_effect_event_definition::event_type()
{
	return _simulation_event_type_projectile_object_impact_effect;
}

char const *c_simulation_projectile_object_impact_effect_event_definition::event_type_name()
{
	return "projectile-object-impact-effect";
}

bool c_simulation_projectile_object_impact_effect_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_projectile_object_impact_effect_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_projectile_object_impact_effect_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "projectile object impact effect: relevance=%5.3f", relevance);
}

long c_simulation_projectile_entity_definition::entity_type()
{
	return _simulation_entity_type_projectile;
}

long c_simulation_projectile_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_projectile_creation_data);
}

bool c_simulation_projectile_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	s_simulation_projectile_creation_data const *projectile_creation_data = NULL;
	bool creation_allowed = true;

	match_assert(THIS_FILE, 436, entity);
	match_assert(THIS_FILE, 437, telemetry_data);

	projectile_creation_data = (s_simulation_projectile_creation_data const *)entity->creation_data;
	if (projectile_creation_data->target_entity_index != NONE && !telemetry_data->provider->entity_is_active(projectile_creation_data->target_entity_index))
	{
		creation_allowed = false;
	}

	return creation_allowed;
}

void c_simulation_projectile_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	s_simulation_projectile_creation_data const *projectile_creation_data = (s_simulation_projectile_creation_data const *)entity->creation_data;

	match_assert(THIS_FILE, 458, entity->creation_data);
	match_assert(THIS_FILE, 459, entity->creation_data_size==sizeof(struct s_simulation_projectile_creation_data));
	match_assert(THIS_FILE, 460, minimum_required_bits);

	*minimum_required_bits =
		object_creation_required_bits() +
		1 + (projectile_creation_data->owner_player_absolute_index != NONE ? 4 : 0) +
		1 + (projectile_creation_data->target_entity_index != NONE ? k_replication_entity_index_encoding_bits : 0) +
		(projectile_creation_data->target_entity_index != NONE ? (projectile_creation_data->target_entity_model_target_index != NONE ? 5 : 0) + 1 : 0) +
		1 +
		1;
}

bool c_simulation_projectile_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	s_simulation_projectile_creation_data *projectile_creation_data_a = (s_simulation_projectile_creation_data *)creation_data_a;
	s_simulation_projectile_creation_data *projectile_creation_data_b = (s_simulation_projectile_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 689, creation_data_size==sizeof(struct s_simulation_projectile_creation_data));

	result = object_creation_compare(&projectile_creation_data_a->object_creation, &projectile_creation_data_b->object_creation);

	return result;
}
