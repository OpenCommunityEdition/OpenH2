/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "effects/player_effects.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "render/render_screen_flash.h"
#include "saved_games/game_state.h"
#include "sound/game_sound.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\player_effects.cpp"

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

enum
{
	CONTINUOUS_EFFECT_FADE_TICKS = TICKS_PER_SECOND / 2,
	DAMAGE_INDICATOR_FADE_TICKS = TICKS_PER_SECOND / 4,
	DAMAGE_INDICATOR_FADE_AMOUNT = UNSIGNED_CHAR_MAX / DAMAGE_INDICATOR_FADE_TICKS
};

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
};

struct screen_fade_definition
{
	real_rgb_color color;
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
static real effect_scale_factor(real zero_scale_factor, real scale);
static void player_effect_update_screen_flash(long user_index, player_effect_datum *datum, screen_flash_definition const *screen_flash, real scale, real time_scale);
static void player_effect_update_camera_impulse(long user_index, player_effect_datum *datum, camera_impulse_definition const *camera_impulse, real_vector3d const *direction, real scale, real time_scale);
static void player_effect_update_camera_shake(long user_index, player_effect_datum *datum, camera_shake_definition const *camera_shake, real scale, real time_scale);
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

/* ---------- code */

void player_effect_initialize(void)
{
	player_effect_globals = (player_effect_globals_definition *)game_state_malloc("player effects", NULL, sizeof(player_effect_globals_definition));
	match_assert(THIS_FILE, 136, player_effect_globals);
}

void player_effect_dispose(void)
{
}

void player_effect_initialize_for_new_map(void)
{
	csmemset(player_effect_globals, 0, sizeof(player_effect_globals_definition));
	player_effect_globals->screen_fade.ticks = NONE;
	player_effect_globals->reference_time = game_time_get();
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

			for (direction_index = 0; direction_index < NUMBEROF(datum->damage_indicator_ticks); direction_index++)
			{
				if (datum->damage_indicator_ticks[direction_index] > 0)
				{
					datum->damage_indicator_ticks[direction_index] = FLOOR(datum->damage_indicator_ticks[direction_index] - DAMAGE_INDICATOR_FADE_AMOUNT, 0);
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
	match_assert(THIS_FILE, 121, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 122, player_effect_globals);

	return &player_effect_globals->player_effects[user_index];
}

void player_effect_add_continuous_effect(long user_index, long effect_index, real distance)
{
	continuous_damage_effect_definition const *definition = continuous_damage_effect_definition_get(effect_index);

	if (distance < definition->cutoff_radius)
	{
		player_effect_datum *player_effect = player_effect_get(user_index);
		continuous_player_effect_datum *effect = &player_effect->continuous_effect;
		real effect_scale = PIN(1.0f - (distance - definition->falloff_radius) / (definition->falloff_radius - definition->cutoff_radius), 0.0f, 1.0f);
		real wobble = periodic_function_evaluate(definition->camera_shake.periodic_function, (real)game_time_get() / definition->camera_shake.periodic_period);
		real scale = (1.0f - definition->camera_shake.periodic_weight) * effect_scale + effect_scale * wobble * definition->camera_shake.periodic_weight;

		effect->translational_shake += MAX(scale * definition->camera_shake.random_translation_magnitude, 0.0f);
		effect->rotational_shake += MAX(scale * definition->camera_shake.random_rotation_magnitude, 0.0f);
		effect->rumble_frequencies[_rumble_frequency_low] += effect_scale * definition->rumble.frequencies[_rumble_frequency_low];
		effect->rumble_frequencies[_rumble_frequency_high] += effect_scale * definition->rumble.frequencies[_rumble_frequency_high];
		player_effect->continuous_effect_timer = CONTINUOUS_EFFECT_FADE_TICKS;
	}
}

void player_effect_continuous_refresh(long effect_index, real_point3d const *origin)
{
	long user_index;

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long unit_index = USER_GET_UNIT_INDEX(user_index);

		if (unit_index != NONE)
		{
			real_point3d object_origin;

			object_get_origin(unit_index, &object_origin);
			player_effect_add_continuous_effect(user_index, effect_index, distance3d(&object_origin, origin));
		}
	}
}

void scripted_player_effect_set_translation(real x, real y, real z)
{
	set_real_point3d(&player_effect_globals->scripted_effect.max_translation, x, y, z);
}

void scripted_player_effect_set_rotation(real yaw, real pitch, real roll)
{
	player_effect_globals->scripted_effect.max_rotation.yaw = yaw * (_pi / 180.0f);
	player_effect_globals->scripted_effect.max_rotation.pitch = pitch * (_pi / 180.0f);
	player_effect_globals->scripted_effect.max_rotation.roll = roll * (_pi / 180.0f);
}

void scripted_player_effect_set_rumble(real left_frequency, real right_frequency)
{
	rumble_player_set_scripted_values(left_frequency, right_frequency);
}

void scripted_player_effect_start(real max_intensity, real attack)
{
	player_effect_globals->scripted_effect.max_intensity = max_intensity;
	player_effect_globals->scripted_effect.timer = (short)real_to_long_round(attack * TICKS_PER_SECOND);
	player_effect_globals->scripted_effect.total_time = player_effect_globals->scripted_effect.timer;
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit, true);
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit, false);
}

void scripted_player_effect_stop(real decay)
{
	player_effect_globals->scripted_effect.timer = (short)real_to_long_round(decay * TICKS_PER_SECOND);
	player_effect_globals->scripted_effect.total_time = player_effect_globals->scripted_effect.timer;
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit, true);
}

void player_effect_screen_flash(long user_index, screen_flash_definition *screen_flash, real scale)
{
	if (user_index != NONE)
	{
		player_effect_datum *datum = player_effect_get(user_index);

		player_effect_update_screen_flash(user_index, datum, screen_flash, scale, 1.0f);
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

		screen_flash.type = _screen_flash_type_lighten;
		screen_flash.priority = _screen_flash_high_priority;
		screen_flash.duration = 1.0f;
		screen_flash.max_intensity = scale;
		screen_flash.zero_scale_factor = 0.0f;
		screen_flash.screen_flash_color = *global_real_argb_white;

		rumble_player_continuous(user_index, scale, scale);
		player_effect_update_screen_flash(user_index, datum, &screen_flash, scale, 1.0f);
		player_effect_update_camera_shake(user_index, datum, &camera_shake, scale, 1.0f);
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

void player_effect_start(long user_index, damage_data const *damage, real_vector3d const *direction, real scale, real total_damage)
{
	match_assert(THIS_FILE, 428, direction);

	global_random_seed_disallow_use();

	if (user_index != NONE)
	{
		damage_effect_definition *definition = damage_effect_definition_get(damage->definition_index);
		player_effect_datum *datum = player_effect_get(user_index);

		player_effect_update_screen_flash(user_index, datum, &definition->screen_flash, scale, 1.0f);
		player_effect_update_camera_impulse(user_index, datum, &definition->camera_impulse, direction, scale, 1.0f);
		player_effect_update_camera_shake(user_index, datum, &definition->camera_shake, scale, 1.0f);
		rumble_player_impulse(user_index, &definition->rumble, scale, 1.0f);

		if (definition->sound.index != NONE)
		{
			unspatialized_impulse_sound_new(definition->sound.index, 1.0f);
		}

		if (total_damage > 0.0f && damage->owner_object_index != NONE)
		{
			if (TEST_BIT(definition->damage.flags, _damage_draw_indicators_down_bit))
			{
				datum->damage_indicator_ticks[_damage_indicate_bottom] = UNSIGNED_CHAR_MAX;
			}
			else
			{
				long unit_index = USER_GET_UNIT_INDEX(user_index);
				unit_datum const *unit = unit_try_and_get(unit_index);
				object_datum const *source_object = (object_datum const *)object_try_and_get_and_verify_type(damage->owner_object_index, _object_mask_all);

				if (unit && source_object)
				{
					observer_result const *camera = observer_get_camera(user_index);

					if (camera)
					{
						real_point3d position;
						real_point3d source_object_position;
						real_vector3d line_of_sight_direction;
						real_vector3d local_direction;
						real_vector3d right;

						unit_get_head_position(unit_index, &position);
						object_get_origin(damage->owner_object_index, &source_object_position);
						vector_from_points3d(&position, &source_object_position, &line_of_sight_direction);
						cross_product3d(&camera->forward, &camera->up, &right);
						set_real_vector3d(
							&local_direction,
							dot_product3d(&line_of_sight_direction, &right),
							dot_product3d(&line_of_sight_direction, &camera->forward),
							dot_product3d(&line_of_sight_direction, &camera->up));

						if (normalize3d(&local_direction) != 0.0f)
						{
							if (fabs(local_direction.k) > 0.5f)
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

	global_random_seed_allow_use();
}

void player_effect_screen_fade_in(real red, real green, real blue, short ticks)
{
	player_effect_globals->screen_fade.color.red = red;
	player_effect_globals->screen_fade.color.green = green;
	player_effect_globals->screen_fade.color.blue = blue;
	player_effect_globals->screen_fade.ticks = ticks;
	player_effect_globals->screen_fade.fading_out = false;
	player_effect_globals->screen_fade.start_time = game_time_get();
}

void player_effect_screen_fade_out(real red, real green, real blue, short ticks)
{
	player_effect_globals->screen_fade.color.red = red;
	player_effect_globals->screen_fade.color.green = green;
	player_effect_globals->screen_fade.color.blue = blue;
	player_effect_globals->screen_fade.ticks = ticks;
	player_effect_globals->screen_fade.fading_out = true;
	player_effect_globals->screen_fade.start_time = game_time_get();
}

void player_effect_get_screen_flash(long user_index, render_screen_flash *screen_flash)
{
	match_assert(THIS_FILE, 571, screen_flash);

	screen_flash->intensity = 0.0f;

	if (!console_is_active())
	{
		if (player_effect_globals->screen_fade.ticks != NONE)
		{
			screen_flash->type = _render_screen_flash_type_lighten;
			screen_flash->color.rgb = player_effect_globals->screen_fade.color;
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
					screen_flash->intensity = transition_function_evaluate(screen_flash_effect->fade_function, ((real)datum->screen_flash_time_left / screen_flash_effect->duration) * screen_flash_effect->zero_scale_factor);
				}
				else
				{
					screen_flash->intensity = screen_flash_effect->zero_scale_factor;
				}

				match_assert(THIS_FILE, 611, screen_flash->intensity>=0.0f && screen_flash->intensity<=1.0f);
			}
		}
	}

	match_assert_valid_real(THIS_FILE, 616, screen_flash->intensity);
}

void player_effect_get_damage_indicators(long user_index, byte *damage_indicators)
{
	player_effect_datum *datum = player_effect_get(user_index);

	csmemcpy(damage_indicators, datum->damage_indicator_ticks, sizeof(datum->damage_indicator_ticks));
}

void player_effect_clear_damage_indicators(long user_index)
{
	player_effect_datum *datum = player_effect_get(user_index);

	csmemset(datum->damage_indicator_ticks, 0, sizeof(datum->damage_indicator_ticks));
}

void player_effect_get_camera_effect_matrix(long user_index, real_matrix4x3 *matrix)
{
	match_assert(THIS_FILE, 673, matrix);

	if (user_index != NONE)
	{
		if (TEST_BIT(player_effect_globals->global_flags, _scripted_effect_running_bit))
		{
			scripted_player_effect_definition const *scripted_effect = &player_effect_globals->scripted_effect;
			real scale = scripted_effect->max_intensity;

			*matrix = *global_identity4x3;

			if (scripted_effect->timer > 0)
			{
				if (TEST_BIT(player_effect_globals->global_flags, _scripted_effect_ending_bit))
				{
					scale *= (real)scripted_effect->timer / (real)scripted_effect->total_time;
				}
				else
				{
					scale *= 1.0f - (real)scripted_effect->timer / (real)scripted_effect->total_time;
				}
			}

			scale = PIN(scale, 0.0f, 1.0f);
			rumble_player_set_scripted_scale(scale);

			matrix4x3_rotation_from_angles(
				matrix,
				_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 702, -1.0f, 1.0f) * scale * scripted_effect->max_rotation.yaw,
				_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 703, -1.0f, 1.0f) * scale * scripted_effect->max_rotation.pitch,
				_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 704, -1.0f, 1.0f) * scale * scripted_effect->max_rotation.roll);
			set_real_point3d(
				&matrix->position,
				_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 707, -1.0f, 1.0f) * scale * scripted_effect->max_translation.y,
				_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 708, -1.0f, 1.0f) * scale * scripted_effect->max_translation.x,
				_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 709, -1.0f, 1.0f) * scale * scripted_effect->max_translation.z);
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
					: effect_scale_value(impulse->temporary_transition, impulse->temporary_zero_scale_factor, impulse->temporary_duration - (real)datum->camera_impulse_time_left, impulse->temporary_duration);

				{
					real_vector3d axis;

					cross_product3d(global_up3d, &datum->direction, &axis);
					matrix4x3_rotation_from_axis_and_angle(&impulse_matrix, &axis, sine(scale * impulse->temporary_rotation), cosine(scale * impulse->temporary_rotation));
					scale_vector3d(&datum->direction, scale * impulse->temporary_translation, (real_vector3d *)&impulse_matrix.position);
					point_from_line3d(&impulse_matrix.position, &datum->jitter, scale, &impulse_matrix.position);
				}

				*matrix = impulse_matrix;
			}
			else
			{
				*matrix = *global_identity4x3;
			}

			if (datum->camera_shake_time_left > 0 || TEST_BIT(datum->flags, _camera_shake_just_started_bit))
			{
				real_matrix4x3 shake_matrix = *global_identity4x3;
				real effect_scale = TEST_BIT(datum->flags, _camera_shake_just_started_bit)
					? 1.0f
					: effect_scale_value(shake->falloff_transition_function, shake->zero_scale_factor, shake->duration - (real)datum->camera_shake_time_left, shake->duration);
				real wobble = periodic_function_evaluate(shake->periodic_function, (shake->duration - (real)datum->camera_shake_time_left) / shake->periodic_period);
				real scale = (1.0f - shake->periodic_weight) * effect_scale + effect_scale * wobble * shake->periodic_weight;
				real translation_magnitude = MAX(scale * shake->random_translation_magnitude, 0.0f);
				real rotation_magnitude = MAX(scale * shake->random_rotation_magnitude, 0.0f);

				if (datum->continuous_effect_timer > 0)
				{
					continuous_player_effect_datum const *continuous_effect = &datum->continuous_effect;
					real continuous_scale = (real)((real)datum->continuous_effect_timer / CONTINUOUS_EFFECT_FADE_TICKS);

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

		_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 653, &rotation_direction);
		matrix4x3_rotation_from_axis_and_angle(shake_matrix, &rotation_direction, sine_magnitude, cosine_magnitude);
	}

	if (translation_magnitude != 0.0f)
	{
		real_vector3d translation_direction;

		_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 662, &translation_direction);
		scale_vector3d(&translation_direction, translation_magnitude, (real_vector3d *)&shake_matrix->position);
	}
}

static void player_effect_update_screen_flash(long user_index, player_effect_datum *datum, screen_flash_definition const *screen_flash, real scale, real time_scale)
{
	bool do_fade = true;
	real true_time_scale = TICKS_PER_SECOND * time_scale;

	if ((datum->screen_flash.priority > screen_flash->priority && (real)datum->screen_flash_time_left > true_time_scale * screen_flash->duration)
		|| render_screen_flash_type_map[screen_flash->type] == _render_screen_flash_type_none)
	{
		do_fade = false;
	}

	if (do_fade)
	{
		datum->screen_flash = *screen_flash;
		datum->screen_flash.duration = true_time_scale * datum->screen_flash.duration;
		datum->screen_flash_time_left = (short)datum->screen_flash.duration;
		datum->screen_flash.zero_scale_factor = PIN(effect_scale_factor(screen_flash->zero_scale_factor, scale), 0.0f, screen_flash->max_intensity);
		SET_FLAG(datum->flags, _screen_flash_just_started_bit, true);
	}
}

static real effect_scale_factor(real zero_scale_factor, real scale)
{
	return (1.0f - zero_scale_factor) * scale + zero_scale_factor;
}

static void player_effect_update_camera_impulse(long user_index, player_effect_datum *datum, camera_impulse_definition const *camera_impulse, real_vector3d const *direction, real scale, real time_scale)
{
	real true_time_scale = TICKS_PER_SECOND * time_scale;
	real temporary_scale = effect_scale_factor(camera_impulse->temporary_zero_scale_factor, scale);

	if (datum->camera_impulse.temporary_duration > (real)datum->camera_impulse_time_left
		|| temporary_scale > datum->camera_impulse.temporary_zero_scale_factor
		|| (temporary_scale >= datum->camera_impulse.temporary_zero_scale_factor && (real)datum->camera_impulse_time_left < true_time_scale * camera_impulse->temporary_duration))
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

		if (fabs((magnitude_squared3d(&normalized_direction)) - 1.0f) < _real_epsilon && fabs(magnitude_squared3d(&normalized_facing) - 1.0f) < _real_epsilon)
		{
			real angle = signed_angle_between_vectors2d((real_vector2d const *)&normalized_facing, (real_vector2d const *)&normalized_direction);

			datum->camera_impulse = *camera_impulse;
			datum->camera_impulse.temporary_zero_scale_factor = temporary_scale;
			datum->camera_impulse.temporary_duration = true_time_scale * datum->camera_impulse.temporary_duration;
			datum->camera_impulse_time_left = (short)datum->camera_impulse.temporary_duration;
			datum->direction.i = (cosine(angle));
			datum->direction.j = sine(angle);
			datum->direction.k = 0.0f;

			{
				real scale = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 876, datum->camera_impulse.temporary_jitter_lower_bound, datum->camera_impulse.temporary_jitter_upper_bound);
				real jitter_angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 877, 0.0f, 2.0f * _pi);

				cross_product3d(&datum->direction, global_up3d, &datum->jitter);
				normalize3d(&datum->jitter);
				rotate_vector_about_axis(&datum->jitter, &datum->direction, sine(jitter_angle), cosine(jitter_angle));
				scale_vector3d(&datum->jitter, scale, &datum->jitter);
			}

			SET_FLAG(datum->flags, _camera_impulse_just_started_bit, true);
		}
	}

	{
		real permanent_scale = effect_scale_factor(camera_impulse->permanent_zero_scale_factor, scale);
		real_vector3d facing;
		real_vector3d perp;
		real_euler_angles2d permanent_impulse;

		player_control_get_aiming_vector(user_index, &facing);
		cross_product3d(global_up3d, &facing, &perp);
		permanent_impulse.yaw = dot_product3d(&perp, direction) * camera_impulse->permanent_angle * permanent_scale;
		permanent_impulse.pitch = dot_product3d(&facing, direction) * camera_impulse->permanent_angle * permanent_scale;
		player_control_permanent_impulse(user_index, &permanent_impulse);
	}
}

static void player_effect_update_camera_shake(long user_index, player_effect_datum *datum, camera_shake_definition const *camera_shake, real scale, real time_scale)
{
	real true_time_scale = TICKS_PER_SECOND * time_scale;
	real camera_shake_scale = effect_scale_factor(camera_shake->zero_scale_factor, scale);

	if ((real)datum->camera_shake_time_left < true_time_scale * camera_shake->duration
		|| camera_shake_scale > datum->camera_shake.zero_scale_factor
		|| (camera_shake_scale >= datum->camera_shake.zero_scale_factor && (real)datum->camera_shake_time_left < true_time_scale * camera_shake->duration))
	{
		datum->camera_shake = *camera_shake;
		datum->camera_shake.zero_scale_factor = camera_shake_scale;
		datum->camera_shake.duration = true_time_scale * datum->camera_shake.duration;
		datum->camera_shake_time_left = (short)datum->camera_shake.duration;
		datum->camera_shake.periodic_period = true_time_scale * datum->camera_shake.periodic_period;
		SET_FLAG(datum->flags, _camera_shake_just_started_bit, true);
	}
}

static real effect_scale_value(short transition, real scale, real dt, real duration)
{
	real value = transition_function_evaluate(transition, 1.0f - dt / duration) * scale;

	return value;
}
