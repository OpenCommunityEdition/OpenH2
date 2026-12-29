/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/replication/replication_event.h"
#include "objects/objects.h"
#include "physics/character_physics_definitions.h"
#include "physics/havok.h"
#include "physics/havok_constants.h"
#include "physics/havok_math.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_view_telemetry.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/units.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\game_interface\\simulation_game_internal.cpp"

enum
{
	k_simulation_definition_table_index_bits = 9,
};

/* ---------- types */

struct s_scenario_simulation_definition_table_element
{
	long definition_index;
};

/* ---------- prototypes */

static bool object_is_dead_or_dying_biped(long object_index);
static long definition_index_get_scenario_simulation_definition_table_index(long definition_index);
static long scenario_simulation_definition_table_get_definition_index(long simulation_definition_table_index);
static long simulation_definition_table_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
static void simulation_fixup_seat_acceleration(long object_index, real_point3d const *position, real_vector3d const *linear_velocity);
static void simulation_warp_object(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);
static void simulation_calculate_velocity_for_velocity_adjustment(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *linear_velocity, real_vector3d const *angular_velocity, real_vector3d *new_linear_velocity_out, real_vector3d *new_angular_velocity_out);

/* ---------- globals */

static real const k_simulation_object_warp_without_interpolation_threshold = 1.0f;
static real const k_simulation_position_update_velocity_adjustment_tolerance = 0.2f;
static real const k_simulation_position_update_ragdoll_velocity_update_tolerance = 0.8f;
static real const k_simulation_position_update_ragdoll_headshot_velocity_update_tolerance = 1.5f;
static real const k_velocity_adjustment_linear_adjustment_scale = 0.9f;
static real const k_velocity_adjustment_linear_update_limit = 0.05f;
static real const k_velocity_adjustment_angular_update_limit = 1.0f;
static real const k_velocity_adjustment_angular_update_scale = 5.0f;
static real const k_angular_velocity_apply_delta = 0.01f;
static real const k_linear_velocity_apply_delta = 0.06f;

/* ---------- public code */

long simulation_evaluate_position_update(long object_index, long update_context, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	object_datum *object = object_get(object_index);
	bool position_outside_velocity_adjustment_tolerance = false;
	bool position_outside_warp_tolerance = false;
	long result = _position_update_result_warp;
	real_point3d current_position;
	real_vector3d current_forward;
	real_vector3d current_up;

	object_get_origin(object_index, &current_position);
	object_get_orientation(object_index, &current_forward, &current_up);

	bool object_is_vehicle = TEST_BIT(_object_mask_vehicle, object->object.object_identifier.get_type());

	if (position != NULL)
	{
		s_simulation_configuration const &simulation_configuration = g_network_configuration.simulation;
		real velocity_adjustment_position_tolerance = 0.0f;
		real warp_position_tolerance = k_simulation_position_update_velocity_adjustment_tolerance;

		if (object_is_dead_or_dying_biped(object_index))
		{
			unit_datum *biped = (unit_datum *)object_get_and_verify_type(object_index, _object_mask_biped);
			if (biped->unit.flags.test(_unit_ragdoll_bit))
			{
				warp_position_tolerance = k_simulation_position_update_ragdoll_headshot_velocity_update_tolerance;
			}
			else
			{
				warp_position_tolerance = k_simulation_position_update_ragdoll_velocity_update_tolerance;
			}
		}

		/* TU 1.5 uses the predicted tolerance fields for correction updates. */
		if (update_context == _position_update_context_correction)
		{
			velocity_adjustment_position_tolerance = object_is_vehicle ? simulation_configuration.vehicle_predicted_accept_tolerance : simulation_configuration.object_predicted_accept_tolerance;
		}
		else
		{
			velocity_adjustment_position_tolerance = object_is_vehicle ? simulation_configuration.vehicle_corrective_accept_tolerance : simulation_configuration.object_corrective_accept_tolerance;
		}

		position_outside_velocity_adjustment_tolerance = distance_squared3d(&current_position, position) > velocity_adjustment_position_tolerance * velocity_adjustment_position_tolerance;
		position_outside_warp_tolerance = distance_squared3d(&current_position, position) > warp_position_tolerance * warp_position_tolerance;
	}

	if (object->object.parent_object_index == NONE)
	{
		switch (update_context)
		{
		case _position_update_context_authoritative:
			if (position_outside_warp_tolerance)
			{
				result = _position_update_result_warp;
			}
			else
			{
				result = _position_update_result_velocity_adjustment;
			}
			break;
		case _position_update_context_correction:
			if (position_outside_velocity_adjustment_tolerance)
			{
				result = _position_update_result_warp;
			}
			else
			{
				result = _position_update_result_ignore;
			}
			break;
		case _position_update_context_predicted:
			if (position_outside_velocity_adjustment_tolerance)
			{
				result = _position_update_result_ignore;
			}
			else if (position_outside_warp_tolerance)
			{
				result = _position_update_result_warp;
			}
			else
			{
				result = _position_update_result_velocity_adjustment;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 193);
			break;
		}
	}
	else
	{
		result = _position_update_result_ignore;
	}

	if (result == _position_update_result_velocity_adjustment &&
		!TEST_BIT(_object_mask_unit, object_get_type(object_index)) &&
		!TEST_BIT(_object_mask_crate, object_get_type(object_index)))
	{
		result = _position_update_result_warp;
	}

	if (!game_is_predicted() && position != NULL && object_get_type(object_index) == _object_type_biped && result == _position_update_result_warp)
	{
		bool collides = false;
		unit_datum *biped = (unit_datum *)object_get_and_verify_type(object_index, _object_mask_biped);
		biped_definition *biped_definition = (::biped_definition *)tag_get(BIPED_DEFINITION_TAG, biped->definition_index);
		hkShape const *shape = character_physics_definition_get_shape(&biped_definition->biped.physics, s_character_physics_definition::_shape_type_standing);

		if (shape->getType() == HK_SHAPE_CAPSULE)
		{
			real const radius_inset = get_havok_constants()->havok_collision_tolerance + 0.001f;
			hkCapsuleShape const *input_capsule = static_cast<hkCapsuleShape const *>(shape);
			hkCapsuleShape capsule_shape(
				input_capsule->getVertex(0),
				input_capsule->getVertex(1),
				FLOOR(input_capsule->getRadius() - radius_inset, get_havok_constants()->havok_collision_tolerance));
			real_matrix4x3 transform;

			object_get_world_matrix(object_index, &transform);
			transform.position = *position;
			collides = havok_world_shape_collides(&capsule_shape, biped->object.havok_component_index, &transform, _havok_group_bipeds);
		}

		if (collides)
		{
			result = _position_update_result_velocity_adjustment;
		}
	}

	return result;
}

void simulation_apply_position_update(long object_index, long update_context, long update_result, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *linear_velocity, real_vector3d const *angular_velocity)
{
	match_assert(THIS_FILE, 258, object_get_ultimate_parent(object_index)==object_index);

	switch (update_result)
	{
	case _position_update_result_ignore:
		break;
	case _position_update_result_velocity_adjustment:
	{
		bool dead_or_dying = object_is_dead_or_dying_biped(object_index);
		bool apply_linear_velocity = linear_velocity != NULL;
		bool apply_angular_velocity = angular_velocity != NULL;

		if (!dead_or_dying && (apply_linear_velocity || apply_angular_velocity))
		{
			real_matrix4x3 current_world_matrix;
			object_get_world_matrix(object_index, &current_world_matrix);

			real_point3d position_for_update = position ? *position : current_world_matrix.position;
			real_vector3d forward_for_update = forward ? *forward : current_world_matrix.forward;
			real_vector3d up_for_update = up ? *up : current_world_matrix.up;
			real_vector3d linear_velocity_for_update;
			real_vector3d angular_velocity_for_update;

			object_get_velocities(object_index, &linear_velocity_for_update, &angular_velocity_for_update);

			if (apply_linear_velocity)
			{
				real_vector3d delta;
				subtract_vectors3d(linear_velocity, &linear_velocity_for_update, &delta);
				if (update_context != _position_update_context_predicted || magnitude_squared3d(&delta) > k_linear_velocity_apply_delta)
				{
					linear_velocity_for_update = *linear_velocity;
				}
				else
				{
					apply_linear_velocity = false;
				}
			}

			if (apply_angular_velocity)
			{
				real_vector3d delta;
				subtract_vectors3d(angular_velocity, &angular_velocity_for_update, &delta);
				if (update_context != _position_update_context_predicted || magnitude_squared3d(&delta) > k_angular_velocity_apply_delta)
				{
					angular_velocity_for_update = *angular_velocity;
				}
				else
				{
					apply_angular_velocity = false;
				}
			}

			real_vector3d new_linear_velocity;
			real_vector3d new_angular_velocity;
			simulation_calculate_velocity_for_velocity_adjustment(object_index, &position_for_update, &forward_for_update, &up_for_update, &linear_velocity_for_update, &angular_velocity_for_update, &new_linear_velocity, &new_angular_velocity);

			if (apply_linear_velocity || apply_angular_velocity)
			{
				if (apply_linear_velocity)
				{
					simulation_fixup_seat_acceleration(object_index, NULL, &new_linear_velocity);
				}
				object_set_velocities(object_index, apply_linear_velocity ? &new_linear_velocity : NULL, apply_angular_velocity ? &new_angular_velocity : NULL);
			}
		}
		break;
	}
	case _position_update_result_warp:
		simulation_warp_object(object_index, position, forward, up, linear_velocity, angular_velocity);
		break;
	default:
		match_unreachable(THIS_FILE, 359);
		break;
	}
}

real simulation_calculate_entity_relevance(long entity_count, long const *entity_indices, real zero_relevance_distance, s_simulation_view_telemetry_data const *telemetry_data, bool *out_player_in_set)
{
	real distance_squared_to_nearest_object = k_real_max;
	bool player_in_set = false;
	bool player_zooming_on_object = false;
	real zoom_relevance_bonus = 0.0f;
	real relevance;

	match_assert(THIS_FILE, 380, telemetry_data);
	match_assert(THIS_FILE, 381, telemetry_data->number_of_players<=NUMBEROF(telemetry_data->players));

	for (long entity_num = 0; entity_num < entity_count; entity_num++)
	{
		for (long telemetry_player_index = 0; telemetry_player_index < telemetry_data->number_of_players; telemetry_player_index++)
		{
			if (telemetry_data->players[telemetry_player_index].controlled_entity_index == entity_indices[entity_num])
			{
				player_in_set = true;
				break;
			}

			long object_index = simulation_object_get_replicated_object_from_entity(entity_indices[entity_num]);
			if (object_index != NONE)
			{
				real_point3d object_position;
				real distance_squared_to_player;

				object_get_origin(object_index, &object_position);
				distance_squared_to_player = distance_squared3d(&object_position, &telemetry_data->players[telemetry_player_index].position);
				distance_squared_to_nearest_object = MIN(distance_squared_to_nearest_object, distance_squared_to_player);

				if (TEST_BIT(_object_mask_unit, object_get_type(object_index)) && telemetry_data->players[telemetry_player_index].desired_zoom_level != NONE)
				{
					real aiming_delta = 0.0f;
					real zoom_tolerance = 1.0f;
					real_vector3d object_direction;

					vector_from_points3d(&telemetry_data->players[telemetry_player_index].position, &object_position, &object_direction);
					if (normalize3d(&object_direction) != 0.0f)
					{
						switch (telemetry_data->players[telemetry_player_index].desired_zoom_level)
						{
						case 0:
							zoom_tolerance = g_network_configuration.simulation.zoom_relevance.zoom_0_tolerance;
							zoom_relevance_bonus = g_network_configuration.simulation.zoom_relevance.zoom_0_relevance_bonus;
							break;
						case 1:
							zoom_tolerance = g_network_configuration.simulation.zoom_relevance.zoom_1_tolerance;
							zoom_relevance_bonus = g_network_configuration.simulation.zoom_relevance.zoom_1_relevance_bonus;
							break;
						default:
						{
							NETWORK_EVENT(_network_event_level_error, ("simulation:internal: zoom level unknown? %d", telemetry_data->players[telemetry_player_index].desired_zoom_level));
							break;
						}
						}

						aiming_delta = dot_product3d(&object_direction, &telemetry_data->players[telemetry_player_index].desired_aiming_vector);
						if (aiming_delta >= zoom_tolerance)
						{
							player_zooming_on_object = true;
						}
					}
				}
			}
		}

		if (player_in_set)
		{
			break;
		}
	}

	if (player_in_set)
	{
		relevance = 1.0f;
	}
	else
	{
		if (zero_relevance_distance > 0.0f)
		{
			relevance = (zero_relevance_distance - square_root(distance_squared_to_nearest_object)) / zero_relevance_distance;
			relevance = MAX(0.0f, relevance);
		}
		else
		{
			relevance = 0.0f;
		}

		if (player_zooming_on_object)
		{
			relevance = MAX(relevance, zoom_relevance_bonus);
		}
	}

	if (out_player_in_set != NULL)
	{
		*out_player_in_set = player_in_set;
	}

	return relevance;
}

real simulation_calculate_event_relevance(c_simulation_event_definition *event_definition, c_replication_outgoing_event const *event, real zero_relevance_distance, s_simulation_view_telemetry_data const *telemetry_data, bool *out_player_in_set)
{
	match_assert(THIS_FILE, 491, event_definition);
	match_assert(THIS_FILE, 492, event);

	long reference_count = event_definition->number_of_entity_references();
	long reference_indices[k_simulation_event_maximum_entity_references];

#ifdef OPENH2_NATIVE
	/* port: only score references held by both the event and the local array. */
	if (reference_count <= 0 || reference_count > k_event_entity_reference_count || reference_count > (long)NUMBEROF(reference_indices))
	{
		if (out_player_in_set)
			*out_player_in_set = false;
		return 0.0f;
	}
#endif
	match_assert(THIS_FILE, 495, reference_count>0 && reference_count<=NUMBEROF(reference_indices));

	for (long reference_num = 0; reference_num < reference_count; reference_num++)
	{
		reference_indices[reference_num] = event->get_entity_reference(reference_num);
	}

	return simulation_calculate_entity_relevance(reference_count, reference_indices, zero_relevance_distance, telemetry_data, out_player_in_set);
}

real simulation_calculate_position_relevance(real_point3d const *position, real zero_relevance_distance, s_simulation_view_telemetry_data const *telemetry_data)
{
	real best_player_relevance = 0.0f;
	s_simulation_position_relevance const *simulation_position_relevance = &g_network_configuration.simulation.position_relevance;

	match_assert(THIS_FILE, 517, telemetry_data->number_of_players<=NUMBEROF(telemetry_data->players));

	for (long telemetry_player_index = 0; telemetry_player_index < telemetry_data->number_of_players; telemetry_player_index++)
	{
		real_vector3d player_to_position;
		real player_distance;
		real cosine_angle;

		vector_from_points3d(&telemetry_data->players[telemetry_player_index].position, position, &player_to_position);
		player_distance = normalize3d(&player_to_position);
		if (player_distance < simulation_position_relevance->distance_to_player_threshold)
		{
			best_player_relevance = 1.0f;
			break;
		}

		cosine_angle = dot_product3d(&player_to_position, &telemetry_data->players[telemetry_player_index].desired_aiming_vector);
		if (cosine_angle > simulation_position_relevance->aiming_vector_high_tolerance)
		{
			best_player_relevance = 1.0f;
			break;
		}

		if ((cosine_angle >= simulation_position_relevance->aiming_vector_medium_tolerance && player_distance < zero_relevance_distance) ||
			player_distance < simulation_position_relevance->distance_to_player_medium_tolerance)
		{
			best_player_relevance = MAX(best_player_relevance, (zero_relevance_distance - player_distance) / zero_relevance_distance);
		}
	}

	return best_player_relevance;
}

void simulation_write_definition_index(char const *description, c_bitstream *packet, long definition_index)
{
	long simulation_table_definition_index = NONE;

	match_assert(THIS_FILE, 557, description);
	match_assert(THIS_FILE, 558, packet);

	if (definition_index != NONE)
	{
		simulation_table_definition_index = definition_index_get_scenario_simulation_definition_table_index(definition_index);
		match_assert(THIS_FILE, 563, simulation_table_definition_index != NONE);
	}

	packet->write_integer(description, simulation_table_definition_index + 1, simulation_definition_table_index_bits());
}

long simulation_read_definition_index(char const *description, c_bitstream *packet)
{
	long simulation_table_definition_index = NONE;
	long definition_index = NONE;

	match_assert(THIS_FILE, 578, description);
	match_assert(THIS_FILE, 579, packet);

	simulation_table_definition_index = packet->read_integer(description, simulation_definition_table_index_bits()) - 1;
	if (simulation_table_definition_index != NONE)
	{
		definition_index = scenario_simulation_definition_table_get_definition_index(simulation_table_definition_index);
	}

	return definition_index;
}

long simulation_definition_table_index_bits(void)
{
	return k_simulation_definition_table_index_bits;
}

/* ---------- private code */

static bool object_is_dead_or_dying_biped(long object_index)
{
	bool dead_or_dying = false;

	match_assert(THIS_FILE, 604, object_index != NONE);

	if (object_get_type(object_index) == _object_type_biped)
	{
		unit_datum *biped = (unit_datum *)object_get_and_verify_type(object_index, _object_mask_biped);
		if ((biped->object.damage_flags.test(_object_dead_bit) && !biped_in_airborne_state(object_index)) ||
			unit_is_dying(object_index) ||
			biped->unit.flags.test(_unit_ragdoll_bit))
		{
			dead_or_dying = true;
		}
	}

	return dead_or_dying;
}

static long definition_index_get_scenario_simulation_definition_table_index(long definition_index)
{
	long table_index = NONE;
	scenario *scenario = global_scenario_try_and_get();

	match_assert(THIS_FILE, 627, definition_index != NONE);

	if (scenario != NULL && scenario->simulation_definition_table.count > 0)
	{
		table_index = bsearch_elements(&definition_index, scenario->simulation_definition_table.address, scenario->simulation_definition_table.count, sizeof(s_scenario_simulation_definition_table_element), simulation_definition_table_bsearch_proc, NULL);
	}

	return table_index;
}

static long scenario_simulation_definition_table_get_definition_index(long simulation_definition_table_index)
{
	long definition_index = NONE;
	scenario *scenario = global_scenario_try_and_get();

	match_assert(THIS_FILE, 650, simulation_definition_table_index != NONE);

	if (scenario != NULL && scenario->simulation_definition_table.count > 0 &&
		PIN(simulation_definition_table_index, 0, scenario->simulation_definition_table.count - 1) == simulation_definition_table_index)
	{
		s_scenario_simulation_definition_table_element *table_element = TAG_BLOCK_GET_ELEMENT(&scenario->simulation_definition_table, simulation_definition_table_index, s_scenario_simulation_definition_table_element);
		match_assert(THIS_FILE, 659, table_element->definition_index != NONE);
		definition_index = table_element->definition_index;
	}

	return definition_index;
}

static long simulation_definition_table_bsearch_proc(void const *inA, void const *inB, void const *compare_data)
{
	return *(long const *)inA - *(long const *)inB;
}

static void simulation_fixup_seat_acceleration(long object_index, real_point3d const *position, real_vector3d const *linear_velocity)
{
	match_assert(THIS_FILE, 681, object_index != NONE);

	if (object_get_type(object_index) == _object_type_vehicle)
	{
		unit_datum *unit = unit_get(object_index);
		real tick_length = game_tick_length();
		real_vector3d position_error;
		real_vector3d velocity_error;
		real_vector3d passenger_translation;
		c_multi_unit_passenger_iterator passenger_iterator;

		if (position != NULL)
		{
			vector_from_points3d(position, &unit->object.relative_position, &position_error);
			add_vectors3d((real_vector3d *)&unit->unit.seat_last_position, &position_error, (real_vector3d *)&unit->unit.seat_last_position);
		}

		if (linear_velocity != NULL)
		{
			subtract_vectors3d(linear_velocity, &unit->object.translational_velocity, &velocity_error);
			scale_vector3d(&velocity_error, tick_length, &passenger_translation);
		}

		passenger_iterator.begin(object_index);
		while (passenger_iterator.next())
		{
			unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);
			if (linear_velocity != NULL)
			{
				add_vectors3d((real_vector3d *)&passenger->unit.seat_last_position, &passenger_translation, (real_vector3d *)&passenger->unit.seat_last_position);
			}
			passenger->unit.flags.set(_unit_acceleration_clear_bit, true);
		}
	}
}

static void simulation_warp_object(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	bool allow_interpolation = true;
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 737, object->object.parent_object_index==NONE);

	if (position != NULL)
	{
		bool interpolation_position_threshold_exceeded = false;
		bool object_has_parent = false;
		bool object_is_under_local_motion_control = false;
		bool object_is_biped = object_get_type(object_index) == _object_type_biped;
		real interpolation_warp_threshold = k_simulation_object_warp_without_interpolation_threshold;

		interpolation_position_threshold_exceeded = distance_squared3d(&object->object.relative_position, position) > interpolation_warp_threshold * interpolation_warp_threshold;
		object_has_parent = object->object.parent_object_index != NONE;
		object_is_under_local_motion_control = simulation_query_local_predictive_control(object_index, _simulation_query_control_motion);

		allow_interpolation = !interpolation_position_threshold_exceeded && !object_has_parent && !object_is_under_local_motion_control && object_is_biped;
	}

	simulation_fixup_seat_acceleration(object_index, position, translational_velocity);

	if (allow_interpolation)
	{
		if (position != NULL)
		{
			object_datum *object = object_get(object_index);
			simulation_set_object_position_for_interpolation(object_index, &object->object.relative_position);
		}
		if (forward != NULL && up != NULL)
		{
			object_datum *object = object_get(object_index);
			simulation_set_object_orientation_for_interpolation(object_index, &object->object.forward, &object->object.up);
		}
	}
	else
	{
		simulation_disable_object_interpolation(object_index);
	}

	object_set_position(object_index, position, forward, up, NULL);
	object_set_velocities(object_index, translational_velocity, angular_velocity);
}

static void simulation_calculate_velocity_for_velocity_adjustment(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *linear_velocity, real_vector3d const *angular_velocity, real_vector3d *new_linear_velocity_out, real_vector3d *new_angular_velocity_out)
{
	match_assert(THIS_FILE, 809, object_index!=NONE);
	match_assert(THIS_FILE, 810, position);
	match_assert(THIS_FILE, 811, forward);
	match_assert(THIS_FILE, 812, up);
	match_assert(THIS_FILE, 813, linear_velocity);
	match_assert(THIS_FILE, 814, angular_velocity);
	match_assert(THIS_FILE, 815, new_linear_velocity_out);
	match_assert(THIS_FILE, 816, new_angular_velocity_out);

	real_matrix4x3 current_world_matrix;
	object_get_world_matrix(object_index, &current_world_matrix);

	real_matrix4x3 desired_world_matrix;
	matrix4x3_from_point_and_vectors(&desired_world_matrix, position, forward, up);

	real_matrix4x3 inverse_current_world_matrix;
	matrix4x3_inverse(&current_world_matrix, &inverse_current_world_matrix);

	real_matrix4x3 transform;
	matrix4x3_multiply(&desired_world_matrix, &inverse_current_world_matrix, &transform);

	real_quaternion rotation;
	matrix3x3_rotation_to_quaternion(&transform.matrix3x3, &rotation);

	real_vector3d angular_acceleration;
	real accerlation_magnitude;
	quaternion_to_angle_and_vector(&rotation, &accerlation_magnitude, &angular_acceleration);
	scale_vector3d(&angular_acceleration, accerlation_magnitude * k_velocity_adjustment_angular_update_scale, &angular_acceleration);
	limit3d(&angular_acceleration, k_velocity_adjustment_angular_update_limit);

	real_vector3d linear_acceleration;
	scale_vector3d((real_vector3d const *)&transform.position, k_velocity_adjustment_linear_adjustment_scale, &linear_acceleration);
	limit3d(&linear_acceleration, k_velocity_adjustment_linear_update_limit);

	add_vectors3d(linear_velocity, &linear_acceleration, new_linear_velocity_out);
	add_vectors3d(angular_velocity, &angular_acceleration, new_angular_velocity_out);
}
