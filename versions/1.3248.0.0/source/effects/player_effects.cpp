#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\player_effects.cpp"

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

player_effect_datum *player_effect_get(long user_index);
void player_effect_update_screen_flash(long user_index, player_effect_datum *datum, screen_flash_definition const *screen_flash, real scale);
void player_effect_update_camera_shake(long user_index, player_effect_datum *datum, camera_shake_definition const *camera_shake, real scale);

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
	match_malloc_assert(THIS_FILE, 161, player_effect_globals);
}

__declspec(noinline) player_effect_datum *player_effect_get(long user_index)
{
	match_assert(THIS_FILE, 146, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 147, player_effect_globals);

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

void player_telefrag_effect_stop(long player_index)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		rumble_player_continuous(user_index, 0.0f, 0.0f);
	}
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
	player_effect_clear_initial_screen_fade();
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

__declspec(noinline) void player_effect_update_screen_flash(long user_index, player_effect_datum *datum, screen_flash_definition const *screen_flash, real scale)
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

void player_effect_update_camera_shake(long user_index, player_effect_datum *datum, camera_shake_definition const *camera_shake, real scale)
{
	real shake_scale = scale;

	if (game_ticks_to_seconds((real)datum->camera_shake_time_left) < camera_shake->duration
		|| shake_scale > datum->camera_shake_scale
		|| (shake_scale >= datum->camera_shake_scale && game_ticks_to_seconds((real)datum->camera_shake_time_left) < camera_shake->duration))
	{
		datum->camera_shake = *camera_shake;
		datum->camera_shake_scale = shake_scale;
		datum->camera_shake_time_left = (short)game_seconds_to_ticks_round(datum->camera_shake.duration);
		SET_FLAG(datum->flags, _camera_shake_just_started_bit, true);
	}
}

void player_effect_dispose(void)
{
}

void player_effect_dispose_from_old_map(void)
{
}
