/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/character_physics_mode_flying.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/character_physics_mode_melee.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "physics/havok_math.h"
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>
#include <hkcollide2/shape/transform/hkTransformShape.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\character_physics.cpp"

/* ---------- globals */

bool enable_animation_influenced_flight = true;
bool enable_flight_noise;

/* ---------- public code */

void c_character_physics_component::initialize(long object_index)
{
	m_object_index = object_index;
	m_mode = _mode_none;
	m_localized_physics_object_index = NONE;
	m_localized_physics_object_in_use_index = NONE;
	match_assert(THIS_FILE, 38, m_object_index!=NONE);
}

void c_character_physics_component::set_mode(e_mode mode)
{
	e_mode old_mode = (e_mode)m_mode;

	if (m_mode != _mode_none)
	{
		switch (get_mode())
		{
		case _mode_ground:
			get_mode_ground()->dispose();
			break;
		case _mode_flying:
			get_mode_flying()->dispose();
			break;
		case _mode_dead:
			get_mode_dead()->dispose();
			break;
		case _mode_melee:
			get_mode_melee()->dispose();
			break;
		case _mode_posture:
		case _mode_climbing:
			get_mode_sentinel()->dispose(m_object_index);
			break;
		default:
			match_unreachable(THIS_FILE, 69);
			break;
		}
	}

	m_mode = (byte)mode;

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->initialize();
		break;
	case _mode_flying:
		get_mode_flying()->initialize();
		break;
	case _mode_dead:
		get_mode_dead()->initialize();
		break;
	case _mode_melee:
		get_mode_melee()->initialize();
		break;
	case _mode_posture:
	case _mode_climbing:
		{
			real_point3d position;

			object_get_origin(m_object_index, &position);
			get_mode_sentinel()->initialize(get_mode() == _mode_climbing, &position);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 101);
		break;
	}

	if (old_mode != get_mode() &&
		(old_mode == _mode_dead ||
		get_mode() == _mode_dead ||
		old_mode == _mode_posture ||
		old_mode == _mode_climbing ||
		get_mode() == _mode_posture ||
		get_mode() == _mode_climbing))
	{
		havok_object_rebuild(m_object_index);
	}
}

c_character_physics_component::e_mode c_character_physics_component::get_mode() const
{
	match_assert(THIS_FILE, 122, IN_RANGE(m_mode, _mode_first, _mode_last));

	return (e_mode)m_mode;
}

bool c_character_physics_component::is_sentinel_mode() const
{
	e_mode mode = get_mode();

	return mode == _mode_posture || mode == _mode_climbing;
}

void c_character_physics_component::set_localized_physics_object_index(long object_index)
{
	m_localized_physics_object_index = object_index;
}

long c_character_physics_component::get_localized_physics_object_index() const
{
	return m_localized_physics_object_index;
}

long c_character_physics_component::get_localized_physics_object_in_use_index() const
{
	return m_localized_physics_object_in_use_index;
}

void c_character_physics_component::update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	match_assert_valid_real_normal3d(THIS_FILE, 159, &physics_input->up);
	match_assert_valid_real_normal3d(THIS_FILE, 160, &physics_input->forward);
	match_assert(THIS_FILE, 161, physics_input->mode==get_mode());
	match_assert(THIS_FILE, 162, physics_input->sub_initialized);

	physics_output->flags = 0;
	physics_output->up = physics_input->up;
	physics_output->forward = physics_input->forward;
	physics_output->new_velocity = *global_zero_vector3d;
	physics_output->animation_state = s_character_physics_update_output_datum::_state_none;
	physics_output->animation_state_urgent = false;
	physics_output->sentinel.is_origin_translated_flag = false;
	physics_output->sentinel.translated_origin = *global_origin3d;
	physics_output->ground.surface_velocity = *global_zero_vector3d;

	if (m_collision_damage_immunity_counter > 0)
	{
		m_collision_damage_immunity_counter--;
	}

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->update(physics_output, physics_input);
		break;
	case _mode_flying:
		get_mode_flying()->update(physics_output, physics_input);
		break;
	case _mode_dead:
		get_mode_dead()->update(physics_output, physics_input);
		break;
	case _mode_melee:
		ping_collision_damage_immunity_counter();
		get_mode_melee()->update(physics_output, physics_input);
		break;
	case _mode_posture:
	case _mode_climbing:
		get_mode_sentinel()->update(physics_output, physics_input);
		break;
	default:
		match_unreachable(THIS_FILE, 205);
		break;
	}

	update_animation(physics_output, physics_input);

	if (physics_input->shape_switch_request != NULL)
	{
		c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);

		if (havok_component->rigid_body_is_shape_current_shape(0, physics_input->shape_switch_request))
		{
			SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_can_swap_shape_bit, true);
		}
		else if (physics_input->shape_switch_request->getType() == HK_SHAPE_CAPSULE)
		{
			real radius_inset = get_havok_constants()->havok_collision_tolerance + _valid_real_epsilon;
			hkCapsuleShape const *input_capsule = (hkCapsuleShape const *)physics_input->shape_switch_request;
			hkCapsuleShape capsule_shape(input_capsule->getVertex(0), input_capsule->getVertex(1), _tmpl_FLOOR<real>(input_capsule->getRadius() - radius_inset, get_havok_constants()->havok_collision_tolerance));
			real_matrix4x3 transform;

			havok_component->get_rigid_body_transform(0, &transform);
			transform.position.z += 0.5f * radius_inset;

			bool collides = havok_world_shape_collides(&capsule_shape, physics_input->havok_component_index, &transform, physics_input->havok_group);
			SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_can_swap_shape_bit, !collides);
		}
		else if (physics_input->shape_switch_request->getType() == HK_SHAPE_SPHERE ||
			physics_input->shape_switch_request->getType() == HK_SHAPE_TRANSFORM &&
			((hkTransformShape const *)physics_input->shape_switch_request)->getChildShape()->getType() == HK_SHAPE_SPHERE)
		{
			SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_can_swap_shape_bit, true);
		}
		else
		{
			SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_can_swap_shape_bit, false);
		}
	}

	if (physics_input->character_physics_definition->flags.test(s_character_physics_definition::_not_physical_bit))
	{
		real_point3d new_position;

		object_set_velocities(m_object_index, &physics_output->new_velocity, NULL);
		point_from_line3d(&physics_input->position, &physics_output->new_velocity, (game_tick_length()), &new_position);
		object_move_position(m_object_index, &new_position, NULL, NULL, NULL);
	}
}

void c_character_physics_component::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 264, physics_input->sub_initialized);
	match_assert(THIS_FILE, 265, physics_input->mode==get_mode());

	physics_output->flags = 0;
	physics_output->ground.ground_contact_point_index = NONE;
	physics_output->ground.bumped_object_index = NONE;
	physics_output->localized_physics_in_use_object_index = NONE;
	SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, true);

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->move(physics_output, physics_input);
		break;
	case _mode_flying:
		get_mode_flying()->move(physics_output, physics_input);
		break;
	case _mode_dead:
		get_mode_dead()->move(physics_output, physics_input);
		break;
	case _mode_melee:
		get_mode_melee()->move(physics_output, physics_input);
		break;
	case _mode_posture:
	case _mode_climbing:
		get_mode_sentinel()->move(physics_output, physics_input);
		break;
	default:
		match_unreachable(THIS_FILE, 292);
		break;
	}

	if (physics_output->localized_physics_in_use_object_index == get_localized_physics_object_index())
	{
		m_localized_physics_object_in_use_index = physics_output->localized_physics_in_use_object_index;
	}
	else if (m_localized_physics_object_index == NONE)
	{
		m_localized_physics_object_in_use_index = NONE;
	}
}

void c_character_physics_component::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 313, physics_input->mode==get_mode());
	match_assert(THIS_FILE, 314, physics_input->sub_initialized);

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->snap_facing(forward, up, physics_input);
		break;
	case _mode_flying:
		get_mode_flying()->snap_facing(forward, up, physics_input);
		break;
	case _mode_dead:
		get_mode_dead()->snap_facing(forward, up, physics_input);
		break;
	case _mode_melee:
		get_mode_melee()->snap_facing(forward, up, physics_input);
		break;
	case _mode_posture:
	case _mode_climbing:
		get_mode_sentinel()->snap_facing(forward, up, physics_input);
		break;
	default:
		match_unreachable(THIS_FILE, 335);
		break;
	}
}

void c_character_physics_component::copy_localized_physics(c_character_physics_component const *source_physics_component)
{
	match_assert(THIS_FILE, 343, source_physics_component!=NULL);

	m_localized_physics_object_index = source_physics_component->m_localized_physics_object_index;
	m_localized_physics_object_in_use_index = source_physics_component->m_localized_physics_object_in_use_index;
}

void c_character_physics_component::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 355, physics_input->mode==get_mode());
	match_assert(THIS_FILE, 356, physics_input->sub_initialized);

	if (TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_urgent_transition_to_idle_state_bit))
	{
		physics_output->animation_state = s_character_physics_update_output_datum::_state_idle;
		physics_output->animation_state_urgent = true;
	}
	else
	{
		switch (get_mode())
		{
		case _mode_ground:
			get_mode_ground()->update_animation(physics_output, physics_input);
			break;
		case _mode_flying:
			get_mode_flying()->update_animation(physics_output, physics_input);
			break;
		case _mode_dead:
			get_mode_dead()->update_animation(physics_output, physics_input);
			break;
		case _mode_melee:
			get_mode_melee()->update_animation(physics_output, physics_input);
			break;
		case _mode_posture:
		case _mode_climbing:
			get_mode_sentinel()->update_animation(physics_output, physics_input);
			break;
		default:
			match_unreachable(THIS_FILE, 385);
			break;
		}
	}
}

bool c_character_physics_component::is_immune_to_collision_damage() const
{
	return m_collision_damage_immunity_counter != 0;
}

void c_character_physics_component::ping_collision_damage_immunity_counter()
{
	real const k_collision_damage_immunity_duration = 0.3f;

	match_assert(THIS_FILE, 404, game_seconds_to_ticks_round(k_collision_damage_immunity_duration)<=UNSIGNED_CHAR_MAX);

	m_collision_damage_immunity_counter = (byte)game_seconds_to_ticks_round(k_collision_damage_immunity_duration);
}

c_character_physics_mode_ground_datum *c_character_physics_component::get_mode_ground()
{
	match_assert(THIS_FILE, 415, get_mode()==_mode_ground);

	return (c_character_physics_mode_ground_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_flying_datum *c_character_physics_component::get_mode_flying()
{
	match_assert(THIS_FILE, 424, get_mode()==_mode_flying);

	return (c_character_physics_mode_flying_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_dead_datum *c_character_physics_component::get_mode_dead()
{
	match_assert(THIS_FILE, 433, get_mode()==_mode_dead);

	return (c_character_physics_mode_dead_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_sentinel_datum *c_character_physics_component::get_mode_sentinel()
{
	match_assert(THIS_FILE, 442, is_sentinel_mode());

	return (c_character_physics_mode_sentinel_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_melee_datum *c_character_physics_component::get_mode_melee()
{
	match_assert(THIS_FILE, 451, get_mode()==_mode_melee);

	return (c_character_physics_mode_melee_datum *)m_character_physics_mode_datum_buffer;
}

void character_physics_update_input_datum_initialize(long object_index, s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, s_character_physics_definition const *character_physics_definition, long havok_component_index, c_animation_manager const *animation_manager, real movement_scale, e_havok_group havok_group, bool connected_to_physics, bool playing_turning_animation, bool animation_control_exact_facing, bool ignore_animation_translation, bool at_rest, bool airborne, bool slipping, bool stunned, real gravity, real boost_power, real_vector3d const *throttle, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *desired_facing_vector, real_vector3d const *aiming, real_vector3d const *velocity, hkShape const *shape_switch_request)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);

	physics_input->mode = characer_physics_component->get_mode();
	physics_input->character_physics_definition = character_physics_definition;
	physics_input->havok_component_index = havok_component_index;
	physics_input->localized_physics_object_index = characer_physics_component->get_localized_physics_object_index();
	physics_input->localized_physics_in_use_object_index = characer_physics_component->get_localized_physics_object_in_use_index();
	physics_input->havok_group = havok_group;
	physics_input->animation_manager = animation_manager;
	physics_input->movement_scale = movement_scale;
	physics_input->flags = 0;
	SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_connected_to_physics_bit, connected_to_physics);
	SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_at_rest_bit, at_rest);
	SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit, airborne);
	SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_slipping_bit, slipping);
	SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_stunned_bit, stunned);
	SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_physically_controlled_rotation_bit, !havok_component->has_infinite_inertia_tensor());
	physics_input->gravity = gravity;
	physics_input->boost_power = boost_power;
	physics_input->throttle = *throttle;
	physics_input->position = *position;
	physics_input->forward = *forward;
	physics_input->up = *up;
	physics_input->aiming = *aiming;
	physics_input->desired_facing_vector = *desired_facing_vector;
	physics_input->velocity = *velocity;
	physics_input->shape_switch_request = shape_switch_request;
	physics_input->desired_movement_speed = *global_zero_vector3d;
	physics_input->acceleration_maximum = 4.8f;
	physics_input->airborne_acceleration_maximum = 0.0f;
	physics_input->sub_initialized = false;

	if (physics_input->animation_manager->valid() && !ignore_animation_translation)
	{
		real_vector3d animation_velocity;
		real animation_yaw_rate;

		animation_manager->read_state_motion_data(object_index, &animation_velocity, &animation_yaw_rate);
		scale_vector3d(&animation_velocity, physics_input->movement_scale, &physics_input->desired_movement_speed);

		if (!realcmp(animation_yaw_rate, 0.0f))
		{
			real_vector3d new_forward = physics_input->forward;
			real apply_yaw = game_tick_length() * animation_yaw_rate;
			/* new in 2007: a turn of more than half a circle in one tick goes the other way; the names of these two are ours */
			real maximum_yaw_rate = k_pi * 30.0f;
			real full_circle_yaw_rate = 2.0f * maximum_yaw_rate;

			if (animation_yaw_rate > maximum_yaw_rate)
			{
				animation_yaw_rate = fmod(animation_yaw_rate, full_circle_yaw_rate) - full_circle_yaw_rate;
				apply_yaw = game_tick_length() * animation_yaw_rate;
				apply_yaw += k_pi * 2.0f;
			}
			else if (animation_yaw_rate < -maximum_yaw_rate)
			{
				animation_yaw_rate = fmod(animation_yaw_rate, full_circle_yaw_rate) + full_circle_yaw_rate;
				apply_yaw = game_tick_length() * animation_yaw_rate;
				apply_yaw -= k_pi * 2.0f;
			}

			rotate_vector_about_axis(&new_forward, &physics_input->up, sine(apply_yaw), cosine(apply_yaw));

			real facing_dot_product;

			if (animation_control_exact_facing && playing_turning_animation && (facing_dot_product = dot_product3d(desired_facing_vector, &physics_input->forward)) > 0.5f)
			{
				real_vector3d previous_cross_desired;
				real_vector3d current_cross_desired;

				cross_product3d(desired_facing_vector, &physics_input->forward, &previous_cross_desired);
				cross_product3d(desired_facing_vector, &new_forward, &current_cross_desired);
				bool turned_away_from_desired = false;

				if (facing_dot_product > 0.99f)
				{
					real new_facing_dot_product = dot_product3d(desired_facing_vector, &new_forward);

					if (new_facing_dot_product < facing_dot_product)
					{
						turned_away_from_desired = true;
					}
				}

				if (dot_product3d(&previous_cross_desired, &physics_input->up) * dot_product3d(&current_cross_desired, &physics_input->up) <= 0.0f || turned_away_from_desired)
				{
					new_forward = *desired_facing_vector;
					SET_BIT(physics_input->flags, s_character_physics_update_input_datum::_urgent_transition_to_idle_state_bit, true);
				}
			}

			physics_input->forward = new_forward;
		}
	}
}

void character_physics_update_input_datum_initialize_ground(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool disable_player_physics, bool walking, bool effected_by_phantom_this_tick, real stun_fraction, real crouch)
{
	match_assert(THIS_FILE, 641, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 642, physics_input->mode==c_character_physics_component::_mode_ground && physics_input->sub_initialized==false);

	physics_input->ground.last_support_havok_component_index = characer_physics_component->get_mode_ground()->get_support_havok_component_index();
	physics_input->ground.last_support_havok_component_matrix = *characer_physics_component->get_mode_ground()->get_support_havok_component_matrix();
	physics_input->ground.ground_plane = *characer_physics_component->get_mode_ground()->get_ground_plane();
	physics_input->ground.stun_fraction = stun_fraction;
	physics_input->ground.effected_by_phantom_this_tick = effected_by_phantom_this_tick;
	physics_input->sub_initialized = true;
	physics_input->ground.movement_forward = physics_input->forward;

	if (TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit))
	{
		crouch = 0.0f;
	}

	s_character_physics_definition const *physics_definition = physics_input->character_physics_definition;
	if (physics_definition->flags.test(s_character_physics_definition::_use_player_physics_bit) && !disable_player_physics)
	{
		s_game_globals_player_information const *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
		match_assert(THIS_FILE, 665, player_information);
		real_vector3d throttle = physics_input->throttle;
		real input_throttle_magnitude_squared;
		real scale = 1.0f;
		input_throttle_magnitude_squared = magnitude_squared3d(&throttle);

		if (input_throttle_magnitude_squared > 1.0f)
		{
			scale_vector3d(&throttle, 1.0f / square_root(input_throttle_magnitude_squared), &throttle);
		}

		if (throttle.i > 0.0f)
		{
			physics_input->desired_movement_speed.i = (1.0f - crouch) * player_information->run_forward_speed + player_information->sneak_forward_speed * crouch;
		}
		else
		{
			physics_input->desired_movement_speed.i = (1.0f - crouch) * player_information->run_backward_speed + player_information->sneak_backward_speed * crouch;
		}
		physics_input->desired_movement_speed.j = (1.0f - crouch) * player_information->run_sideways_speed + player_information->sneak_sideways_speed * crouch;
		physics_input->desired_movement_speed.k = 0.0f;
		physics_input->acceleration_maximum = (1.0f - crouch) * player_information->run_acceleration + player_information->sneak_acceleration * crouch;
		physics_input->airborne_acceleration_maximum = player_information->airborne_acceleration;

		if (walking)
		{
			physics_input->desired_movement_speed.i = throttle.i > 0.0f ? player_information->walking_speed : 0.0f;
			physics_input->desired_movement_speed.j = 0.0f;
		}

		physics_input->desired_movement_speed.i = scale * throttle.i * physics_input->desired_movement_speed.i;
		physics_input->desired_movement_speed.j = scale * throttle.j * physics_input->desired_movement_speed.j;
		physics_input->ground.movement_forward = physics_input->desired_facing_vector;
	}
	else if (!TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_slipping_bit) && !TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit))
	{
		physics_input->acceleration_maximum = k_real_max;
	}
}

void character_physics_update_input_datum_initialize_flying(long object_index, s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, real bank, real crouch)
{
	match_assert(THIS_FILE, 723, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 724, physics_input->mode==c_character_physics_component::_mode_flying && physics_input->sub_initialized==false);

	physics_input->flying.bank = bank;
	physics_input->sub_initialized = true;

	s_character_physics_definition const *physics_definition = physics_input->character_physics_definition;
	real deceleration_amount = 1.0f - MIN(1.0f, magnitude3d(&physics_input->throttle));
	real velocity_modifier = 1.0f;

	if (physics_definition->flying.flying_crouch_velocity_modifier > 0.0f)
	{
		if (crouch == 1.0f)
		{
			velocity_modifier = physics_definition->flying.flying_crouch_velocity_modifier;
		}
		else if (crouch > 0.0f)
		{
			velocity_modifier = 1.0f + (physics_definition->flying.flying_crouch_velocity_modifier - 1.0f) * crouch;
		}
	}
	velocity_modifier *= physics_input->boost_power;

	real_vector3d max_speed;
	max_speed.i = velocity_modifier * physics_input->movement_scale * physics_definition->flying.flying_velocity;
	max_speed.j = velocity_modifier * physics_input->movement_scale * physics_definition->flying.flying_sidestep_velocity;
	max_speed.k = velocity_modifier * physics_input->movement_scale * physics_definition->flying.flying_sidestep_velocity;
	physics_input->acceleration_maximum = velocity_modifier * physics_input->movement_scale * ((1.0f - deceleration_amount) * physics_definition->flying.flying_acceleration + deceleration_amount * physics_definition->flying.flying_deceleration);
	physics_input->airborne_acceleration_maximum = physics_input->acceleration_maximum;
	physics_input->desired_movement_speed.i = physics_input->throttle.i * max_speed.i;
	physics_input->desired_movement_speed.j = physics_input->throttle.j * max_speed.j;
	physics_input->desired_movement_speed.k = physics_input->throttle.k * max_speed.k;

	if (enable_animation_influenced_flight)
	{
		real_vector3d animation_velocity;
		real animation_yaw_rate;

		physics_input->animation_manager->read_state_motion_data(object_index, &animation_velocity, &animation_yaw_rate);
		scale_vector3d(&animation_velocity, physics_input->movement_scale, &animation_velocity);

		real_vector3d normalized_animation_velocity = animation_velocity;
		approximate_normalize3d(&normalized_animation_velocity);
		real velocity_dot = dot_product3d(&normalized_animation_velocity, &physics_input->desired_movement_speed);
		point_from_line3d((real_point3d *)&physics_input->desired_movement_speed, &normalized_animation_velocity, -velocity_dot, (real_point3d *)&physics_input->desired_movement_speed);
		add_vectors3d(&physics_input->desired_movement_speed, &animation_velocity, &physics_input->desired_movement_speed);
	}

	if (enable_flight_noise)
	{
		long noise_bits = game_time_get() * physics_input->havok_component_index;
		real_vector3d noise_offset;

		noise_offset.i = TEST_BIT(noise_bits, 0) ? 1.0f : 0.0f;
		noise_offset.j = TEST_BIT(noise_bits, 1) ? 1.0f : 0.0f;
		noise_offset.k = TEST_BIT(noise_bits, 2) ? 1.0f : 0.0f;
		noise_offset.i *= TEST_BIT(noise_bits, 3) ? 1.0f : -1.0f;
		noise_offset.j *= TEST_BIT(noise_bits, 4) ? 1.0f : -1.0f;
		noise_offset.k *= TEST_BIT(noise_bits, 5) ? 1.0f : -1.0f;
		noise_offset.i *= TEST_BIT(noise_bits, 6) ? 1.0f : 0.5f;
		noise_offset.j *= TEST_BIT(noise_bits, 7) ? 1.0f : 0.5f;
		noise_offset.k *= TEST_BIT(noise_bits, 8) ? 1.0f : 0.5f;
		scale_vector3d(&noise_offset, 0.2f, &noise_offset);
		multiply_vectors3d(&noise_offset, &max_speed, &noise_offset);
		add_vectors3d(&physics_input->desired_movement_speed, &noise_offset, &physics_input->desired_movement_speed);
	}
}

void character_physics_update_input_datum_initialize_dead(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool update_size, bool in_relaxation_state)
{
	match_assert(THIS_FILE, 829, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 830, physics_input->mode==c_character_physics_component::_mode_dead && physics_input->sub_initialized==false);

	physics_input->dead.resting_surface_normal = *characer_physics_component->get_mode_dead()->get_resting_surface_normal();
	physics_input->dead.update_size = update_size;
	physics_input->dead.in_relaxation_state = in_relaxation_state;
	physics_input->sub_initialized = true;
}

void character_physics_update_input_datum_initialize_sentinel(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, c_animation_id animation_id, real_point3d const *position, real_point3d const *animation_position, real_vector3d const *desired_velocity)
{
	match_assert(THIS_FILE, 848, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 849, characer_physics_component->is_sentinel_mode() && physics_input->sub_initialized==false);

	physics_input->sentinel.animation_id = animation_id;
	physics_input->sentinel.position = *position;
	physics_input->sentinel.animation_position = *animation_position;
	physics_input->sentinel.desired_velocity = *desired_velocity;
	physics_input->sub_initialized = true;
}

void character_physics_update_input_datum_initialize_melee(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool has_target, real_point3d const *target_position, real_vector3d const *target_velocity, real target_distance)
{
	match_assert(THIS_FILE, 868, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 869, physics_input->mode==c_character_physics_component::_mode_melee && physics_input->sub_initialized==false);

	physics_input->melee.has_target = has_target;
	physics_input->melee.target_position = *target_position;
	physics_input->melee.target_velocity = *target_velocity;
	physics_input->melee.target_distance = target_distance;
	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, s_character_physics_definition const *character_physics_definition, long havok_component_index, long local_physics_space_object_index, bool at_rest, bool airborne, bool running_custom_animation_with_no_translation, bool recovering_from_jump, bool jumped, real_point3d const *position, real_vector3d const *aiming, real_vector3d const *throttle)
{
	physics_input->localized_physics_object_index = characer_physics_component->get_localized_physics_object_index();
	physics_input->localized_physics_in_use_object_index = characer_physics_component->get_localized_physics_object_in_use_index();
	physics_input->local_physics_space_object_index = local_physics_space_object_index;
	physics_input->mode = characer_physics_component->get_mode();
	physics_input->sub_initialized = false;
	physics_input->character_physics_definition = character_physics_definition;
	physics_input->havok_component_index = havok_component_index;
	physics_input->flags = 0;
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_at_rest_bit, at_rest);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit, airborne);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_running_custom_animation_with_no_translation_bit, running_custom_animation_with_no_translation);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_recovering_from_jump_bit, recovering_from_jump);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_jumped_bit, jumped);
	physics_input->position = *position;
	physics_input->aiming = *aiming;
	physics_input->throttle = *throttle;
}

void character_physics_move_input_datum_initialize_ground(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component)
{
	match_assert(THIS_FILE, 921, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 922, characer_physics_component->get_mode()==c_character_physics_component::_mode_ground);

	physics_input->sub_initialized = true;
	physics_input->ground.last_support_havok_component_index = characer_physics_component->get_mode_ground()->get_support_havok_component_index();
}

void character_physics_move_input_datum_initialize_flying(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component)
{
	match_assert(THIS_FILE, 934, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 935, characer_physics_component->get_mode()==c_character_physics_component::_mode_flying);

	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize_dead(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool in_relaxation_state)
{
	match_assert(THIS_FILE, 947, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 948, characer_physics_component->get_mode()==c_character_physics_component::_mode_dead);

	physics_input->dead.in_relaxation_state = in_relaxation_state;
	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize_sentinel(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, real_point3d const *sentinel_physics_position)
{
	match_assert(THIS_FILE, 961, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 962, characer_physics_component->is_sentinel_mode());

	physics_input->sentinel.sentinel_physics_position = *sentinel_physics_position;
	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize_melee(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component)
{
	match_assert(THIS_FILE, 974, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 975, characer_physics_component->get_mode()==c_character_physics_component::_mode_melee);

	physics_input->sub_initialized = true;
}
