/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/console.h"
#include "main/main.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

enum
{
	_game_save_priority_none = 0,
	_game_save_priority_safe,
	_game_save_priority_no_timeout,
	_game_save_priority_immediate,

	k_number_of_game_save_priorities
};

enum
{
	k_game_save_safe_interval_count = 3,
	k_game_save_safe_interval_ticks = TICKS_PER_SECOND / 3,
	k_game_save_timeout_ticks = 8 * TICKS_PER_SECOND
};

/* ---------- prototypes */

static void game_save(long save_priority);
static bool game_safe_to_save_internal(bool force_quiet);
static void restore_player_health(void);

/* ---------- globals */

bool debug_game_save;
static long game_save_priority = _game_save_priority_none;
static long game_save_ticks_until_next_check = 0;
static long game_save_start_time = 0;
static short game_save_safe_interval_count = 0;

/* ---------- public code */

bool game_safe_to_save(void)
{
	bool safe = game_safe_to_save_internal(false);
	return safe;
}

bool game_safe_to_speak(void)
{
	if (!dangerous_projectiles_near_player() && !players_any_are_dead())
	{
		return true;
	}

	return false;
}

bool game_all_quiet(void)
{
	if (!dangerous_projectiles_near_player() &&
		!dangerous_items_near_player() &&
		!dangerous_effects_near_player() &&
		!any_unit_is_dangerous() &&
		!ai_enemies_can_see_player())
	{
		return true;
	}

	return false;
}

bool game_saving(void)
{
	return game_save_priority != _game_save_priority_none;
}

void game_save_cancel(void)
{
	if (debug_game_save)
	{
		console_printf("game save cancelled");
	}

	game_save_priority = _game_save_priority_none;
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

void game_save_update(void)
{
	if (game_save_priority > _game_save_priority_none)
	{
		bool save_now = false;

		if (game_save_priority == _game_save_priority_immediate)
		{
			if (game_is_lost())
			{
				if (debug_game_save)
				{
					console_printf("game is lost, cannot save");
				}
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

			game_save_ticks_until_next_check = k_game_save_safe_interval_ticks;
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
		}
		else if (game_save_priority != _game_save_priority_no_timeout)
		{
			if (game_time_get() >= game_save_start_time + k_game_save_timeout_ticks)
			{
				if (debug_game_save)
				{
					console_printf("timeout trying to save");
				}

				game_save_cancel();
			}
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

static bool game_safe_to_save_internal(bool force_quiet)
{
	bool safe = true;

	if (safe && ai_enemies_can_see_player())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: ai_enemies_can_see_player");
		}

		safe = false;
	}

	if (safe && dangerous_projectiles_near_player())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: dangerous_projectiles_near_player");
		}

		safe = false;
	}

	if (safe && dangerous_items_near_player())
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

	if (safe && any_unit_is_dangerous())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: any_unit_is_dangerous");
		}

		safe = false;
	}

	if (safe && players_any_are_in_the_air())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: players_any_are_in_the_air");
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

	if (safe && vehicle_moving_near_any_player())
	{
		if (debug_game_save && !force_quiet)
		{
			console_warning("not safe to save: vehicle_moving_near_any_player");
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
