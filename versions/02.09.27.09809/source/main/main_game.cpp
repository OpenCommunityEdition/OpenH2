/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/main_game.h"
#include "bink/bink_playback.h"
#include "cache/animation_cache.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "data_mining/data_mining.h"
#include "editor/editor_stubs.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine_list.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "input/input_xbox.h"
#include "interface/damaged_media.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_storage.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_screenshot.h"
#include "math/random_math.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/tools/network_webstats.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "sound/sound_dsound_xbox.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\main\\main_game.cpp"

enum
{
	k_maximum_cooperative_players = 2
};

enum e_game_loaded_status
{
	_game_loaded_status_none = 0,
	_game_loaded_status_map_loading,
	_game_loaded_status_map_loaded,
	_game_loaded_status_map_unloading,
	_game_loaded_status_map_reloading,
	_game_loaded_status_pregame
};

/* ---------- types */

struct s_main_game_globals
{
	e_map_memory_configuration map_memory_configuration;
	e_game_loaded_status game_loaded_status;
	char game_loaded_scenario_path[260];

	bool map_reset_in_progress;
	bool map_change_pending;
	bool map_change_pending_unload;
	unsigned long map_change_initiate_time;
	long map_change_timer;
	game_options pending_game_options;

	bool load_core_on_game_launch;
	char core_name[255];

	long launch_player_count;
	game_options launch_game_options;
};

struct s_map_memory_configuration_procs
{
	void (*dispose)(void);
	void (*initialize)(e_map_memory_configuration configuration);
};

/* ---------- prototypes */

static void main_game_internal_map_load_begin(bool reload_map);
static void main_game_internal_map_load_complete(bool reload_map, char const *scenario_path);
static void main_game_internal_map_load_abort(bool reload_map);
static void main_game_internal_map_unload_begin(void);
static void main_game_internal_map_unload_complete(void);
static void main_game_internal_pregame_load(void);
static void main_game_internal_pregame_unload(void);
static void main_game_configure_map_memory(game_options const *options);
static e_map_memory_configuration compute_desired_map_memory_configuration(game_options const *options);
static bool main_game_start(game_options const *options);
static void main_game_campaign_loaded(game_options const *options);
static bool main_game_load_blocking(char const *scenario_path);
static void main_menu_build_game_options(e_main_menu_entry_point entry_point, game_options *options);
static void main_menu_launch_internal(e_main_menu_entry_point entry_point);
static void main_menu_enter(e_main_menu_entry_point entry_point);
#ifdef TAG_BUILD
void scenario_unload_level_only(void);
#endif

/* ---------- globals */

static s_map_memory_configuration_procs const map_memory_configuration_procs[] =
{
	{ network_memory_shared_dispose, network_memory_shared_initialize },
	{ user_interface_memory_dispose, user_interface_memory_initialize },
	{ saved_game_files_memory_dispose, saved_game_files_memory_initialize },
	{ voice_memory_dispose, voice_memory_initialize },
	{ network_webstats_memory_dispose, network_webstats_memory_initialize },
	{ platform_sound_codec_dispose, platform_sound_codec_initialize },
	{ animation_cache_memory_dispose, animation_cache_memory_initialize },
	{ geometry_cache_memory_dispose, geometry_cache_memory_initialize }
};

#ifdef _XBOX
static memory_status scenario_load_memory_status = { 0xFFFFFFFF, 0 };
#endif

static s_main_game_globals main_game_globals;

bool debug_load_panic_to_main_menu;

#ifdef TAG_BUILD

/* ---------- inline code */

/* Windows has no physical memory map */

inline void physical_memory_stage_push(memory_stage stage)
{
}

inline void physical_memory_stage_pop(memory_stage stage)
{
}

#endif

/* ---------- code */

void main_game_initialize(void)
{
	game_options_new(&main_game_globals.launch_game_options);
}

void main_game_launch_default(void)
{
	if (!main_game_loaded_map() && !main_game_loaded_pregame())
	{
		game_options options;

		if (game_options_get_launch_settings(&options, main_game_globals.map_change_pending))
		{
			main_game_change(&options);
		}

		if (!main_game_globals.map_change_pending)
		{
			if (game_in_editor())
			{
				match_vwarn(THIS_FILE, 176, false, "editor did not specify a level to load!");
			}
			else
			{
				main_menu_launch();
			}
		}
	}
}

void main_game_reset_map(void)
{
	game_options options;
	bool success;

	main_game_globals.map_reset_in_progress = true;

	simulation_stop();
	director_notify_map_reset();
	players_detach_from_map();

	if (data_mine_tracking_event(_event_sp_game_map_reset))
	{
		data_mine_insert_sp_map_reset();
	}

	csmemcpy(&options, game_options_get(), sizeof(options));

	if (game_in_editor())
	{
		options.initial_bsp_index = global_structure_bsp_index_get();
	}

	if (options.initial_bsp_index == global_structure_bsp_index_get())
	{
		game_dispose_from_old_structure_bsp();
	}
	else
	{
		scenario_switch_structure_bsp(NONE);
	}

	game_dispose_from_old_map();
	errors_clear();
	input_flush();

	success = main_game_start(&options);

	main_game_globals.map_reset_in_progress = false;

	if (!success)
	{
		error(_error_log, "### ERROR main_game_reset_map couldn't restart the game!");
		main_game_load_panic();
	}
}

#ifdef TAG_BUILD
void main_game_reload_map(short structure_bsp_index)
{
	director_notify_map_reset();

	if (main_game_loaded_map())
	{
		main_game_reload_map_by_name(main_game_loaded_map_name(), structure_bsp_index);
	}
	else
	{
		error(_error_silent, "main_reload_map: no game is loaded!");
	}
}

void main_game_reload_map_by_name(char const *map_name, short structure_bsp_index)
{
	if (game_in_progress())
	{
		game_options options;

		csmemcpy(&options, game_options_get(), sizeof(options));
		csstrnzcpy(options.scenario_path, map_name, sizeof(options.scenario_path));

		if (structure_bsp_index != NONE)
		{
			options.initial_bsp_index = structure_bsp_index;
		}

		options.game_simulation = _game_simulation_local;
		csstrnzcpy(main_game_globals.game_loaded_scenario_path, map_name, sizeof(main_game_globals.game_loaded_scenario_path));
		options.load_level_only = true;
		options.random_seed = generate_random_seed();

		main_game_change(&options);
	}
}
#endif

bool main_game_reset_in_progress(void)
{
	return main_game_globals.map_reset_in_progress;
}

void main_game_change(game_options const *options)
{
	if (options)
	{
		match_assert(THIS_FILE, 271, game_options_verify(options));
		csmemcpy(&main_game_globals.pending_game_options, options, sizeof(main_game_globals.pending_game_options));
	}

	main_game_globals.map_change_pending_unload = options == NULL;
	main_game_globals.map_change_pending = true;
	main_game_globals.map_change_initiate_time = system_milliseconds();

	if (network_life_cycle_game_is_in_progress())
	{
		bool end_life_cycle = true;

		if (options)
		{
			if (options->game_network_type != _game_network_type_none)
			{
				end_life_cycle = false;
			}
			else if (options->game_mode == _game_mode_ui_shell &&
				options->main_menu_entry_point >= _main_menu_entry_point_unused_postgame2 &&
				options->main_menu_entry_point <= _main_menu_entry_point_postgame)
			{
				end_life_cycle = false;
			}
		}

		if (end_life_cycle)
		{
			network_life_cycle_end();
		}
	}
}

bool main_game_change_in_progress(void)
{
	return main_game_globals.map_change_pending;
}

void main_game_change_abort(void)
{
	main_game_globals.map_change_pending = false;
}

void main_game_change_update(void)
{
	bool change_map = main_game_globals.map_change_pending;
	bool unload_map = main_game_globals.map_change_pending_unload;
	bool important_file_io_in_progress = user_interface_storage_io_in_progress();

	if (change_map && !unload_map && important_file_io_in_progress)
	{
		change_map = false;
	}

	if (user_interface_active_map_switch_preventing_dialog())
	{
		change_map = false;
	}

	if (change_map)
	{
		if (unload_map)
		{
			if (main_game_loaded_pregame())
			{
				/* nothing to unload */
			}
			else
			{
				main_game_change_immediate(NULL);
			}
		}
		else
		{
			main_game_change_immediate(&main_game_globals.pending_game_options);
		}

		main_game_globals.map_change_pending = false;
		main_game_globals.map_change_pending_unload = false;
		main_game_globals.map_change_timer = 0;
	}
}

bool main_game_change_immediate(game_options const *options)
{
	bool success = false;

	main_game_unload(options);
	main_events_reset();
	main_game_configure_map_memory(options);
	main_status("map", NULL);

	if (options == NULL)
	{
		main_game_internal_pregame_load();
		success = true;
	}
	else
	{
		errors_clear();
		input_flush();
		main_status("map", "loading %s", options->scenario_path);

		match_assert(THIS_FILE, 455, game_options_verify(options));

		if (main_game_load_map(options) && main_game_start(options))
		{
			main_status("map", "loaded %s", options->scenario_path);

			NETWORK_EVENT(_network_event_level_message, ("lifecycle: MAP-LOADED %s", options->scenario_path));

			if (data_mine_tracking_event(_event_map_loaded))
			{
				data_mine_insert_map_loaded_event(options->scenario_path);
			}

			if (options->game_mode == _game_mode_campaign)
			{
				if (data_mine_tracking_event(_event_sp_game_start))
				{
					data_mine_insert_single_player_game_options(_event_sp_game_start);
				}

				main_game_campaign_loaded(options);
			}
			else if (options->game_mode == _game_mode_ui_shell)
			{
				bool suppress_main_menu;

				data_mine_upload_to_debug_server();

				suppress_main_menu = main_startup_sequence();
				if (!suppress_main_menu)
				{
					main_menu_enter(options->main_menu_entry_point);
				}
			}
			else if (options->game_mode == _game_mode_multiplayer)
			{
				char variant_name[32];

				wchar_string_to_ascii_string(options->game_variant.name, variant_name, NUMBEROF(variant_name));

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MULTIPLAYER-GAME %s", game_engine_type_get_string(options->game_variant.game_engine_index)));

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MULTIPLAYER-VARIANT %s", variant_name));
			}

			if (main_game_globals.load_core_on_game_launch)
			{
				main_load_core_name(main_game_globals.core_name);
				main_game_globals.load_core_on_game_launch = false;
			}

			success = true;
		}
		else
		{
			main_status("map", "load-failed %s", options->scenario_path);
			error(_error_log, "### ERROR main_game_change_immediate() failed for '%s', cannot load game", options->scenario_path);
			main_game_load_panic();
		}
	}

	match_assert(THIS_FILE, 526, main_game_loaded_map() || main_game_loaded_pregame());

	return success;
}

void main_game_goto_next_level(void)
{
	e_map_id next_campaign_map_id = _map_id_none;
	char const *next_campaign_scenario_path = NULL;
	game_options options;

	if (data_mine_tracking_event(_event_sp_game_level_completed))
	{
		data_mine_insert_sp_level_completed();
	}

	csmemcpy(&options, game_options_get(), sizeof(options));

	match_assert(THIS_FILE, 607, options.game_mode==_game_mode_campaign);

	if (online_connection_established())
	{
		network_webstats_submit_campaign_level_complete_results(&options);
	}

	if (options.campaign_id != _campaign_id_none)
	{
		next_campaign_map_id = levels_get_campaign_next_map_id(options.campaign_id, options.map_id);

		if (next_campaign_map_id != _map_id_none)
		{
			s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(options.campaign_id, next_campaign_map_id);

			if (level_data)
			{
				next_campaign_scenario_path = level_data->scenario_file;
			}
			else
			{
				error(_error_silent, "### ERROR main_game_goto_next_level: unable to retrieve level data for next level (campaign 0x%08X map 0x%08X next-map 0x%08X)",
					options.campaign_id, options.map_id, next_campaign_map_id);
			}
		}
	}

	if (next_campaign_map_id != _map_id_none && next_campaign_scenario_path)
	{
		options.map_id = next_campaign_map_id;
		csstrnzcpy(options.scenario_path, next_campaign_scenario_path, sizeof(options.scenario_path));
		options.campaign_allow_persistent_storage = false;
		options.random_seed = generate_random_seed();
		players_build_persistent_player_options(&options);
		players_store_persistent_campaign_data_on_game_won(&options);

		if (network_squad_session_set_coop_game_options(options.campaign_id, next_campaign_map_id, next_campaign_scenario_path))
		{
			/* the session changes the map */
		}
		else
		{
			main_game_change(&options);
		}
	}
	else
	{
		console_printf("congratulations, you won the game!");
		main_menu_launch_end_game();
	}
}

bool main_game_load_map(game_options const *options)
{
	bool success = false;
	bool reload_map = false;
	bool map_loaded = false;

	match_assert(THIS_FILE, 684, game_options_verify(options));
#ifdef TAG_BUILD
	if (main_game_globals.game_loaded_status == _game_loaded_status_map_reloading)
	{
		match_assert(THIS_FILE, 690, options->load_level_only);
		match_assert(THIS_FILE, 691, strncmp(options->scenario_path, main_game_globals.game_loaded_scenario_path, NUMBEROF(main_game_globals.game_loaded_scenario_path))==0);
		match_assert(THIS_FILE, 692, main_load_map_status(options->scenario_path)==_map_load_status_loaded);

		reload_map = true;
		map_loaded = true;
	}
	else
#endif
	{
		match_assert(THIS_FILE, 700, main_game_globals.game_loaded_status==_game_loaded_status_none);

		switch (main_load_map_status(options->scenario_path))
		{
		case _map_load_status_none:
		case _map_load_status_loading:
			map_loaded = main_game_load_blocking(options->scenario_path);
			break;
		case _map_load_status_loaded:
			map_loaded = true;
			break;
		case _map_load_status_failed_to_load:
			break;
		default:
			match_unreachable(THIS_FILE, 721);
			break;
		}
	}

	if (map_loaded)
	{
		main_tag_load_begin(options->game_mode, NONE, options->scenario_path);
		main_game_internal_map_load_begin(reload_map);

		if (scenario_load(options->scenario_path))
		{
			main_game_internal_map_load_complete(reload_map, options->scenario_path);
			success = true;
		}
		else
		{
			main_game_internal_map_load_abort(reload_map);
		}

		main_tag_load_end();
	}
	else
	{
		damaged_media_halt_and_display_error();
	}

	match_assert(THIS_FILE, 751, main_game_globals.game_loaded_status==(success ? _game_loaded_status_map_loaded : _game_loaded_status_none));

	return success;
}

void main_game_unload(game_options const *options)
{
#ifdef TAG_BUILD
	bool reload_map = false;

#endif
	movie_stop();

	if (game_in_progress())
	{
		if (data_mine_tracking_event(_event_sp_game_finish))
		{
			data_mine_insert_single_player_game_options(_event_sp_game_finish);
		}

		simulation_stop();
		scenario_switch_structure_bsp(NONE);
		game_dispose_from_old_map();
	}

#ifdef TAG_BUILD
	if (options && options->load_level_only)
	{
		reload_map = strncmp(options->scenario_path, main_game_globals.game_loaded_scenario_path, NUMBEROF(main_game_globals.game_loaded_scenario_path)) == 0;
	}

#endif
	switch (main_game_globals.game_loaded_status)
	{
	case _game_loaded_status_none:
		break;
	case _game_loaded_status_map_loaded:
	case _game_loaded_status_map_reloading:
#ifdef TAG_BUILD
		if (reload_map)
		{
			if (main_game_globals.game_loaded_status == _game_loaded_status_map_loaded)
			{
				scenario_unload_level_only();
				main_game_globals.game_loaded_status = _game_loaded_status_map_reloading;
			}
		}
		else
#endif
		{
			main_game_internal_map_unload_begin();
			scenario_unload();
			main_game_internal_map_unload_complete();
		}
		break;
	case _game_loaded_status_pregame:
		main_game_internal_pregame_unload();
		break;
	default:
		match_unreachable(THIS_FILE, 830);
		break;
	}

#ifdef TAG_BUILD
	if (reload_map && main_game_globals.game_loaded_status == _game_loaded_status_map_reloading)
	{
		/* the tags stay loaded */
	}
	else
#endif
	{
		match_assert(THIS_FILE, 843, main_game_globals.game_loaded_status==_game_loaded_status_none);
	}
}

bool main_game_loaded_pregame(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_pregame;
}

bool main_game_loaded_map(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_map_loaded;
}

char const *main_game_loaded_map_name(void)
{
	match_assert(THIS_FILE, 864, main_game_loaded_map());

	return main_game_globals.game_loaded_scenario_path;
}

static void main_game_internal_map_load_begin(bool reload_map)
{
	match_assert(THIS_FILE, 872, main_game_globals.game_loaded_status==(reload_map ? _game_loaded_status_map_reloading : _game_loaded_status_none));

	if (reload_map)
	{
		/* the caches are still open */
	}
	else
	{
#ifdef _XBOX
		check_memory_status(&scenario_load_memory_status, "scenario_load");
#endif
		physical_memory_stage_push(_memory_stage_level_initialize);
		dynamic_cache_file_open();
	}

	main_game_globals.game_loaded_status = _game_loaded_status_map_loading;
}

static void main_game_internal_map_load_complete(bool reload_map, char const *scenario_path)
{
	match_assert(THIS_FILE, 898, main_game_globals.game_loaded_status==_game_loaded_status_map_loading);

	if (reload_map)
	{
		/* the caches are still open */
	}
	else
	{
#if defined(DEBUG) && defined(_XBOX)
		long free_physical_memory;
		s_system_memory_information information;
#endif

		animation_cache_open();
		scenario_get_game_globals()->language_packs[get_current_language()].load_data();
		geometry_cache_open();
		texture_cache_open();
		sound_cache_open();

#if defined(DEBUG) && defined(_XBOX)
		free_physical_memory = physical_memory_get_remaining();
		system_memory_information_get(&information);
		error(_error_delayed, "system memory info: free phys= %d, free virt= %d, total= %d, tracked heap= %d, tracked nonheap= %d",
			free_physical_memory, information.free, information.total, information.tracked_heap_size, information.tracked_nonheap_size);
#endif
	}

	main_game_globals.game_loaded_status = _game_loaded_status_map_loaded;
	csstrnzcpy(main_game_globals.game_loaded_scenario_path, scenario_path, sizeof(main_game_globals.game_loaded_scenario_path));
}

static void main_game_internal_map_load_abort(bool reload_map)
{
	match_assert(THIS_FILE, 942, main_game_globals.game_loaded_status==_game_loaded_status_map_loading || (reload_map && main_game_globals.game_loaded_status==_game_loaded_status_map_reloading));

	if (reload_map)
	{
		sound_cache_close();
		texture_cache_close();
		geometry_cache_close();
		scenario_get_game_globals()->language_packs[get_current_language()].unload_data();
		animation_cache_close();
		scenario_unload();
	}

	dynamic_cache_file_close();
	physical_memory_stage_pop(_memory_stage_level_initialize);
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

static void main_game_internal_map_unload_begin(void)
{
	match_assert(THIS_FILE, 972, main_game_globals.game_loaded_status==_game_loaded_status_map_loaded);
	match_assert(THIS_FILE, 974, !bink_playback_active());

	sound_cache_close();
	texture_cache_close();
	geometry_cache_close();
	scenario_get_game_globals()->language_packs[get_current_language()].unload_data();
	animation_cache_close();

	main_game_globals.game_loaded_status = _game_loaded_status_map_unloading;
	csstrnzcpy(main_game_globals.game_loaded_scenario_path, "", sizeof(main_game_globals.game_loaded_scenario_path));
}

static void main_game_internal_map_unload_complete(void)
{
	match_assert(THIS_FILE, 994, main_game_globals.game_loaded_status==_game_loaded_status_map_unloading);

	dynamic_cache_file_close();
	physical_memory_stage_pop(_memory_stage_level_initialize);
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

static void main_game_internal_pregame_load(void)
{
	match_assert(THIS_FILE, 1009, main_game_globals.game_loaded_status==_game_loaded_status_none);

	physical_memory_stage_push(_memory_stage_level_initialize);
	texture_cache_open_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_pregame;
}

static void main_game_internal_pregame_unload(void)
{
	match_assert(THIS_FILE, 1026, main_game_globals.game_loaded_status==_game_loaded_status_pregame);

	texture_cache_close_pregame();
	physical_memory_stage_pop(_memory_stage_level_initialize);
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

bool map_memory_configuration_is_campaign(e_map_memory_configuration configuration)
{
	bool campaign = false;

	switch (configuration)
	{
	case _map_memory_configuration_online_campaign:
	case _map_memory_configuration_online_coop_campaign:
	case _map_memory_configuration_campaign:
	case _map_memory_configuration_coop_campaign:
		campaign = true;
		break;
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
		campaign = false;
		break;
	default:
		match_unreachable(THIS_FILE, 1059);
		break;
	}

	return campaign;
}

bool map_memory_configuration_is_coop_campaign(e_map_memory_configuration configuration)
{
	bool coop_campaign = false;

	switch (configuration)
	{
	case _map_memory_configuration_online_coop_campaign:
	case _map_memory_configuration_coop_campaign:
		coop_campaign = true;
		break;
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
	case _map_memory_configuration_online_campaign:
	case _map_memory_configuration_campaign:
		coop_campaign = false;
		break;
	default:
		match_unreachable(THIS_FILE, 1085);
		break;
	}

	return coop_campaign;
}

bool map_memory_configuration_is_online_campaign(e_map_memory_configuration configuration)
{
	bool online_campaign = false;

	switch (configuration)
	{
	case _map_memory_configuration_online_campaign:
	case _map_memory_configuration_online_coop_campaign:
		online_campaign = true;
		break;
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
	case _map_memory_configuration_campaign:
	case _map_memory_configuration_coop_campaign:
		online_campaign = false;
		break;
	default:
		match_unreachable(THIS_FILE, 1111);
		break;
	}

	return online_campaign;
}

static void main_game_configure_map_memory(game_options const *options)
{
	e_map_memory_configuration desired_memory_configuration = compute_desired_map_memory_configuration(options);

#ifdef _XBOX
	match_assert(THIS_FILE, 1191, desired_memory_configuration>_map_memory_configuration_none && desired_memory_configuration<k_map_memory_configuration_count);
#endif

#ifdef TAG_BUILD
	if (main_game_globals.game_loaded_status == _game_loaded_status_map_reloading)
	{
		match_assert(THIS_FILE, 1197, options->load_level_only);
		match_assert(THIS_FILE, 1198, desired_memory_configuration==main_game_globals.map_memory_configuration);

		return;
	}

#endif

	if (main_game_globals.map_memory_configuration != desired_memory_configuration)
	{
		if (main_game_globals.map_memory_configuration > _map_memory_configuration_none)
		{
			for (long index = 0; index < NUMBEROF(map_memory_configuration_procs); index++)
			{
				if (map_memory_configuration_procs[index].dispose)
				{
					map_memory_configuration_procs[index].dispose();
				}
			}

			physical_memory_stage_pop(_memory_stage_map_configuration);
			main_game_globals.map_memory_configuration = _map_memory_configuration_none;
		}

		physical_memory_stage_push(_memory_stage_map_configuration);
		main_game_globals.map_memory_configuration = desired_memory_configuration;

		for (long index = 0; index < NUMBEROF(map_memory_configuration_procs); index++)
		{
			if (map_memory_configuration_procs[index].initialize)
			{
				map_memory_configuration_procs[index].initialize(desired_memory_configuration);
			}
		}
	}
}

static e_map_memory_configuration compute_desired_map_memory_configuration(game_options const *options)
{
	e_map_memory_configuration desired_memory_configuration = _map_memory_configuration_multiplayer;

	if (options && options->game_mode == _game_mode_campaign)
	{
		switch (options->game_simulation)
		{
		case _game_simulation_distributed_client:
		case _game_simulation_distributed_server:
			break;
		default:
			if (online_connection_established())
			{
				desired_memory_configuration = options->campaign_is_cooperative ? _map_memory_configuration_online_coop_campaign : _map_memory_configuration_online_campaign;
			}
			else
			{
				desired_memory_configuration = options->campaign_is_cooperative ? _map_memory_configuration_coop_campaign : _map_memory_configuration_campaign;
			}
			break;
		}
	}

	return desired_memory_configuration;
}

void main_game_load_panic(void)
{
	bool recovered = false;

	main_game_unload(NULL);

	match_assert(THIS_FILE, 1252, !main_game_loaded_map() && !main_game_loaded_pregame());

	if (debug_load_panic_to_main_menu)
	{
		static bool recursion_lock = false;

		if (recursion_lock)
		{
			error(_error_log, "### ERROR main_game_load_panic: recursion lock triggered (we must have failed to load the main menu from a panic state)");
		}
		else
		{
			game_options options;

			recursion_lock = true;
			main_menu_build_game_options(_main_menu_entry_point_default, &options);
			main_game_change_immediate(&options);

			match_assert(THIS_FILE, 1281, main_game_loaded_map() || main_game_loaded_pregame());

			recursion_lock = false;
			recovered = true;
		}
	}

	if (!recovered)
	{
		error(_error_log, "### ERROR main game load failed, unable to recover, aborting to pregame");
		main_game_internal_pregame_load();
		main_halt_and_display_errors();
	}

	match_assert(THIS_FILE, 1297, main_game_loaded_map() || main_game_loaded_pregame());
}

void main_game_launch_set_map_name(char const *map_name)
{
	match_assert(THIS_FILE, 1308, map_name);

	csstrnzcpy(main_game_globals.launch_game_options.scenario_path, map_name, sizeof(main_game_globals.launch_game_options.scenario_path));
}

void main_game_launch_set_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 1317, difficulty>=0 && difficulty<k_campaign_difficulty_levels_count);

	main_game_globals.launch_game_options.game_mode = _game_mode_campaign;
	main_game_globals.launch_game_options.campaign_difficulty = (short)difficulty;
}

void main_game_launch_set_coop_player_count(long coop_player_count)
{
	if (coop_player_count >= 1 && coop_player_count <= k_maximum_cooperative_players)
	{
		main_game_globals.launch_game_options.game_mode = _game_mode_campaign;
		main_game_globals.launch_game_options.campaign_is_cooperative = coop_player_count > 1;
		main_game_globals.launch_player_count = coop_player_count;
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
		main_game_globals.launch_player_count = splitscreen_count;

		if (main_game_globals.launch_game_options.game_variant.game_engine_index == _game_engine_type_none)
		{
			build_default_game_variant(&main_game_globals.launch_game_options.game_variant, _game_variant_type_slayer);
			main_game_globals.launch_game_options.game_variant.round_time_limit = 0;
		}
	}
	else
	{
		error(_error_silent, "main_game_launch_set_multiplayer_splitscreen_count: invalid player count %d (must be from 1-%d)", splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	}
}

void main_game_launch_set_multiplayer_variant(char const *variant_name)
{
	struct
	{
		char const *name;
		e_game_variant_type type;
	} variant_pairs[] =
	{
		{ "slayer", _game_variant_type_slayer },
		{ "oddball", _game_variant_type_oddball },
		{ "juggernaut", _game_variant_type_juggernaut },
		{ "king", _game_variant_type_king },
		{ "ctf", _game_variant_type_ctf },
		{ "invasion", _game_variant_type_assault },
		{ "territories", _game_variant_type_territories }
	};
	long variant_count = NUMBEROF(variant_pairs);
	long variant_index;

	for (variant_index = 0; variant_index < variant_count; variant_index++)
	{
		if (strcmp(variant_name, variant_pairs[variant_index].name) == 0)
		{
			break;
		}
	}

	if (variant_index == variant_count)
	{
		error(_error_silent, "invalid variant name [%s] provided, defaulting to slayer", variant_name);
		build_default_game_variant(&main_game_globals.launch_game_options.game_variant, _game_variant_type_slayer);
	}
	else
	{
		build_default_game_variant(&main_game_globals.launch_game_options.game_variant, variant_pairs[variant_index].type);
	}

	main_game_globals.launch_game_options.game_variant.round_time_limit = 0;
}

void main_game_launch_set_initial_structure_bsp_index(long structure_bsp_index)
{
	main_game_globals.launch_game_options.initial_bsp_index = (short)structure_bsp_index;
}

void main_game_launch_set_tick_rate(long tick_rate)
{
	main_game_globals.launch_game_options.game_tick_rate = (short)tick_rate;
}

void main_game_launch_legacy(char const *map_name)
{
	damaged_media_clear_error();
	main_game_launch(map_name);
}

void main_game_launch(char const *map_name)
{
	bool valid_game = true;

	cache_file_map_clear_all_failures();
	main_game_launch_set_map_name(map_name);

	switch (main_game_globals.launch_game_options.game_mode)
	{
	case _game_mode_campaign:
		main_game_globals.launch_game_options.campaign_difficulty = PIN(main_game_globals.launch_game_options.campaign_difficulty, 0, k_campaign_difficulty_levels_count - 1);

		if (main_game_globals.launch_game_options.campaign_is_cooperative)
		{
			main_game_globals.launch_player_count = PIN(main_game_globals.launch_player_count, 1, k_maximum_cooperative_players);
		}
		else
		{
			main_game_globals.launch_player_count = 1;
		}
		break;
	case _game_mode_multiplayer:
		main_game_globals.launch_player_count = PIN(main_game_globals.launch_player_count, 1, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
		break;
	default:
		error(_error_silent, "main_game_launch: unknown game mode %d!", main_game_globals.launch_game_options.game_mode);
		valid_game = false;
		break;
	}

	if (valid_game)
	{
		game_options_setup_default_players(main_game_globals.launch_player_count, &main_game_globals.launch_game_options);
		main_game_change(&main_game_globals.launch_game_options);
	}
}

void main_menu_launch(void)
{
	main_menu_launch_internal(_main_menu_entry_point_default);
}

void main_menu_launch_postgame(void)
{
	main_menu_launch_internal(_main_menu_entry_point_postgame);
}

void main_menu_launch_end_game(void)
{
	main_menu_launch_internal(_main_menu_entry_point_end_game);
}

void main_menu_launch_coop_lobby(void)
{
	main_menu_launch_internal(_main_menu_entry_point_coop_lobby);
}

void main_game_load_from_core_name(char const *core_name)
{
	game_options core_options;

	if (game_state_get_game_options_from_core(core_name, &core_options))
	{
		main_game_globals.load_core_on_game_launch = true;
		csstrnzcpy(main_game_globals.core_name, core_name, sizeof(main_game_globals.core_name));
		main_game_change(&core_options);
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

static bool main_game_start(game_options const *options)
{
	bool success = false;

	game_initialize_for_new_map(options);
	game_create_objects();
	game_create_players();

	if (scenario_switch_initial_structure_bsp(options->initial_bsp_index))
	{
		game_start();
		game_create_ai();
		success = true;
	}
	else
	{
		game_dispose_from_old_map();
	}

	return success;
}

static void main_game_campaign_loaded(game_options const *options)
{
	match_assert(THIS_FILE, 1580, options);
	match_assert(THIS_FILE, 1581, game_in_progress() && game_is_campaign());

	if (options->game_mode == _game_mode_campaign && options->map_id != _map_id_none)
	{
		user_interface_set_last_campaign_level(options->map_id);
	}

	if (!options->campaign_is_cooperative && user_interface_get_reload_from_persistent_storage())
	{
		long profile_index = user_interface_get_solo_campaign_player_profile_index();

		game_state_try_and_load_from_persistent_storage(profile_index);
	}
}

static bool main_game_load_blocking(char const *scenario_path)
{
	bool map_loaded;

	main_game_internal_pregame_load();
	map_loaded = main_load_map(scenario_path, _map_load_type_immediate);
	main_game_internal_pregame_unload();

	return map_loaded;
}

static void main_menu_build_game_options(e_main_menu_entry_point entry_point, game_options *options)
{
	match_assert(THIS_FILE, 1622, options);

	game_options_new(options);
	options->game_mode = _game_mode_ui_shell;
	csstrnzcpy(options->scenario_path, "scenarios\\ui\\mainmenu\\mainmenu", sizeof(options->scenario_path));
	options->main_menu_entry_point = entry_point;
	game_options_setup_default_players(1, options);
}

static void main_menu_launch_internal(e_main_menu_entry_point entry_point)
{
	if (game_in_progress() && game_is_ui_shell())
	{
		main_menu_enter(entry_point);
	}
	else
	{
		game_options options;

		main_menu_build_game_options(entry_point, &options);
		main_game_change(&options);
	}
}

static void main_menu_enter(e_main_menu_entry_point entry_point)
{
	user_interface_enter_game_shell(entry_point);
}
