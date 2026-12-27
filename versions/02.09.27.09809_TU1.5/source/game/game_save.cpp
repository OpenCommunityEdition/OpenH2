/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/console.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\game_save.cpp"

enum
{
	_game_save_priority_none = 0,
	_game_save_priority_safe,
	_game_save_priority_no_timeout,
	_game_save_priority_immediate,
	_game_save_priority_cinematic_skip,

	k_number_of_game_save_priorities
};

enum
{
	k_game_save_safe_interval_count = 3
};

/* ---------- structures */

struct s_game_save_game_state_globals
{
	long time_of_last_game_save;
};

/* ---------- prototypes */

static void game_save(long save_priority);
static bool not_enough_time_since_last_save(void);
static bool game_safe_to_save_internal(bool force_quiet);
static void restore_player_health(void);

/* ---------- globals */

static real const k_safe_to_save_retry_time = 0.33f;
static real const k_safe_to_save_maximum_time = 8.0f;
static real const k_minimum_time_between_saves = 10.0f;

s_game_save_game_state_globals *g_game_save_game_state_globals;
bool debug_game_save;

/* The executable stores the save scheduler globals together in .data, including the zero values. */
#pragma data_seg(push, ".data")
static long game_save_priority = _game_save_priority_none;
static long game_save_ticks_until_next_check = 0;
static long game_save_start_time = 0;
static short game_save_safe_interval_count = 0;
static long game_save_unsafe_object_index = NONE;
#pragma data_seg(pop)

/* ---------- public code */

void game_save_initialize(void)
{
	g_game_save_game_state_globals = (s_game_save_game_state_globals *)game_state_malloc("s_game_save_game_state_globals", NULL, sizeof(s_game_save_game_state_globals));
}

void game_save_dispose(void)
{
}

void game_save_initialize_for_new_map(void)
{
	g_game_save_game_state_globals->time_of_last_game_save = NONE;
	game_save_cancel();
}

void game_save_dispose_from_old_map(void)
{
}

bool game_safe_to_save(void)
{
	bool safe = game_safe_to_save_internal(false);
	return safe;
}

bool game_safe_to_speak(void)
{
	long dangerous_object_index = NONE;

	if (!dangerous_projectiles_near_player(&dangerous_object_index) && !players_any_are_dead())
	{
		return true;
	}

	return false;
}

bool game_all_quiet(void)
{
	long dangerous_object_index = NONE;

	if (!dangerous_projectiles_near_player(&dangerous_object_index) &&
		!dangerous_items_near_player(&dangerous_object_index) &&
		!dangerous_effects_near_player() &&
		!any_unit_is_dangerous(&dangerous_object_index) &&
		!ai_enemies_can_see_player(&dangerous_object_index))
	{
		return true;
	}

	return false;
}

bool game_saving(void)
{
	bool game_save_pending = game_save_priority != _game_save_priority_none;
	bool result = main_save_map_pending() || game_save_pending;
	return result;
}

void game_save_cancel(void)
{
	if (debug_game_save)
	{
		console_printf("game save cancelled");
	}

	game_save_priority = _game_save_priority_none;
}

void game_save_cinematic_skip(void)
{
	if (debug_game_save)
	{
		console_printf("beginning cinematic skip game save");
	}

	game_save(_game_save_priority_cinematic_skip);
}

void game_save_immediate(void)
{
	if (debug_game_save)
	{
		console_printf("beginning immediate game save");
	}

	game_save(_game_save_priority_immediate);
}

void game_save_no_timeout(void)
{
	if (debug_game_save)
	{
		console_printf("beginning no-timeout game save");
	}

	game_save(_game_save_priority_no_timeout);
}

void game_save_safe(void)
{
	if (debug_game_save)
	{
		console_printf("beginning safe game save");
	}

	game_save(_game_save_priority_safe);
}

void game_save_initialize_for_saved_game(long game_state_proc_flags)
{
	if (!TEST_BIT(game_state_proc_flags, _dont_cancel_pending_game_save_bit))
	{
		game_save_cancel();
	}
}

void game_save_update(void)
{
	if (cinematic_in_progress())
	{
		if (game_save_priority == _game_save_priority_cinematic_skip)
		{
			if (game_is_lost())
			{
				if (debug_game_save)
				{
					console_printf("game is lost, cannot save, cancelling");
				}

				game_save_cancel();
			}
			else
			{
				if (debug_game_save)
				{
					console_printf("saving for cinematic skip!");
				}

				game_save_priority = _game_save_priority_none;
				main_save_map();
			}
		}
	}
	else if (game_save_priority > _game_save_priority_none)
	{
		bool save_now = false;

		if (game_save_priority >= _game_save_priority_immediate)
		{
			if (game_is_lost())
			{
				if (debug_game_save)
				{
					console_printf("game is lost, cannot save");
				}

				game_save_cancel();
			}
			else
			{
				if (debug_game_save)
				{
					console_printf("performing immediate save");
				}

				save_now = true;
			}
		}
		else if (game_save_ticks_until_next_check > 0)
		{
			game_save_ticks_until_next_check--;
		}
		else
		{
			if (game_safe_to_save())
			{
				if (debug_game_save)
				{
					console_printf("game currently safe to save");
				}

				game_save_safe_interval_count += 1;
				if (game_save_safe_interval_count >= k_game_save_safe_interval_count)
				{
					save_now = true;
				}
			}
			else
			{
				if (debug_game_save)
				{
					console_printf("game currently unsafe to save");
				}

				game_save_safe_interval_count = 0;
			}

			game_save_ticks_until_next_check = game_seconds_to_ticks_round(k_safe_to_save_retry_time);
		}

		if (save_now)
		{
			if (debug_game_save)
			{
				console_printf("saving!");
			}

			game_save_priority = _game_save_priority_none;
			restore_player_health();
			main_save_map();
			g_game_save_game_state_globals->time_of_last_game_save = game_time_get();
		}
		else if (game_save_priority != _game_save_priority_no_timeout)
		{
			if (game_ticks_to_seconds((real)(game_time_get() - game_save_start_time)) >= k_safe_to_save_maximum_time)
			{
				if (debug_game_save)
				{
					console_printf("timeout trying to save");
				}

				game_save_cancel();
			}
		}

		if (debug_game_save &&
			game_save_unsafe_object_index != 0 &&
			object_try_and_get(game_save_unsafe_object_index))
		{
			real_point3d p0;
			real_point3d p1;

			object_get_origin(game_save_unsafe_object_index, &p0);

			s_observer_result const *camera = observer_get_camera(0);
			if (camera)
			{
				point_from_line3d(&camera->position, &camera->forward, 0.05f, &p1);
			}

			render_debug_line(false, &p0, &p1, global_real_argb_red);
			render_debug_sphere(false, &p0, 0.5f, global_real_argb_red);
			render_debug_string_at_point(&p0,
				tag_get_name(object_get(game_save_unsafe_object_index)->definition_index),
				global_real_argb_white);
		}
	}
}

/* ---------- private code */

static void game_save(long save_priority)
{
	if (save_priority <= game_save_priority)
	{
	}
	else
	{
		game_save_priority = save_priority;
		game_save_ticks_until_next_check = 0;
		game_save_start_time = game_time_get();
		game_save_safe_interval_count = 0;
	}
}

static bool not_enough_time_since_last_save(void)
{
	bool enough_time = g_game_save_game_state_globals->time_of_last_game_save == NONE ||
		game_time_get() > g_game_save_game_state_globals->time_of_last_game_save + game_seconds_to_ticks_round(k_minimum_time_between_saves);

	match_assert(THIS_FILE, 436,
		g_game_save_game_state_globals->time_of_last_game_save==NONE || g_game_save_game_state_globals->time_of_last_game_save<=game_time_get());

	return !enough_time;
}

static bool game_safe_to_save_internal(bool force_quiet)
{
	bool safe = true;

	game_save_unsafe_object_index = NONE;

	if (safe && not_enough_time_since_last_save())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: not_enough_time_since_last_save");
		}

		safe = false;
	}

	if (safe && ai_enemies_can_see_player(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: ai_enemies_can_see_player");
		}

		safe = false;
	}

	if (safe && dangerous_projectiles_near_player(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: dangerous_projectiles_near_player");
		}

		safe = false;
	}

	if (safe && dangerous_items_near_player(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: dangerous_items_near_player");
		}

		safe = false;
	}

	if (safe && dangerous_effects_near_player())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: dangerous_effects_near_player");
		}

		safe = false;
	}

	if (safe && any_unit_is_dangerous(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: any_unit_is_dangerous");
		}

		safe = false;
	}

	if (safe && players_any_are_in_the_air(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: players_any_are_in_the_air");
		}

		safe = false;
	}

	if (safe && players_any_are_near_death(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: players_any_are_near_death");
		}

		safe = false;
	}

	if (safe && players_any_are_dead())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: players_any_are_dead");
		}

		safe = false;
	}

	if (safe && game_is_lost())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: game_is_lost");
		}

		safe = false;
	}

	if (safe && vehicle_moving_near_any_player(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: vehicle_moving_near_any_player");
		}

		safe = false;
	}

	if (safe && vehicle_about_to_detonate_near_any_player(&game_save_unsafe_object_index))
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: vehicle_about_to_detonate_near_any_player");
		}

		safe = false;
	}

	return safe;
}

static void restore_player_health(void)
{
	c_data_iterator<player_datum> player_iterator;
	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_try_and_get(player->unit_index);
			if (unit && unit->object.body_vitality < 1.0f)
			{
				unit->object.body_vitality = 1.0f;
				unit->object.body_stun_ticks = 0;
			}
		}
	}
}
