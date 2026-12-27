/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "simulation/game_interface/simulation_game_damage.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/tag_group_tags.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_damage.cpp"

enum
{
	k_breakable_surface_group_surface_count = 32
};

/* ---------- globals */

c_simulation_damage_aftermath_event_definition g_simulation_damage_aftermath_event_definition;
c_simulation_damage_section_response_event_definition g_simulation_damage_section_response_event_definition;
c_simulation_breakable_surface_damage_event_definition g_simulation_breakable_surface_damage_event_definition;
c_simulation_breakable_surface_group_entity_definition g_simulation_breakable_surface_group_entity_definition;

/* ---------- public code */

long c_simulation_damage_aftermath_event_definition::event_type()
{
	return _simulation_event_type_damage_aftermath;
}

char const *c_simulation_damage_aftermath_event_definition::event_type_name()
{
	return "damage-aftermath";
}

long c_simulation_damage_aftermath_event_definition::payload_size()
{
	return sizeof(s_simulation_damage_aftermath_event_data);
}

long c_simulation_damage_aftermath_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_damage_aftermath_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_damage_aftermath_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_damage_aftermath_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 116, event);
	match_assert(THIS_FILE, 117, out_minimum_required_bits);

	*out_minimum_required_bits = 64;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_damage_aftermath_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 155, event);
	match_assert(THIS_FILE, 156, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_damage_aftermath_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "damage aftermath: relevance=%5.3f", relevance);
}

void c_simulation_damage_aftermath_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_damage_aftermath_event_data const *damage_aftermath_data = (s_simulation_damage_aftermath_event_data const *)payload;

	match_assert(THIS_FILE, 221, payload_size==sizeof(struct s_simulation_damage_aftermath_event_data));
	match_assert(THIS_FILE, 222, payload);
	match_assert(THIS_FILE, 223, packet);

	simulation_definition_index_encode_raw("damage-definition-index", packet, &damage_aftermath_data->damage_definition_index);
	packet->write_integer("damage-owner-player-index", damage_aftermath_data->damage_owner_player_absolute_index + 1, 5);
	packet->write_bool("direction-valid", damage_aftermath_data->direction_valid);
	if (damage_aftermath_data->direction_valid)
	{
		packet->write_unit_vector("direction", &damage_aftermath_data->direction);
	}
	packet->write_quantized_real("scale", damage_aftermath_data->scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	packet->write_quantized_real("shake-scale", damage_aftermath_data->shake_scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	packet->write_bool("shield-depleted-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_shield_depleted_bit));
	packet->write_bool("area-of-effect-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_area_of_effect_bit));
	packet->write_bool("any-damage-dealt-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_any_damage_dealt_bit));
	packet->write_bool("damaged-by-friendly-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_damaged_by_friendly_bit));
	packet->write_bool("silent-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_silent_bit));
	packet->write_bool("killed-instantly-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_killed_instantly_bit));
	packet->write_bool("outside-aoe-dmg-range", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_outside_aoe_damage_range_bit));
	packet->write_bool("lethal-headshot-bit", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_headshot_bit));
	packet->write_quantized_real("body-damage", damage_aftermath_data->body_damage, k_damage_aftermath_body_damage_minimum, k_damage_aftermath_body_damage_maximum, 7, false);
	packet->write_quantized_real("shield-damage", damage_aftermath_data->shield_damage, k_damage_aftermath_shield_damage_minimum, k_damage_aftermath_shield_damage_maximum, 6, false);
	packet->write_integer("body-part", damage_aftermath_data->body_part + 1, 4);
	packet->write_integer("node-index", damage_aftermath_data->node_index + 1, 8);
	packet->write_integer("ping-type", damage_aftermath_data->ping_type, 3);
	packet->write_integer("damage-reporting-info", damage_aftermath_data->damage_reporting_info, 8);
}

bool c_simulation_damage_aftermath_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_damage_aftermath_event_data *damage_aftermath_data = (s_simulation_damage_aftermath_event_data *)payload;

	match_assert(THIS_FILE, 298, payload_size==sizeof(struct s_simulation_damage_aftermath_event_data));
	match_assert(THIS_FILE, 299, payload);
	match_assert(THIS_FILE, 300, packet);

	simulation_definition_index_decode_raw("damage-definition-index", packet, &damage_aftermath_data->damage_definition_index);
	damage_aftermath_data->damage_owner_player_absolute_index = (short)(packet->read_integer("damage-owner-player-index", 5) - 1);
	damage_aftermath_data->flags = 0;
	damage_aftermath_data->direction_valid = packet->read_bool("direction-valid");
	if (damage_aftermath_data->direction_valid)
	{
		packet->read_unit_vector("direction", &damage_aftermath_data->direction);
	}
	else
	{
		damage_aftermath_data->direction = *global_zero_vector3d;
	}
	damage_aftermath_data->scale = packet->read_quantized_real("scale", k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	damage_aftermath_data->shake_scale = packet->read_quantized_real("shake-scale", k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	damage_aftermath_data->result_flags = 0;
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_shield_depleted_bit, packet->read_bool("shield-depleted-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_area_of_effect_bit, packet->read_bool("area-of-effect-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_any_damage_dealt_bit, packet->read_bool("any-damage-dealt-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_damaged_by_friendly_bit, packet->read_bool("damaged-by-friendly-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_silent_bit, packet->read_bool("silent-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_killed_instantly_bit, packet->read_bool("killed-instantly-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_outside_aoe_damage_range_bit, packet->read_bool("outside-aoe-dmg-range"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_headshot_bit, packet->read_bool("lethal-headshot-bit"));
	damage_aftermath_data->body_damage = packet->read_quantized_real("body-damage", k_damage_aftermath_body_damage_minimum, k_damage_aftermath_body_damage_maximum, 7, false);
	damage_aftermath_data->shield_damage = packet->read_quantized_real("shield-damage", k_damage_aftermath_shield_damage_minimum, k_damage_aftermath_shield_damage_maximum, 6, false);
	damage_aftermath_data->body_part = (short)(packet->read_integer("body-part", 4) - 1);
	damage_aftermath_data->node_index = (short)(packet->read_integer("node-index", 8) - 1);
	damage_aftermath_data->ping_type = packet->read_integer("ping-type", 3);
	damage_aftermath_data->damage_reporting_info = (byte)packet->read_integer("damage-reporting-info", 8);

	return true;
}

bool c_simulation_damage_aftermath_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_damage_aftermath_event_data const *simulation_damage_aftermath_event_data = (s_simulation_damage_aftermath_event_data const *)payload;
	bool game_event_applied = false;
	long damaged_object_index;
	long damage_source_object_index;

	match_assert(THIS_FILE, 397, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 398, entity_reference_indices);
	match_assert(THIS_FILE, 399, payload_size==sizeof(struct s_simulation_damage_aftermath_event_data));
	match_assert(THIS_FILE, 400, payload);

	damaged_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	damage_source_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (damaged_object_index != NONE)
	{
		long damage_owner_player_index = NONE;
		long damage_owner_team_index = NONE;

		if (simulation_damage_aftermath_event_data->damage_owner_player_absolute_index != NONE)
		{
			player_datum *damage_owner_player = (player_datum *)datum_try_and_get_absolute(player_data, simulation_damage_aftermath_event_data->damage_owner_player_absolute_index);

			if (damage_owner_player)
			{
				damage_owner_player_index = simulation_damage_aftermath_event_data->damage_owner_player_absolute_index | (damage_owner_player->identifier << 16);
				damage_owner_team_index = damage_owner_player->configuration.team_index;
			}
		}

		if (!tag_try_and_get_unsafe(DAMAGE_EFFECT_DEFINITION_TAG, simulation_damage_aftermath_event_data->damage_definition_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: damage aftermath event has invalid damage definition tag index (0x%08X)", simulation_damage_aftermath_event_data->damage_definition_index));
		}
		else
		{
			s_damage_aftermath_result_data result_data;

			csmemset(&result_data, 0, sizeof(result_data));
			result_data.damage_owner.damage_owner_object_index = damage_source_object_index;
			result_data.damage_owner.damage_owner_player_index = damage_owner_player_index;
			result_data.damage_owner.damage_owner_team_index = (short)damage_owner_team_index;
			result_data.damage_definition_index = simulation_damage_aftermath_event_data->damage_definition_index;
			if (simulation_damage_aftermath_event_data->direction_valid)
			{
				result_data.direction = simulation_damage_aftermath_event_data->direction;
			}
			result_data.flags = simulation_damage_aftermath_event_data->result_flags;
			result_data.scale = simulation_damage_aftermath_event_data->scale;
			result_data.shake_scale = simulation_damage_aftermath_event_data->shake_scale;
			result_data.ping_type = simulation_damage_aftermath_event_data->ping_type;
			result_data.body_part = simulation_damage_aftermath_event_data->body_part;
			result_data.node_index = simulation_damage_aftermath_event_data->node_index;
			result_data.body_damage = simulation_damage_aftermath_event_data->body_damage;
			result_data.shield_damage = simulation_damage_aftermath_event_data->shield_damage;
			result_data.damage_reporting_info = simulation_damage_aftermath_event_data->damage_reporting_info;
			result_data.unknown30 = 0.0f;
			object_get_origin(damaged_object_index, &result_data.epicenter);
			result_data.area_of_effect_distance = 0.0f;

			if (TEST_BIT(simulation_damage_aftermath_event_data->result_flags, _object_damage_aftermath_shield_depleted_bit))
			{
				object_deplete_shield(damaged_object_index);
			}

			object_apply_damage_aftermath(damaged_object_index, &result_data);

			if (object_get_type(damaged_object_index) == _object_type_biped && TEST_BIT(simulation_damage_aftermath_event_data->result_flags, _object_damage_aftermath_headshot_bit))
			{
				biped_died(damaged_object_index, simulation_damage_aftermath_event_data->node_index, &simulation_damage_aftermath_event_data->direction, false);
			}
		}

		game_event_applied = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: damage-aftermath event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}

	return game_event_applied;
}

long c_simulation_damage_section_response_event_definition::event_type()
{
	return _simulation_event_type_damage_section_response;
}

char const *c_simulation_damage_section_response_event_definition::event_type_name()
{
	return "damage-section-response";
}

long c_simulation_damage_section_response_event_definition::payload_size()
{
	return sizeof(s_simulation_damage_section_response_data);
}

long c_simulation_damage_section_response_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_damage_section_response_event_definition::reference_delays_entity_deletion()
{
	return true;
}

bool c_simulation_damage_section_response_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_damage_section_response_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 546, event);
	match_assert(THIS_FILE, 547, out_minimum_required_bits);

	*out_minimum_required_bits = 9;
}

real c_simulation_damage_section_response_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 564, event);
	match_assert(THIS_FILE, 565, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_damage_section_response_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "damage section response: relevance=%5.3f", relevance);
}

void c_simulation_damage_section_response_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_damage_section_response_data const *simulation_damage_section_response_data = (s_simulation_damage_section_response_data const *)payload;

	match_assert(THIS_FILE, 612, payload_size==sizeof(struct s_simulation_damage_section_response_data));
	match_assert(THIS_FILE, 613, payload);
	match_assert(THIS_FILE, 614, packet);

	packet->write_integer("damage-section-index", simulation_damage_section_response_data->damage_section_index, 4);
	packet->write_integer("response-index", simulation_damage_section_response_data->response_index, 4);
	packet->write_integer("damage-section-response-type", simulation_damage_section_response_data->response_type, 1);
}

bool c_simulation_damage_section_response_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_damage_section_response_data *simulation_damage_section_response_data = (s_simulation_damage_section_response_data *)payload;

	match_assert(THIS_FILE, 630, payload_size==sizeof(struct s_simulation_damage_section_response_data));
	match_assert(THIS_FILE, 631, payload);
	match_assert(THIS_FILE, 632, packet);

	simulation_damage_section_response_data->damage_section_index = packet->read_integer("damage-section-index", 4);
	simulation_damage_section_response_data->response_index = packet->read_integer("response-index", 4);
	simulation_damage_section_response_data->response_type = packet->read_integer("damage-section-response-type", 1);

	return true;
}

bool c_simulation_damage_section_response_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	bool game_event_applied = false;
	s_simulation_damage_section_response_data const *simulation_damage_section_response_data = (s_simulation_damage_section_response_data const *)payload;
	long damaged_object_index = NONE;

	match_assert(THIS_FILE, 651, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 652, entity_reference_indices);
	match_assert(THIS_FILE, 653, payload_size==sizeof(struct s_simulation_damage_section_response_data));
	match_assert(THIS_FILE, 654, payload);

	damaged_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (damaged_object_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: section-response event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}
	else
	{
		object_datum *damaged_object = object_get(damaged_object_index);
		object_definition *damaged_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, damaged_object->definition_index);

		match_assert(THIS_FILE, 666, damaged_object_definition);

		if (damaged_object_definition->object.model.index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: oject 0x%08X has no model index!", damaged_object_index));
		}
		else
		{
			object_damage_section *object_damage_sections = NULL;
			long damage_section_count = 0;

			object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(damaged_object_index, damaged_object, &damaged_object->object.damage_sections, sizeof(object_damage_section), &damage_section_count);
			if (simulation_damage_section_response_data->damage_section_index < 0 || simulation_damage_section_response_data->damage_section_index >= damage_section_count)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: oject 0x%08X has invalid damage_section_index %i", damaged_object_index, simulation_damage_section_response_data->damage_section_index));
			}
			else
			{
				s_model_damage_section *damage_section = NULL;
				s_model_definition *damaged_model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, damaged_object_definition->object.model.index);
				s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&damaged_model_definition->damage_info, 0, s_model_damage_info);

				if (damaged_model_definition->damage_info.count <= 0)
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: oject 0x%08X model definition has no damage sections", damaged_object_index));
				}
				else
				{
					damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, simulation_damage_section_response_data->damage_section_index, s_model_damage_section);
					if (simulation_damage_section_response_data->response_index < 0 || simulation_damage_section_response_data->response_index >= damage_section->instantaneous_health_responses.count)
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: oject 0x%08X has invalid response_index %i", damaged_object_index, simulation_damage_section_response_data->response_index));
					}
					else if (PIN(simulation_damage_section_response_data->response_type, _damage_section_response_fire, _damage_section_response_effect_only) != simulation_damage_section_response_data->response_type)
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: response type is out of range"));
					}
					else
					{
						object_damage_section *damaged_object_damage_section = &object_damage_sections[simulation_damage_section_response_data->damage_section_index];
						s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, simulation_damage_section_response_data->response_index, s_instantaneous_damage_response);

						if (TEST_BIT(damaged_object_damage_section->response_flags, simulation_damage_section_response_data->response_index))
						{
							NETWORK_EVENT(_network_event_level_warning, ("simulation:event: oject 0x%08X response index %i has already fired", damaged_object_index, simulation_damage_section_response_data->response_index));
						}
						else if (simulation_damage_section_response_data->response_type == _damage_section_response_effect_only && response->response_delay_effect.index == NONE)
						{
							NETWORK_EVENT(_network_event_level_warning, ("simulation:event: oject 0x%08X response index %i has a bad delay effect index", damaged_object_index, simulation_damage_section_response_data->response_index));
						}
						else
						{
							damage_section_response_fire_from_simulation_event(damaged_object_index, simulation_damage_section_response_data->damage_section_index, simulation_damage_section_response_data->response_index, (e_damage_section_response_type)simulation_damage_section_response_data->response_type);
							game_event_applied = true;
						}
					}
				}
			}
		}
	}

	return game_event_applied;
}

long c_simulation_breakable_surface_damage_event_definition::event_type()
{
	return _simulation_event_type_breakable_surface_damage;
}

char const *c_simulation_breakable_surface_damage_event_definition::event_type_name()
{
	return "breakable-surface-damage";
}

long c_simulation_breakable_surface_damage_event_definition::payload_size()
{
	return sizeof(s_simulation_breakable_surface_damage_event_data);
}

long c_simulation_breakable_surface_damage_event_definition::number_of_entity_references()
{
	return 0;
}

bool c_simulation_breakable_surface_damage_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_breakable_surface_damage_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_breakable_surface_damage_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 798, event);
	match_assert(THIS_FILE, 799, out_minimum_required_bits);

	*out_minimum_required_bits = 151;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_breakable_surface_damage_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	return 0.0f;
}

void c_simulation_breakable_surface_damage_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	match_assert(THIS_FILE, 850, event);
	match_assert(THIS_FILE, 851, telemetry_data);
	match_assert(THIS_FILE, 852, buffer_length > 0);
	match_assert(THIS_FILE, 853, buffer);

	csnzprintf(buffer, buffer_length, "damage section response");
}

void c_simulation_breakable_surface_damage_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_breakable_surface_damage_event_data const *simulation_breakable_surface_damage_event_data = (s_simulation_breakable_surface_damage_event_data const *)payload;

	match_assert(THIS_FILE, 867, payload_size==sizeof(struct s_simulation_breakable_surface_damage_event_data));
	match_assert(THIS_FILE, 868, payload);
	match_assert(THIS_FILE, 869, packet);

	packet->write_integer("instanced-geometry-instance-index", simulation_breakable_surface_damage_event_data->instanced_geometry_instance_index + 1, 10);
	packet->write_integer("breakable-surface-index", simulation_breakable_surface_damage_event_data->breakable_surface_index + 1, 8);
	packet->write_integer("seed-surface-index", simulation_breakable_surface_damage_event_data->seed_surface_index + 1, 17);
	packet->write_raw_data("location", &simulation_breakable_surface_damage_event_data->location, SIZEOF_BITS(simulation_breakable_surface_damage_event_data->location));
	packet->write_bool("default-direction", simulation_breakable_surface_damage_event_data->default_direction);
	if (!simulation_breakable_surface_damage_event_data->default_direction)
	{
		packet->write_unit_vector("direction", &simulation_breakable_surface_damage_event_data->direction);
	}
	simulation_write_quantized_position(packet, &simulation_breakable_surface_damage_event_data->epicenter, 13, false);
	simulation_definition_index_encode("damage-definition-index", packet, simulation_breakable_surface_damage_event_data->damage_definition_index);
}

bool c_simulation_breakable_surface_damage_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_breakable_surface_damage_event_data *simulation_breakable_surface_damage_event_data = (s_simulation_breakable_surface_damage_event_data *)payload;

	match_assert(THIS_FILE, 899, payload_size==sizeof(struct s_simulation_breakable_surface_damage_event_data));
	match_assert(THIS_FILE, 900, payload);
	match_assert(THIS_FILE, 901, packet);

	simulation_breakable_surface_damage_event_data->instanced_geometry_instance_index = packet->read_integer("instanced-geometry-instance-index", 10) - 1;
	simulation_breakable_surface_damage_event_data->breakable_surface_index = packet->read_integer("breakable-surface-index", 8) - 1;
	simulation_breakable_surface_damage_event_data->seed_surface_index = packet->read_integer("seed-surface-index", 17) - 1;
	packet->read_raw_data("location", &simulation_breakable_surface_damage_event_data->location, SIZEOF_BITS(simulation_breakable_surface_damage_event_data->location));
	simulation_breakable_surface_damage_event_data->default_direction = packet->read_bool("default-direction");
	if (!simulation_breakable_surface_damage_event_data->default_direction)
	{
		packet->read_unit_vector("direction", &simulation_breakable_surface_damage_event_data->direction);
	}
	else
	{
		simulation_breakable_surface_damage_event_data->direction = *global_up3d;
	}
	simulation_read_quantized_position(packet, &simulation_breakable_surface_damage_event_data->epicenter, 13);
	simulation_breakable_surface_damage_event_data->damage_definition_index = simulation_definition_index_decode("damage-definition-index", packet);

	return true;
}

bool c_simulation_breakable_surface_damage_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	bool game_event_applied = false;
	s_simulation_breakable_surface_damage_event_data const *simulation_breakable_surface_damage_event_data = (s_simulation_breakable_surface_damage_event_data const *)payload;

	match_assert(THIS_FILE, 937, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 938, payload_size==sizeof(struct s_simulation_breakable_surface_damage_event_data));
	match_assert(THIS_FILE, 939, payload);

	if (!tag_try_and_get_unsafe(DAMAGE_EFFECT_DEFINITION_TAG, simulation_breakable_surface_damage_event_data->damage_definition_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: breakable surface damage event has invalid damage definition tag index (0x%08X)", simulation_breakable_surface_damage_event_data->damage_definition_index));
	}
	else
	{
		s_damage_data damage_data = { 0 };

		damage_data.location = simulation_breakable_surface_damage_event_data->location;
		damage_data.epicenter = simulation_breakable_surface_damage_event_data->epicenter;
		damage_data.definition_index = simulation_breakable_surface_damage_event_data->damage_definition_index;
		damage_data.direction = simulation_breakable_surface_damage_event_data->direction;
		distributed_client_breakable_surface_damage_effect(simulation_breakable_surface_damage_event_data->instanced_geometry_instance_index, simulation_breakable_surface_damage_event_data->breakable_surface_index, &damage_data, simulation_breakable_surface_damage_event_data->seed_surface_index);
	}

	return game_event_applied;
}

long c_simulation_breakable_surface_group_entity_definition::entity_type()
{
	return _simulation_entity_type_breakable_surface_group;
}

char const *c_simulation_breakable_surface_group_entity_definition::entity_type_name()
{
	return "breakable-surface-group";
}

long c_simulation_breakable_surface_group_entity_definition::state_data_size()
{
	return sizeof(s_simulation_breakable_surface_group_state_data);
}

long c_simulation_breakable_surface_group_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_breakable_surface_group_creation_data);
}

long c_simulation_breakable_surface_group_entity_definition::update_flag_count()
{
	return k_simulation_breakable_surface_group_update_flag_count;
}

unsigned long c_simulation_breakable_surface_group_entity_definition::initial_update_mask()
{
	return MASK(k_simulation_breakable_surface_group_update_flag_count);
}

bool c_simulation_breakable_surface_group_entity_definition::entity_replication_required_for_view_activation(
	s_simulation_entity const *entity)
{
	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_attached_to_object(
	s_simulation_entity const *entity)
{
	return false;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_breakable_surface_group_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 1028, minimum_required_bits);

	*minimum_required_bits = 16;
}

void c_simulation_breakable_surface_group_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1060, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "breakable surface group creation: relevance=%5.3f", relevance);
}

void c_simulation_breakable_surface_group_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 1074, update_data);
	match_assert(THIS_FILE, 1075, minimum_required_bits);

	*minimum_required_bits = 33;
}

void c_simulation_breakable_surface_group_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 1112, entity);
	match_assert(THIS_FILE, 1113, entity->state_data_size==sizeof(struct s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1114, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "breakable surface group update:relevance=%5.3f: period=%d", relevance, update_period);
}

void c_simulation_breakable_surface_group_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_breakable_surface_group_creation_data const *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data const *)creation_data;

	match_assert(THIS_FILE, 1131, creation_data_size==sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1132, creation_data);

	packet->push_structure("breakable-surface-group-creation", NONE, 0);
	packet->write_raw_data("group_index", &breakable_surface_creation_data->group_index, SIZEOF_BITS(breakable_surface_creation_data->group_index));
	packet->pop_structure("breakable-surface-group-creation", NONE);
}

bool c_simulation_breakable_surface_group_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	bool decode_success = false;
	s_simulation_breakable_surface_group_creation_data *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data *)creation_data;

	match_assert(THIS_FILE, 1151, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1152, creation_data);

	packet->push_structure("breakable-surface-group-creation", NONE, 0);
	packet->read_raw_data("group_index", &breakable_surface_creation_data->group_index, SIZEOF_BITS(breakable_surface_creation_data->group_index));
	packet->pop_structure("breakable-surface-group-creation", NONE);

	decode_success = !packet->overflowed();
	decode_success = decode_success && breakable_surface_creation_data->group_index != NONE;

	return decode_success;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_breakable_surface_group_state_data const *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data const *)state_data;
	bool wrote_update = false;
	c_entity_update_encode_helper update;

	match_assert(THIS_FILE, 1180, update_mask != 0);
	match_assert(THIS_FILE, 1181, state_data_size==sizeof(struct s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1182, state_data);
	match_assert(THIS_FILE, 1183, update_mask_written);
	match_assert(THIS_FILE, 1184, (*update_mask_written & MASK(k_simulation_breakable_surface_group_update_flag_count))==0);

	packet->push_structure("breakable-surface-group-update", NONE, 0);
	if (update.make_room_for_update(packet, must_leave_space_bits, _simulation_breakable_surface_group_update_bit, k_simulation_breakable_surface_group_update_flag_count, update_mask))
	{
		if (update.write_component_header(_simulation_breakable_surface_group_update_bit, "surface-group-update-exists"))
		{
			packet->write_raw_data("flags", &breakable_surface_state_data->flags, SIZEOF_BITS(breakable_surface_state_data->flags));
		}
		update.finish_component();

		update.finish_update(update_mask_written);
		wrote_update = true;
	}
	packet->pop_structure("breakable-surface-group-update", NONE);

	return wrote_update;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_simulation_breakable_surface_group_state_data *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data *)state_data;

	match_assert(THIS_FILE, 1214, update_mask);
	match_assert(THIS_FILE, 1215, state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1216, state_data);
	match_assert(THIS_FILE, 1217, packet);
	match_assert(THIS_FILE, 1218, (*update_mask & MASK(k_simulation_breakable_surface_group_update_flag_count))==0);

	bandwidth_profiler_record_push(_bandwidth_usage_type_breakable_surfaces, packet);
	packet->push_structure("breakable-surface-group-update", NONE, 0);

	if (packet->read_bool("surface-group-update-exists"))
	{
		packet->read_raw_data("flags", &breakable_surface_state_data->flags, SIZEOF_BITS(breakable_surface_state_data->flags));
		SET_FLAG(*update_mask, _simulation_breakable_surface_group_update_bit, true);
	}

	packet->pop_structure("breakable-surface-group-update", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_breakable_surfaces, packet);

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	match_assert(THIS_FILE, 1240, state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	match_assert(THIS_FILE, 1252, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));

	return true;
}

void c_simulation_breakable_surface_group_entity_definition::build_creation_data(
	s_simulation_entity const *entity,
	long creation_data_size,
	void *creation_data)
{
	s_simulation_breakable_surface_group_creation_data *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data *)creation_data;

	match_assert(THIS_FILE, 1266, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1267, creation_data);
	match_assert(THIS_FILE, 1268, entity);
	match_assert(THIS_FILE, 1269, entity->object_index != NONE);

	breakable_surface_creation_data->group_index = (short)entity->object_index;
}

bool c_simulation_breakable_surface_group_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	match_assert(THIS_FILE, 1282, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1283, baseline_state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1284, baseline_state_data);

	csmemset(baseline_state_data, 0, sizeof(s_simulation_breakable_surface_group_state_data));

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::build_updated_state_data(
	s_simulation_entity const *entity,
	unsigned long *update_mask,
	long update_state_data_size,
	void *update_state_data)
{
	s_simulation_breakable_surface_group_state_data *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data *)update_state_data;
	long group_index = NONE;

	match_assert(THIS_FILE, 1300, entity);
	match_assert(THIS_FILE, 1301, update_state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1302, update_state_data);
	match_assert(THIS_FILE, 1303, update_mask);
	match_assert(THIS_FILE, 1304, *update_mask);

	if (TEST_BIT(*update_mask, _simulation_breakable_surface_group_update_bit))
	{
		unsigned long old_flags = breakable_surface_state_data->flags;

		group_index = entity->object_index;
		for (long group_surface_index = 0; group_surface_index < k_breakable_surface_group_surface_count; group_surface_index++)
		{
			long surface_index = breakable_surface_local_index_from_group_index_and_offset(group_index, group_surface_index);
			long instanced_geometry_instance_index = NONE;
			long breakable_surface_index = NONE;
			bool indicies_valid = breakable_surface_get_indicies(surface_index, &instanced_geometry_instance_index, &breakable_surface_index);

			if (indicies_valid)
			{
				bool surface_extant = breakable_surface_extant(instanced_geometry_instance_index, breakable_surface_index);

				SET_FLAG(breakable_surface_state_data->flags, group_surface_index, !surface_extant);
			}
		}

		if (old_flags != breakable_surface_state_data->flags)
		{
			SET_FLAG(*update_mask, _simulation_breakable_surface_group_update_bit, true);
		}
	}

	return true;
}

void c_simulation_breakable_surface_group_entity_definition::rotate_entity_indices(
	s_simulation_entity const *entity)
{
	long group_index;
	long current_entity_index;

	match_assert(THIS_FILE, 1348, entity);
	match_assert(THIS_FILE, 1349, entity->entity_type==entity_type());

	group_index = entity->object_index;
	current_entity_index = breakable_surface_group_get_entity_index(group_index);
	if (current_entity_index != NONE && ENTITY_INDEX_TO_ABSOLUTE_INDEX(current_entity_index) == ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity->entity_index))
	{
		breakable_surface_group_set_entity_index(group_index, entity->entity_index);
		NETWORK_EVENT(_network_event_level_status, ("simulation:entity: breakable surface group %d entity rotation 0x%08X -> 0x%08X", group_index, current_entity_index, entity->entity_index));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: breakable surface group %d entity 0x%08X can't rotate attached entity 0x%08X", group_index, entity->entity_index, current_entity_index));
	}
}

bool c_simulation_breakable_surface_group_entity_definition::create_game_entity(
	s_simulation_entity *entity,
	long creation_data_size,
	void const *creation_data,
	unsigned long initial_update_mask,
	long initial_state_data_size,
	void const *initial_state_data)
{
	s_simulation_breakable_surface_group_creation_data const *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data const *)creation_data;
	bool success = true;

	match_assert(THIS_FILE, 1388, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1389, entity);
	match_assert(THIS_FILE, 1390, entity->entity_type == entity_type());

	match_assert(THIS_FILE, 1392, breakable_surface_creation_data->group_index!= NONE);

	entity->object_index = breakable_surface_creation_data->group_index;
	if (initial_update_mask != 0)
	{
		success = success && update_game_entity(entity, initial_update_mask, initial_state_data_size, initial_state_data);
	}

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::update_game_entity(
	s_simulation_entity *entity,
	unsigned long update_mask,
	long update_state_data_size,
	void const *update_state_data)
{
	s_simulation_breakable_surface_group_state_data const *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data const *)update_state_data;

	match_assert(THIS_FILE, 1413, update_mask != 0);
	match_assert(THIS_FILE, 1414, entity);
	match_assert(THIS_FILE, 1415, update_state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1416, update_state_data);

	for (long group_surface_index = 0; group_surface_index < k_breakable_surface_group_surface_count; group_surface_index++)
	{
		if (TEST_BIT(breakable_surface_state_data->flags, group_surface_index))
		{
			long group_index = entity->object_index;
			long local_surface_index = breakable_surface_local_index_from_group_index_and_offset(group_index, group_surface_index);
			long instanced_geometry_instance_index = NONE;
			long breakable_surface_index = NONE;
			bool indicies_valid = breakable_surface_get_indicies(local_surface_index, &instanced_geometry_instance_index, &breakable_surface_index);

			if (!indicies_valid)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: breakable surface has bad indicies local index 0x%08X, group index 0x%08X", local_surface_index, group_index));
			}
			else
			{
				bool surface_extant = breakable_surface_extant(instanced_geometry_instance_index, breakable_surface_index);

				if (surface_extant)
				{
					breakable_surface_flags_set(instanced_geometry_instance_index, breakable_surface_index, false);
				}
			}
		}
	}

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::delete_game_entity(
	s_simulation_entity *entity)
{
	match_assert(THIS_FILE, 1457, entity);
	match_assert(THIS_FILE, 1458, entity->entity_type == entity_type());

	entity->object_index = NONE;

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::promote_entity_to_authority(
	s_simulation_entity *entity)
{
	long group_index = NONE;

	match_assert(THIS_FILE, 1471, entity);
	match_assert(THIS_FILE, 1472, entity->entity_type == entity_type());

	group_index = entity->object_index;
	if (breakable_surface_group_get_entity_index(group_index) != NONE)
	{
		breakable_surface_group_set_entity_index(group_index, NONE);
		NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: entity index collision during breakable surface promotion group index 0x%08X, entity index 0x%08X", group_index, entity->entity_index));
	}
	breakable_surface_group_set_entity_index(group_index, entity->entity_index);

	return true;
}
