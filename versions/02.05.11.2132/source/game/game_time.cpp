/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "hs/hs.h"
#include "main/main_game.h"
#include "math/real_math.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_time.cpp"

enum
{
	k_maximum_ticks_ahead_of_client = 128
};

/* ---------- types */

struct game_time_globals_definition
{
	bool initialized;
	long game_connection;
	bool paused;
	long time;
	real speed;
	real leftover_dt;
	short elapsed_ticks;
	short monitor_state;
	short monitor_counter;
	short monitor_latency;
};

struct s_game_time_statistics
{
	bool active;
	bool first_line;
	unsigned long last_milliseconds;
	short frame_count;
	short total_milliseconds_elapsed;
	short minimum_milliseconds_per_frame;
	short maximum_milliseconds_per_frame;
	short total_latency;
	short minimum_latency;
	short maximum_latency;
	short server_updates;
	short minimum_server_updates;
	short maximum_server_updates;
};

/* ---------- prototypes */

static void game_time_statistics_new(void);
static void game_time_statistics_frame(short latency, short server_updates);

/* ---------- globals */

bool debug_pause_game;
bool debug_pause_game_active;

static s_game_time_statistics game_time_statistics;
static game_time_globals_definition *game_time_globals;

/* ---------- code */

bool game_time_initialized(void)
{
	return game_time_globals && game_time_globals->initialized;
}

void game_time_initialize(void)
{
	game_time_globals = (game_time_globals_definition *)game_state_malloc("game time globals", NULL, sizeof(game_time_globals_definition));
	csmemset(game_time_globals, 0, sizeof(game_time_globals_definition));
}

void game_time_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 116, game_time_globals && !game_time_globals->initialized);
	csmemset(game_time_globals, 0, sizeof(game_time_globals_definition));
	game_time_globals->initialized = true;
	update_server_new();
}

void game_time_dispose_from_old_map(void)
{
	if (game_time_globals && game_time_globals->initialized)
	{
		update_server_delete();
		game_time_end();
		game_time_globals->initialized = false;
	}
}

void game_time_dispose(void)
{
}

void game_time_reset(void)
{
	match_assert(THIS_FILE, 148, game_time_globals && game_time_globals->initialized);

	if (game_connection_get() == _game_connection_local)
	{
		long previous_time = game_time_get();

		game_time_end();
		game_time_dispose_from_old_map();
		game_time_initialize_for_new_map();
		hs_reset_time(previous_time);
		game_time_start(_game_connection_local);
	}
}

void game_time_start(long game_connection)
{
	match_assert(THIS_FILE, 179, game_time_globals && game_time_globals->initialized);
	match_assert(THIS_FILE, 180, game_time_globals->game_connection==_game_connection_none);

	match_assert(THIS_FILE, 183, (game_connection > _game_connection_none) && (game_connection < NUMBER_OF_GAME_CONNECTIONS));
	game_time_globals->game_connection = game_connection;

	game_time_set_speed(1.0f);
	game_time_globals->leftover_dt = 0.0f;
	game_time_statistics_new();

	match_assert(THIS_FILE, 192, players_count()>0);

	switch (game_connection)
	{
	case _game_connection_local:
	case _game_connection_network_server:
		update_server_start(0);
		break;
	case _game_connection_network_client:
	case _game_connection_film_playback:
		update_client_start(0);
		break;
	default:
		match_unreachable(THIS_FILE, 208);
		break;
	}
}

void game_time_end(void)
{
	if (game_in_progress())
	{
		game_time_globals->game_connection = _game_connection_none;
	}
}

real game_time_update(real time_delta_sec)
{
	real game_dt = 0.0f;
	long game_ticks_elapsed = 0;
	long game_ticks_desired = 0;
	long game_ticks_available = 0;

	if (debug_pause_game != debug_pause_game_active)
	{
		game_time_set_paused(debug_pause_game);
		debug_pause_game_active = debug_pause_game;
	}

	if (game_in_progress() && !game_time_globals->paused && game_time_get_speed() > 0.0f)
	{
		long maximum_ticks_elapsed = TICKS_PER_SECOND;
		bool match_network_time = false;

		game_dt = game_time_get_speed() * time_delta_sec;

		switch (game_connection_get())
		{
		case _game_connection_local:
		case _game_connection_film_playback:
			break;
		case _game_connection_network_client:
			maximum_ticks_elapsed = update_client_get_maximum_actions();
			match_network_time = true;
			break;
		case _game_connection_network_server:
		{
			network_game_server *server = global_network_game_server_get();

			if (server)
			{
				long oldest_update = network_game_server_get_oldest_client_update_received(server);
				long ticks_ahead = game_time_get() - oldest_update;

				match_vassert(THIS_FILE, 276, ticks_ahead >= 0, "update server believes its clients are in the future!");
				match_vassert(THIS_FILE, 277, ticks_ahead <= k_maximum_ticks_ahead_of_client, "update server is too far ahead of a client for the client to ever catch up!");

				if (game_time_get() > 0)
				{
					long ticks_available = k_maximum_ticks_ahead_of_client - ticks_ahead;

					maximum_ticks_elapsed = MIN(maximum_ticks_elapsed, ticks_available);

					if (maximum_ticks_elapsed <= 0)
					{
						network_game_server_stalled_on_client(server, true);
					}
					else
					{
						network_game_server_stalled_on_client(server, false);
					}
				}
				else
				{
					maximum_ticks_elapsed = 1;
				}
			}
			else
			{
				match_vassert(THIS_FILE, 305, main_game_change_in_progress(), "network server went down but the game connection is still networked");
				maximum_ticks_elapsed = 0;
			}
			break;
		}
		default:
			match_unreachable(THIS_FILE, 313);
			break;
		}

		{
			real dt = time_delta_sec + game_time_globals->leftover_dt;
			real ticks_per_second = game_time_get_speed() * TICKS_PER_SECOND;
			real whole_ticks = floor(dt * ticks_per_second);
			real leftover_dt = dt - whole_ticks / ticks_per_second;

			game_ticks_desired = real_to_long_chop(whole_ticks);
			game_ticks_elapsed = game_ticks_desired;

			if (match_network_time)
			{
				long backoff_time = 1;
				long easein_time = 6;

				if (game_ticks_elapsed > maximum_ticks_elapsed)
				{
					game_ticks_elapsed = FLOOR(maximum_ticks_elapsed - backoff_time, 0);
				}
				else if (game_ticks_elapsed + backoff_time + easein_time < maximum_ticks_elapsed)
				{
					game_ticks_elapsed = FLOOR(maximum_ticks_elapsed - backoff_time, 0);
				}
				else if (game_ticks_elapsed + backoff_time < maximum_ticks_elapsed)
				{
					game_ticks_elapsed += 1;
				}
			}
			else if (game_ticks_elapsed > maximum_ticks_elapsed)
			{
				game_ticks_elapsed = maximum_ticks_elapsed;
				leftover_dt = 0.0f;
				game_dt = whole_ticks / TICKS_PER_SECOND;
			}

			match_assert(THIS_FILE, 365, game_ticks_elapsed<=maximum_ticks_elapsed);

			game_time_globals->leftover_dt = PIN(leftover_dt, 0.0f, 100.0f);
		}

		if (game_ticks_elapsed > 0)
		{
			switch (game_connection_get())
			{
			case _game_connection_local:
				update_client_local_ticks((short)game_ticks_elapsed);
				break;
			case _game_connection_network_server:
				network_game_server_update_ticks(global_network_game_server_get(), (short)game_ticks_elapsed);
				break;
			}

			game_ticks_available = update_client_get_maximum_possible_server_time() - game_time_globals->time;
			game_ticks_elapsed = MIN(game_ticks_elapsed, game_ticks_available);

			for (long tick_index = 0; tick_index < game_ticks_elapsed; tick_index++)
			{
				long subsystem = CEILING(tick_index + 1, _profile_frame_subsystem_game3);

				profile_attribute_enter_private(_profile_system_frame, subsystem);
				game_tick();
				profile_attribute_exit_private(_profile_system_frame, subsystem);

				game_time_globals->time++;
			}
		}
	}

	game_time_statistics_frame((short)game_ticks_available, (short)game_ticks_elapsed);
	game_time_globals->elapsed_ticks = (short)game_ticks_elapsed;

	return game_dt;
}

long game_time_get(void)
{
	match_assert(THIS_FILE, 422, game_time_globals && game_time_globals->initialized);

	return game_time_globals->time;
}

short game_time_get_elapsed(void)
{
	match_assert(THIS_FILE, 431, game_time_globals && game_time_globals->initialized);

	return game_time_globals->elapsed_ticks;
}

bool game_in_progress(void)
{
	bool result = false;

	if (game_time_globals && game_time_globals->initialized)
	{
		result = game_time_globals->game_connection != _game_connection_none;
	}

	return result;
}

bool game_connection_is_networked(long game_connection)
{
	bool result = false;

	switch (game_connection)
	{
	case _game_connection_network_client:
	case _game_connection_network_server:
		result = true;
		break;
	}

	return result;
}

long game_connection_get(void)
{
	long result = _game_connection_none;

	if (game_time_globals && game_time_globals->initialized)
	{
		result = game_time_globals->game_connection;
	}

	return result;
}

bool game_time_get_paused(void)
{
	match_assert(THIS_FILE, 481, game_time_globals);

	return game_time_globals->paused;
}

void game_time_set_paused(bool paused)
{
	match_assert(THIS_FILE, 488, game_time_globals);

	game_time_globals->paused = paused;
}

real game_time_get_speed(void)
{
	match_assert(THIS_FILE, 497, game_time_globals);

	return game_time_globals->speed;
}

void game_time_set_speed(real speed)
{
	match_assert(THIS_FILE, 504, game_time_globals);

	game_time_globals->speed = speed;
}

/* ---------- private code */

static void game_time_statistics_new(void)
{
	game_time_statistics.first_line = true;
	game_time_statistics.active = false;
}

static void game_time_statistics_frame(short latency, short server_updates)
{
	if (!game_time_statistics.active)
	{
		game_time_statistics.frame_count = 0;
		game_time_statistics.total_milliseconds_elapsed = 0;
		game_time_statistics.minimum_milliseconds_per_frame = SHORT_MAX;
		game_time_statistics.maximum_milliseconds_per_frame = SHORT_MIN;
		game_time_statistics.total_latency = 0;
		game_time_statistics.minimum_latency = SHORT_MAX;
		game_time_statistics.maximum_latency = SHORT_MIN;
		game_time_statistics.server_updates = 0;
		game_time_statistics.minimum_server_updates = SHORT_MAX;
		game_time_statistics.maximum_server_updates = SHORT_MIN;
		game_time_statistics.last_milliseconds = system_milliseconds();
		game_time_statistics.active = true;
	}
	else
	{
		unsigned long system_time = system_milliseconds();
		short milliseconds_elapsed = (short)(system_time - game_time_statistics.last_milliseconds);

		game_time_statistics.last_milliseconds = system_time;
		game_time_statistics.frame_count += 1;
		game_time_statistics.total_milliseconds_elapsed += milliseconds_elapsed;

		if (milliseconds_elapsed > game_time_statistics.maximum_milliseconds_per_frame)
		{
			game_time_statistics.maximum_milliseconds_per_frame = milliseconds_elapsed;
		}

		if (milliseconds_elapsed < game_time_statistics.minimum_milliseconds_per_frame)
		{
			game_time_statistics.minimum_milliseconds_per_frame = milliseconds_elapsed;
		}

		game_time_statistics.total_latency += latency;

		if (latency > game_time_statistics.maximum_latency)
		{
			game_time_statistics.maximum_latency = latency;
		}

		if (latency < game_time_statistics.minimum_latency)
		{
			game_time_statistics.minimum_latency = latency;
		}

		game_time_statistics.server_updates += server_updates;

		if (server_updates > game_time_statistics.maximum_server_updates)
		{
			game_time_statistics.maximum_server_updates = server_updates;
		}

		if (server_updates < game_time_statistics.minimum_server_updates)
		{
			game_time_statistics.minimum_server_updates = server_updates;
		}

		if (game_time_statistics.total_milliseconds_elapsed >= 1000 && game_time_statistics.frame_count > 0)
		{
			if (game_time_statistics.minimum_latency)
			{
				short monitor_state = game_time_statistics.minimum_latency >= 0;

				if (monitor_state != game_time_globals->monitor_state)
				{
					game_time_globals->monitor_state = monitor_state;
					game_time_globals->monitor_counter = 0;
					game_time_globals->monitor_latency = monitor_state ? SHORT_MAX : SHORT_MIN;
				}

				switch (game_time_globals->monitor_state)
				{
				case 0:
					if (game_time_statistics.minimum_latency > game_time_globals->monitor_latency)
					{
						game_time_globals->monitor_latency = game_time_statistics.minimum_latency;
					}
					break;
				case 1:
					if (game_time_statistics.minimum_latency < game_time_globals->monitor_latency)
					{
						game_time_globals->monitor_latency = game_time_statistics.minimum_latency;
					}
					break;
				}

				game_time_globals->monitor_counter += 1;

				if (game_time_globals->monitor_counter == 5)
				{
					game_time_globals->monitor_state = NONE;
				}
			}
			else
			{
				game_time_globals->monitor_state = NONE;
			}

			game_time_statistics.active = false;
		}
	}
}
