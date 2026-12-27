/*
FIRST_PERSON_WEAPONS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "effects/effects.h"
#include "effects/particles.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_lod.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\first_person_weapons.cpp"

#define FIRST_PERSON_WEAPON_FIRING_PUSH_BACK_VELOCITY 0.05f

enum
{
	_first_person_overlay_frame_moving_front = 0,
	_first_person_overlay_frame_moving_back,
	_first_person_overlay_frame_moving_left,
	_first_person_overlay_frame_moving_right,
	_first_person_overlay_frame_turning_up,
	_first_person_overlay_frame_turning_down,
	_first_person_overlay_frame_turning_left,
	_first_person_overlay_frame_turning_right,
	_first_person_overlay_frame_firing_push_back,
	NUMBER_OF_FIRST_PERSON_WEAPON_OVERLAY_FRAMES
};

enum
{
	FIRST_PERSON_WEAPON_FIRING_INTERPOLATION_FRAMES = 3,
	FIRST_PERSON_WEAPON_INTERPOLATION_FRAMES = 6,
	FIRST_PERSON_WEAPON_RELOAD_SETTLE_TICKS = 44,
	FIRST_PERSON_WEAPON_PREDICTION_TICKS = 30
};

/* ---------- types */

struct first_person_weapon
{
	bool visible;
	long unit_index;
	long weapon_index;
	short interpolation_frame_index;
	short interpolation_frame_count;
	c_animation2_graph_navigator navigator;
	c_animation2_impulse_navigator moving_navigator;
	c_animation2_impulse_navigator overlays_navigator;
	c_animation2_impulse_navigator ammunition_navigator;
	c_animation2_impulse_navigator overcharged_jitter_navigator;
	short ticks_until_pose;
	short ticks_idle;
	short ticks_until_predict;
	real firing_push_back;
	real firing_push_back_velocity;
	real_vector2d position;
	real_vector2d position_velocity;
	real_vector2d turning;
	real_vector2d turning_velocity;
	bool rendered;
	real_vector3d render_forward;
	real_euler_angles2d render_facing;
	real_euler_angles2d last_render_facing;
	real_point3d render_position;
	real_point3d last_render_position;
	real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];
	real_orientation original_node_orientations[MAXIMUM_NODES_PER_MODEL];
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
	bool weapon_node_remapping_table_valid;
	long weapon_node_remapping_table[MAXIMUM_NODES_PER_MODEL];
	bool hands_node_remapping_table_valid;
	long hands_node_remapping_table[MAXIMUM_NODES_PER_MODEL];
	bool shotgun_empty;
	short shotgun_shells_to_reload;
	short shotgun_reload_type;
	long current_sound_index;
	short current_sound_state;
};

/* ---------- prototypes */

static first_person_weapon *first_person_weapon_get(long user_index);
static void first_person_weapon_build_model(long object_index, long render_model_index, real_matrix4x3 const *animation_graph_node_matrices, long *model_node_indices_to_animation_node_indices, render_first_person_model *model);
static void first_person_weapon_update(long user_index);
static void first_person_weapon_next_state(long user_index);
static void first_person_weapon_set_state(long user_index, long new_state, bool reset_sounds);
static long first_person_animation_from_state(long state);
static void first_person_weapon_start_interpolation(long user_index, short frame_count);
static void first_person_weapon_build_node_matrices(long user_index);
static void first_person_weapon_switch_weapons(long user_index);
static void first_person_weapon_new_unit(long user_index, long unit_index);
static void first_person_weapon_set_visibility(long user_index, bool visible);
static void model_remap_node_matrices_to_match_animation_graph(long model_index, real_matrix4x3 *model_node_matrices, real_matrix4x3 const *animation_graph_node_matrices, long *model_node_indices_to_animation_node_indices);
static void first_person_weapon_message(long user_index, long weapon_index, long message_type);
static long first_person_weapon_state_from_weapon_message(short message_type);
static void weapon_play_first_person_weapon_sound(long weapon_index, long message_type);
static void first_person_weapon_reset_interpolation(long user_index);
static void first_person_weapon_predict(long user_index);

/* ---------- globals */

static first_person_weapon *first_person_weapons;

/* ---------- code */

void first_person_weapons_initialize(void)
{
	first_person_weapons = (first_person_weapon *)game_state_malloc("first person weapons", NULL, k_number_of_users * sizeof(*first_person_weapons));
	match_assert(THIS_FILE, 113, first_person_weapons);
}

void first_person_weapons_dispose(void)
{
}

void first_person_weapons_initialize_for_new_map(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		csmemset(first_person_weapon, 0, sizeof(*first_person_weapon));
		first_person_weapon->unit_index = NONE;
		first_person_weapon->weapon_index = NONE;
		first_person_weapon->current_sound_index = NONE;
		first_person_weapon->current_sound_state = NONE;
	}
}

static first_person_weapon *first_person_weapon_get(long user_index)
{
	match_assert(THIS_FILE, 99, user_index>=0 && user_index<k_number_of_users);

	return &first_person_weapons[user_index];
}

void first_person_weapons_dispose_from_old_map(void)
{
}

void first_person_weapons_update(void)
{
	global_random_seed_disallow_use();

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
			player_datum *player = player_get(player_index);

			if (first_person_weapon->unit_index != player->unit_index)
			{
				first_person_weapon_new_unit(user_index, player->unit_index);
			}

			if (first_person_weapon->weapon_index == NONE)
			{
				first_person_weapon_switch_weapons(user_index);
			}

			first_person_weapon_update(user_index);
		}
	}

	global_random_seed_allow_use();
}

long first_person_weapon_build_models(long user_index, long first_person_object_index, long maximum_model_count, render_first_person_model *models)
{
	long model_count = 0;

	if (render.user_index != NONE)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(render.user_index);
		weapon_datum *weapon = NULL;
		weapon_definition *weapon_definition = NULL;
		bool visible = false;

		if (first_person_weapon->unit_index == first_person_object_index && first_person_weapon->weapon_index != NONE)
		{
			weapon = weapon_get(first_person_weapon->weapon_index);
			weapon_definition = weapon_definition_get(weapon->definition_index);
			visible = director_get_perspective(render.user_index) == _director_perspective_first_person;
			visible = visible && first_person_weapon->navigator.valid();
			visible = visible && player_control_get_zoom_level(render.user_index) == NONE;
		}

		first_person_weapon_set_visibility(render.user_index, visible);

		if (visible)
		{
			s_game_globals_first_person_interface *first_person_interface = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->first_person_interface, 0, s_game_globals_first_person_interface);
			long weapon_model_index = weapon_definition->weapon.interface_definition.first_person.model.index;
			long hands_model_index = first_person_interface->hands.index;

			first_person_weapon_build_node_matrices(render.user_index);

			if (model_count < maximum_model_count && first_person_weapon->weapon_node_remapping_table_valid && weapon_model_index != NONE)
			{
				first_person_weapon_build_model(first_person_object_index, weapon_model_index, first_person_weapon->node_matrices, first_person_weapon->weapon_node_remapping_table, &models[model_count++]);
			}

			if (model_count < maximum_model_count && first_person_weapon->hands_node_remapping_table_valid && hands_model_index != NONE)
			{
				first_person_weapon_build_model(first_person_object_index, hands_model_index, first_person_weapon->node_matrices, first_person_weapon->hands_node_remapping_table, &models[model_count++]);
			}
		}
	}

	match_assert(THIS_FILE, 280, model_count <= maximum_model_count);

	return model_count;
}

static void first_person_weapon_build_model(long object_index, long render_model_index, real_matrix4x3 const *animation_graph_node_matrices, long *model_node_indices_to_animation_node_indices, render_first_person_model *model)
{
	model->object_index = object_index;
	model->render_model_index = render_model_index;
	model_remap_node_matrices_to_match_animation_graph(render_model_index, model->node_matrices, animation_graph_node_matrices, model_node_indices_to_animation_node_indices);
	rendered_model_storage_initialize(&model->rendered_model_storage);
}

long first_person_weapon_get_user_index(long weapon_index)
{
	long user_index;
	long result = NONE;

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		if (weapon_index == first_person_weapon->weapon_index)
		{
			result = user_index;
			break;
		}
	}

	return result;
}

long first_person_weapon_get_weapon_index(long user_index)
{
	long weapon_index = NONE;

	if (user_index != NONE)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		weapon_index = first_person_weapon->weapon_index;
	}

	return weapon_index;
}

bool first_person_weapon_is_visible(long user_index)
{
	bool visible = false;

	if (user_index != NONE)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		visible = first_person_weapon->visible;
	}

	return visible;
}

void first_person_weapon_message_from_unit(long unit_index, short message_type)
{
	long user_index = player_index_from_unit_index(unit_index) == NONE ? NONE : player_get(player_index_from_unit_index(unit_index))->user_index;
	long weapon_index = unit_get_current_weapon(unit_index);

	first_person_weapon_message(user_index, weapon_index, message_type);
}

void first_person_weapon_message_from_weapon(long weapon_index, short message_type)
{
	long user_index = first_person_weapon_get_user_index(weapon_index);

	first_person_weapon_message(user_index, weapon_index, message_type);
}

short first_person_weapon_get_markers_by_string_id_render(long weapon_index, string_id name, object_marker *markers, short maximum_marker_count)
{
	long user_index = first_person_weapon_get_user_index(weapon_index);

	if (render.user_index == user_index)
	{
		return first_person_weapon_get_markers_by_string_id(weapon_index, name, markers, maximum_marker_count);
	}

	return 0;
}

short first_person_weapon_get_markers_by_string_id(long weapon_index, string_id name, object_marker *markers, short maximum_marker_count)
{
	short marker_count = 0;
	weapon_datum *weapon = weapon_try_and_get(weapon_index);

	if (weapon)
	{
		long user_index = first_person_weapon_get_user_index(weapon_index);

		if (user_index != NONE && director_get_perspective(user_index) == _director_perspective_first_person)
		{
			first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (first_person_weapon->weapon_node_remapping_table_valid &&
				weapon_definition->weapon.interface_definition.first_person.model.index != NONE &&
				weapon_definition->weapon.interface_definition.first_person.animations.index != NONE)
			{
				marker_count = (short)render_model_get_markers_by_string_id(
					weapon_definition->weapon.interface_definition.first_person.model.index,
					name,
					NULL,
					first_person_weapon->weapon_node_remapping_table,
					MAXIMUM_NODES_PER_MODEL,
					first_person_weapon->node_matrices,
					false,
					markers,
					maximum_marker_count);
			}
		}
	}

	return marker_count;
}

void first_person_weapon_center_flashlight(long unit_index, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	long user_index = player_index_from_unit_index(unit_index) == NONE ? NONE : player_get(player_index_from_unit_index(unit_index))->user_index;

	if (user_index != NONE)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		if (first_person_weapon->visible)
		{
			object_marker marker;

			if (first_person_weapon_get_markers_by_string_id(first_person_weapon->weapon_index, _string_id_flashlight, &marker, 1) > 0)
			{
				point_from_line3d(&marker.matrix.position, &marker.matrix.forward, -0.5f, position);
				*forward = marker.matrix.forward;
				*up = marker.matrix.up;
			}
		}
	}
}

bool first_person_weapon_adjust_light(long weapon_index, string_id marker_name, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	unit_datum *unit = unit_get(weapon->object.parent_object_index);
	bool adjusted = false;

	if (unit->unit.player_index != NONE)
	{
		player_datum *player = player_get(unit->unit.player_index);

		if (player->user_index != NONE && player->user_index == render.user_index)
		{
			first_person_weapon *first_person_weapon = first_person_weapon_get(player->user_index);

			if (first_person_weapon->visible)
			{
				object_marker marker;

				if (first_person_weapon_get_markers_by_string_id(weapon_index, marker_name, &marker, 1) > 0)
				{
					*position = marker.matrix.position;
					*forward = marker.matrix.forward;
					*up = marker.matrix.up;
					adjusted = true;
				}
			}
		}
	}

	return adjusted;
}

real_matrix4x3 *first_person_weapon_get_node_matrix(long user_index, short node_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	c_animation2_rig_definition *rig;

	first_person_weapon->navigator.get_graph_classes(NULL, &rig);
	match_assert(THIS_FILE, 624, node_index>=0 && node_index<rig->m_nodes.count);
	match_assert(THIS_FILE, 627, node_index>=0 && node_index<MAXIMUM_NODES_PER_MODEL);

	return &first_person_weapon->node_matrices[node_index];
}

static void first_person_weapon_update(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	if (first_person_weapon->weapon_index != NONE && !weapon_try_and_get(first_person_weapon->weapon_index))
	{
		error(_error_log, "first-person weapon (0x%x) user %d, deleted unexpectedly", first_person_weapon->weapon_index, user_index);
		first_person_weapon->weapon_index = NONE;
	}

	if (first_person_weapon->unit_index != NONE && first_person_weapon->weapon_index != NONE)
	{
		unit_datum *unit = unit_get(first_person_weapon->unit_index);
		weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);

		if (first_person_weapon->navigator.get_state_name() == _string_id_overheated || first_person_weapon->navigator.get_state_name() == _string_id_overheating)
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit))
			{
				first_person_weapon_set_state(user_index, _string_id_o_h_exit, true);
			}

			if (!TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
			{
				first_person_weapon_set_state(user_index, _string_id_idle, true);
			}
		}

		{
			long sound_definition_index;
			short animation_result = animation_update(&first_person_weapon->navigator, &first_person_weapon->navigator.m_impulse, &sound_definition_index);
			animation const *animation = first_person_weapon->navigator.get_animation();

			if (animation_result == _animation_key_frame)
			{
			}
			else if (animation_result == _animation_will_restart_on_next_frame || (animation && animation->frame_count == 1))
			{
				first_person_weapon_next_state(user_index);
			}

			if (sound_definition_index != NONE && director_get_perspective(user_index) == _director_perspective_first_person)
			{
				first_person_weapon->current_sound_index = object_impulse_sound_new(first_person_weapon->weapon_index, sound_definition_index, NONE, global_origin3d, global_forward3d, 1.0f);
				first_person_weapon->current_sound_state = first_person_weapon->navigator.get_state_name();
			}
		}

		{
			bool moving = magnitude3d(&unit->unit.throttle) > 0.1f;

			if (unit_flying_through_air(first_person_weapon->unit_index))
			{
				moving = false;
			}

			if (first_person_weapon->moving_navigator.valid())
			{
				animation_update(&first_person_weapon->navigator, &first_person_weapon->moving_navigator, NULL);

				if (!moving)
				{
					if (first_person_weapon->navigator.get_state_name() == _string_id_idle)
					{
						first_person_weapon_start_interpolation(user_index, FIRST_PERSON_WEAPON_INTERPOLATION_FRAMES);
					}

					first_person_weapon->moving_navigator.reset();
				}
			}
			else if (moving)
			{
				first_person_weapon->navigator.find_parallel_impulse(&first_person_weapon->moving_navigator, NULL, _string_id_moving);
			}
		}

		if (first_person_weapon->overcharged_jitter_navigator.valid())
		{
			if (first_person_weapon->navigator.get_state_name() == _string_id_overcharged)
			{
				first_person_weapon->navigator.find_parallel_impulse(&first_person_weapon->overcharged_jitter_navigator, NULL, _string_id_overcharged_jitter);

				animation const *animation = first_person_weapon->overcharged_jitter_navigator.get_animation(&first_person_weapon->navigator);

				first_person_weapon->overcharged_jitter_navigator.set_frame_time(
					fmod(first_person_weapon->overcharged_jitter_navigator.get_frame_time() + 2.0f + 2.0f * weapon->weapon.overcharged, animation->frame_count));
			}
			else
			{
				first_person_weapon->overcharged_jitter_navigator.reset();
			}
		}

		if (first_person_weapon->rendered)
		{
			real_vector2d facing = *(real_vector2d *)&first_person_weapon->render_forward;

			normalize2d(&facing);

			real const maximum_acceleration = 0.08f;
			real const maximum_velocity = 0.5f;

			accelerate_to_position(&first_person_weapon->position.i, &first_person_weapon->position_velocity.i, unit->unit.throttle.i, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, false);
			accelerate_to_position(&first_person_weapon->position.j, &first_person_weapon->position_velocity.j, unit->unit.throttle.j, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, false);

			{
				real const scale = 30.0f;
				real const maximum_acceleration = 0.03f;
				real const maximum_velocity = 0.2f;
				real_vector2d turning;

				turning.i = signed_angular_difference(first_person_weapon->last_render_facing.yaw, first_person_weapon->render_facing.yaw) * scale;
				turning.j = -scale * signed_angular_difference(first_person_weapon->last_render_facing.pitch, first_person_weapon->render_facing.pitch);
				turning.i = PIN(turning.i, -1.0f, 1.0f);
				turning.j = PIN(turning.j, -1.0f, 1.0f);
				accelerate_to_position(&first_person_weapon->turning.i, &first_person_weapon->turning_velocity.i, turning.i, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, false);
				accelerate_to_position(&first_person_weapon->turning.j, &first_person_weapon->turning_velocity.j, turning.j, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, false);
			}
		}

		{
			real const maximum_acceleration = 0.01f;
			real const maximum_velocity = 0.2f;

			accelerate_to_position(&first_person_weapon->firing_push_back, &first_person_weapon->firing_push_back_velocity, 0.0f, maximum_acceleration, maximum_velocity, 0.0f, 1.0f, false);
		}

		if (first_person_weapon->firing_push_back == 1.0f)
		{
			first_person_weapon->firing_push_back_velocity = 0.0f;
		}

		if (first_person_weapon->interpolation_frame_count > 0 && (first_person_weapon->interpolation_frame_index += 1) >= first_person_weapon->interpolation_frame_count)
		{
			first_person_weapon->interpolation_frame_count = 0;
		}

		if (player_control_get_autoaim_level(user_index) == 0.0f &&
			player_control_get_zoom_level(user_index) == NONE &&
			first_person_weapon->firing_push_back == 0.0f &&
			first_person_weapon->position.i == 0.0f &&
			first_person_weapon->position.j == 0.0f &&
			first_person_weapon->turning.i == 0.0f &&
			first_person_weapon->turning.j == 0.0f)
		{
			if (first_person_weapon->navigator.get_state_name() == _string_id_idle)
			{
				s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

				if (!first_person_weapon->ticks_until_pose)
				{
					first_person_weapon->ticks_until_pose = (short)(_real_random_range(
						get_global_local_random_seed_address(),
						THIS_FILE,
						1112,
						player_information->first_person_idle_time_lower_bound,
						player_information->first_person_idle_time_upper_bound) * TICKS_PER_SECOND);
				}

				if ((first_person_weapon->ticks_idle += 1) > first_person_weapon->ticks_until_pose)
				{
					first_person_weapon->ticks_until_pose = 0;

					if (_real_random(get_global_local_random_seed_address(), THIS_FILE, 1120) >= player_information->first_person_idle_skip_fraction)
					{
						first_person_weapon_set_state(user_index, _string_id_posing, true);
					}
				}
			}
			else
			{
				first_person_weapon->ticks_idle = 0;
			}
		}
		else
		{
			first_person_weapon->ticks_idle = 0;

			if (first_person_weapon->navigator.get_state_name() == _string_id_posing)
			{
				first_person_weapon_set_state(user_index, _string_id_idle, true);
			}
		}
	}

	if (--first_person_weapon->ticks_until_predict <= 0)
	{
		first_person_weapon_predict(user_index);
	}
}

static void first_person_weapon_next_state(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	string_id new_state = _string_id_invalid;

	switch (first_person_weapon->navigator.get_state_name())
	{
	case _string_id_idle:
	case _string_id_posing:
	case _string_id_fire_1:
	case _string_id_fire_2:
	case _string_id_misfire_1:
	case _string_id_misfire_2:
	case _string_id_melee:
	case _string_id_light_on:
	case _string_id_light_off:
	case _string_id_ready:
	case _string_id_throw_grenade:
	case _string_id_o_h_exit:
		new_state = _string_id_idle;
		break;

	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_3rdhit:
		new_state = _string_id_idle;
		break;

	case _string_id_overheating:
	case _string_id_overheating_again:
	case _string_id_throw_overheated:
	case _string_id_o_h_s_enter:
		new_state = _string_id_overheated;
		break;

	case _string_id_put_away:
		first_person_weapon->navigator.set_frame_time(first_person_weapon->navigator.get_frame_time() - 1.0f);
		break;

	case _string_id_enter:
		{
			weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.weapon_type == _weapon_type_shotgun && first_person_weapon->shotgun_reload_type == _shotgun_reload_type_first_and_last_round)
			{
				new_state = first_person_weapon->shotgun_empty ? _string_id_exit_empty : _string_id_exit_full;
			}
			else
			{
				new_state = _string_id_idle;
			}
		}
		break;

	case _string_id_reload_empty:
	case _string_id_reload_full:
		{
			weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.weapon_type == _weapon_type_shotgun)
			{
				if (first_person_weapon->shotgun_reload_type != _shotgun_reload_type_first_round && first_person_weapon->shotgun_reload_type != NONE)
				{
					match_assert(THIS_FILE, 718, first_person_weapon->shotgun_reload_type == _shotgun_reload_type_first_and_last_round || first_person_weapon->shotgun_reload_type == _shotgun_reload_type_last_round);
					new_state = first_person_weapon->shotgun_empty ? _string_id_exit_empty : _string_id_exit_full;
				}
				else
				{
					new_state = _string_id_idle;
				}
			}
			else
			{
				new_state = _string_id_idle;
			}
		}
		break;

	case _string_id_exit_empty:
	case _string_id_exit_full:
		new_state = _string_id_idle;
		break;
	}

	if (new_state != _string_id_invalid)
	{
		first_person_weapon_set_state(user_index, new_state, false);
	}
}

static void first_person_weapon_set_state(long user_index, long new_state, bool reset_sounds)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	if (first_person_weapon->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);

		if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
		{
			switch (new_state)
			{
			case _string_id_throw_grenade:
				new_state = _string_id_throw_overheated;
				break;
			case _string_id_ready:
				new_state = _string_id_overheating_again;
				break;
			}
		}
	}

	switch (new_state)
	{
	case _string_id_ready:
		if (first_person_weapon->navigator.get_state_name() == _string_id_ready)
		{
			new_state = _string_id_invalid;
		}
		break;

	case _string_id_light_on:
	case _string_id_light_off:
		if (first_person_weapon->navigator.get_state_name() != _string_id_idle && first_person_weapon->navigator.get_state_name() != _string_id_posing)
		{
			new_state = _string_id_invalid;
		}
		break;

	case _string_id_fire_1:
	case _string_id_fire_2:
	case _string_id_misfire_1:
	case _string_id_misfire_2:
		{
			string_id current_state = first_person_weapon->navigator.get_state_name();

			if (current_state != _string_id_idle &&
				current_state != _string_id_posing &&
				current_state != _string_id_fire_1 &&
				current_state != _string_id_overcharged &&
				current_state != _string_id_enter &&
				current_state != _string_id_o_h_exit &&
				current_state != _string_id_exit_empty &&
				current_state != _string_id_exit_full &&
				current_state != _string_id_reload_empty &&
				current_state != _string_id_reload_full)
			{
				new_state = _string_id_invalid;
			}
		}
		break;
	}

	if (new_state != _string_id_invalid && first_person_weapon->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		string_id animation_type;
		short interpolation_frames;

		if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol && new_state == _string_id_overheated && !TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
		{
			new_state = _string_id_idle;
		}

		animation_type = (string_id)first_person_animation_from_state(new_state);

		if (weapon_definition->weapon.weapon_type == _weapon_type_shotgun && first_person_weapon->navigator.get_state_name() == _string_id_exit_empty)
		{
			interpolation_frames = 0;
		}
		else
		{
			switch (new_state)
			{
			case _string_id_melee:
			case _string_id_ready:
			case _string_id_overheated:
			case _string_id_melee_1sthit:
			case _string_id_melee_1sthit2idle:
			case _string_id_melee_2ndhit:
			case _string_id_melee_2ndhit2idle:
			case _string_id_melee_3rdhit:
				interpolation_frames = 0;
				break;
			case _string_id_fire_1:
			case _string_id_fire_2:
			case _string_id_misfire_1:
			case _string_id_misfire_2:
				interpolation_frames = FIRST_PERSON_WEAPON_FIRING_INTERPOLATION_FRAMES;
				break;
			default:
				interpolation_frames = FIRST_PERSON_WEAPON_INTERPOLATION_FRAMES;
				break;
			}
		}

		if (first_person_weapon->unit_index != NONE && first_person_weapon->weapon_index != NONE)
		{
			short animation_index;

			if (interpolation_frames > 0)
			{
				first_person_weapon_start_interpolation(user_index, interpolation_frames);
			}

			first_person_weapon->navigator.set_goal_state((string_id)new_state, true);
			first_person_weapon->navigator.jump_to_goal();
			first_person_weapon->navigator.next_impulse(NULL, _string_id_default, NULL);
			animation_index = (short)first_person_weapon->navigator.get_animation_index();

			if (animation_index != NONE)
			{
				if (reset_sounds && first_person_weapon->current_sound_index != NONE && first_person_weapon->current_sound_state != _string_id_overheating)
				{
					sound_stop_impulse(first_person_weapon->current_sound_index);
					first_person_weapon->current_sound_index = NONE;
					first_person_weapon->current_sound_state = NONE;
				}
			}
		}
	}
}

static long first_person_animation_from_state(long state)
{
	string_id type;

	switch (state)
	{
	case _string_id_idle:
		type = _string_id_idle;
		break;
	case _string_id_overheated:
		type = _string_id_overheated;
		break;
	case _string_id_overcharged:
		type = _string_id_overcharged;
		break;
	case _string_id_posing:
		type = _string_id_posing;
		break;
	case _string_id_fire_1:
		type = _string_id_fire_1;
		break;
	case _string_id_fire_2:
		type = _string_id_fire_2;
		break;
	case _string_id_misfire_1:
		type = _string_id_misfire_1;
		break;
	case _string_id_misfire_2:
		type = _string_id_misfire_2;
		break;
	case _string_id_melee:
		type = _string_id_melee;
		break;
	case _string_id_light_on:
		type = _string_id_light_off;
		break;
	case _string_id_light_off:
		type = _string_id_light_on;
		break;
	case _string_id_reload_empty:
		type = _string_id_reload_empty;
		break;
	case _string_id_reload_full:
		type = _string_id_reload_full;
		break;
	case _string_id_put_away:
		type = _string_id_put_away;
		break;
	case _string_id_ready:
		type = _string_id_ready;
		break;
	case _string_id_throw_grenade:
		type = _string_id_throw_grenade;
		break;
	case _string_id_throw_overheated:
		type = _string_id_throw_overheated;
		break;
	case _string_id_overheating:
		type = _string_id_overheating;
		break;
	case _string_id_overheating_again:
		type = _string_id_overheating_again;
		break;
	case _string_id_enter:
		type = _string_id_enter;
		break;
	case _string_id_exit_empty:
		type = _string_id_exit_empty;
		break;
	case _string_id_exit_full:
		type = _string_id_exit_full;
		break;
	case _string_id_o_h_exit:
		type = _string_id_o_h_exit;
		break;
	case _string_id_o_h_s_enter:
		type = _string_id_o_h_s_enter;
		break;
	case _string_id_melee_1sthit:
		type = _string_id_melee_1sthit;
		break;
	case _string_id_melee_1sthit2idle:
		type = _string_id_melee_1sthit2idle;
		break;
	case _string_id_melee_2ndhit:
		type = _string_id_melee_2ndhit;
		break;
	case _string_id_melee_2ndhit2idle:
		type = _string_id_melee_2ndhit2idle;
		break;
	case _string_id_melee_3rdhit:
		type = _string_id_melee_3rdhit;
		break;
	default:
		type = _string_id_invalid;
		break;
	}

	return type;
}

static void first_person_weapon_start_interpolation(long user_index, short frame_count)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	csmemcpy(first_person_weapon->original_node_orientations, first_person_weapon->node_orientations, sizeof(first_person_weapon->original_node_orientations));

	if (frame_count >= first_person_weapon->interpolation_frame_count - first_person_weapon->interpolation_frame_index)
	{
		first_person_weapon->interpolation_frame_index = 0;
		first_person_weapon->interpolation_frame_count = frame_count;
	}
}

static void first_person_weapon_build_node_matrices(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	if (!first_person_weapon->rendered)
	{
		euler_angles2d_from_vector3d(&first_person_weapon->render_facing, &render.camera.forward);
		first_person_weapon->render_position = render.camera.position;
	}

	first_person_weapon->last_render_facing = first_person_weapon->render_facing;
	first_person_weapon->last_render_position = first_person_weapon->render_position;
	euler_angles2d_from_vector3d(&first_person_weapon->render_facing, &render.camera.forward);
	first_person_weapon->render_position = render.camera.position;
	first_person_weapon->render_forward = render.camera.forward;
	first_person_weapon->rendered = true;

	if (first_person_weapon->weapon_index != NONE && !weapon_try_and_get(first_person_weapon->weapon_index))
	{
		error(_error_log, "first-person weapon (0x%x) user %d, deleted unexpectedly", first_person_weapon->weapon_index, user_index);
		first_person_weapon->weapon_index = NONE;
	}

	if (first_person_weapon->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		render_model_definition *model = render_model_definition_get(weapon_definition->weapon.interface_definition.first_person.model.index);
		c_animation2_rig_definition *rig;

		if (first_person_weapon->ammunition_navigator.valid() || first_person_weapon->overlays_navigator.valid())
		{
			if (first_person_weapon->navigator.valid())
			{
				animation const *animation = first_person_weapon->navigator.get_animation();

				first_person_weapon->navigator.get_node_orientations(NULL, 1.0f, first_person_weapon->node_orientations);

				if (animation_is_compressed(animation))
				{
					s_game_globals_first_person_interface *first_person_interface = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->first_person_interface, 0, s_game_globals_first_person_interface);
					render_model_definition *render_model = render_model_definition_get(weapon_definition->weapon.interface_definition.first_person.model.index);
					short node_index;

					for (node_index = 0; node_index < render_model->nodes.count; node_index++)
					{
						short graph_node_index = (short)first_person_weapon->weapon_node_remapping_table[node_index];
						render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

						if (!BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, graph_node_index))
						{
							first_person_weapon->node_orientations[graph_node_index].translation = node->default_translation;
						}
						else
						{
							first_person_weapon->node_orientations[graph_node_index].translation.x += node->default_translation.x;
							first_person_weapon->node_orientations[graph_node_index].translation.y += node->default_translation.y;
							first_person_weapon->node_orientations[graph_node_index].translation.z += node->default_translation.z;
						}
					}

					render_model = render_model_definition_get(first_person_interface->hands.index);

					for (node_index = 0; node_index < render_model->nodes.count; node_index++)
					{
						short graph_node_index = (short)first_person_weapon->hands_node_remapping_table[node_index];
						render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

						if (!BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, graph_node_index))
						{
							first_person_weapon->node_orientations[graph_node_index].translation = node->default_translation;
						}
						else
						{
							first_person_weapon->node_orientations[graph_node_index].translation.x += node->default_translation.x;
							first_person_weapon->node_orientations[graph_node_index].translation.y += node->default_translation.y;
							first_person_weapon->node_orientations[graph_node_index].translation.z += node->default_translation.z;
						}
					}
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1252, false, NULL);
				model_get_node_orientations(model, first_person_weapon->node_orientations);
			}

			if (first_person_weapon->ammunition_navigator.valid())
			{
				animation const *animation = first_person_weapon->ammunition_navigator.get_animation(&first_person_weapon->navigator);
				short rounds_loaded;

				if (weapon_definition->weapon.weapon_type == _weapon_type_needler &&
					(first_person_weapon->navigator.get_state_name() == _string_id_reload_empty || first_person_weapon->navigator.get_state_name() == _string_id_reload_full))
				{
					rounds_loaded = weapon->weapon.magazines[0].rounds_loaded;

					short original_time = weapon->weapon.magazines[0].original_time;
					short ticks = original_time - weapon->weapon.magazines[0].state_timer;

					if (ticks >= FIRST_PERSON_WEAPON_RELOAD_SETTLE_TICKS)
					{
						weapon_magazine_definition *weapon_magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, struct weapon_magazine_definition);
						real real_ticks = (real)(ticks - FIRST_PERSON_WEAPON_RELOAD_SETTLE_TICKS);
						real fraction = MIN(real_ticks / 5.0f, 1.0f);
						short new_rounds_loaded = MIN(weapon->weapon.magazines[0].rounds_total, weapon_magazine_definition->rounds_loaded_maximum);
						real rounds_to_add = (real)(new_rounds_loaded - rounds_loaded);

						rounds_loaded += (short)(rounds_to_add * fraction);
					}

					first_person_weapon->ammunition_navigator.set_frame_time(rounds_loaded);
					first_person_weapon->ammunition_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, 1.0f, first_person_weapon->node_orientations);
					first_person_weapon->ammunition_navigator.set_frame_time(0.0f);
				}
				else if (weapon->weapon.magazines[0].rounds_loaded < animation->frame_count)
				{
					rounds_loaded = weapon->weapon.magazines[0].rounds_loaded;

					first_person_weapon->ammunition_navigator.set_frame_time(rounds_loaded);
					first_person_weapon->ammunition_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, 1.0f, first_person_weapon->node_orientations);
					first_person_weapon->ammunition_navigator.set_frame_time(0.0f);
				}
			}

			if (first_person_weapon->moving_navigator.valid())
			{
				first_person_weapon->moving_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, 1.0f, first_person_weapon->node_orientations);
			}

			if (first_person_weapon->overcharged_jitter_navigator.valid())
			{
				first_person_weapon->overcharged_jitter_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, 0.5f + weapon->weapon.overcharged, first_person_weapon->node_orientations);
			}

			if (first_person_weapon->overlays_navigator.valid())
			{
				animation const *animation = first_person_weapon->overlays_navigator.get_animation(&first_person_weapon->navigator);

				if (animation->frame_count >= NUMBER_OF_FIRST_PERSON_WEAPON_OVERLAY_FRAMES)
				{
					if (first_person_weapon->position.i > 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_moving_front);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, first_person_weapon->position.i, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->position.i < 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_moving_back);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, -first_person_weapon->position.i, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->position.j > 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_moving_right);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, first_person_weapon->position.j, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->position.j < 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_moving_left);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, -first_person_weapon->position.j, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->turning.i > 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_turning_up);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, first_person_weapon->turning.i, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->turning.i < 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_turning_down);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, -first_person_weapon->turning.i, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->turning.j > 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_turning_right);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, first_person_weapon->turning.j, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->turning.j < 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_turning_left);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, -first_person_weapon->turning.j, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->firing_push_back > 0.0f)
					{
						first_person_weapon->overlays_navigator.set_frame_time(_first_person_overlay_frame_firing_push_back);
						first_person_weapon->overlays_navigator.get_node_orientations(&first_person_weapon->navigator, NULL, first_person_weapon->firing_push_back, first_person_weapon->node_orientations);
					}
				}
			}

			if (first_person_weapon->interpolation_frame_count > 0)
			{
				c_animation2_rig_definition *rig;

				first_person_weapon->navigator.get_graph_classes(NULL, &rig);
				interpolate_node_orientations(
					(short)rig->m_nodes.count,
					first_person_weapon->original_node_orientations,
					first_person_weapon->node_orientations,
					first_person_weapon->interpolation_frame_index,
					first_person_weapon->interpolation_frame_count);
			}
		}

		first_person_weapon->navigator.get_graph_classes(NULL, &rig);
		rig->node_matrices_from_orientations(first_person_weapon->node_matrices, first_person_weapon->node_orientations, &render.camera.position, &render.camera.forward, &render.camera.up);
	}
}

bool first_person_weapon_has_melee_combo(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	bool result = false;

	if (first_person_weapon->navigator.valid_graph() && first_person_weapon->navigator.get_mode_index() != NONE)
	{
		result = first_person_weapon->navigator.mode_has_state(_string_id_melee_1sthit);
	}

	return result;
}

static void first_person_weapon_switch_weapons(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	bool was_visible = first_person_weapon->visible;

	if (was_visible)
	{
		first_person_weapon_set_visibility(user_index, false);
	}

	first_person_weapon->weapon_index = NONE;

	if (first_person_weapon->unit_index != NONE)
	{
		unit_datum *unit = unit_get(first_person_weapon->unit_index);
		long weapon_index = unit_inventory_get_weapon(first_person_weapon->unit_index, unit->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.interface_definition.first_person.model.index != NONE && weapon_definition->weapon.interface_definition.first_person.animations.index != NONE)
			{
				animation_graph *animation_graph = animation_graph_definition_get(weapon_definition->weapon.interface_definition.first_person.animations.index);
				c_animation2_rig_definition *animation_rig;
				s_game_globals_first_person_interface *first_person_interface;

				first_person_weapon->navigator.reset_graph(animation_graph->animation2_graph_index, false);
				first_person_weapon->navigator.get_graph_classes(NULL, &animation_rig);
				first_person_interface = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->first_person_interface, 0, s_game_globals_first_person_interface);

				if (first_person_interface->hands.index != NONE)
				{
					first_person_weapon->hands_node_remapping_table_valid = animation_rig->build_model_mapping_table(first_person_interface->hands.index, first_person_weapon->hands_node_remapping_table);
				}

				first_person_weapon->weapon_node_remapping_table_valid = animation_rig->build_model_mapping_table(weapon_definition->weapon.interface_definition.first_person.model.index, first_person_weapon->weapon_node_remapping_table);

				if (first_person_weapon->weapon_node_remapping_table_valid && first_person_weapon->hands_node_remapping_table_valid)
				{
					first_person_weapon->weapon_index = weapon_index;
					first_person_weapon->firing_push_back = 0.0f;
					first_person_weapon->firing_push_back_velocity = 0.0f;
					first_person_weapon->ticks_idle = 0;
					first_person_weapon->current_sound_index = NONE;
					first_person_weapon->current_sound_state = NONE;
					first_person_weapon->interpolation_frame_count = 0;
					first_person_weapon_set_state(user_index, _string_id_idle, true);
					first_person_weapon->overcharged_jitter_navigator.reset();
					first_person_weapon->moving_navigator.reset();
					first_person_weapon->overlays_navigator.reset();
					first_person_weapon->ammunition_navigator.reset();
					first_person_weapon->navigator.find_parallel_impulse(&first_person_weapon->overcharged_jitter_navigator, NULL, _string_id_overcharged_jitter);
					first_person_weapon->navigator.find_parallel_impulse(&first_person_weapon->overlays_navigator, NULL, _string_id_overlays);
					first_person_weapon->navigator.find_parallel_impulse(&first_person_weapon->ammunition_navigator, NULL, _string_id_ammunition);

					if (first_person_weapon->overlays_navigator.valid())
					{
						animation const *animation = first_person_weapon->overlays_navigator.get_animation(&first_person_weapon->navigator);

						if (animation->frame_count < NUMBER_OF_FIRST_PERSON_WEAPON_OVERLAY_FRAMES)
						{
							first_person_weapon->overlays_navigator.reset();
						}
					}

					if (was_visible)
					{
						first_person_weapon_set_visibility(user_index, true);
					}
				}
			}
		}
	}

	first_person_weapon_predict(user_index);
}

static void first_person_weapon_new_unit(long user_index, long unit_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	first_person_weapon->rendered = false;
	first_person_weapon->unit_index = unit_index;
	first_person_weapon_switch_weapons(user_index);
}

static void first_person_weapon_set_visibility(long user_index, bool visible)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	if (visible != first_person_weapon->visible)
	{
		if (visible)
		{
			match_assert(THIS_FILE, 1530, first_person_weapon->weapon_index!=NONE);
			effects_notify_first_person(user_index, first_person_weapon->weapon_index, true);
		}
		else if (first_person_weapon->weapon_index != NONE)
		{
			effects_notify_first_person(user_index, first_person_weapon->weapon_index, false);
			particles_stop_on_first_person_weapon(user_index);
		}

		first_person_weapon->visible = visible;
	}
}

static void model_remap_node_matrices_to_match_animation_graph(long model_index, real_matrix4x3 *model_node_matrices, real_matrix4x3 const *animation_graph_node_matrices, long *model_node_indices_to_animation_node_indices)
{
	render_model_definition *model = render_model_definition_get(model_index);
	short node_index;

	for (node_index = 0; node_index < model->nodes.count; node_index++)
	{
		long graph_node_index = model_node_indices_to_animation_node_indices[node_index];

		if (graph_node_index == NONE)
		{
			graph_node_index = model_node_indices_to_animation_node_indices[0];
		}

		model_node_matrices[node_index] = animation_graph_node_matrices[graph_node_index];
	}
}

static void first_person_weapon_message(long user_index, long weapon_index, long message_type)
{
	if (user_index != NONE)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		string_id new_state = _string_id_invalid;
		c_animation2_rig_definition *rig;
		animation const *animation;

		switch (message_type)
		{
		case _first_person_weapon_message_drop:
			first_person_weapon->weapon_index = NONE;
			break;
		case _first_person_weapon_message_ready:
			first_person_weapon_switch_weapons(user_index);
			break;
		case _first_person_weapon_message_primary_fire:
			first_person_weapon->firing_push_back_velocity += FIRST_PERSON_WEAPON_FIRING_PUSH_BACK_VELOCITY;
			break;
		case _first_person_weapon_message_reload_while_empty:
		case _first_person_weapon_message_reload_while_full:
			player_control_unzoom(user_index);
			break;
		}

		if (first_person_weapon->weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);

			if (weapon->definition_index != NONE)
			{
				weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

				switch (weapon_definition->weapon.weapon_type)
				{
				case _weapon_type_shotgun:
					if (message_type == _first_person_weapon_message_reload_while_empty || message_type == _first_person_weapon_message_reload_while_full)
					{
						weapon_magazine_definition *weapon_magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, struct weapon_magazine_definition);
						short rounds_loaded = weapon->weapon.magazines[0].rounds_loaded;
						short rounds_total = weapon->weapon.magazines[0].rounds_total;

						if (first_person_weapon->navigator.get_state_name() != _string_id_enter &&
							first_person_weapon->navigator.get_state_name() != _string_id_o_h_exit &&
							first_person_weapon->navigator.get_state_name() != _string_id_exit_empty &&
							first_person_weapon->navigator.get_state_name() != _string_id_exit_full &&
							first_person_weapon->navigator.get_state_name() != _string_id_reload_empty &&
							first_person_weapon->navigator.get_state_name() != _string_id_reload_full &&
							!weapon->weapon.magazines[0].state)
						{
							first_person_weapon->shotgun_shells_to_reload = (short)MIN(weapon_magazine_definition->rounds_loaded_maximum - rounds_loaded, rounds_total);
							first_person_weapon->shotgun_empty = rounds_loaded == 0;
							first_person_weapon->shotgun_reload_type = first_person_weapon->shotgun_shells_to_reload == 1 ? _shotgun_reload_type_first_and_last_round : _shotgun_reload_type_first_round;
						}
						else if (MIN(weapon_magazine_definition->rounds_loaded_maximum - rounds_loaded, rounds_total) == 1)
						{
							first_person_weapon->shotgun_reload_type = _shotgun_reload_type_last_round;
						}
						else
						{
							first_person_weapon->shotgun_reload_type = NONE;
						}

						switch (first_person_weapon->shotgun_reload_type)
						{
						case _shotgun_reload_type_first_round:
						case _shotgun_reload_type_first_and_last_round:
							new_state = _string_id_enter;
							break;
						case NONE:
							new_state = _string_id_reload_empty;
							break;
						}
					}
					break;
				}
			}
		}

		if (new_state == _string_id_invalid)
		{
			new_state = (string_id)first_person_weapon_state_from_weapon_message((short)message_type);
		}

		if (new_state != _string_id_invalid)
		{
			first_person_weapon_set_state(user_index, new_state, true);
		}

		switch (message_type)
		{
		case _first_person_weapon_message_ready:
		case _first_person_weapon_message_melee_1sthit:
		case _first_person_weapon_message_melee_2ndhit:
		case _first_person_weapon_message_melee_3rdhit:
			first_person_weapon_reset_interpolation(user_index);
			break;
		}

		first_person_weapon->navigator.get_graph_classes(NULL, &rig);
		animation = first_person_weapon->navigator.get_animation();

		if (animation && animation->sound_index != NONE)
		{
			long sound_definition_index = rig->get_sound_reference(animation->sound_index)->sound.index;

			if (sound_definition_index != NONE)
			{
				object_impulse_sound_new(first_person_weapon->weapon_index, sound_definition_index, NONE, global_origin3d, global_forward3d, 1.0f);
			}
		}
	}
	else if (weapon_index != NONE)
	{
		weapon_play_first_person_weapon_sound(weapon_index, message_type);
	}
}

static long first_person_weapon_state_from_weapon_message(short message_type)
{
	string_id state;

	switch (message_type)
	{
	case _first_person_weapon_message_primary_fire:
		state = _string_id_fire_1;
		break;
	case _first_person_weapon_message_secondary_fire:
		state = _string_id_fire_2;
		break;
	case _first_person_weapon_message_primary_misfire:
		state = _string_id_misfire_1;
		break;
	case _first_person_weapon_message_secondary_misfire:
		state = _string_id_misfire_2;
		break;
	case _first_person_weapon_message_melee:
		state = _string_id_melee;
		break;
	case _first_person_weapon_message_light_on:
		state = _string_id_light_on;
		break;
	case _first_person_weapon_message_light_off:
		state = _string_id_light_off;
		break;
	case _first_person_weapon_message_reload_while_empty:
		state = _string_id_reload_empty;
		break;
	case _first_person_weapon_message_reload_while_full:
		state = _string_id_reload_full;
		break;
	case _first_person_weapon_message_put_away:
		state = _string_id_put_away;
		break;
	case _first_person_weapon_message_ready:
		state = _string_id_ready;
		break;
	case _first_person_weapon_message_charged:
		state = _string_id_overcharged;
		break;
	case _first_person_weapon_message_overheating:
		state = _string_id_overheating;
		break;
	case _first_person_weapon_message_throw_grenade:
		state = _string_id_throw_grenade;
		break;
	case _first_person_weapon_message_overheating_super_recoil:
		state = _string_id_o_h_s_enter;
		break;
	case _first_person_weapon_message_melee_1sthit:
		state = _string_id_melee_1sthit;
		break;
	case _first_person_weapon_message_melee_1sthit2idle:
		state = _string_id_melee_1sthit2idle;
		break;
	case _first_person_weapon_message_melee_2ndhit:
		state = _string_id_melee_2ndhit;
		break;
	case _first_person_weapon_message_melee_2ndhit2idle:
		state = _string_id_melee_2ndhit2idle;
		break;
	case _first_person_weapon_message_melee_3rdhit:
		state = _string_id_melee_3rdhit;
		break;
	case _first_person_weapon_message_idle:
		state = _string_id_idle;
		break;
	default:
		state = _string_id_invalid;
		break;
	}

	return state;
}

static void weapon_play_first_person_weapon_sound(long weapon_index, long message_type)
{
	long sound_definition_index = NONE;

	weapon_get_first_person_animation(weapon_index, message_type, &sound_definition_index);

	if (sound_definition_index != NONE)
	{
		object_impulse_sound_new(weapon_index, sound_definition_index, NONE, global_origin3d, global_forward3d, 1.0f);
	}
}

static void first_person_weapon_reset_interpolation(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	first_person_weapon->interpolation_frame_index = 0;
	first_person_weapon->interpolation_frame_count = 0;
}

static void first_person_weapon_predict(long user_index)
{
#ifndef TAG_BUILD
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

	if (first_person_weapon->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		predicted_resources_precache(&weapon_definition->weapon.predicted_resources);
	}

	first_person_weapon->ticks_until_predict = FIRST_PERSON_WEAPON_PREDICTION_TICKS;
#endif
}

bool weapon_has_first_person_melee_combo(long weapon_index)
{
	bool result = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		if (weapon_definition->weapon.interface_definition.first_person.animations.index != NONE)
		{
			animation_graph *model_animation_graph = animation_graph_definition_get(weapon_definition->weapon.interface_definition.first_person.animations.index);
			c_animation2_graph_definition *graph_definition = animation2_graph_definition_get(model_animation_graph->animation2_graph_index);
			c_animation2_graph_definition *default_graph = animation2_graph_definition_get(graph_definition->m_graph_index);
			c_animation2_rig_definition *rig = default_graph->get_rig(graph_definition->m_default_rig_index);
			long mode_index = default_graph->rig_find_mode(graph_definition->m_default_rig_index, rig->m_default_mode_name);
			long state_index = default_graph->mode_find_state(mode_index, _string_id_melee_1sthit);

			result = state_index != NONE;
		}
	}

	return result;
}

animation const *weapon_get_first_person_animation(long weapon_index, long state, long *sound_index)
{
	animation const *animation = NULL;

	if (weapon_index != NONE && state != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		if (weapon_definition->weapon.interface_definition.first_person.animations.index != NONE)
		{
			animation_graph *model_animation_graph = animation_graph_definition_get(weapon_definition->weapon.interface_definition.first_person.animations.index);
			c_animation2_graph_definition *graph_definition = animation2_graph_definition_get(model_animation_graph->animation2_graph_index);
			c_animation2_graph_definition *default_graph = animation2_graph_definition_get(graph_definition->m_graph_index);
			c_animation2_rig_definition *rig = default_graph->get_rig(graph_definition->m_default_rig_index);
			long impulse_index = NONE;
			long mode_index = default_graph->rig_find_mode(graph_definition->m_default_rig_index, rig->m_default_mode_name);
			long state_index = default_graph->mode_find_state(mode_index, (string_id)state);

			if (state_index != NONE)
			{
				c_animation2_state_definition *state_definition = default_graph->get_state(state_index);

				impulse_index = state_definition->m_default_impulse_index;
			}
			else
			{
				impulse_index = default_graph->mode_find_parallel_impulse(mode_index, (string_id)state);

				if (impulse_index != NONE)
				{
					impulse_index = default_graph->rig_find_parallel_impulse(graph_definition->m_default_rig_index, (string_id)state);
				}
			}

			if (impulse_index != NONE)
			{
				long animation_index = default_graph->impulse_get_animation(impulse_index, NULL);

				if (animation_index != NONE)
				{
					animation = rig->get_animation(animation_index);

					if (sound_index && animation && animation->sound_index != NONE)
					{
						*sound_index = rig->get_sound_reference(animation->sound_index)->sound.index;
					}
				}
			}
		}
	}

	return animation;
}

short weapon_get_first_person_animation_time(long weapon_index, long state, short time_type, short shotgun_reload_type)
{
	short result = 0;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	animation const *animation = weapon_get_first_person_animation(weapon_index, state, NULL);

	if (animation)
	{
		switch (time_type)
		{
		case _first_person_animation_time_end:
			if (weapon_definition->weapon.weapon_type != _weapon_type_shotgun)
			{
				result = animation->frame_count;
			}
			else
			{
				switch (shotgun_reload_type)
				{
				case _shotgun_reload_type_first_round:
					result = animation->frame_count;
					break;
				case _shotgun_reload_type_first_and_last_round:
					result = animation->frame_count;
					break;
				}
			}
			break;
		case _first_person_animation_time_key:
			result = animation_key_frame_index(animation);
			break;
		default:
			match_vassert(THIS_FILE, 1857, false, NULL);
			break;
		}
	}

	return result;
}
