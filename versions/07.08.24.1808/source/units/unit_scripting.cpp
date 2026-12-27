/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_unit_seats.h"
#include "hs/object_lists.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "models/models.h"
#include "objects/damage.h"
#include "objects/object_scripting.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\unit_scripting.cpp"

/* ---------- prototypes */

static bool unit_start_user_animation_private(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, long relative_object_index, bool enable_looping);

/* ---------- code */

void unit_scripting_set_maximum_vitality(long unit_index, real body_vitality, real shield_vitality)
{
	if (unit_index != NONE)
	{
		object_datum *object = object_get(unit_index);

		if (!object->object.damage_flags.test(_object_dead_bit))
		{
			object_initialize_vitality(unit_index, &body_vitality, &shield_vitality);
		}
	}
}

void units_scripting_set_maximum_vitality(long object_list_index, real body_vitality, real shield_vitality)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	while (object_index != NONE)
	{
		unit_scripting_set_maximum_vitality(object_index, body_vitality, shield_vitality);
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void unit_scripting_set_current_vitality(long unit_index, real body_vitality, real shield_vitality)
{
	if (unit_index != NONE)
	{
		object_datum *object = object_get(unit_index);

		if (!object->object.damage_flags.test(_object_dead_bit))
		{
			real shield_vitality_fraction;
			real body_vitality_fraction;

			if (object->object.maximum_shield_vitality <= 0.0f)
			{
				shield_vitality_fraction = 0.0f;
			}
			else if (shield_vitality >= object->object.maximum_shield_vitality)
			{
				shield_vitality_fraction = 1.0f;
			}
			else
			{
				shield_vitality_fraction = shield_vitality / object->object.maximum_shield_vitality;
			}

			if (object->object.maximum_body_vitality <= 0.0f)
			{
				body_vitality_fraction = 0.0f;
			}
			else if (body_vitality >= object->object.maximum_body_vitality)
			{
				body_vitality_fraction = 1.0f;
			}
			else
			{
				body_vitality_fraction = body_vitality / object->object.maximum_body_vitality;
			}

			if (object->object.shield_vitality > 0.0f && shield_vitality_fraction <= 0.0f)
			{
				object_deplete_shield(unit_index);
			}
			object->object.shield_vitality = shield_vitality_fraction;

			if (object->object.body_vitality > 0.0f && body_vitality_fraction <= 0.0f)
			{
				object_deplete_body(unit_index, global_damage_owner_unknown, true, false);
			}
			object->object.body_vitality = body_vitality_fraction;
		}
	}
}

void units_scripting_set_current_vitality(long object_list_index, real body_vitality, real shield_vitality)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	while (object_index != NONE)
	{
		unit_scripting_set_current_vitality(object_index, body_vitality, shield_vitality);
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

real unit_scripting_get_health(long unit_index)
{
	return object_scripting_get_health(unit_index);
}

real unit_scripting_get_shield(long unit_index)
{
	return object_scripting_get_shield(unit_index);
}

short unit_scripting_get_grenade_count(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	short grenade_count = 0;

	if (unit)
	{
		for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
		{
			grenade_count += unit->unit.grenade_counts[grenade_type];
		}
	}

	return grenade_count;
}

bool unit_scripting_has_weapon(long unit_index, long weapon_definition_index)
{
	bool result = false;

	if (unit_index != NONE && weapon_definition_index != NONE)
	{
		result = unit_has_weapon_definition_index(unit_index, weapon_definition_index);
	}

	return result;
}

bool unit_scripting_has_weapon_readied(long unit_index, long weapon_definition_index)
{
	bool result = false;

	if (unit_index != NONE && weapon_definition_index != NONE)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

			if (weapon_index != NONE && weapon_get(weapon_index)->definition_index == weapon_definition_index)
			{
				result = true;
			}
		}
	}

	return result;
}

void unit_scripting_impervious(long object_list_index, bool impervious)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	while (object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			unit->unit.flags.set(_unit_impervious_bit, impervious);
		}

		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void unit_scripting_doesnt_drop_items(long object_list_index)
{
	long object_list_reference_index;

	for (long object_index = object_list_get_first(object_list_index, &object_list_reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &object_list_reference_index))
	{
		unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			unit->unit.flags.set(_unit_doesnt_drop_items_bit, true);
		}
	}
}

void unit_scripting_suspended(long unit_index, bool suspend)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_suspended_bit, suspend);
		unit->object.translational_velocity = *global_zero_vector3d;

		if (unit->object.object_identifier.get_type() == _object_type_biped)
		{
			biped_datum *biped = biped_get(unit_index);

			biped->biped.flags.set(_biped_airborne_bit, false);
		}
	}
}

void unit_scripting_can_blink(long unit_index, bool can_blink)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_cannot_blink_bit, !can_blink);
	}
}

void unit_scripting_actively_controlled(long unit_index, bool actively_controlled)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_actively_controlled_bit, actively_controlled);
	}
}

void unit_scripting_set_active_camo(long unit_index, bool enable_active_camo, real transition_time)
{
	if (unit_index != NONE)
	{
		real minimum_transition_time = game_tick_length();
		real camouflage_rate = 1.0f / (0.25f * MAX(transition_time, minimum_transition_time));

		if (enable_active_camo)
		{
			unit_active_camouflage_enable(unit_index, camouflage_rate, false);
		}
		else
		{
			unit_active_camouflage_disable(unit_index, camouflage_rate);
		}
	}
}

void unit_scripting_open(long unit_index)
{
	unit_action_request request;

	csmemset(&request, 0, sizeof(request));
	request.type = _unit_action_open;
	request.vehicle_open_or_close.immediate = false;
	request.vehicle_open_or_close.startup_only = false;
	unit_action_submit(unit_index, &request);
}

void unit_scripting_close(long unit_index)
{
	unit_action_submit(unit_index, _unit_action_close);
}

bool unit_scripting_is_emitting(long unit_index)
{
	bool result = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (!unit->object.damage_flags.test(_object_dead_bit))
		{
			result = unit_action_executing(unit_index, _unit_action_emit_ai);
		}
	}

	return result;
}

bool unit_scripting_start_user_animation_list(long object_list_index, long animation_graph_index, string_id animation_name_id, bool interpolate)
{
	bool success = true;
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	while (object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			success = success && unit_start_user_animation(object_index, animation_graph_index, animation_name_id, interpolate);
		}

		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}

	return success;
}

void unit_scripting_stop_custom_animation(long unit_index)
{
	unit_stop_custom_animation(unit_index, _string_id_current);
}

void unit_scripting_set_emotion(long unit_index, short emotion)
{
	if (unit_index != NONE)
	{
		unit_set_emotional_state(unit_index, emotion, 1.0f, 1.0f);
	}
}

void unit_scripting_set_emotion_animation(long unit_index, string_id emotion_name)
{
	if (unit_index != NONE)
	{
		unit_set_emotional_state_by_name(unit_index, emotion_name, 1.0f, 1.0f);
	}
}

void unit_scripting_set_emotional_state(long unit_index, string_id emotion_name, real weight, short hs_ticks)
{
	if (unit_index != NONE)
	{
		real seconds = hs_ticks_to_seconds(hs_ticks);

		unit_set_emotional_state_by_name(unit_index, emotion_name, weight, seconds);
	}
}

void unit_scripting_raise_weapon(long unit_index, short hs_ticks)
{
	if (unit_index != NONE)
	{
		unit_animation_raise_weapon(unit_index, hs_ticks_to_seconds(hs_ticks));
	}
}

void unit_scripting_lower_weapon(long unit_index, short hs_ticks)
{
	if (unit_index != NONE)
	{
		unit_animation_lower_weapon(unit_index, hs_ticks_to_seconds(hs_ticks));
	}
}

bool unit_scripting_in_vehicle(long unit_index)
{
	bool in_vehicle = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.parent_seat_index != NONE)
		{
			in_vehicle = true;
		}
	}

	return in_vehicle;
}

bool unit_scripting_vehicle_test_seat(long unit_index, string_id seat_name_id, long child_index)
{
	bool in_seat = false;

	if (unit_index != NONE && child_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(unit_index);
		unit_datum *child_unit = unit_get(child_index);

		if (unit)
		{
			unit_seat_source seat_array[64];
			short num_seats = 0;

			num_seats = unit_get_all_seats(unit_index, seat_array, NUMBEROF(seat_array));
			for (long seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
			{
				unit_seat const *seat = seat_array[seat_array_index].seat;

				if ((seat_name_id == _string_id_invalid || seat_name_id == seat->label) &&
					child_unit->object.parent_object_index == seat_array[seat_array_index].unit_index &&
					child_unit->unit.parent_seat_index == seat_array[seat_array_index].seat_index)
				{
					in_seat = true;
					break;
				}
			}
		}
	}

	return in_seat;
}

bool unit_scripting_vehicle_test_seat_list(long parent_unit_index, string_id seat_name_id, long object_list_index)
{
	bool in_seat = false;

	if (parent_unit_index != NONE)
	{
		unit_seat_source seat_array[64];
		short num_seats = 0;

		num_seats = unit_get_all_seats(parent_unit_index, seat_array, NUMBEROF(seat_array));
		for (long seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
		{
			unit_seat const *seat = seat_array[seat_array_index].seat;
			long seat_index = seat_array[seat_array_index].seat_index;
			long unit_index = seat_array[seat_array_index].unit_index;

			if (seat_name_id == _string_id_invalid || seat_name_id == seat->label)
			{
				c_object_iterator<unit_datum> iterator;
				bool seat_filled_flag = false;

				iterator.begin(_object_mask_unit, 0);
				while (iterator.next())
				{
					unit_datum *child_unit = iterator.get_datum();

					if (child_unit->object.parent_object_index == unit_index && child_unit->unit.parent_seat_index == seat_index)
					{
						seat_filled_flag = true;
						break;
					}
				}

				if (seat_filled_flag)
				{
					long object_list_reference_index;
					long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

					while (object_index != NONE && iterator.get_index() != object_index)
					{
						object_index = object_list_get_next(object_list_index, &object_list_reference_index);
					}

					if (iterator.get_index() == object_index)
					{
						in_seat = true;
					}
				}
			}
		}
	}

	return in_seat;
}

void unit_scripting_enter_vehicle(long unit_index, long parent_unit_index, string_id seat_name_id)
{
	if (unit_index != NONE && parent_unit_index != NONE && seat_name_id != _string_id_empty_string)
	{
		unit_datum *unit = unit_get(unit_index);

		if (!unit->object.damage_flags.test(_object_dead_bit))
		{
			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
			}

			if (unit->object.parent_object_index == NONE)
			{
				unit_datum *parent_unit = unit_get(parent_unit_index);
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				match_assert(THIS_FILE, 601, parent_unit_definition);

				for (long seat_index = 0; seat_index < parent_unit_definition->unit.seats.count; seat_index++)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 605, parent_unit_definition)->unit.seats, seat_index, unit_seat);

					if (seat_name_id == seat->label &&
						!unit_seat_filled(parent_unit_index, seat_index) &&
						unit_has_animation_to_enter_seat(unit_index, parent_unit_index, seat_index))
					{
						unit_action_request request;

						request.type = _unit_action_vehicle_enter;
						request.vehicle_enter.vehicle_index = parent_unit_index;
						request.vehicle_enter.seat_index = seat_index;
						request.vehicle_enter.immediate = false;
						request.vehicle_enter.force_entry = false;
						unit_action_submit(unit_index, &request);
						break;
					}
				}
			}
		}
	}
}

void unit_scripting_board_vehicle(long unit_index, string_id seat_name_id)
{
	if (seat_name_id != _string_id_empty_string)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (parent_object->object.object_identifier.get_type() == _object_type_vehicle)
			{
				unit_datum *vehicle = (unit_datum *)parent_object;
				struct unit_definition *unit_definition = unit_definition_get(vehicle->definition_index);
				match_assert(THIS_FILE, 644, unit_definition);

				for (long seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 648, unit_definition)->unit.seats, seat_index, unit_seat);

					if (seat_name_id == seat->label)
					{
						unit_action_submit(unit_index, _unit_action_vehicle_board);
						break;
					}
				}
			}
		}
	}
}

void unit_scripting_exit_vehicle(long unit_index)
{
	unit_scripting_exit_vehicle2(unit_index, _unit_exit_vehicle_normal);
}

void unit_scripting_exit_vehicle2(long unit_index, short type)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			if (type == _unit_exit_vehicle_normal)
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit);
			}
			else if (type == _unit_exit_vehicle_ejection)
			{
				unit_action_request request;

				request.type = _unit_action_vehicle_ejection;
				request.vehicle_ejection.kill = false;
				request.vehicle_ejection.immediate = true;
				unit_action_submit(unit_index, &request);
			}
			else if (type == _unit_exit_vehicle_ejection_and_kill)
			{
				unit_action_request request;

				request.type = _unit_action_vehicle_ejection;
				request.vehicle_ejection.kill = true;
				request.vehicle_ejection.immediate = true;
				unit_action_submit(unit_index, &request);
			}
			else if (type == _unit_exit_vehicle_to_standing)
			{
				unit_action_request request;

				request.type = _unit_action_vehicle_exit;
				request.vehicle_exit.exit_to_standing = true;
				unit_action_submit(unit_index, &request);
			}
			else
			{
				error(_error_silent, "HS WARNING: unit_exit_vehicle passed invalid argument %i", type);
			}
		}
	}
}

long unit_scripting_unit_driver(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	long driver_unit_index = NONE;

	if (unit)
	{
		driver_unit_index = unit->unit.motion_control_unit_index;
	}

	return driver_unit_index;
}

long unit_scripting_unit_gunner(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	long gunner_unit_index = NONE;

	if (unit)
	{
		gunner_unit_index = unit->unit.weapon_control_unit_index;
	}

	return gunner_unit_index;
}

long unit_scripting_unit_riders(long unit_index)
{
	long object_list_index = NONE;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		object_list_index = object_list_new();
		if (object_list_index != NONE)
		{
			long child_index = unit->object.first_child_object_index;

			while (child_index != NONE)
			{
				object_datum *child = object_get(child_index);

				if (TEST_BIT(_object_mask_unit, child->object.object_identifier.get_type()))
				{
					unit_datum *child_unit = (unit_datum *)child;

					if (child_unit->unit.parent_seat_index != NONE)
					{
						object_list_add(object_list_index, child_index);
					}
				}

				child_index = child->object.next_object_index;
			}
		}
	}

	return object_list_index;
}

short vehicle_scripting_load_magic(long parent_object_index, long hs_unit_seat_designator, long object_list_index)
{
	short entry_count = 0;

	if (parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(parent_object_index);

		if (!parent_object->object.damage_flags.test(_object_dead_bit))
		{
			unit_seat_source seat_array[64];
			long seat_count = hs_get_unit_seats(parent_object_index, hs_unit_seat_designator, _vehicle_seat_desire_any, _unit_seat_empty, seat_array, NUMBEROF(seat_array));

			if (seat_count > 0)
			{
				long object_list_reference_index;

				for (long load_object_index = object_list_get_first(object_list_index, &object_list_reference_index);
					load_object_index != NONE;
					load_object_index = object_list_get_next(object_list_index, &object_list_reference_index))
				{
					object_datum *load_object = object_get(load_object_index);

					if (TEST_BIT(_object_mask_unit, load_object->object.object_identifier.get_type()))
					{
						unit_datum *load_unit = (unit_datum *)load_object;

						for (long seat_index = 0; seat_index < seat_count; seat_index++)
						{
							unit_seat_source *source = &seat_array[seat_index];

							if (source->unit_index != NONE && unit_has_animation_to_enter_seat(load_object_index, source->unit_index, source->seat_index))
							{
								unit_action_request request;

								if (load_unit->object.parent_object_index != NONE)
								{
									unit_action_submit(load_object_index, _unit_action_vehicle_exit_immediate);
								}

								request.type = _unit_action_vehicle_enter;
								request.vehicle_enter.vehicle_index = source->unit_index;
								request.vehicle_enter.seat_index = source->seat_index;
								request.vehicle_enter.immediate = false;
								request.vehicle_enter.force_entry = false;
								if (unit_action_submit(load_object_index, &request))
								{
									source->unit_index = NONE;
									entry_count++;
									break;
								}
							}
						}
					}
				}
			}
		}
	}

	return entry_count;
}

short vehicle_scripting_unload(long object_index, long hs_unit_seat_designator)
{
	short exit_count = 0;

	if (object_index != NONE)
	{
		unit_seat_source seat_array[64];
		long seat_count = hs_get_unit_seats(object_index, hs_unit_seat_designator, _vehicle_seat_desire_any, _unit_seat_occupied, seat_array, NUMBEROF(seat_array));

		for (long seat_index = 0; seat_index < seat_count; seat_index++)
		{
			if (seat_array[seat_index].unit_index != NONE)
			{
				long occupant_unit_index = unit_seat_get_occupant(seat_array[seat_index].unit_index, seat_array[seat_index].seat_index);

				if (occupant_unit_index != NONE && unit_action_submit(occupant_unit_index, _unit_action_vehicle_exit))
				{
					exit_count++;
				}
			}
		}
	}

	return exit_count;
}

void unit_scripting_set_animation_mode(long unit_index, string_id animation_mode_id)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 889, unit)->unit.animation_storage);

		unit_animation->forced_animation_mode_name = animation_mode_id;
	}
}

void unit_scripting_magic_melee_attack(void)
{
	long user_index = players_first_active_user();
	long unit_index = player_get_unit_index_from_user_index(user_index);

	if (unit_index != NONE)
	{
		unit_action_request request;

		csmemset(&request, 0, sizeof(request));
		request.type = _unit_action_melee_ai;
		request.melee_ai.melee_direction = _unit_melee_direction_front;
		unit_action_submit(unit_index, &request);
	}
}

void unit_scripting_aim_without_turning(long unit_index, bool aim_without_turning)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_aim_without_turning_bit, aim_without_turning);
	}
}

void unit_scripting_set_enterable_by_player(long unit_index, bool enterable_by_player)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_not_enterable_by_player_bit, !enterable_by_player);
	}
}

bool unit_scripting_get_enterable_by_player(long unit_index)
{
	bool result = true;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		/* an original bug: this returns the opposite, true if a player may not enter */
		result = unit->unit.flags.test(_unit_not_enterable_by_player_bit);
	}

	return result;
}

void unit_scripting_set_only_takes_damage_from_players_team_bit(long unit_index, bool only_takes_damage_from_players_team)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_only_takes_damage_from_players_team_bit, only_takes_damage_from_players_team);
	}
}

bool unit_custom_animation_at_frame(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, short frame_index)
{
	bool success = false;

	if (unit_start_user_animation(unit_index, animation_graph_index, animation_name_id, interpolate))
	{
		real animation_time = (real)frame_index / k_animation_frames_per_second;

		unit_animation_set_animation_time(unit_index, animation_time, false);
		success = true;
	}

	return success;
}

bool unit_start_user_animation(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate)
{
	return unit_start_user_animation_private(unit_index, animation_graph_index, animation_name_id, interpolate, NONE, false);
}

static bool unit_start_user_animation_private(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, long relative_object_index, bool enable_looping)
{
	bool success = false;

	if (unit_index != NONE && animation_graph_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit_animation_set_custom_animation(unit_index, animation_graph_index, animation_name_id, enable_looping, object_custom_animations_hold_on_last_frame()))
		{
			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1010, unit)->unit.animation_storage);

			object_set_always_active(unit_index, true);
			if (interpolate)
			{
				object_start_interpolation(unit_index, k_standard_interpolation_time);
			}
			else
			{
				object_reset_interpolation(unit_index);
			}

			unit_animation->flags.set(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, true);
			unit_animation->flags.set(_unit_animation_custom_bit, true);
			unit_animation->animation_relative_object_index = relative_object_index;
			if (relative_object_index != NONE)
			{
				object_stop_having_parent(unit_index);
				if (unit->object.physics_flags.test(_object_connected_to_physics_bit))
				{
					object_disconnect_from_physics(unit_index);
				}
				object_set_position(unit_index, global_origin3d, global_forward3d, global_up3d, NULL);
				object_set_velocities(unit_index, global_zero_vector3d, global_zero_vector3d);
				object_wake(unit_index);
				object_set_in_limbo(unit_index, false);
				object_activate(unit_index);
			}

			object_set_at_rest(unit_index, true);
			object_compute_node_matrices(unit_index);
			success = true;
		}
	}

	return success;
}

bool unit_start_user_animation_loop(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate)
{
	return unit_start_user_animation_private(unit_index, animation_graph_index, animation_name_id, interpolate, NONE, true);
}

bool unit_start_user_animation_relative(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, long relative_object_index)
{
	return unit_start_user_animation_private(unit_index, animation_graph_index, animation_name_id, interpolate, relative_object_index, false);
}

bool unit_start_user_animation_relative_loop(long unit_index, long animation_graph_index, string_id animation_name_id, bool interpolate, long relative_object_index)
{
	return unit_start_user_animation_private(unit_index, animation_graph_index, animation_name_id, interpolate, relative_object_index, true);
}

real unit_get_custom_animation_time_remaining(long unit_index)
{
	real time_remaining = 0.0f;

	if (unit_index != NONE && unit_animation_get_state(unit_index) == _string_id_user_animation)
	{
		real animation_duration;
		real animation_time = unit_animation_get_animation_time(unit_index, &animation_duration);

		time_remaining = animation_duration - animation_time;
	}

	return time_remaining;
}

short unit_get_custom_animation_scripting_ticks_remaining(long unit_index)
{
	real time_remaining = unit_get_custom_animation_time_remaining(unit_index);
	long hs_ticks_remaining = hs_seconds_to_ticks(time_remaining);

	hs_ticks_remaining = MAX(hs_ticks_remaining - 2, 0);

	return (short)hs_ticks_remaining;
}

void unit_stop_custom_animation(long unit_index, string_id seat_name)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1148, unit)->unit.animation_storage);

		if (unit_animation->flags.test(_unit_animation_custom_bit))
		{
			long previous_relative_object_index = unit_animation->animation_relative_object_index;
			bool previous_reattach_after_custom_animation = unit_animation->flags.test(_unit_animation_reattach_after_custom_animation_bit);

			unit_animation->flags.set(_unit_animation_custom_bit, false);
			unit_animation->flags.set(_unit_animation_reattach_after_custom_animation_bit, false);
			unit_animation->animation_relative_object_index = NONE;
			object_set_always_active(unit_index, false);
			unit_animation_restore_graph(unit_index);

			if (seat_name == _string_id_current)
			{
				seat_name = _string_id_patrol;
			}

			bool dual_wielding = unit_is_dual_wielding(unit_index);
			string_id primary_weapon_class = _string_id_current;
			string_id primary_weapon_name = _string_id_current;

			if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE)
			{
				match_assert(THIS_FILE, 1183, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]>=0 && unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit);

				long weapon_object_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]];
				if (weapon_object_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_object_index);
					weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

					primary_weapon_class = dual_wielding ? _string_id_dual : weapon_definition->weapon.weapon_class_name;
					primary_weapon_name = weapon_definition->weapon.weapon_name;
				}
			}

			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1196, unit)->object.animation_manager);
			animation_manager->pause_playback(false);
			unit_animation_set_seat_weapons_and_state(unit_index, seat_name, primary_weapon_class, primary_weapon_name, _string_id_idle, 0.0f, FLAG(_allow_default_state_bit), true);

			if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] != NONE)
			{
				match_assert(THIS_FILE, 1206, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]>=0 && unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit);

				long weapon_object_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]];
				if (weapon_object_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_object_index);
					weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
					string_id secondary_weapon_class = dual_wielding ? _string_id_dual : weapon_definition->weapon.weapon_class_name;

					unit_animation_set_weapon(unit_index, secondary_weapon_class, weapon_definition->weapon.weapon_name, false);
				}
			}

			if (previous_reattach_after_custom_animation && previous_relative_object_index != NONE)
			{
				object_reset_interpolation(unit_index);

				real_matrix4x3 desired_origin_matrix;
				::unit_definition *unit_definition = unit_definition_get(unit->definition_index);
				render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);
				real_matrix4x3 const *default_inverse_matrix = model_get_default_inverse_matrix(render_model, 0);
				real_matrix4x3 const *root_node_matrix = object_get_node_matrix(unit_index, 0);

				matrix4x3_multiply(root_node_matrix, default_inverse_matrix, &desired_origin_matrix);
				unit->object.physics_flags.set(_object_disable_physics_bit, false);
				if (unit->object.parent_object_index == NONE)
				{
					object_set_position(unit_index, &desired_origin_matrix.position, &desired_origin_matrix.forward, &desired_origin_matrix.up, NULL);
					object_set_velocities(unit_index, global_zero_vector3d, global_zero_vector3d);
					object_reconnect_to_physics(unit_index);
				}
			}
		}
	}
}

bool unit_is_playing_custom_animation(long unit_index)
{
	bool custom_animation = false;

	if (unit_index != NONE)
	{
		custom_animation = unit_animation_get_state(unit_index) == _string_id_user_animation;
	}

	return custom_animation;
}
