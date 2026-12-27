/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "input/input_xbox.h"
#include "interface/user_interface.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_screenshot.h"
#include "networking/network_game_globals.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\main_game.cpp"

#define MAIN_MENU_SCENARIO_PATH "scenarios\\ui\\mainmenu\\mainmenu"

enum
{
	k_maximum_cooperative_players = 2
};

/* ---------- types */

struct s_main_game_globals
{
	bool map_loaded;
	char map_name[256];

	bool map_change_pending;
	long map_change_timer;
	long pending_game_connection;
	game_options pending_game_options;

	bool load_core_on_game_launch;
	char core_name[255];

	game_options launch_game_options;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
void main_game_reload_map(void);
void main_game_reload_map_by_name(char const *map_name);
#endif

static bool main_game_start(long game_connection, game_options const *options, unsigned short player_count, network_player *players);
static void main_game_campaign_loaded(game_options const *options);
static void main_menu_launch_internal(long entry_point);
static void main_menu_loaded(void);
static void main_menu_enter(long entry_point);

/* ---------- globals */

static s_main_game_globals main_game_globals;

/* ---------- code */

void main_game_initialize(void)
{
	game_options_new(&main_game_globals.launch_game_options);
}

void main_game_launch_default(void)
{
	if (!main_game_globals.map_change_pending)
	{
#ifdef _XBOX
		FILE *file = fopen("d:\\launch.txt", "r");
#else
		FILE *file = fopen("launch.txt", "r");
#endif

		if (file)
		{
			char buffer[256];

			if (fgets(buffer, sizeof(buffer) - 1, file))
			{
				char *end = strpbrk(buffer, "\r\n\t");
				game_options options;

				if (end)
				{
					*end = '\0';
				}

				game_options_new(&options);
				options.game_mode = _game_mode_campaign;
				csstrnzcpy(options.map_name, buffer, sizeof(options.map_name));
				options.campaign_difficulty = _campaign_difficulty_level_normal;
				options.campaign_player_count = 1;
				options.campaign_allow_persistent_storage = true;
				main_game_change(_game_connection_local, &options);
			}

			fclose(file);
		}
	}

	if (!main_game_globals.map_change_pending)
	{
		if (game_in_editor())
		{
			match_vwarn(THIS_FILE, 121, false, "editor did not specify a level to load!");
		}
		else
		{
			main_menu_launch();
		}
	}
}

void main_game_unload(void)
{
	main_game_change_immediate(_game_connection_none, NULL, NONE, NULL);
}

void main_game_reset_map(void)
{
	long game_connection;
	game_options options;

	if (game_is_networked())
	{
		return;
	}

	game_connection = game_connection_get();
	csmemcpy(&options, game_options_get(), sizeof(options));
	game_dispose_from_old_structure_bsp();
	game_dispose_from_old_map();
	errors_clear();
	input_flush();

	if (!main_game_start(game_connection, &options, NONE, NULL))
	{
		error(_error_immediate, "### ERROR main_game_reset_map couldn't restart the game");
	}
}

void main_game_change(long game_connection, game_options const *options)
{
	match_assert(THIS_FILE, 184, game_connection>=0 && game_connection<NUMBER_OF_GAME_CONNECTIONS);
	match_assert(THIS_FILE, 185, game_options_verify(options));

	main_game_globals.pending_game_connection = game_connection;
	csmemcpy(&main_game_globals.pending_game_options, options, sizeof(main_game_globals.pending_game_options));
	main_game_globals.map_change_pending = true;
}

bool main_game_change_in_progress(void)
{
	return main_game_globals.map_change_pending;
}

void main_game_change_abort(void)
{
	main_game_globals.map_change_pending = false;
}

#ifdef TAG_BUILD
void main_game_reload_map(void)
{
	if (main_game_globals.map_loaded)
	{
		main_game_reload_map_by_name(main_game_globals.map_name);
	}
	else
	{
		error(_error_silent, "main_reload_map: no game is loaded!");
	}
}

void main_game_reload_map_by_name(char const *map_name)
{
	if (game_in_progress() && !game_is_networked())
	{
		game_options options;

		csmemcpy(&options, game_options_get(), sizeof(options));
		csstrnzcpy(options.map_name, map_name, sizeof(options.map_name));
		options.load_level_only = true;
		main_game_change(_game_connection_local, &options);
	}
}
#endif

void main_game_change_update(void)
{
	bool change_map = main_game_change_in_progress();
	bool important_file_io_in_progress = false;

	if (change_map && important_file_io_in_progress)
	{
		change_map = false;
	}

	if (change_map)
	{
		bool success = main_game_change_immediate(main_game_globals.pending_game_connection, &main_game_globals.pending_game_options, NONE, NULL);

		main_game_globals.map_change_pending = false;
		main_game_globals.map_change_timer = 0;

		if (!success)
		{
			error(_error_delayed, "### ERROR main_game_change() failed, cannot load game");
			main_halt_and_display_errors();
		}
	}
}

bool main_game_change_immediate(long game_connection, game_options const *options, unsigned short player_count, network_player *players)
{
	bool success = false;

	main_game_unload_map(options);
	main_events_reset();

	if (options && options->game_mode == _game_mode_ui_shell)
	{
	}
	else if (!game_connection_is_networked(game_connection))
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();
	}

	if (game_connection == _game_connection_none)
	{
		success = true;
	}
	else
	{
		match_assert(THIS_FILE, 313, options!=NULL);

		errors_clear();
		input_flush();

		if (main_game_load_map(game_connection, options) && main_game_start(game_connection, options, player_count, players))
		{
			network_game_client_map_loaded();

			if (options->game_mode == _game_mode_campaign)
			{
				main_game_campaign_loaded(options);
			}
			else if (options->game_mode == _game_mode_ui_shell)
			{
				bool suppress_main_menu = main_startup_sequence();

				main_menu_loaded();

				if (!suppress_main_menu)
				{
					main_menu_enter(options->main_menu_entry_point);
				}
			}

			if (main_game_globals.load_core_on_game_launch)
			{
				main_load_core_name(main_game_globals.core_name);
				main_game_globals.load_core_on_game_launch = false;
			}

			success = true;
		}
	}

	return success;
}

void main_game_goto_next_level(void)
{
	bool game_completed;
	long next_level_number;
	game_options options;

	csmemcpy(&options, game_options_get(), sizeof(options));

	match_assert(THIS_FILE, 408, options.game_mode==_game_mode_campaign);

	next_level_number = campaign_levels_get_next_level(options.map_name, &game_completed);

	if (game_completed)
	{
		error(_error_silent, "congratulations, you won the game!");
		main_roll_credits();
	}
	else if (next_level_number >= 0 && next_level_number < NUMBER_OF_CAMPAIGN_LEVELS)
	{
		if (game_connection_get() == _game_connection_local)
		{
			csstrnzcpy(options.map_name, campaign_level_number_to_path(next_level_number), sizeof(options.map_name));
			options.campaign_allow_persistent_storage = false;
			main_game_change(_game_connection_local, &options);
		}
		else
		{
			main_menu_launch();
		}
	}
	else
	{
		error(_error_silent, "main_goto_next_level: don't know which level follows %s (%d)", options.map_name, next_level_number);
		main_menu_launch();
	}
}

bool main_game_load_map(long game_connection, game_options const *options)
{
	bool done = false;

	match_assert(THIS_FILE, 454, game_options_verify(options));

	if (main_load_map(options->map_name, _level_loading_blocking))
	{
		main_tag_load_begin(options->game_mode, options->map_name);

		if (scenario_load(options->map_name))
		{
			main_game_globals.map_loaded = true;
			csstrnzcpy(main_game_globals.map_name, options->map_name, sizeof(main_game_globals.map_name));
			done = true;
		}

		main_tag_load_end();
	}

	return done;
}

void main_game_unload_map(game_options const *options)
{
	movie_stop();

	if (game_in_progress())
	{
		game_dispose_from_old_structure_bsp();
		game_dispose_from_old_map();
	}

	if (main_game_globals.map_loaded)
	{
#ifdef TAG_BUILD
		if (options && options->load_level_only)
		{
			scenario_unload_level_only();
		}
		else
#endif
		{
			scenario_unload();
		}
		main_game_globals.map_loaded = false;
	}
}

bool main_game_loaded(void)
{
	return main_game_globals.map_loaded;
}

char const *main_game_loaded_map_name(void)
{
	return main_game_loaded() ? main_game_globals.map_name : NULL;
}

void main_game_launch_set_map_name(char const *map_name)
{
	match_assert(THIS_FILE, 535, map_name);

	csstrnzcpy(main_game_globals.launch_game_options.map_name, map_name, sizeof(main_game_globals.launch_game_options.map_name));
}

void main_game_launch_set_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 544, difficulty>=0 && difficulty<NUMBER_OF_CAMPAIGN_DIFFICULTY_LEVELS);

	main_game_globals.launch_game_options.game_mode = _game_mode_campaign;
	main_game_globals.launch_game_options.campaign_difficulty = (short)difficulty;
}

void main_game_launch_set_coop_player_count(long coop_player_count)
{
	if (coop_player_count >= 1 && coop_player_count <= k_maximum_cooperative_players)
	{
		main_game_globals.launch_game_options.game_mode = _game_mode_campaign;
		main_game_globals.launch_game_options.campaign_player_count = (char)coop_player_count;
	}
	else
	{
		error(_error_silent, "main_game_launch_set_coop_player_count: invalid player count %d (must be from 1-%d)", coop_player_count, k_maximum_cooperative_players);
	}
}

void main_game_launch_set_multiplayer_splitscreen_count(long splitscreen_count)
{
	if (splitscreen_count >= 1 && splitscreen_count <= MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		main_game_globals.launch_game_options.game_mode = _game_mode_multiplayer;
		main_game_globals.launch_game_options.multiplayer_player_count = (char)splitscreen_count;
	}
	else
	{
		error(_error_silent, "main_game_launch_set_multiplayer_splitscreen_count: invalid player count %d (must be from 1-%d)", splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	}
}

void main_game_launch_set_multiplayer_variant(char const *variant_name)
{
	game_variant variant;

	match_assert(THIS_FILE, 589, variant_name);

	if (game_engine_get_builtin_variant(variant_name, &variant) || game_variant_get_by_name(variant_name, &variant))
	{
		main_game_globals.launch_game_options.game_mode = _game_mode_multiplayer;
		main_game_globals.launch_game_options.game_variant = variant;
	}
	else
	{
		error(_error_silent, "main_game_launch_set_multiplayer_variant: unknown variant '%s'", variant_name);
	}
}

void main_game_launch_legacy(char const *map_name)
{
	main_game_launch(map_name);
}

void main_game_launch(char const *map_name)
{
	bool valid_game = true;

	main_game_launch_set_map_name(map_name);

	switch (main_game_globals.launch_game_options.game_mode)
	{
	case _game_mode_campaign:
		main_game_globals.launch_game_options.campaign_difficulty =
			PIN(main_game_globals.launch_game_options.campaign_difficulty, 0, NUMBER_OF_CAMPAIGN_DIFFICULTY_LEVELS - 1);
		main_game_globals.launch_game_options.campaign_player_count =
			PIN(main_game_globals.launch_game_options.campaign_player_count, 1, k_maximum_cooperative_players);
		break;
	case _game_mode_multiplayer:
		main_game_globals.launch_game_options.multiplayer_player_count =
			PIN(main_game_globals.launch_game_options.multiplayer_player_count, 1, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
		break;
	default:
		error(_error_silent, "main_game_launch: unknown game mode %d!", main_game_globals.launch_game_options.game_mode);
		valid_game = false;
		break;
	}

	if (valid_game)
	{
		main_game_change(_game_connection_local, &main_game_globals.launch_game_options);
	}
}

void main_game_halt(void)
{
	main_game_launch_set_map_name(MAIN_MENU_SCENARIO_PATH);
	main_game_change(_game_connection_none, &main_game_globals.launch_game_options);
}

void main_menu_launch(void)
{
	main_menu_launch_internal(_main_menu_entry_point_default);
}

void main_menu_launch_pregame(void)
{
	e_main_menu_entry_point entry_point = _main_menu_entry_point_default;

	if (network_game_is_splitscreen_local())
	{
		entry_point = _main_menu_entry_point_splitscreen_pregame;
	}
	else if (global_network_game_server_get())
	{
		entry_point = _main_menu_entry_point_server_pregame;
	}
	else if (global_network_game_client_get())
	{
		entry_point = _main_menu_entry_point_client_pregame;
	}
	else
	{
		error(_error_silent, "main_menu_launch_pregame: not currently in a networked game!");
	}

	main_menu_launch_internal(entry_point);
}

void main_game_load_from_core_name(char const *core_name)
{
	game_options core_options;

	if (game_state_get_game_options_from_core(core_name, &core_options))
	{
		main_game_globals.load_core_on_game_launch = true;
		strncpy(main_game_globals.core_name, core_name, sizeof(main_game_globals.core_name));
		main_game_change(_game_connection_local, &core_options);
	}
	else
	{
		error(_error_silent, "Failed to get game options from core (so I can't load it!)");
	}
}

void main_game_load_from_core(void)
{
	main_game_load_from_core_name("core");
}

/* ---------- private code */

static bool main_game_start(long game_connection, game_options const *options, unsigned short player_count, network_player *players)
{
	bool success = false;

	game_initialize_for_new_map(options);
	game_create_objects();
	game_create_players(player_count, players);

	if (scenario_switch_initial_structure_bsp())
	{
		FILE *file;

		game_time_start(game_connection);
		game_initial_pulse();
		success = true;

#ifdef _XBOX
		file = fopen("d:\\launch.txt", "r");
#else
		file = fopen("launch.txt", "r");
#endif

		if (file)
		{
			char buffer[256];

			if (fgets(buffer, sizeof(buffer) - 1, file) && fgets(buffer, sizeof(buffer) - 1, file))
			{
				char *end = strpbrk(buffer, "\r\n\t");

				if (end)
				{
					*end = '\0';
				}

				hs_wake_by_name(buffer);
			}

			fclose(file);
		}
	}

	return success;
}

static void main_game_campaign_loaded(game_options const *options)
{
	long level_number;

	match_assert(THIS_FILE, 766, options);
	match_assert(THIS_FILE, 767, game_in_progress() && game_is_campaign());

	level_number = campaign_level_name_to_level_number(options->map_name);

	if (options->campaign_player_count == 1 && options->campaign_allow_persistent_storage)
	{
		game_state_try_and_load_from_persistent_storage();
	}

	if (level_number != NONE)
	{
		global_preferences *preferences;
		char i;

		for (i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
		{
			player_profile_save_last_level_played(i, level_number);
		}

		preferences = global_preferences_get();
		csstrnzcpy(preferences->last_campaign_level, options->map_name, sizeof(preferences->last_campaign_level));
		global_preferences_write();
	}
}

static void main_menu_launch_internal(long entry_point)
{
	if (game_in_progress() && game_is_ui_shell())
	{
		game_time_reset();
		main_menu_enter((e_main_menu_entry_point)entry_point);
	}
	else
	{
		game_options options;

		game_options_new(&options);
		options.game_mode = _game_mode_ui_shell;
		csstrnzcpy(options.map_name, MAIN_MENU_SCENARIO_PATH, sizeof(options.map_name));
		options.main_menu_entry_point = (e_main_menu_entry_point)entry_point;
		main_game_change(_game_connection_local, &options);
	}
}

static void main_menu_loaded(void)
{
}

static void main_menu_enter(long entry_point)
{
	user_interface_enter_game_shell(entry_point);
}
