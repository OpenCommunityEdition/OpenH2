/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "editor/editor_stubs.h"
#include "effects/player_effects.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "hs/hs.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_owner.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/game_sound_player_effects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\player_effects.cpp"

enum
{
	_screen_flash_just_started_bit = 0,
	_camera_impulse_just_started_bit,
	_camera_shake_just_started_bit
};

enum
{
	_scripted_effect_running_bit = 0,
	_scripted_effect_ending_bit,
	k_scripted_effect_flags_count
};

static real const k_continuous_effect_fade_time = 0.5f;
static real const k_damage_indicator_fade_time = 0.25f;
static real const k_damage_indicator_vertical_threshold = 0.5f;

/* ---------- types */

struct continuous_player_effect_datum
{
	real rumble_frequencies[NUMBER_OF_RUMBLE_FREQUENCIES];
	real translational_shake;
	real rotational_shake;
};

struct player_effect_datum
{
	real_vector3d direction;
	real_vector3d jitter;
	screen_flash_definition screen_flash;
	camera_impulse_definition camera_impulse;
	camera_shake_definition camera_shake;
	continuous_player_effect_datum continuous_effect;
	short continuous_effect_timer;
	short screen_flash_time_left;
	short camera_impulse_time_left;
	short camera_shake_time_left;
	byte damage_indicator_ticks[NUMBER_OF_DAMAGE_INDICATOR_DIRECTIONS];
	byte flags;
	byte damage_ticks;
	real_vector3d damage_direction_in_viewspace;
	real camera_shake_scale;
	real camera_impulse_scale;
};

struct screen_fade_definition
{
	long start_time;
	short ticks;
	bool fading_out;
};

struct scripted_player_effect_definition
{
	real_point3d max_translation;
	real_euler_angles3d max_rotation;
	real max_intensity;
	short timer;
	short total_time;
};

struct player_effect_globals_definition
{
	screen_fade_definition screen_fade;
	scripted_player_effect_definition scripted_effect;
	unsigned long global_flags;
	long reference_time;
	player_effect_datum player_effects[k_number_of_users];
};

/* ---------- prototypes */

static player_effect_datum *player_effect_get(long user_index);
static void get_shake_matrix(real translation_magnitude, real rotation_magnitude, real_matrix4x3 *shake_matrix);
static void player_effect_update_screen_flash(long user_index, player_effect_datum *datum, screen_flash_definition const *screen_flash, real scale);
static void player_effect_update_camera_impulse(long user_index, player_effect_datum *datum, camera_impulse_definition const *camera_impulse, real_vector3d const *direction, real scale);
static void player_effect_update_camera_shake(long user_index, player_effect_datum *datum, camera_shake_definition const *camera_shake, real scale);
static real effect_scale_value(short transition, real scale, real dt, real duration);

/* ---------- globals */

static short render_screen_flash_type_map[NUMBER_OF_SCREEN_FLASH_TYPES] =
{
	_render_screen_flash_type_none,
	_render_screen_flash_type_lighten,
	_render_screen_flash_type_darken,
	_render_screen_flash_type_max,
	_render_screen_flash_type_min,
	_render_screen_flash_type_invert,
	_render_screen_flash_type_tint
};

static player_effect_globals_definition *player_effect_globals;
static real_rgb_color screen_fade_color;
static bool screen_fade_is_initial;

/* ---------- code */

void player_effect_initialize(void)
{
	player_effect_globals = (player_effect_globals_definition *)game_state_malloc("player effects", NULL, sizeof(player_effect_globals_definition));
	match_assert(THIS_FILE, 156, player_effect_globals);
}

void player_effect_dispose(void)
{
}

void player_effect_initialize_for_new_map(void)
{
	csmemset(player_effect_globals, 0, sizeof(player_effect_globals_definition));
	player_effect_globals->screen_fade.ticks = NONE;
	player_effect_globals->reference_time = game_time_get();
	screen_fade_is_initial = false;
	screen_fade_color = *global_real_rgb_black;

	if (game_is_campaign()
		&& hs_running_game_scripts()
		&& !game_in_editor())
	{
		if (TEST_BIT(global_scenario_get()->flags, _scenario_snap_to_white_at_start_bit))
		{
			scripted_player_effect_screen_fade_out(1.0f, 1.0f, 1.0f, 0);
		}
		else
		{
			scripted_player_effect_screen_fade_out(0.0f, 0.0f, 0.0f, 0);
		}

		screen_fade_is_initial = true;
	}
}

void player_effect_dispose_from_old_map(void)
{
}

void player_effect_update(void)
{
	long user_index;

	if (player_effect_globals->screen_fade.ticks != NONE
		&& game_time_get() - player_effect_globals->screen_fade.start_time > player_effect_globals->screen_fade.ticks
		&& !player_effect_globals->screen_fade.fading_out)
	{
		player_effect_globals->screen_fade.ticks = NONE;
	}

	if (TEST_BIT(player_effect_globals->global_flags, _scripted_effect_running_bit))
	{
		scripted_player_effect_definition *scripted_effect = &player_effect_globals->scripted_effect;

		if (scripted_effect->timer > 0)
		{
			scripted_effect->timer -= 1;
		}
		else if (TEST_BIT(player_effect_globals->global_flags, _scripted_effect_ending_bit))
		{
			SET_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit, false);
			rumble_player_clear_scripted_effect();
		}
	}

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			short direction_index;
			player_effect_datum *datum = player_effect_get(user_index);
			long fade_amount = UNSIGNED_CHAR_MAX / game_seconds_to_ticks_round(k_damage_indicator_fade_time);

			for (direction_index = 0; direction_index < NUMBEROF(datum->damage_indicator_ticks); direction_index++)
			{
				if (datum->damage_indicator_ticks[direction_index] > 0)
				{
					datum->damage_indicator_ticks[direction_index] = FLOOR(datum->damage_indicator_ticks[direction_index] - fade_amount, 0);
				}
			}

			if (datum->damage_ticks > 0)
			{
				datum->damage_ticks -= fade_amount;
				if (datum->damage_ticks < 0)
				{
					datum->damage_ticks = 0;
				}
			}

			SET_FLAG(datum->flags, _screen_flash_just_started_bit, false);
			if (datum->screen_flash_time_left > 0)
			{
				datum->screen_flash_time_left -= 1;
			}

			SET_FLAG(datum->flags, _camera_impulse_just_started_bit, false);
			if (datum->camera_impulse_time_left > 0)
			{
				datum->camera_impulse_time_left -= 1;
			}

			SET_FLAG(datum->flags, _camera_shake_just_started_bit, false);
			if (datum->camera_shake_time_left > 0)
			{
				datum->camera_shake_time_left -= 1;
			}

			if (datum->continuous_effect_timer > 0)
			{
				datum->continuous_effect_timer -= 1;
				if (datum->continuous_effect_timer == 0)
				{
					rumble_player_continuous(user_index, 0.0f, 0.0f);
					csmemset(&datum->continuous_effect, 0, sizeof(datum->continuous_effect));
				}
			}
		}
		else
		{
			player_effect_datum *datum = player_effect_get(user_index);

			csmemset(datum, 0, sizeof(player_effect_datum));
			rumble_player_clear(user_index);
		}
	}
}

static player_effect_datum *player_effect_get(long user_index)
{
	match_assert(THIS_FILE, 141, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 142, player_effect_globals);

	return &player_effect_globals->player_effects[user_index];
}

void scripted_player_effect_set_translation(real x, real y, real z)
{
	set_real_point3d(&player_effect_globals->scripted_effect.max_translation, x, y, z);
}

void scripted_player_effect_set_rotation(real yaw, real pitch, real roll)
{
	player_effect_globals->scripted_effect.max_rotation.yaw = yaw * k_degrees_to_radians;
	player_effect_globals->scripted_effect.max_rotation.pitch = pitch * k_degrees_to_radians;
	player_effect_globals->scripted_effect.max_rotation.roll = roll * k_degrees_to_radians;
}

void scripted_player_effect_set_rumble(real left_frequency, real right_frequency)
{
	rumble_player_set_scripted_values(left_frequency, right_frequency);
}

void scripted_player_effect_start(real max_intensity, real attack)
{
	player_effect_globals->scripted_effect.max_intensity = max_intensity;
	player_effect_globals->scripted_effect.timer = (short)game_seconds_to_ticks_round(attack);
	player_effect_globals->scripted_effect.total_time = player_effect_globals->scripted_effect.timer;
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit, true);
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit, false);
}

void scripted_player_effect_stop(real decay)
{
	player_effect_globals->scripted_effect.timer = (short)game_seconds_to_ticks_round(decay);
	player_effect_globals->scripted_effect.total_time = player_effect_globals->scripted_effect.timer;
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit, true);
}

void player_effect_screen_flash(long user_index, screen_flash_definition *screen_flash, real scale)
{
	if (user_index != NONE)
	{
		player_effect_datum *datum = player_effect_get(user_index);

		player_effect_update_screen_flash(user_index, datum, screen_flash, scale);
	}
}

void player_effect_screen_flash_stop(long user_index)
{
	if (user_index != NONE)
	{
		player_effect_datum *datum = player_effect_get(user_index);

		csmemset(&datum->screen_flash, 0, sizeof(datum->screen_flash));
		datum->screen_flash_time_left = 0;
		SET_FLAG(datum->flags, _screen_flash_just_started_bit, false);
	}
}

void player_telefrag_effect_start(long user_index, real scale)
{
	if (user_index != NONE)
	{
		screen_flash_definition screen_flash;
		camera_shake_definition camera_shake;
		player_effect_datum *datum = player_effect_get(user_index);

		csmemset(&screen_flash, 0, sizeof(screen_flash));
		csmemset(&camera_shake, 0, sizeof(camera_shake));

		camera_shake.duration = 1.0f;
		camera_shake.random_translation_magnitude = scale * 0.01;
		camera_shake.periodic_period = 1.0f;

		screen_flash.type = _screen_flash_type_lighten;
		screen_flash.priority = _screen_flash_high_priority;
		screen_flash.duration = 1.0f;
		screen_flash.max_intensity = scale;
		screen_flash.screen_flash_color = *global_real_argb_white;

		rumble_player_continuous(user_index, scale, scale);
		player_effect_update_screen_flash(user_index, datum, &screen_flash, scale);
		player_effect_update_camera_shake(user_index, datum, &camera_shake, scale);
	}
}

void player_telefrag_effect_stop(long player_index)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		rumble_player_continuous(user_index, 0.0f, 0.0f);
	}
}

void player_effect_start(long user_index, long damage_effect_definition_index, s_damage_owner const *damage_owner, real_vector3d const *direction, real damage_scale, real shake_scale, bool any_damage_dealt)
{
	match_assert(THIS_FILE, 448, direction);

	random_seed_disallow_use();

	if (user_index != NONE)
	{
		s_damage_effect_definition const *definition = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_effect_definition_index);
		player_effect_datum *datum = player_effect_get(user_index);
		long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

		if (unit_index != NONE)
		{
			unit_datum const *unit = unit_get(unit_index);
			bool shielded = unit->object.shield_vitality > 0.0f;
			long response_class_index;

			for (response_class_index = 0; response_class_index < definition->player_responses.count; response_class_index++)
			{
				s_damage_effect_player_response_definition const *response = TAG_BLOCK_GET_ELEMENT(&definition->player_responses, response_class_index, s_damage_effect_player_response_definition const);

				if ((shielded && response->type != _damage_effect_player_response_type_unshielded)
					|| (!shielded && response->type != _damage_effect_player_response_type_shielded))
				{
					if (response->screen_flash.duration > 0.05f && response->screen_flash.max_intensity > 0.05f)
					{
						screen_flash_definition adjusted_screen_flash = response->screen_flash;

						if (shielded)
						{
							adjusted_screen_flash.screen_flash_color.alpha = 1.0f;
							adjusted_screen_flash.screen_flash_color.red = 0.0f;
							adjusted_screen_flash.screen_flash_color.green = 0.6f;
							adjusted_screen_flash.screen_flash_color.blue = 0.8f;
						}
						else
						{
							adjusted_screen_flash.screen_flash_color.alpha = 1.0f;
							adjusted_screen_flash.screen_flash_color.red = 1.0f;
							adjusted_screen_flash.screen_flash_color.green = 0.0f;
							adjusted_screen_flash.screen_flash_color.blue = 0.0f;
						}

						if (adjusted_screen_flash.duration > 0.5f && unit->unit.parent_seat_index == NONE)
						{
							adjusted_screen_flash.duration = 0.8f;
							adjusted_screen_flash.max_intensity = 0.6f;
							adjusted_screen_flash.priority = _screen_flash_medium_priority;
							adjusted_screen_flash.type = _screen_flash_type_lighten;
							adjusted_screen_flash.fade_function = _transition_function_early;
						}
						else
						{
							adjusted_screen_flash.duration = shielded ? 0.2f : 0.3f;
							adjusted_screen_flash.max_intensity = 0.3f;
							adjusted_screen_flash.priority = _screen_flash_medium_priority;
							adjusted_screen_flash.type = _screen_flash_type_lighten;
							adjusted_screen_flash.fade_function = _transition_function_linear;
						}

						player_effect_update_screen_flash(user_index, datum, &adjusted_screen_flash, transition_function_evaluate(_transition_function_very_early, damage_scale));
					}

					rumble_player_impulse(user_index, damage_effect_definition_index, response_class_index, shake_scale);
					game_sound_player_effects_start_impulse(damage_effect_definition_index, response_class_index);
					break;
				}
			}
		}

		player_effect_update_camera_impulse(user_index, datum, &definition->camera_impulse, direction, shake_scale);
		player_effect_update_camera_shake(user_index, datum, &definition->camera_shake, shake_scale);

		if (definition->sound.index != NONE)
		{
			unspatialized_impulse_sound_new(definition->sound.index, 1.0f);
		}

		if (any_damage_dealt && damage_owner->damage_owner_object_index != NONE)
		{
			if (TEST_BIT(definition->damage.flags, _damage_draw_indicators_down_bit))
			{
				datum->damage_indicator_ticks[_damage_indicate_bottom] = UNSIGNED_CHAR_MAX;
			}
			else
			{
				long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;
				unit_datum const *unit = unit_try_and_get(unit_index);
				object_datum const *source_object = (object_datum const *)object_try_and_get_and_verify_type(damage_owner->damage_owner_object_index, _object_mask_all);

				if (unit && source_object)
				{
					s_observer_result const *camera = observer_get_camera(user_index);

					if (camera)
					{
						real_point3d position;
						real_point3d source_object_position;
						real_vector3d line_of_sight_direction;
						real_vector3d local_direction;
						real_vector3d right;

						unit_get_head_position(unit_index, &position);
						object_get_origin(damage_owner->damage_owner_object_index, &source_object_position);
						vector_from_points3d(&position, &source_object_position, &line_of_sight_direction);
						cross_product3d(&camera->forward, &camera->up, &right);
						set_real_vector3d(
							&local_direction,
							dot_product3d(&line_of_sight_direction, &right),
							dot_product3d(&line_of_sight_direction, &camera->forward),
							dot_product3d(&line_of_sight_direction, &camera->up));

						datum->damage_direction_in_viewspace.i = local_direction.i;
						datum->damage_direction_in_viewspace.j = local_direction.k;
						datum->damage_direction_in_viewspace.k = local_direction.j;
						datum->damage_ticks = UNSIGNED_CHAR_MAX;

						if (normalize3d(&local_direction) != 0.0f)
						{
							if (fabs(local_direction.k) > k_damage_indicator_vertical_threshold)
							{
								if (local_direction.k > 0.0f)
								{
									datum->damage_indicator_ticks[_damage_indicate_top] = UNSIGNED_CHAR_MAX;
								}
								else
								{
									datum->damage_indicator_ticks[_damage_indicate_bottom] = UNSIGNED_CHAR_MAX;
								}
							}

							real yaw = arctangent(local_direction.j, local_direction.i);
							real abs_yaw = fabs(yaw);

							if (yaw < _pi / 4.0f || yaw > 3.0f * _pi / 4.0f)
							{
								if (abs_yaw > _pi / 2.0f)
								{
									datum->damage_indicator_ticks[_damage_indicate_left] = UNSIGNED_CHAR_MAX;
								}
								else
								{
									datum->damage_indicator_ticks[_damage_indicate_right] = UNSIGNED_CHAR_MAX;
								}
							}
						}
					}
				}
			}
		}
	}

	random_seed_allow_use();
}

void scripted_player_effect_screen_fade_in(real red, real green, real blue, short hs_ticks)
{
	real fade_time = hs_ticks_to_seconds(hs_ticks);

	screen_fade_color.red = red;
	screen_fade_color.green = green;
	screen_fade_color.blue = blue;
	player_effect_globals->screen_fade.ticks = (short)game_seconds_to_ticks_round(fade_time);
	player_effect_globals->screen_fade.fading_out = false;
	player_effect_globals->screen_fade.start_time = game_time_get();
	screen_fade_is_initial = false;
}

void scripted_player_effect_screen_fade_out(real red, real green, real blue, short hs_ticks)
{
	real fade_time = hs_ticks_to_seconds(hs_ticks);

	screen_fade_color.red = red;
	screen_fade_color.green = green;
	screen_fade_color.blue = blue;
	player_effect_globals->screen_fade.ticks = (short)game_seconds_to_ticks_round(fade_time);
	player_effect_globals->screen_fade.fading_out = true;
	player_effect_globals->screen_fade.start_time = game_time_get();
}

void player_effect_clear_initial_screen_fade(void)
{
	screen_fade_is_initial = false;
}

void player_effect_get_screen_flash(long user_index, render_screen_flash *screen_flash)
{
	match_assert(THIS_FILE, 673, screen_flash);

	screen_flash->intensity = 0.0f;

	if (!console_is_active())
	{
		if (player_effect_globals->screen_fade.ticks != NONE)
		{
			screen_flash->type = _render_screen_flash_type_lighten;
			if (screen_fade_is_initial)
			{
				if (TEST_BIT(global_scenario_get()->flags, _scenario_snap_to_white_at_start_bit))
				{
					screen_flash->color.rgb = *global_real_rgb_white;
				}
				else
				{
					screen_flash->color.rgb = *global_real_rgb_black;
				}
			}
			else
			{
				screen_flash->color.rgb = screen_fade_color;
			}
			screen_flash->color.alpha = 1.0f;
			screen_flash->intensity = player_effect_globals->screen_fade.ticks > 0
				? transition_function_evaluate(_transition_function_cosine, PIN((real)(game_time_get() - player_effect_globals->screen_fade.start_time) / (real)player_effect_globals->screen_fade.ticks, 0.0f, 1.0f))
				: 1.0f;

			if (!player_effect_globals->screen_fade.fading_out)
			{
				screen_flash->intensity = 1.0f - screen_flash->intensity;
			}

			screen_flash->intensity = PIN(screen_flash->intensity, 0.0f, 1.0f);
		}
		else if (user_index != NONE)
		{
			player_effect_datum *datum = player_effect_get(user_index);
			screen_flash_definition const *screen_flash_effect = &datum->screen_flash;

			if (datum->screen_flash_time_left > 0 || TEST_BIT(datum->flags, _screen_flash_just_started_bit))
			{
				screen_flash->type = render_screen_flash_type_map[screen_flash_effect->type];
				screen_flash->color = screen_flash_effect->screen_flash_color;

				if (screen_flash_effect->duration > 0.0f)
				{
					screen_flash->intensity = transition_function_evaluate(screen_flash_effect->fade_function, (real)datum->screen_flash_time_left / screen_flash_effect->duration) * screen_flash_effect->max_intensity;
				}
				else
				{
					screen_flash->intensity = screen_flash_effect->max_intensity;
				}

				screen_flash->intensity = PIN(screen_flash->intensity, 0.0f, 1.0f);
			}
		}
	}

	match_assert_valid_real(THIS_FILE, 739, screen_flash->intensity);
}

void player_effect_get_damage_indicators(long user_index, byte *damage_indicators, real_vector3d *damage_direction_in_viewspace, byte *damage_ticks)
{
	player_effect_datum *datum = player_effect_get(user_index);

	if (damage_indicators)
	{
		csmemcpy(damage_indicators, datum->damage_indicator_ticks, sizeof(datum->damage_indicator_ticks));
	}

	if (damage_direction_in_viewspace)
	{
		*damage_direction_in_viewspace = datum->damage_direction_in_viewspace;
	}

	if (damage_ticks)
	{
		*damage_ticks = datum->damage_ticks;
	}
}

void player_effect_clear_damage_indicators(long user_index)
{
	player_effect_datum *datum = player_effect_get(user_index);

	csmemset(datum->damage_indicator_ticks, 0, sizeof(datum->damage_indicator_ticks));
	datum->damage_direction_in_viewspace = *global_zero_vector3d;
	datum->damage_ticks = 0;
}

void player_effect_apply_camera_effect_matrix(long user_index, real_matrix4x3 *matrix)
{
	match_assert(THIS_FILE, 814, matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 815, matrix);

	if (user_index != NONE)
	{
		if (TEST_BIT(player_effect_globals->global_flags, _scripted_effect_running_bit))
		{
			scripted_player_effect_definition const *scripted_effect = &player_effect_globals->scripted_effect;
			real scale = scripted_effect->max_intensity;
			real_matrix4x3 effect_matrix = *global_identity4x3;

			if (scripted_effect->timer > 0)
			{
				if (TEST_BIT(player_effect_globals->global_flags, _scripted_effect_ending_bit))
				{
					scale *= ((real)scripted_effect->timer / (real)scripted_effect->total_time);
				}
				else
				{
					scale *= (1.0f - (real)scripted_effect->timer / (real)scripted_effect->total_time);
				}
			}

			scale = PIN(scale, 0.0f, 1.0f);
			rumble_player_set_scripted_scale(scale);

			matrix4x3_rotation_from_angles(
				&effect_matrix,
				_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 845, -1.0f, 1.0f) * scale * scripted_effect->max_rotation.yaw,
				_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 846, -1.0f, 1.0f) * scale * scripted_effect->max_rotation.pitch,
				_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 847, -1.0f, 1.0f) * scale * scripted_effect->max_rotation.roll);

			/* Draw Z, Y, X in that order. The X and Y limits are crossed. */
			real const &translation_scale = scale;
			real const translation_z = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 852, -1.0f, 1.0f) * translation_scale * scripted_effect->max_translation.z;
			real const translation_y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 851, -1.0f, 1.0f) * translation_scale * scripted_effect->max_translation.x;
			effect_matrix.position.x = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 850, -1.0f, 1.0f) * translation_scale * scripted_effect->max_translation.y;
			effect_matrix.position.y = translation_y;
			effect_matrix.position.z = translation_z;

			matrix4x3_multiply(matrix, &effect_matrix, matrix);
		}
		else
		{
			player_effect_datum *datum = player_effect_get(user_index);
			camera_impulse_definition const *impulse = &datum->camera_impulse;
			camera_shake_definition const *shake = &datum->camera_shake;

			if (datum->camera_impulse_time_left > 0 || TEST_BIT(datum->flags, _camera_impulse_just_started_bit))
			{
				real_matrix4x3 impulse_matrix;
				real scale = TEST_BIT(datum->flags, _camera_impulse_just_started_bit)
					? 1.0f
					: effect_scale_value(impulse->temporary_transition, datum->camera_impulse_scale, impulse->temporary_duration - (real)datum->camera_impulse_time_left, impulse->temporary_duration);

				{
					real_vector3d axis;

					cross_product3d(global_up3d, &datum->direction, &axis);
					matrix4x3_rotation_from_axis_and_angle(&impulse_matrix, &axis, sine(scale * impulse->temporary_rotation), cosine((scale * impulse->temporary_rotation)));
					scale_vector3d(&datum->direction, (scale * impulse->temporary_translation), (real_vector3d *)&impulse_matrix.position);
					point_from_line3d(&impulse_matrix.position, &datum->jitter, scale, &impulse_matrix.position);
				}

				matrix4x3_multiply(matrix, &impulse_matrix, matrix);
			}

			if (datum->camera_shake_time_left > 0 || TEST_BIT(datum->flags, _camera_shake_just_started_bit))
			{
				real_matrix4x3 shake_matrix = *global_identity4x3;
				real effect_scale = TEST_BIT(datum->flags, _camera_shake_just_started_bit)
					? 1.0f
					: effect_scale_value(shake->falloff_transition_function, datum->camera_shake_scale, shake->duration - game_ticks_to_seconds((real)datum->camera_shake_time_left), shake->duration);
				real function_input = ((shake->duration - game_ticks_to_seconds((real)datum->camera_shake_time_left)) / shake->periodic_period);
				real wobble = periodic_function_evaluate(shake->periodic_function, function_input);
				real scale = (1.0f - shake->periodic_weight) * effect_scale + effect_scale * wobble * shake->periodic_weight;
				real translation_magnitude = MAX(shake->random_translation_magnitude * scale, 0.0f);
				real rotation_magnitude = MAX(shake->random_rotation_magnitude * scale, 0.0f);

				if (datum->continuous_effect_timer > 0)
				{
					continuous_player_effect_datum const *continuous_effect = &datum->continuous_effect;
					real continuous_scale = game_ticks_to_seconds((real)datum->continuous_effect_timer) / k_continuous_effect_fade_time;

					translation_magnitude += continuous_scale * continuous_effect->translational_shake;
					rotation_magnitude += continuous_scale * continuous_effect->rotational_shake;
					rumble_player_continuous(user_index, continuous_effect->rumble_frequencies[_rumble_frequency_low], continuous_effect->rumble_frequencies[_rumble_frequency_high]);
				}

				get_shake_matrix(translation_magnitude, rotation_magnitude, &shake_matrix);
				matrix4x3_multiply(matrix, &shake_matrix, matrix);
			}
		}
	}
}

static void get_shake_matrix(real translation_magnitude, real rotation_magnitude, real_matrix4x3 *shake_matrix)
{
	if (rotation_magnitude != 0.0f)
	{
		real sine_magnitude = sine(rotation_magnitude);
		real cosine_magnitude = cosine(rotation_magnitude);
		real_vector3d rotation_direction;

		_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 793, &rotation_direction);
		matrix4x3_rotation_from_axis_and_angle(shake_matrix, &rotation_direction, sine_magnitude, cosine_magnitude);
	}

	if (translation_magnitude != 0.0f)
	{
		real_vector3d translation_direction;

		_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 802, &translation_direction);
		scale_vector3d(&translation_direction, translation_magnitude, (real_vector3d *)&shake_matrix->position);
	}
}

static void player_effect_update_screen_flash(long user_index, player_effect_datum *datum, screen_flash_definition const *screen_flash, real scale)
{
	bool do_fade = true;

	if ((datum->screen_flash.priority > screen_flash->priority && game_ticks_to_seconds((real)datum->screen_flash_time_left) > screen_flash->duration)
		|| render_screen_flash_type_map[screen_flash->type] == _render_screen_flash_type_none)
	{
		do_fade = false;
	}

	if (do_fade)
	{
		datum->screen_flash = *screen_flash;
		datum->screen_flash.duration = (real)game_tick_rate() * datum->screen_flash.duration;
		datum->screen_flash_time_left = (short)datum->screen_flash.duration;
		datum->screen_flash.max_intensity = datum->screen_flash.max_intensity * scale;
		SET_FLAG(datum->flags, _screen_flash_just_started_bit, true);
	}
}

static void player_effect_update_camera_impulse(long user_index, player_effect_datum *datum, camera_impulse_definition const *camera_impulse, real_vector3d const *direction, real scale)
{
	real temporary_scale = scale;

	if (camera_impulse->temporary_duration > (real)datum->camera_impulse_time_left
		|| temporary_scale > datum->camera_impulse_scale
		|| (temporary_scale >= datum->camera_impulse_scale && camera_impulse->temporary_duration > game_ticks_to_seconds((real)datum->camera_impulse_time_left)))
	{
		real_vector3d normalized_direction = *direction;
		real_vector3d normalized_facing;
		real_euler_angles2d facing;

		normalized_direction.k = 0.0f;
		normalize3d(&normalized_direction);

		facing = *player_control_get_facing_angles(user_index);
		vector3d_from_euler_angles2d(&normalized_facing, &facing);
		normalized_facing.k = 0.0f;
		normalize3d(&normalized_facing);

		if (realcmp(magnitude_squared3d(&normalized_direction), 1.0f) && realcmp(magnitude_squared3d(&normalized_facing), 1.0f))
		{
			real angle = signed_angle_between_vectors2d((real_vector2d const *)&normalized_facing, (real_vector2d const *)&normalized_direction);

			datum->camera_impulse = *camera_impulse;
			datum->camera_impulse_scale = temporary_scale;
			datum->camera_impulse.temporary_duration = (real)game_tick_rate() * datum->camera_impulse.temporary_duration;
			datum->camera_impulse_time_left = (short)datum->camera_impulse.temporary_duration;
			datum->direction.i = cosine(angle);
			datum->direction.j = sine(angle);
			datum->direction.k = 0.0f;

			{
				real random_scale = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1005, datum->camera_impulse.temporary_jitter_lower_bound, datum->camera_impulse.temporary_jitter_upper_bound);
				real random_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1006, 0.0f, 2.0f * _pi);

				cross_product3d(&datum->direction, global_up3d, &datum->jitter);
				normalize3d(&datum->jitter);
				rotate_vector_about_axis(&datum->jitter, &datum->direction, sine(random_angle), cosine(random_angle));
				scale_vector3d(&datum->jitter, random_scale, &datum->jitter);
			}

			SET_FLAG(datum->flags, _camera_impulse_just_started_bit, true);
		}
	}
}

static void player_effect_update_camera_shake(long user_index, player_effect_datum *datum, camera_shake_definition const *camera_shake, real scale)
{
	real shake_scale = scale;

	if (camera_shake->duration > game_ticks_to_seconds((real)datum->camera_shake_time_left)
		|| shake_scale > datum->camera_shake_scale
		|| (shake_scale >= datum->camera_shake_scale && camera_shake->duration > game_ticks_to_seconds((real)datum->camera_shake_time_left)))
	{
		datum->camera_shake = *camera_shake;
		datum->camera_shake_scale = shake_scale;
		datum->camera_shake_time_left = (short)game_seconds_to_ticks_round(datum->camera_shake.duration);
		SET_FLAG(datum->flags, _camera_shake_just_started_bit, true);
	}
}

static real effect_scale_value(short transition, real scale, real dt, real duration)
{
	real value = transition_function_evaluate(transition, 1.0f - dt / duration) * scale;

	return value;
}
