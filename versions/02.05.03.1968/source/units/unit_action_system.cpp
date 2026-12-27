/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "game/cheats.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\unit_action_system.cpp"

/* ---------- prototypes */

static bool unit_action_weapon_put_away(long unit_index);
static bool unit_action_weapon_ready_desired(long unit_index);

/* ---------- private code */

static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index == NONE)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 61, alignment_vector);
		set_real_vector3d(&unit->object.forward, alignment_vector->i, alignment_vector->j, 0.0f);
		unit->object.up = *global_up3d;
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 65, &unit->object.forward, &unit->object.up);
	}
}

static bool unit_action_animation_start(long unit_index, long impulse_name, short interpolation_frame_count)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	c_animation2_graph_navigator *navigator = &unit->object.animation;
	c_animation2_weapon_navigator *weapon_navigator = &unit->unit.animation.weapon;
	c_animation2_impulse_navigator *impulse_navigator = &unit->unit.animation.action;

	if (impulse_name == _string_id_invalid)
	{
		impulse_navigator->reset();
		interpolation_frame_count = 6;
		result = true;
	}
	else
	{
		result = navigator->find_parallel_impulse(impulse_navigator, weapon_navigator, (string_id)impulse_name);
	}

	if (result && interpolation_frame_count > 0)
	{
		object_start_interpolation(unit_index, interpolation_frame_count);
	}

	return result;
}

static void unit_action_adjust_for_seat_change(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short weapon_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 0);

	if (weapon_index != unit->unit.current_weapon_index)
	{
		unit_action_weapon_put_away(unit_index);

		if (weapon_index != NONE)
		{
			unit_action_request request;

			request.type = _unit_action_weapon_ready;
			request.weapon_ready.weapon_index = weapon_index;
			unit_action_submit(unit_index, request);
		}
	}
}

static bool unit_action_enter_seat(long unit_index, long parent_unit_index, short seat_index, bool animate, bool already_attached)
{
	bool result = false;

	if (unit_can_enter_seat(unit_index, parent_unit_index, seat_index, NULL))
	{
		unit_datum *unit = unit_get(unit_index);
		unit_datum *parent_unit = unit_get(parent_unit_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, unit_seat);
		real_vector3d offset;

		if (already_attached)
		{
			match_assert(THIS_FILE, 154, unit->object.parent_object_index==parent_unit_index);
		}
		else
		{
			match_assert(THIS_FILE, 158, unit->object.parent_object_index==NONE);
		}

		unit_prepare_to_change_seats(unit_index);

		{
			real_point3d old_origin;
			object_marker marker;

			object_get_origin(unit_index, &old_origin);
			object_get_markers_by_string_id(parent_unit_index, seat->marker_name.m_id, &marker, 1);
			vector_from_points3d(&marker.matrix.position, &old_origin, &offset);
			matrix4x3_inverse_transform_vector(&marker.matrix, &offset, &offset);
		}

		object_attach_to_marker(parent_unit_index, seat->marker_name.m_id, unit_index, _string_id_empty_string);
		unit->unit.parent_seat_index = seat_index;
		unit->object.parent_object_index = parent_unit_index;
		unit_update_driver_and_gunner(parent_unit_index);

		if (animate)
		{
			unit_animation_set_seat_and_state(unit_index, seat->label.m_id, _string_id_enter, true);
		}
		else
		{
			unit_animation_set_seat_and_state(unit_index, seat->label.m_id, _string_id_idle, true);
		}

		unit_action_adjust_for_seat_change(unit_index);
		object_offset_interpolation(unit_index, &offset);
		object_compute_node_matrices_recursive(unit_index);
		ai_handle_enter_vehicle(unit_index, parent_unit_index);
		unit_unzoom(unit_index);
		result = true;
	}

	return result;
}

static bool unit_action_vehicle_entry_submit(long unit_index, unit_action_request &request)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = unit_action_enter_seat(unit_index, request.vehicle_enter.vehicle_index, request.vehicle_enter.seat_index, true, false);

	if (result)
	{
		BIT_VECTOR_SET_FLAG(unit->unit.action_state.executing_actions, request.type, true);
	}

	return result;
}

static void unit_action_vehicle_entry_finished(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

	object_set_hidden(unit_index, TEST_FLAG(seat->flags, _unit_seat_is_invisible_bit));

	if (parent_unit->unit.driver_object_index == unit_index)
	{
		unit_animation_set_state(unit->object.parent_object_index, _string_id_closing);
	}
}

static void unit_action_exit_seat_end(long unit_index)
{
	static profile_section profile_section_unit_action_exit_seat_end = { "unit_action_exit_seat_end", NONE, true };

	profile_enter(profile_section_unit_action_exit_seat_end);

	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		real_vector3d transformed_exit_offset;
		real_point3d default_root_node_translation;
		long parent_object_index = unit->object.parent_object_index;
		real_point3d new_position;
		unit_datum *parent_unit = unit_get(parent_object_index);
		real_vector3d exit_offset;
		real_matrix4x3 const *default_matrix = NULL;

		{
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
			real_matrix4x3 const *node_matrix = object_get_node_matrix(unit_index, 0);
			object_marker marker;

			object_get_markers_by_string_id(parent_object_index, seat->marker_name.m_id, &marker, 1);
			vector_from_points3d(&marker.matrix.position, &node_matrix->position, &exit_offset);
			matrix4x3_inverse_transform_vector(&marker.matrix, &exit_offset, &transformed_exit_offset);
		}

		{
			unit_definition *unit_definition = unit_definition_get(unit->definition_index);
			s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);
			render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);
			render_model_node *root_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, 0, render_model_node);

			default_matrix = &root_node->default_inverse_matrix;
			default_root_node_translation = root_node->default_translation;
		}

		if (parent_unit->unit.driver_object_index == unit_index && parent_unit->object.animation.get_state_name() != _string_id_opening)
		{
			unit_animation_set_state(unit->object.parent_object_index, _string_id_opening);
		}

		unit->unit.last_vehicle_index = parent_object_index;
		unit->unit.game_time_at_last_vehicle_exit = game_time_get();

		if (unit->unit.driver_object_index == unit_index)
		{
			unit->unit.driver_object_index = NONE;
		}

		if (unit->unit.gunner_object_index == unit_index)
		{
			unit->unit.gunner_object_index = NONE;
		}

		object_detach(unit_index);
		new_position.x = exit_offset.i + unit->object.position.x;
		new_position.y = exit_offset.j + unit->object.position.y;
		new_position.z = exit_offset.k + unit->object.position.z - default_root_node_translation.z;
		object_set_position(unit_index, &new_position, NULL, NULL);

		{
			real_matrix4x3 const *new_node_matrix = object_get_node_matrix(unit_index, 0);
			real_matrix4x3 matrix;

			matrix4x3_multiply(new_node_matrix, default_matrix, &matrix);
			unit->object.forward = matrix.forward;
			unit->object.up = matrix.up;
		}

		object_set_hidden(unit_index, false);
		unit->unit.parent_seat_index = NONE;
		unit->unit.animation.desired_seat = _string_id_stand;

		if (parent_unit->unit.driver_object_index == unit_index)
		{
			parent_unit->unit.driver_object_index = NONE;
		}

		if (parent_unit->unit.gunner_object_index == unit_index)
		{
			parent_unit->unit.gunner_object_index = NONE;
		}

		unit_update_driver_and_gunner(parent_object_index);
		unit->unit.animation.desired_seat = _string_id_stand;
		unit->unit.animation_update.state_desired = _string_id_airborne;
		unit->unit.animation_update.crouching = false;
		unit_animation_set_seat_and_state(unit_index, _string_id_stand, _string_id_airborne, false);
		unit_action_adjust_for_seat_change(unit_index);
		((real_orientation *)object_header_block_get(unit_index, &unit->object.original_node_orientations))->translation = default_root_node_translation;

		if (unit->object.type == _object_type_biped)
		{
			biped_exit_seat_end(unit_index, parent_object_index);
		}

		object_compute_node_matrices_recursive(unit_index);
	}

	profile_exit(profile_section_unit_action_exit_seat_end);
}

/* ---------- public code */

bool unit_action_exit_seat(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		if (unit->object.type == _object_type_vehicle)
		{
			unit_action_exit_seat_end(unit_index);
		}
		else
		{
			unit_animation_set_state(unit_index, _string_id_exit);

			if (unit->object.animation.valid())
			{
				unit_datum *parent_unit = unit_get(unit->object.parent_object_index);

				if (parent_unit->unit.driver_object_index == unit_index)
				{
					unit_animation_set_state(unit->object.parent_object_index, _string_id_opening);
				}

				object_set_hidden(unit_index, false);
				ai_handle_exit_vehicle(unit_index, unit->object.parent_object_index);
				result = true;
			}
		}
	}

	return result;
}

/* ---------- private code */

static bool unit_action_vehicle_exit_submit(long unit_index, unit_action_request &request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	unit_seat *seat = unit_get_current_seat(unit_index);

	if (TEST_FLAG(seat->flags, _unit_seat_boarding_bit) && seat->boarding_seat != NONE && unit->unit.player_index != NONE)
	{
		result = unit_action_submit(unit_index, _unit_action_vehicle_board);
	}
	else
	{
		result = unit_action_exit_seat(unit_index);

		if (result)
		{
			BIT_VECTOR_SET_FLAG(unit->unit.action_state.executing_actions, request.type, true);
		}
	}

	return result;
}

static void unit_action_vehicle_exit_finished(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);
	render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);
	c_animation2_graph_navigator *graph_navigator = &unit->object.animation;
	c_animation2_impulse_navigator *impulse_navigator = &unit->object.animation.m_impulse;
	c_animation2_rig_definition *rig;
	real_vector3d root_velocity;
	real_matrix4x3 matrix;

	graph_navigator->get_graph_classes(NULL, &rig);
	rig->animation_get_root_velocity(impulse_navigator->get_animation_index(), impulse_navigator->get_frame_time(), render_model, &root_velocity);
	matrix4x3_transform_vector(object_get_world_matrix(unit_index, &matrix), &root_velocity, &root_velocity);
	unit_action_exit_seat_end(unit_index);
	add_vectors3d(&unit->object.translational_velocity, &root_velocity, &unit->object.translational_velocity);
}

static bool unit_action_vehicle_exit_immediate_submit(long unit_index, unit_action_request &request)
{
	unit_action_exit_seat_end(unit_index);

	return true;
}

static void unit_throw_grenade_move_to_hand(long unit_index)
{
	long object_index;
	unit_datum *unit = unit_get(unit_index);
	s_game_globals_grenade *grenade = scenario_get_game_globals()->grenades.count != 0 ?
		TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, unit->unit.current_grenade_index, s_game_globals_grenade) :
		NULL;

	if (unit->unit.player_index != NONE && (cheat.infinite_ammo || game_engine_infinite_grenades(unit->unit.player_index)))
	{
		/* the player does not run out */
	}
	else if (unit->unit.actor_index != NONE && actor_has_unlimited_grenades(unit->unit.actor_index))
	{
		/* nor does the actor */
	}
	else
	{
		match_assert(THIS_FILE, 537, unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES);
		match_assert(THIS_FILE, 538, unit->unit.grenade_counts[unit->unit.current_grenade_index]>0);
		unit->unit.grenade_counts[unit->unit.current_grenade_index] -= 1;
	}

	if (grenade)
	{
		object_placement_data placement_data;
		object_marker marker;

		object_get_markers_by_name(unit_index, "left hand", &marker, 1);
		object_placement_data_new(&placement_data, grenade->projectile.index, unit_index);
		placement_data.flags |= FLAG(_new_object_never_automatically_delete_bit);
		unit_get_aiming_vector(unit_index, &placement_data.forward);
		normalize3d(perpendicular3d(&placement_data.forward, &placement_data.up));
		placement_data.position = marker.matrix.position;
		object_index = object_new(&placement_data);

		if (object_index != NONE)
		{
			object_attach_to_node(unit_index, object_index, marker.node_index);
			unit->unit.action_state.throw_object_index = object_index;
			unit->unit.action_state.throw_state = _throw_in_hand;
		}
		else
		{
			unit->unit.action_state.throw_state = _throw_ending;
		}
	}
	else
	{
		unit->unit.action_state.throw_state = _throw_ending;
	}
}

static void unit_throw_grenade_release(long unit_index, bool premature)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->unit.action_state.throw_state == _throw_in_hand)
	{
		if (unit->unit.action_state.throw_object_index != NONE)
		{
			real_vector3d velocity;
			long grenade_index = unit->unit.action_state.throw_object_index;

			object_detach(grenade_index);

			if (unit->unit.actor_index != NONE)
			{
				real_point3d origin;

				object_get_origin(unit->unit.action_state.throw_object_index, &origin);
				actor_aim_grenade(unit->unit.actor_index, &origin, &velocity);
			}
			else
			{
				if (unit->unit.player_index != NONE)
				{
					s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
					real_vector3d forward;
					real_vector3d left;
					real_vector3d up;
					real_point3d new_grenade_origin;

					forward = unit->unit.aiming_vector;

					if (normalize3d(cross_product3d(global_up3d, &forward, &left)) == 0.0f)
					{
						left = *global_up3d;
					}

					normalize3d(cross_product3d(&forward, &left, &up));
					unit_get_camera_position(unit_index, &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &forward, (player_information->grenade_origin.i), &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &left, (player_information->grenade_origin.j), &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &up, (player_information->grenade_origin.k), &new_grenade_origin);
					object_translate(grenade_index, &new_grenade_origin, NULL);
				}

				{
					real scale = unit_definition->unit.grenade_velocity * (1.0f / TICKS_PER_SECOND);

					scale_vector3d(&unit->unit.aiming_vector, scale, &velocity);
				}
			}

			if (premature)
			{
				real power = (real)unit->unit.action_state.throw_ticks / (real)unit->unit.action_state.throw_full_power_ticks;

				if (power < 1.0f)
				{
					real_vector3d fumble_velocity;
					real range = _real_random_range(get_global_random_seed_address(), THIS_FILE, 647, 0.6f * (1.0f / TICKS_PER_SECOND), 1.4f * (1.0f / TICKS_PER_SECOND));

					scale_vector3d(&unit->unit.aiming_vector, range, &fumble_velocity);
					scale_vector3d(&velocity, power, &velocity);
					point_from_line3d((real_point3d *)&velocity, &fumble_velocity, 1.0f - power, (real_point3d *)&velocity);
				}
			}

			{
				object_datum *grenade = object_get(grenade_index);

				subtract_vectors3d(&velocity, &grenade->object.translational_velocity, &velocity);
				projectile_accelerate(grenade_index, &velocity);
			}

			unit->unit.action_state.throw_state = _throw_ending;
			unit->unit.action_state.throw_object_index = NONE;

			{
				real_point3d camera_position;

				unit_get_camera_position(unit_index, &camera_position);

				if (object_force_inside_bsp(grenade_index, &camera_position))
				{
				}
				else
				{
					object_delete(grenade_index);
				}
			}
		}
		else
		{
			unit->unit.action_state.throw_state = _throw_ending;
		}
	}
}

static bool unit_action_throw_grenade(long unit_index, unit_action_request &request)
{
	unit_datum *unit = unit_get(unit_index);
	long weapon_index = unit_get_current_weapon(unit_index);
	bool result;

	match_assert(THIS_FILE, 704, unit->object.type == _object_type_biped);
	result = false;

	if (unit_get_grenade_count(unit_index, unit_get_current_grenade_type(unit_index)) > 0 &&
		!unit_animation_busy(unit_index) &&
		!weapon_prevents_grenade_throwing(weapon_index))
	{
		if (weapon_index != NONE)
		{
			weapon_stop_reload(weapon_index);
		}

		biped_stop_melee_attack(unit_index);

		if (unit_action_animation_start(unit_index, _string_id_throw_grenade, 3))
		{
			animation const *animation;
			s_game_globals_grenade *grenade;
			real_vector2d aiming_alignment;

			unit->unit.action_state.throw_state = _throw_wind_up;
			unit->unit.action_state.throw_ticks = 0;
			animation = unit->unit.animation.action.get_animation(&unit->object.animation);

			if (animation)
			{
				unit->unit.action_state.throw_full_power_ticks = (short)(animation_key_frame_index(animation) - unit->unit.animation.action.get_frame_time() + 1.0f);
			}

			aiming_alignment = *(real_vector2d *)&unit->unit.aiming_vector;

			if (normalize2d(&aiming_alignment) > 0.0f)
			{
				unit_align_facing(unit_index, &aiming_alignment);
			}

			first_person_weapon_message_from_unit(unit_index, _first_person_weapon_message_throw_grenade);
			player_control_unzoom(user_index_from_unit_index(unit_index));

			grenade = scenario_get_game_globals()->grenades.count != 0 ?
				TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, unit->unit.current_grenade_index, s_game_globals_grenade) :
				NULL;

			if (grenade && grenade->throwing_effect.index != NONE)
			{
				effect_new_from_object(grenade->throwing_effect.index, unit_index, unit_index, 0.0f, 0.0f, NULL, NULL);
			}

			result = true;
		}
	}

	if (result)
	{
		BIT_VECTOR_SET_FLAG(unit->unit.action_state.executing_actions, _unit_action_grenade, true);
	}

	return result;
}

/* ---------- public code */

bool grenade_update(long unit_index)
{
	bool result = true;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = &unit->unit.action_state;

	switch (unit_action_state->throw_state)
	{
	case _throw_wind_up:
		if (unit->object.animation.get_frame_time() >= 2.0f)
		{
			unit_throw_grenade_move_to_hand(unit_index);
		}
		break;

	case _throw_ending:
		result = false;
		break;

	case _throw_in_hand:
		unit_action_state->throw_ticks += 1;

		if (unit_action_state->throw_ticks >= unit_action_state->throw_full_power_ticks)
		{
			unit_throw_grenade_release(unit_index, false);
		}
		break;
	}

	return result;
}

void grenade_interrupt(long unit_index)
{
	unit_throw_grenade_release(unit_index, true);
}

/* ---------- private code */

static bool unit_action_primary_recoil_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_fire_1, 2);
}

static bool unit_action_secondary_recoil_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_fire_2, 2);
}

static bool unit_action_weapon_primary_chamber_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_chamber_1, 2);
}

static bool unit_action_weapon_secondary_chamber_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_chamber_2, 2);
}

static bool unit_action_weapon_primary_reload_submit(long unit_index, unit_action_request &request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.current_weapon_index != NONE)
	{
		long weapon_index = unit_get_current_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			SET_FLAG(weapon->weapon.control_flags, _weapon_control_reload_bit, true);
			result = unit_action_animation_start(unit_index, _string_id_reload_1, 6);
		}
	}

	return result;
}

static void unit_action_weapon_primary_reload_interrupt(long unit_index)
{
	long weapon_index = unit_get_current_weapon(unit_index);

	if (weapon_index != NONE)
	{
		weapon_stop_reload(weapon_index);
	}
}

static bool unit_action_weapon_secondary_reload_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_reload_2, 6);
}

static bool unit_action_weapon_primary_charged_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_charged_1, 2);
}

static bool unit_action_weapon_secondary_charged_submit(long unit_index, unit_action_request &request)
{
	return unit_action_animation_start(unit_index, _string_id_charged_2, 2);
}

static bool unit_action_weapon_put_away(long unit_index)
{
	bool finished = false;
	unit_datum *unit = unit_get(unit_index);
	long weapon_index = unit_get_current_weapon(unit_index);

	if (weapon_index != NONE && weapon_put_away(weapon_index, true))
	{
		first_person_weapon_message_from_unit(unit_index, _first_person_weapon_message_put_away);
		item_hide_inventory(weapon_index);
		unit->unit.weapon_last_used_at_game_time[unit->unit.current_weapon_index] = game_time_get();
		unit->unit.current_weapon_index = NONE;
		finished = true;
	}

	unit_unzoom(unit_index);

	return finished;
}

static bool unit_action_weapon_ready_desired(long unit_index)
{
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	long desired_weapon_index = unit_get_desired_weapon(unit_index);

	if (desired_weapon_index != NONE && unit_set_or_test_weapon_label(unit_index, weapon_get_label(desired_weapon_index), true))
	{
		char const *hand_marker = NULL;
		char const *grip_marker = NULL;
		c_animation2_weapon_class_definition *weapon_class;

		unit->unit.animation.weapon.get_classes(&unit->object.animation, &weapon_class, NULL);
		hand_marker = string_id_get_string_const(weapon_class->m_hand_marker_name);
		grip_marker = string_id_get_string_const(weapon_class->m_grip_marker_name);
		item_show_inventory(desired_weapon_index, unit_index, weapon_class->m_hand_marker_name, weapon_class->m_grip_marker_name);
		unit->unit.current_weapon_index = unit->unit.desired_weapon_index;
		weapon_ready(desired_weapon_index);
		first_person_weapon_message_from_unit(unit_index, _first_person_weapon_message_ready);
		unit->unit.desired_weapon_index = NONE;
		success = unit_action_animation_start(unit_index, _string_id_ready, 6);
	}

	unit_unzoom(unit_index);

	return success;
}

static bool unit_action_weapon_ready_submit(long unit_index, unit_action_request &request)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_weapon_index = request.weapon_ready.weapon_index;
	unit_action_weapon_ready_desired(unit_index);

	return true;
}

static bool unit_action_weapon_switch_submit(long unit_index, unit_action_request &request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.desired_weapon_index != unit->unit.current_weapon_index && !unit_animation_busy(unit_index))
	{
		long desired_weapon_index = unit_get_desired_weapon(unit_index);

		if (desired_weapon_index != NONE && unit_can_use_weapon(unit_index, desired_weapon_index))
		{
			if (unit->unit.current_weapon_index == NONE)
			{
				unit_action_weapon_ready_desired(unit_index);
			}
			else
			{
				unit_action_animation_start(unit_index, _string_id_put_away, 6);

				if (unit_action_weapon_put_away(unit_index))
				{
					unit_action_weapon_ready_desired(unit_index);
				}
				else
				{
					BIT_VECTOR_SET_FLAG(unit->unit.action_state.executing_actions, _unit_action_weapon_switch, true);
				}
			}
		}

		result = true;
	}

	return result;
}

/* ---------- public code */

bool unit_action_weapon_switch_update(long unit_index)
{
	bool result = true;

	if (unit_action_weapon_put_away(unit_index))
	{
		unit_action_weapon_ready_desired(unit_index);
		result = false;
	}

	return result;
}

/* ---------- private code */

static bool unit_action_drop_current_weapon_submit(long unit_index, unit_action_request &request)
{
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	long current_weapon_index = unit_get_current_weapon(unit_index);
	short next_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 1);

	if (current_weapon_index != NONE &&
		(next_index != unit->unit.current_weapon_index || true) &&
		!TEST_FLAG(object_get(current_weapon_index)->object.flags, _object_hidden_bit) &&
		weapon_put_away(current_weapon_index, true))
	{
		first_person_weapon_message_from_unit(unit_index, _first_person_weapon_message_drop);
		item_hide_inventory(current_weapon_index);
		unit_drop_item(unit_index, current_weapon_index);
		unit->unit.weapon_object_indices[unit->unit.current_weapon_index] = NONE;
		unit->unit.current_weapon_index = NONE;
		unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, NONE, 0);

		if (!weapon_can_be_fired(current_weapon_index))
		{
			object_delete(current_weapon_index);
		}

		success = true;
	}

	return success;
}

static bool unit_action_open_submit(long unit_index, unit_action_request &request)
{
	unit_animation_set_state(unit_index, _string_id_opening);

	return true;
}

static bool unit_action_close_submit(long unit_index, unit_action_request &request)
{
	unit_animation_set_state(unit_index, _string_id_closing);

	return true;
}

static bool unit_action_can_play_animation_impulse(long unit_index, long animation_name)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit_animation_busy(unit_index))
	{
		result = false;
	}
	else if (unit->object.parent_object_index != NONE)
	{
		if (unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_try_and_get(unit->object.parent_object_index);

			if (parent_unit)
			{
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				switch (animation_name)
				{
				case _string_id_panic:
				case _string_id_celebrate:
					result = TEST_FLAG(seat_definition->flags, _unit_seat_allow_vehicle_communication_animations_bit);
					break;
				}
			}
		}
	}
	else
	{
		switch (animation_name)
		{
		case _string_id_panic:
		case _string_id_celebrate:
			result = false;
			break;

		default:
			result = true;
			break;
		}
	}

	return result;
}

static short unit_action_impulse_get_interpolation(long animation_name)
{
	short result = 0;

	switch (animation_name)
	{
	case _string_id_dive_front:
	case _string_id_dive_back:
	case _string_id_dive_left:
	case _string_id_dive_right:
	case _string_id_surprise_front:
	case _string_id_surprise_back:
		result = 3;
		break;

	case _string_id_berserk:
	case _string_id_evade_left:
	case _string_id_evade_right:
	case _string_id_signal_move:
	case _string_id_signal_attack:
	case _string_id_warn:
	case _string_id_celebrate:
	case _string_id_panic:
		result = 6;
		break;

	default:
		match_halt(THIS_FILE, 1330);
		break;
	}

	return result;
}

/* ---------- public code */

bool unit_action_ai_impulse(long unit_index, long animation_name, real_vector2d *alignment_vector)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit_action_can_play_animation_impulse(unit_index, animation_name) && unit_animation_set_state(unit_index, (string_id)animation_name))
	{
		long interpolation_frame_count = unit_action_impulse_get_interpolation(animation_name);

		object_start_interpolation(unit_index, (short)interpolation_frame_count);
		unit->unit.animation.flags |= FLAG(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit);

		if (alignment_vector && unit->object.type == _object_type_biped && unit->object.parent_object_index == NONE)
		{
			unit_align_facing(unit_index, alignment_vector);
		}

		result = true;
	}

	return result;
}

bool unit_action_test_impulse(long unit_index, long animation_name)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit_action_can_play_animation_impulse(unit_index, animation_name))
	{
		c_animation2_impulse_navigator impulse;

		unit->object.animation.find_parallel_impulse(&impulse, &unit->unit.animation.weapon, (string_id)animation_name);
		result = impulse.get_animation_index() != NONE;
	}

	return result;
}

/* ---------- private code */

static bool unit_action_ai_impulse_submit(long unit_index, unit_action_request &request)
{
	bool result;

	if (request.ai_impulse.valid_alignment)
	{
		result = unit_action_ai_impulse(unit_index, request.ai_impulse.animation_name, &request.ai_impulse.alignment);
	}
	else
	{
		result = unit_action_ai_impulse(unit_index, request.ai_impulse.animation_name, NULL);
	}

	return result;
}

static bool unit_action_melee_submit(long unit_index, unit_action_request &request)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation2_graph_navigator *navigator = &unit->object.animation;
	c_animation2_weapon_navigator *weapon_navigator = &unit->unit.animation.weapon;
	c_animation2_impulse_navigator *impulse_navigator = &unit->unit.animation.action;
	bool result = false;

	result = navigator->find_parallel_impulse(impulse_navigator, weapon_navigator, (string_id)request.melee.animation_name);

	if (!result)
	{
		switch (request.melee.animation_name)
		{
		case _string_id_melee_1sthit:
		case _string_id_melee_2ndhit:
		case _string_id_melee_3rdhit:
			result = navigator->find_parallel_impulse(impulse_navigator, weapon_navigator, _string_id_melee);
			break;

		case _string_id_melee_1sthit2idle:
		case _string_id_melee_2ndhit2idle:
			result = true;
			break;
		}
	}

	if (result)
	{
		result = unit_action_animation_start(unit_index, request.melee.animation_name, 0);

		if (result)
		{
			object_reset_interpolation(unit_index);
		}
	}

	return result;
}

static bool unit_action_vehicle_board_submit(long unit_index, unit_action_request &request)
{
	bool result = true;

	result = unit_animation_set_state(unit_index, _string_id_board);

	if (result)
	{
		unit_datum *unit = unit_get(unit_index);
		long occupant_unit_index;

		if (unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (TEST_MASK(FLAG(parent_object->object.type), _object_mask_unit))
			{
				unit_datum *parent_unit = (unit_datum *)parent_object;
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (seat_definition->boarding_seat != NONE)
				{
					occupant_unit_index = unit_seat_get_occupant(unit->object.parent_object_index, seat_definition->boarding_seat);

					if (occupant_unit_index != NONE)
					{
						unit_action_request ejection_request;

						ejection_request.type = _unit_action_vehicle_ejection;
						ejection_request.vehicle_ejection.kill = false;
						unit_action_submit(occupant_unit_index, ejection_request);
					}
				}
			}
		}
	}

	return result;
}

static void unit_action_vehicle_board_finished(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(unit->object.parent_object_index);

		if (TEST_MASK(FLAG(parent_object->object.type), _object_mask_unit))
		{
			unit_datum *parent_unit = (unit_datum *)parent_object;
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			short boarding_seat_index;

			{
				unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				boarding_seat_index = seat_definition->boarding_seat;
			}

			if (boarding_seat_index != NONE)
			{
				unit_action_enter_seat(unit_index, unit->object.parent_object_index, boarding_seat_index, false, true);
			}
			else
			{
				error(_error_silent, "WARNING: Tried to board from a non-boarding seat, or boarding seat has no target seat specified.");
			}
		}
		else
		{
			error(_error_silent, "WARNING: Tried to board when I wasn't in a unit!");
		}
	}
	else
	{
		error(_error_silent, "WARNING: Tried to board when I wasn't in a vehicle!");
	}
}

static bool unit_action_vehicle_ejection_submit(long unit_index, unit_action_request &request)
{
	bool result = unit_animation_set_state(unit_index, _string_id_ejection);

	if (result)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.action_state.ejection_kill = request.vehicle_ejection.kill;
	}

	return result;
}

static void unit_action_vehicle_ejection_finished(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit_action_vehicle_exit_finished(unit_index);

	if (unit->unit.action_state.ejection_kill)
	{
		unit_kill(unit_index);
	}
}

/* ---------- globals */

static unit_action_definition unit_action_vehicle_enter_definition =
{
	unit_action_vehicle_entry_submit,
	NULL,
	unit_action_vehicle_entry_finished,
	NULL
};

static unit_action_definition unit_action_vehicle_exit_definition =
{
	unit_action_vehicle_exit_submit,
	NULL,
	unit_action_vehicle_exit_finished,
	NULL
};

static unit_action_definition unit_action_vehicle_exit_immediate_definition =
{
	unit_action_vehicle_exit_immediate_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_grenade_definition =
{
	unit_action_throw_grenade,
	grenade_update,
	NULL,
	grenade_interrupt
};

static unit_action_definition unit_action_weapon_primary_recoil_definition =
{
	unit_action_primary_recoil_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_secondary_recoil_definition =
{
	unit_action_secondary_recoil_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_primary_chamber_definition =
{
	unit_action_weapon_primary_chamber_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_secondary_chamber_definition =
{
	unit_action_weapon_secondary_chamber_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_primary_reload_definition =
{
	unit_action_weapon_primary_reload_submit,
	NULL,
	NULL,
	unit_action_weapon_primary_reload_interrupt
};

static unit_action_definition unit_action_weapon_secondary_reload_definition =
{
	unit_action_weapon_secondary_reload_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_primary_charged_definition =
{
	unit_action_weapon_primary_charged_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_secondary_charged_definition =
{
	unit_action_weapon_secondary_charged_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_ready_definition =
{
	unit_action_weapon_ready_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_switch_definition =
{
	unit_action_weapon_switch_submit,
	unit_action_weapon_switch_update,
	NULL,
	NULL
};

static unit_action_definition unit_action_weapon_drop_definition =
{
	unit_action_drop_current_weapon_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_open_definition =
{
	unit_action_open_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_close_definition =
{
	unit_action_close_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_ai_impulse_definition =
{
	unit_action_ai_impulse_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_melee_definition =
{
	unit_action_melee_submit,
	NULL,
	NULL,
	NULL
};

static unit_action_definition unit_action_vehicle_board_definition =
{
	unit_action_vehicle_board_submit,
	NULL,
	unit_action_vehicle_board_finished,
	NULL
};

static unit_action_definition unit_action_vehicle_ejection_definition =
{
	unit_action_vehicle_ejection_submit,
	NULL,
	unit_action_vehicle_ejection_finished,
	NULL
};

unit_action_definition *global_unit_action_list[NUMBER_OF_UNIT_ACTIONS] =
{
	&unit_action_grenade_definition,
	&unit_action_vehicle_enter_definition,
	&unit_action_vehicle_exit_definition,
	&unit_action_vehicle_exit_immediate_definition,
	NULL,
	NULL,
	&unit_action_weapon_primary_recoil_definition,
	&unit_action_weapon_secondary_recoil_definition,
	&unit_action_weapon_primary_chamber_definition,
	&unit_action_weapon_secondary_chamber_definition,
	&unit_action_weapon_primary_reload_definition,
	&unit_action_weapon_secondary_reload_definition,
	&unit_action_weapon_primary_charged_definition,
	&unit_action_weapon_secondary_charged_definition,
	&unit_action_weapon_ready_definition,
	&unit_action_weapon_switch_definition,
	&unit_action_weapon_drop_definition,
	&unit_action_open_definition,
	&unit_action_close_definition,
	&unit_action_ai_impulse_definition,
	&unit_action_melee_definition,
	&unit_action_vehicle_board_definition,
	&unit_action_vehicle_ejection_definition
};

/* ---------- public code */

void unit_action_update(long unit_index)
{
	short action_iterator;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = &unit->unit.action_state;

	for (action_iterator = 0; action_iterator < NUMBER_OF_UNIT_ACTIONS; action_iterator++)
	{
		if (BIT_VECTOR_TEST_FLAG(unit_action_state->executing_actions, action_iterator))
		{
			unit_action_definition *action_definition = global_unit_action_list[action_iterator];

			if (action_definition->update)
			{
				bool result = action_definition->update(unit_index);

				if (!result)
				{
					BIT_VECTOR_SET_FLAG(unit_action_state->executing_actions, action_iterator, false);
				}
			}
		}
	}
}

void unit_action_finished(long unit_index, short action_type)
{
	unit_datum *unit = unit_get(unit_index);
	unit_action_definition *action_definition = global_unit_action_list[action_type];

	if (action_definition->finished)
	{
		action_definition->finished(unit_index);
	}

	BIT_VECTOR_SET_FLAG(unit->unit.action_state.executing_actions, action_type, false);
}

void unit_action_interrupted(long unit_index, short action_type)
{
	unit_datum *unit = unit_get(unit_index);
	unit_action_definition *action_definition = global_unit_action_list[action_type];

	if (action_definition->interrupt)
	{
		action_definition->interrupt(unit_index);
	}

	BIT_VECTOR_SET_FLAG(unit->unit.action_state.executing_actions, action_type, false);
}

bool unit_action_executing(long unit_index, short action_type)
{
	unit_datum *unit = unit_get(unit_index);

	return BIT_VECTOR_TEST_FLAG(unit->unit.action_state.executing_actions, action_type);
}

bool unit_action_submit(long unit_index, short action_type)
{
	unit_action_request request;

	request.type = action_type;

	return unit_action_submit(unit_index, request);
}

bool unit_action_submit_impulse(long unit_index, long animation_name, real_vector2d *alignment_vector)
{
	unit_action_request request;

	request.type = _unit_action_ai_impulse;
	request.ai_impulse.animation_name = animation_name;

	if (alignment_vector)
	{
		request.ai_impulse.alignment = *alignment_vector;
		request.ai_impulse.valid_alignment = true;
	}
	else
	{
		request.ai_impulse.valid_alignment = false;
	}

	return unit_action_submit(unit_index, request);
}

bool unit_action_submit(long unit_index, unit_action_request &request)
{
	bool result = true;
	unit_action_definition *action_definition = global_unit_action_list[request.type];

	if (action_definition && action_definition->submit)
	{
		result = action_definition->submit(unit_index, request);
	}

	return result;
}
