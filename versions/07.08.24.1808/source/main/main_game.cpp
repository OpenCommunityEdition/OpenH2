/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "main/map_manager.h"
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
#include "interface/user_interface.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_screenshot.h"
#include "math/random_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/rasterizer_globals.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_dsound_xbox.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include <stdio.h>
#include <string.h>
#include <string> // nothing here needs it; tool has its _DebugHeapAllocator<char>::allocate in this object
#include <windows.h>

#include "architect/h2alang/h2alang.h"

#ifndef TAG_BUILD
#include "achievements/achievement_events.h"
#include "achievements/achievement_manager.h"
#include "cache/cache_file_verification.h"
#include "cache/map_file_validation.h"
#include "cache/predicted_resources.h"
#include "effects/effect_definitions.h"
#include "effects/particle_model_definitions.h"
#include "interface/damaged_media.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_storage.h"
#include "main/licensing.h"
#include "models/render_model_definitions.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_loading.h"
#include "networking/network_memory.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_cheater.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/panorama/panorama_user_history.h"
#include "networking/tools/network_webstats.h"
#include "render/weather_system_definitions.h"
#include "simulation/simulation.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#endif

/* The declaration count of these headers gives the order of the /ZI temporaries in Sapien main_game_load_panic. */
#include "main/main_render.h"
#ifdef SAPIEN_BUILD
#include "simulation/simulation_view_telemetry.h"
#include "main/game_preferences.h"
#include "game/game_time.h"
#include "sapien/tag_resource.h"
#else
#include "simulation/simulation_view.h"
#endif

/* ---------- constants */

/* sapien has a copy of this file compiled with Edit and Continue, see match_line_base */
#ifdef SAPIEN_BUILD
#define THIS_FILE "e:\\h2v\\main\\source\\main\\main_game.cpp"
#else
#define THIS_FILE "..\\main\\main_game.cpp"
#endif

enum
{
	k_maximum_cooperative_players = 2
};

/* ---------- types */

struct s_map_memory_configuration_procs
{
	void (*dispose)(void);
	void (*initialize)(e_map_memory_configuration configuration);
};

/* ---------- prototypes */

static void main_game_internal_map_load_begin(bool reload_map);
long main_game_preload_predicted_resources(tag_block const *predicted_resources, long tag_index);
long main_game_preload_weapon(long weapon_definition_index);
bool main_game_preload_sound(long index, bool *error);
static bool main_game_internal_map_load_complete(bool reload_map, wchar_t const *scenario_path);
static void main_game_internal_map_load_abort(bool reload_map);
static void main_game_internal_map_unload_begin(void);
static void main_game_internal_map_unload_complete(void);
static bool main_game_internal_pregame_load(void);
static void main_game_internal_pregame_unload(void);
static void main_game_configure_map_memory(game_options const *options);
static e_map_memory_configuration compute_desired_map_memory_configuration(game_options const *options);
static bool main_game_start(game_options const *options);
static void main_game_campaign_loaded(game_options const *options);
static bool main_game_load_blocking(wchar_t const *scenario_path);
static void main_menu_build_game_options(e_main_menu_entry_point entry_point, game_options *options);
static void main_menu_launch_internal(e_main_menu_entry_point entry_point);
static void main_menu_enter(e_main_menu_entry_point entry_point);
#ifdef TAG_BUILD
static void main_game_change_unused(void);
#endif
static void main_game_profile_start(void);
static void main_game_profile_mark(char const *description);
static void main_game_profile_stop(void);

/* in files of others; their names, but for the first one, are guesses */
void rasterizer_loading_initialize(bool fade_to_white);
void rasterizer_loading_finish(void);
void rasterizer_loading_dispose(void);
bool texture_cache_preload(long index, bool *error);
bool rasterizer_shader_preload(long shader_index);
void shell_idle_while_loading(void);

#ifndef TAG_BUILD

/* the same for the game */
extern long shell_exit_code;
long async_work_list_get_count(void);
bool network_squad_session_set_coop_game_options(e_campaign_id campaign_id, e_map_id map_id, wchar_t const *scenario_path);
char const *game_engine_type_get_name(long game_engine_type);

/* xlive.dll, ordinal 653 */
extern "C" void __stdcall XNotifyDelayUI(ULONG milliseconds);

#endif

/* ---------- globals */

static s_map_memory_configuration_procs const map_memory_configuration_procs[] =
{
#ifndef TAG_BUILD
	{ network_memory_shared_dispose, network_memory_shared_initialize },
	{ user_interface_memory_dispose, user_interface_memory_initialize },
#endif
	{ saved_game_files_memory_dispose, saved_game_files_memory_initialize },
#ifndef TAG_BUILD
	{ network_webstats_memory_dispose, network_webstats_memory_initialize },
#endif
	{ platform_sound_codec_dispose, platform_sound_codec_initialize },
	{ geometry_cache_memory_dispose, geometry_cache_memory_initialize }
};

s_main_game_globals main_game_globals;

#ifdef TAG_BUILD
static long main_game_preloaded_sound_count = NONE;
#else
/* the next weapon whose sounds are loaded */
static tag_iterator main_game_preload_weapon_iterator;
static long main_game_preload_weapon_index = NONE;
#endif
static bool main_menu_launched_from_startup = true;

/* the times of the steps of loading a map go into a file */
static unsigned long main_game_profile_start_time;
static FILE *main_game_profile_file;

bool debug_load_panic_to_main_menu;
bool main_game_show_load_failure = true; /* the name is 34's */


/* ---------- inline code */

/* Windows has no physical memory map */

inline void physical_memory_stage_push(memory_stage stage)
{
}

inline void physical_memory_stage_pop(memory_stage stage)
{
}


/* ---------- code */

void main_game_initialize(void)
{
	game_options_new(&main_game_globals.launch_game_options);
}

/* for the option /fuzzmap: "map_string" holds the name of a map file. In the tools it only empties the path, because the map is never added.
   The name of the function is a guess. */
bool main_game_options_build_from_map_file(char const *map_string, game_options *options)
{
	match_line_base(189);

	bool success;
	char temp_map_name[256];
	char *name;
	char *extension;

	match_assert(THIS_FILE, __LINE__Var + 1, options && map_string);

	success = false;
	options->load_level_only = true;
	strcpy_s(temp_map_name, map_string);

	name = strchr(temp_map_name, ' ');
	if (name)
	{
		name++;
		extension = strchr(name, '.');
		if (extension)
		{
			char const *file_path = name;
			char map_name[32];

			extension[4] = '\0';
			csmemset(map_name, 0, sizeof(map_name));

			extension--;
			while (*extension != '\\' && *extension != ' ')
			{
				extension--;
			}
			extension++;

			strcpy_s(map_name, extension);
			extension = strchr(map_name, '.');
			if (extension)
			{
				*extension = '\0';
			}

			map_descriptor map = { 0 };
			int length = MultiByteToWideChar(CP_ACP, 0, file_path, -1, NULL, 0);

			MultiByteToWideChar(CP_ACP, 0, file_path, -1, map.file_path, length);

#ifdef TAG_BUILD
			success = false;
#else
			success = validate_map_file(&map);
#endif
			success = success && g_map_manager.replace_map(&map);

			options->game_mode = _game_mode_multiplayer;
			options->load_map_securely = true;
			main_game_globals.game_loaded_status = _game_loaded_status_none;
			csmemset(options->scenario_path, 0, sizeof(options->scenario_path));
			csmemset(&options->secure_map_id, 0, sizeof(options->secure_map_id));
			ustrnzcpy(options->secure_map_id.map_name, map.name, NUMBEROF(options->secure_map_id.map_name));
			csmemcpy(&options->secure_map_id.hash, &map.hash, sizeof(options->secure_map_id.hash));
		}
	}

	return success;
}

void main_game_launch_default(void)
{
	match_line_base(260);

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
				match_vwarn(THIS_FILE, __LINE__Var + 21, false, "editor did not specify a level to load!");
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

#ifndef TAG_BUILD
	simulation_stop();
#endif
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
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2282).c_str());
#else
		error(_error_log, "### ERROR main_game_reset_map couldn't restart the game!");
#endif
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
		error(_error_silent, c_string_resource(2284).c_str());
	}
}

void main_game_reload_map_by_name(wchar_t const *map_name, short structure_bsp_index)
{
	if (game_in_progress())
	{
		game_options options;

		csmemcpy(&options, game_options_get(), sizeof(options));
		csstrnzcpy(options.scenario_path, map_name, NUMBEROF(options.scenario_path));

		if (structure_bsp_index != NONE)
		{
			options.initial_bsp_index = structure_bsp_index;
		}

		options.game_simulation = _game_simulation_local;
		csstrnzcpy(main_game_globals.game_loaded_scenario_path, map_name, NUMBEROF(main_game_globals.game_loaded_scenario_path));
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
	match_line_base(382);

	if (options)
	{
#ifndef TAG_BUILD
		/* without a license only the main menu and these levels can be played */
		if (licensing_get(_licsec_unknown0) && options->map_id != _map_id_none && options->map_id != 1 && options->map_id != 101 && options->map_id != 105)
		{
			main_menu_launch_internal(_main_menu_entry_point_main_menu);
			return;
		}

#endif
		match_assert(THIS_FILE, __LINE__Var + 19, game_options_verify(options));
		csmemcpy(&main_game_globals.pending_game_options, options, sizeof(main_game_globals.pending_game_options));
	}

	main_game_globals.map_change_pending_unload = options == NULL;
	main_game_globals.map_change_pending = true;
	main_game_globals.map_change_initiate_time = system_milliseconds();

#ifndef TAG_BUILD
	if (network_life_cycle_game_is_in_progress())
	{
		bool end_life_cycle = true;

		if (options)
		{
			if (options->game_network_type != _game_network_type_none)
			{
				end_life_cycle = false;
			}
			else if (options->game_mode == _game_mode_ui_shell)
			{
				switch (options->main_menu_entry_point)
				{
				case _main_menu_entry_point_new3:
				case _main_menu_entry_point_coop_lobby:
				case _main_menu_entry_point_unused_postgame4:
				case _main_menu_entry_point_unused_postgame5:
				case _main_menu_entry_point_postgame:
					end_life_cycle = false;
					break;
				}
			}
		}

		if (end_life_cycle)
		{
			network_life_cycle_end();
		}
	}
#endif
}

bool main_game_change_in_progress(void)
{
	return main_game_globals.map_change_pending;
}

void main_game_change_abort(void)
{
	main_game_globals.map_change_pending = false;
}

bool main_game_change_update(void)
{
	bool change_map = main_game_globals.map_change_pending;
	bool unload_map = main_game_globals.map_change_pending_unload;
	bool success = true;

	if (global_d3d_device && FAILED(global_d3d_device->TestCooperativeLevel()))
	{
		rasterizer_globals.device_lost = true;

		return success;
	}

#ifdef TAG_BUILD
	bool important_file_io_in_progress = false;
#else
	bool important_file_io_in_progress = user_interface_storage_io_in_progress();
#endif

	if (change_map && !unload_map && important_file_io_in_progress)
	{
		change_map = false;
	}

#ifndef TAG_BUILD
	if (user_interface_active_map_switch_preventing_dialog())
	{
		change_map = false;
	}

#endif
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
				success = main_game_change_immediate(NULL);
			}
		}
		else
		{
			success = main_game_change_immediate(&main_game_globals.pending_game_options);
		}

		main_game_globals.map_change_pending = false;
		main_game_globals.map_change_pending_unload = false;
		main_game_globals.map_change_timer = 0;
	}


	return success;
}

bool main_game_change_immediate(game_options const *options)
{
	match_line_base(574);

	main_game_globals.multiplayer_load_in_progress = options &&
		(options->game_mode == _game_mode_multiplayer || (options->game_mode == _game_mode_ui_shell && options->main_menu_entry_point == _main_menu_entry_point_postgame));
	main_game_globals.show_loading_screen = options &&
		(options->game_mode == _game_mode_multiplayer || options->game_mode == _game_mode_campaign || options->game_mode == _game_mode_ui_shell) &&
		shell_application_type() == _shell_application_game;

	main_game_profile_start();
	main_game_profile_mark("before rasterizer_loading_initialize");

	if (shell_command_line_flag_is_set((e_shell_command_line_flag)18))
	{
		char const *map_string = strstr(shell_get_command_line(), "/fuzzmap");
		bool found = main_game_options_build_from_map_file(map_string, (game_options *)options);

		if (found)
		{
			main_game_globals.game_loaded_status = _game_loaded_status_none;
		}
	}

#ifndef TAG_BUILD
	if (main_game_globals.multiplayer_load_in_progress)
	{
		network_loading_initialize();
	}

#endif
	if (main_game_globals.show_loading_screen)
	{
		rasterizer_loading_initialize(main_game_globals.loading_screen_fade_to_white);
	}

	bool success = false;

	main_game_unload(options);
	main_slow_loading_callback();
	main_events_reset();
	main_slow_loading_callback();
#ifndef TAG_BUILD
	network_loading_lock();
#endif
	main_game_configure_map_memory(options);
#ifndef TAG_BUILD
	network_loading_unlock();
#endif
	main_slow_loading_callback();
#ifndef TAG_BUILD
	main_status("map", NULL);
#endif
	main_game_profile_mark("after unloading");
	main_slow_loading_callback();
#ifdef TAG_BUILD
	main_game_change_unused();
#else
	licensing_update();
#endif
	main_slow_loading_callback();

	if (options == NULL)
	{
		success = main_game_internal_pregame_load();
		main_game_profile_mark("after loading pregame");
	}
	else
	{
		errors_clear();
		input_flush();

		/* These empty branches leave no code, but the compiler counts them: 2004 reports what it loads with main_status() here, which is empty in 2007.
		   What they ask is inferred from that. */
		if (options->load_map_securely)
		{
#ifndef TAG_BUILD
			main_status("map", "loading custom map %S", options->secure_map_id.map_name);
#endif
		}
		else
		{
#ifndef TAG_BUILD
			main_status("map", "loading %S", options->scenario_path);
#endif
		}

		match_assert(THIS_FILE, __LINE__Var + 130, game_options_verify(options));

		main_slow_loading_callback();

#ifndef TAG_BUILD
		if (options->campaign_id != _campaign_id_none)
		{
			panorama_presence_set_campaign_map(options->map_id);
			panorama_presence_set_campaign_difficulty(options->campaign_difficulty);
			panorama_presence_set(3);
		}

#endif
		if (main_game_load_map(options) && main_game_start(options))
		{
			main_slow_loading_callback();
			main_game_profile_mark("after main_game_load_map");

			if (options->load_map_securely)
			{
#ifndef TAG_BUILD
				main_status("map", "loaded custom map %S", options->secure_map_id.map_name);

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: CUSTOM-MAP-LOADED %S", options->secure_map_id.map_name));
#endif
			}
			else
			{
#ifndef TAG_BUILD
				main_status("map", "loaded %S", options->scenario_path);

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MAP-LOADED %S", options->scenario_path));
#endif
			}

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
#ifndef TAG_BUILD
				char variant_name[32];

				panorama_user_history_get()->handle_multiplayer_map_loaded(options->map_id, &options->secure_map_id, &options->game_variant);
				wchar_string_to_ascii_string(options->game_variant.name, variant_name, NUMBEROF(variant_name));

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MULTIPLAYER-GAME %s", game_engine_type_get_name(options->game_variant.game_engine_index)));

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MULTIPLAYER-VARIANT %s", variant_name));
#endif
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
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2283).c_str(), c_string_converter(options->scenario_path).get_wide());
			main_game_load_panic();
			success = false;

			if (main_game_show_load_failure)
			{
				MessageBoxW(NULL, c_string_resource(0x1452).c_str(), c_string_resource(0x1453).c_str(), MB_OK);
			}

			if (options->game_mode == _game_mode_campaign)
			{
				main_exit_game();
				success = false;
				goto done;
			}

			if (shell_command_line_flag_is_set((e_shell_command_line_flag)18))
			{
				main_exit_game();
				success = false;
				goto done;
			}
			else if (options->game_mode != _game_mode_ui_shell)
			{
				game_options ui_options;

				main_menu_build_game_options(options->main_menu_entry_point, &ui_options);
				main_game_change_immediate(&ui_options);
			}

			success = false;
#else
			if (shell_command_line_flag_is_set((e_shell_command_line_flag)18))
			{
				main_exit_game();
				success = false;
				goto done;
			}
			else if (options->game_mode != _game_mode_ui_shell)
			{
				game_options ui_options;
				e_ui_error error_code;

				main_menu_build_game_options(options->main_menu_entry_point, &ui_options);
				main_game_change_immediate(&ui_options);
				error_code = (e_ui_error)(options->load_map_securely ? 192 : 230);
				display_error_dialog_ok(_user_interface_channel_game_error, error_code, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
			}
			else
			{
				shell_exit_code = 108;
				main_exit_game();
				success = false;
				goto done;
			}

			success = false;
#endif
		}
	}

	main_slow_loading_callback();
#ifndef TAG_BUILD

	if (success)
	{
		s_cache_file_scenario_verify_failure failure;

		while (!cache_file_verification_shared_map_done())
		{
			main_slow_loading_callback();
		}

		if (!cache_file_verification_shared_map_verify(&failure))
		{
			online_cheater_caught(failure.type, failure.reason);
			success = false;
		}
	}

#endif
	main_game_profile_stop();

done:
	if (main_game_globals.show_loading_screen)
	{
		rasterizer_loading_finish();
		rasterizer_loading_dispose();
		main_game_globals.loading_screen_fade_to_white = false;
	}

#ifndef TAG_BUILD
	network_loading_dispose();
#endif
	main_time_reset();

	return success;
}

#ifdef TAG_BUILD
/* the name is a guess */
static void main_game_change_unused(void)
{
}
#endif

void main_game_goto_next_level(void)
{
	match_line_base(1004);

	game_options options;
	e_map_id next_campaign_map_id = _map_id_none;
	wchar_t const *next_campaign_scenario_path = NULL;

	if (data_mine_tracking_event(_event_sp_game_level_completed))
	{
		data_mine_insert_sp_level_completed();
	}

	csmemcpy(&options, game_options_get(), sizeof(options));

	match_assert(THIS_FILE, __LINE__Var + 12, options.game_mode==_game_mode_campaign);

	wchar_t next_campaign_scenario_path_wide[256];

#ifndef TAG_BUILD
	if (options.map_id != _map_id_none)
	{
		s_achievement_event_campaign_level_complete event(options.map_id);

		achievement_manager::get()->handle_event(&event);
	}

	achievement_manager::get()->start_next_level();

	if (online_connection_established())
	{
		network_webstats_submit_campaign_level_complete_results(&options);
	}

#endif
	if (options.campaign_id != _campaign_id_none)
	{
		next_campaign_map_id = levels_get_campaign_next_map_id(options.campaign_id, options.map_id);

		if (next_campaign_map_id != _map_id_none)
		{
			s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(options.campaign_id, next_campaign_map_id);

			if (level_data)
			{
				if (MultiByteToWideChar(CP_UTF8, 0, level_data->scenario_file, -1, next_campaign_scenario_path_wide, NUMBEROF(next_campaign_scenario_path_wide)))
				{
					next_campaign_scenario_path = next_campaign_scenario_path_wide;
				}
			}
			else
			{
#ifdef TAG_BUILD
				error(_error_silent, c_string_resource(2285).c_str(),
					options.campaign_id, options.map_id, next_campaign_map_id);
#else
				error(_error_silent, "### ERROR main_game_goto_next_level: unable to retrieve level data for next level (campaign 0x%08X map 0x%08X next-map 0x%08X)",
					options.campaign_id, options.map_id, next_campaign_map_id);
#endif
			}
		}
	}

	if (next_campaign_map_id != _map_id_none && next_campaign_scenario_path)
	{
		options.map_id = next_campaign_map_id;
		csstrnzcpy(options.scenario_path, next_campaign_scenario_path, NUMBEROF(options.scenario_path));
		options.campaign_allow_persistent_storage = false;
		options.random_seed = generate_random_seed();
		players_build_persistent_player_options(&options);
		players_store_persistent_campaign_data_on_game_won(&options);

#ifdef TAG_BUILD
		if (true)
#else
		if (network_squad_session_set_coop_game_options(options.campaign_id, next_campaign_map_id, next_campaign_scenario_path))
#endif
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
	match_line_base(1112);

	bool success = false;
	bool reload_map = false;
	bool map_loaded = false;

	main_slow_loading_callback();
	main_game_profile_mark("entering main_game_load_map()");

	match_assert(THIS_FILE, __LINE__Var + 9, game_options_verify(options));

#ifdef TAG_BUILD
	if (main_game_globals.game_loaded_status == _game_loaded_status_map_reloading)
	{
		match_assert(THIS_FILE, __LINE__Var + 15, options->load_level_only);
		match_assert(THIS_FILE, __LINE__Var + 16, wcsncmp(options->scenario_path, main_game_globals.game_loaded_scenario_path, NUMBEROF(main_game_globals.game_loaded_scenario_path))==0);
		match_assert(THIS_FILE, __LINE__Var + 17, main_load_map_status(options->scenario_path)==_map_load_status_loaded);

		reload_map = true;
		map_loaded = true;
	}
	else
#endif
	{
		e_map_load_status status = _map_load_status_none;

		match_assert(THIS_FILE, __LINE__Var + 27, main_game_globals.game_loaded_status ==_game_loaded_status_none);

		if (options->load_map_securely)
		{
			status = main_load_map_status_secure(&options->secure_map_id);
		}
		else
		{
			status = main_load_map_status(options->scenario_path);
		}

		main_slow_loading_callback();
		main_game_profile_mark("after main_load_map_status[_secure]");

		switch (status)
		{
		case _map_load_status_none:
		case _map_load_status_loading:
			match_assert(THIS_FILE, __LINE__Var + 47, !options->load_map_securely);
			map_loaded = main_game_load_blocking(options->scenario_path);
			break;
		case _map_load_status_loaded:
			map_loaded = true;
			break;
		case _map_load_status_failed_to_load:
			break;
		default:
			match_unreachable(THIS_FILE, __LINE__Var + 63);
			break;
		}
	}

	main_slow_loading_callback();
	main_game_profile_mark("after possibly loading the map blocking");

	if (map_loaded)
	{
		main_tag_load_begin(options->game_mode, NONE, options->scenario_path);
		main_game_profile_mark("after main_tag_load_begin");
		main_slow_loading_callback();
		main_game_internal_map_load_begin(reload_map);
		main_game_profile_mark("after main_game_internal_map_load_begin");
		main_slow_loading_callback();

		if (options->load_map_securely)
		{
			bool done = false;

			for (long attempt = 0; !done; attempt++)
			{
				success = scenario_load_custom(options->secure_map_id.map_name, attempt, &done);
				main_slow_loading_callback();
			}
		}
		else
		{
			char scenario_path[260];
			bool done;

			if (!WideCharToMultiByte(CP_UTF8, 0, options->scenario_path, -1, scenario_path, sizeof(scenario_path), NULL, NULL))
			{
				match_assert(THIS_FILE, __LINE__Var + 96, false);
			}

			done = false;
			for (long attempt = 0; !done; attempt++)
			{
				success = scenario_load_attempt(scenario_path, attempt, &done);
				main_slow_loading_callback();
			}
		}

		if (success)
		{
			success = main_game_internal_map_load_complete(reload_map, options->scenario_path);
			main_game_profile_mark("after main_game_internal_map_load_complete");
		}
		else
		{
			main_game_internal_map_load_abort(reload_map);
		}

		main_slow_loading_callback();
		main_tag_load_end();
		main_game_profile_mark("after main_tag_load_end");
	}
#ifndef TAG_BUILD
	else
	{
		damaged_media_halt_and_display_error();
	}
#endif

	match_assert(THIS_FILE, __LINE__Var + 133, main_game_globals.game_loaded_status==(success ? _game_loaded_status_map_loaded : _game_loaded_status_none));

	main_slow_loading_callback();
	main_game_profile_mark("leaving main_game_load_map()");

	return success;
}

void main_game_unload(game_options const *options)
{
	match_line_base(1256);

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

#ifndef TAG_BUILD
		simulation_stop();
#endif
		scenario_switch_structure_bsp(NONE);
		game_dispose_from_old_map();
	}

#ifdef TAG_BUILD
	if (options && options->load_level_only)
	{
		reload_map = wcsncmp(options->scenario_path, main_game_globals.game_loaded_scenario_path, NUMBEROF(main_game_globals.game_loaded_scenario_path)) == 0;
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
			main_game_profile_mark("before main_game_internal_map_unload_begin");
			main_game_internal_map_unload_begin();
			main_game_profile_mark("after main_game_internal_map_unload_begin");
			scenario_unload();
			main_game_internal_map_unload_complete();
		}
		break;
	case _game_loaded_status_pregame:
		main_game_internal_pregame_unload();
		break;
	default:
		match_unreachable(THIS_FILE, __LINE__Var + 75);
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
		match_assert(THIS_FILE, __LINE__Var + 88, main_game_globals.game_loaded_status==_game_loaded_status_none);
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

wchar_t const *main_game_loaded_map_name(void)
{
	match_line_base(1364);

	match_assert(THIS_FILE, __LINE__Var + 1, main_game_loaded_map());

	return main_game_globals.game_loaded_scenario_path;
}

static void main_game_internal_map_load_begin(bool reload_map)
{
	match_line_base(1372);

	match_assert(THIS_FILE, __LINE__Var + 1, main_game_globals.game_loaded_status==(reload_map ? _game_loaded_status_map_reloading : _game_loaded_status_none));

	if (reload_map)
	{
		/* the caches are still open */
	}
	else
	{
		physical_memory_stage_push(_memory_stage_level_initialize);
		dynamic_cache_file_open();
	}

	main_game_globals.game_loaded_status = _game_loaded_status_map_loading;
}

#ifndef TAG_BUILD
/* asks for the sound data of all permutations; the names of this one and the next two are guesses */
static long main_game_preload_sound_definition(long sound_definition_index)
{
	long count = 0;
	sound_definition *sound = sound_definition_get(sound_definition_index);

	for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(sound); pitch_range_index < pitch_range_count; pitch_range_index++)
	{
		s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

		for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(pitch_range); permutation_index < permutation_count; permutation_index++)
		{
			sound_cache_sound_predict(sound_definition_index, sound_permutation_get_chunk(sound_pitch_range_get_permutation(pitch_range, permutation_index), 0));
			count++;
		}
	}

	return count;
}

#endif
/* nothing in the tools calls the next two; the names are guesses */
long main_game_preload_predicted_resources(tag_block const *predicted_resources, long tag_index)
{
	match_line_base(1424);

	long count;

	match_assert(THIS_FILE, __LINE__Var + 1, predicted_resources);

	count = 0;

#ifndef TAG_BUILD
	if (tag_index != NONE)
	{
		if (tag_get_group_tag(tag_index) == SOUND_DEFINITION_TAG)
		{
			count = main_game_preload_sound_definition(tag_index);
		}
		else
		{
			effect_definition *effect = (effect_definition *)tag_get(EFFECT_DEFINITION_TAG, tag_index);

			match_assert(THIS_FILE, __LINE__Var + 16, effect);

			for (short event_index = 0; event_index < effect->events.count; event_index++)
			{
				effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);

				for (short part_index = 0; part_index < event->parts.count; part_index++)
				{
					effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

					if (part->reference.group_tag == SOUND_DEFINITION_TAG)
					{
						count += main_game_preload_sound_definition(part->reference.index);
					}
				}
			}
		}
	}

#endif
	return count;
}

long main_game_preload_weapon(long weapon_definition_index)
{
	match_line_base(1467);

	long count = 0;
	struct weapon_definition *weapon_definition = weapon_definition_get(weapon_definition_index);

	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.ready_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.overheated_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.detonation_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.weapon_power_on_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.weapon_power_off_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.pickup_sound.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.zoom_in_sound.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.zoom_out_sound.index);

	for (short barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 21, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

		count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, barrel_definition->damage_effect.index);

		for (short effect_index = 0; effect_index < barrel_definition->firing_effects.count; effect_index++)
		{
			barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 28, barrel_definition)->firing_effects, effect_index, barrel_firing_effect);

			count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, firing_effect->effects[0].index);
			count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, firing_effect->effects[1].index);
			count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, firing_effect->effects[2].index);
		}
	}

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 42, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);

		count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, trigger_definition->charging.charging_effect.index);
	}

	return count;
}

/* "pcm preload"; in the tools it finds nothing to load */
bool main_game_preload_sound(long index, bool *error)
{
	bool result = false;

	*error = false;

#ifdef TAG_BUILD
	return main_game_preloaded_sound_count != NONE || result;
#else
	if (is_dedicated_server())
	{
		return false;
	}

	if (index == 0)
	{
		csmemset(&main_game_preload_weapon_iterator, 0, sizeof(main_game_preload_weapon_iterator));
		tag_iterator_new(&main_game_preload_weapon_iterator, WEAPON_DEFINITION_TAG);
		main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);

		while (async_work_list_get_count() < 128 && main_game_preload_weapon_index != NONE)
		{
			main_game_preload_weapon(main_game_preload_weapon_index);
			main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);
		}

		return true;
	}

	while (async_work_list_get_count() > 64 && async_category_in_queue(_async_category_cache_file_sound))
	{
		sleep(10);
	}

	if (main_game_preload_weapon_index != NONE)
	{
		main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);

		while (async_work_list_get_count() < 64 && main_game_preload_weapon_index != NONE)
		{
			main_game_preload_weapon(main_game_preload_weapon_index);
			main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);
		}
	}

	result = async_work_list_get_count() > 0 && async_category_in_queue(_async_category_cache_file_sound);

	return main_game_preload_weapon_index != NONE || result;
#endif
}

static bool main_game_internal_map_load_complete(bool reload_map, wchar_t const *scenario_path)
{
	match_line_base(1570);

	bool success = true;
	bool failed = false;

	match_assert(THIS_FILE, __LINE__Var + 3, main_game_globals.game_loaded_status==_game_loaded_status_map_loading);

	if (reload_map)
	{
		/* the caches are still open */
	}
	else
	{
		long index;

		scenario_get_game_globals()->language_packs[get_current_language()].load_data(get_current_language());
		geometry_cache_open();
		main_game_profile_mark("before texture_cache_open");
		success = success && texture_cache_open();
		main_game_profile_mark("after texture_cache_open");

		index = 0;
		for (index = 0; success; index++)
		{
			bool error = false;

			if (!texture_cache_preload(index, &error))
			{
				break;
			}

			if (error)
			{
				if (main_game_globals.multiplayer_load_in_progress)
				{
					failed = true;
					break;
				}
				else
				{
					while (true)
					{
						HRESULT result = global_d3d_device->TestCooperativeLevel();

						if (result == D3DERR_DEVICENOTRESET || SUCCEEDED(result))
						{
							rasterizer_globals.device_lost = true;
							rasterizer_recreate_device(false);
							break;
						}
						else if (result == D3DERR_DEVICELOST)
						{
							sleep(50);
						}
						else
						{
							success = false;
							failed = true;
							break;
						}

						main_slow_loading_callback();
					}
				}
			}

			main_slow_loading_callback();
		}

		main_game_profile_mark("after done loading textures");

		if (success)
		{
#ifndef TAG_BUILD
			tag_iterator iterator;
			long tag_index;

			main_game_profile_mark("before bsp preload");
			for (long structure_bsp_index = 0; structure_bsp_index < global_scenario->structure_bsp_references.count; structure_bsp_index++)
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

				if (scenario_structure_bsp_load((short)structure_bsp_index, reference, true))
				{
					structure_bsp_fixup(reference->structure_bsp.index);
				}
				else
				{
					success = false;
				}

				main_slow_loading_callback();
			}
			main_game_profile_mark("after bsp preload");

			main_game_profile_mark("before render model preload");
			tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);
			for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
			{
				render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

				/* the program has a copy of the check, but no line of it */
				for (long section_index = 0; section_index < render_model->sections.count; section_index++)
				{
					geometry_cache_block_load(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 90, render_model)->sections, section_index, render_model_section)->block_info);
				}

				if (render_model->prt_info.count > 0)
				{
					geometry_cache_block_load(&TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info)->block_info);
				}

				main_slow_loading_callback();
			}
			main_game_profile_mark("after render model preload");

			main_game_profile_mark("before weather preload");
			tag_iterator_new(&iterator, WEATHER_SYSTEM_DEFINITION_TAG);
			for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
			{
				c_weather_system *weather_system = weather_system_definition_get(tag_index);

				geometry_cache_block_load(&TAG_BLOCK_GET_ELEMENT(weather_system->get_particle_system_block(), 0, c_particle_system_lite)->get_geometry_block_info());
				main_slow_loading_callback();
			}
			main_game_profile_mark("after weather preload");

			if (!is_dedicated_server())
			{
				main_game_profile_mark("before particle model preload");
				tag_iterator_new(&iterator, PARTICLE_MODEL_DEFINITION_TAG);
				for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
				{
					c_particle_model_definition *particle_model = (c_particle_model_definition *)c_particle_model_definition::get(tag_index);

					if (particle_model->loaded_in_cache())
					{
						particle_model->create_index_buffer();
					}

					main_slow_loading_callback();
				}
				main_game_profile_mark("after particle model preload");
			}
		}

		if (success)
		{
#endif
			main_game_profile_mark("before shader preload");
			for (long shader_index = 0; ; shader_index++)
			{
				if (!rasterizer_shader_preload(shader_index))
				{
					break;
				}

				main_slow_loading_callback();
			}
			main_game_profile_mark("after shader preload");
			sound_cache_open();
		}

		main_game_profile_mark("before pcm preload");
		for (index = 0; success; index++)
		{
			bool error = false;

			main_slow_loading_callback();
			if (!main_game_preload_sound(index, &error))
			{
				break;
			}

			if (error)
			{
				break;
			}
		}
		main_game_profile_mark("after pcm preload");
	}

	if (!success)
	{
		main_game_globals.game_loaded_status = _game_loaded_status_none;
	}
	else
	{
		main_game_globals.game_loaded_status = _game_loaded_status_map_loaded;
		csstrnzcpy(main_game_globals.game_loaded_scenario_path, scenario_path, NUMBEROF(main_game_globals.game_loaded_scenario_path));
	}

	return success;
}

static void main_game_internal_map_load_abort(bool reload_map)
{
	match_line_base(1769);

	match_assert(THIS_FILE, __LINE__Var + 2, main_game_globals.game_loaded_status==_game_loaded_status_map_loading || (reload_map && main_game_globals.game_loaded_status==_game_loaded_status_map_reloading));

	if (reload_map)
	{
		sound_cache_close();
		texture_cache_close();
		geometry_cache_close();
		scenario_get_game_globals()->language_packs[get_current_language()].unload_data();
		scenario_unload();
	}

	dynamic_cache_file_close();
	physical_memory_stage_pop(_memory_stage_level_initialize);
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

static void main_game_internal_map_unload_begin(void)
{
	match_line_base(1801);

	match_assert(THIS_FILE, __LINE__Var + 1, main_game_globals.game_loaded_status==_game_loaded_status_map_loaded);

	sound_cache_close();
	main_game_profile_mark("after sound_cache_close");
	texture_cache_close();
	main_game_profile_mark("after texture_cache_close");
	geometry_cache_close();
	main_game_profile_mark("after geometry_cache_close");
	scenario_get_game_globals()->language_packs[get_current_language()].unload_data();
	main_game_profile_mark("after unloading language pack");

	main_game_globals.game_loaded_status = _game_loaded_status_map_unloading;
	csstrnzcpy(main_game_globals.game_loaded_scenario_path, L"", NUMBEROF(main_game_globals.game_loaded_scenario_path));
}

static void main_game_internal_map_unload_complete(void)
{
	match_line_base(1828);

	match_assert(THIS_FILE, __LINE__Var + 1, main_game_globals.game_loaded_status==_game_loaded_status_map_unloading);

	dynamic_cache_file_close();
	physical_memory_stage_pop(_memory_stage_level_initialize);
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

static bool main_game_internal_pregame_load(void)
{
	match_line_base(1843);

	bool success = true;

	match_assert(THIS_FILE, __LINE__Var + 3, main_game_globals.game_loaded_status==_game_loaded_status_none);

	physical_memory_stage_push(_memory_stage_level_initialize);
	success = success && texture_cache_open_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_pregame;

	return success;
}

static void main_game_internal_pregame_unload(void)
{
	match_line_base(1862);

	match_assert(THIS_FILE, __LINE__Var + 1, main_game_globals.game_loaded_status==_game_loaded_status_pregame);

	texture_cache_close_pregame();
	physical_memory_stage_pop(_memory_stage_level_initialize);
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

bool map_memory_configuration_is_campaign(e_map_memory_configuration configuration)
{
	match_line_base(1878);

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
		match_unreachable(THIS_FILE, __LINE__Var + 18);
		break;
	}

	return campaign;
}

bool map_memory_configuration_is_coop_campaign(e_map_memory_configuration configuration)
{
	match_line_base(1904);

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
		match_unreachable(THIS_FILE, __LINE__Var + 18);
		break;
	}

	return coop_campaign;
}

bool map_memory_configuration_is_online_campaign(e_map_memory_configuration configuration)
{
	match_line_base(1930);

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
		match_unreachable(THIS_FILE, __LINE__Var + 18);
		break;
	}

	return online_campaign;
}

static void main_game_configure_map_memory(game_options const *options)
{
	match_line_base(2015);

	e_map_memory_configuration desired_memory_configuration = compute_desired_map_memory_configuration(options);

#ifdef TAG_BUILD
	match_assert(THIS_FILE, __LINE__Var + 19, desired_memory_configuration>_map_memory_configuration_none && desired_memory_configuration<k_map_memory_configuration_count);

	if (main_game_globals.game_loaded_status == _game_loaded_status_map_reloading)
	{
		match_assert(THIS_FILE, __LINE__Var + 25, options->load_level_only);
		match_assert(THIS_FILE, __LINE__Var + 26, desired_memory_configuration==main_game_globals.map_memory_configuration);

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
#ifndef TAG_BUILD
			if (online_connection_established())
			{
				desired_memory_configuration = options->campaign_is_cooperative ? _map_memory_configuration_online_coop_campaign : _map_memory_configuration_online_campaign;
				break;
			}

#endif
			if (options->campaign_is_cooperative)
			{
				desired_memory_configuration = _map_memory_configuration_coop_campaign;
			}
			else
			{
				desired_memory_configuration = _map_memory_configuration_campaign;
			}
			break;
		}
	}

	return desired_memory_configuration;
}

void main_game_load_panic(void)
{
	match_line_base(2087);

	bool recovered = false;

	main_game_unload(NULL);

	match_assert(THIS_FILE, __LINE__Var + 8, !main_game_loaded_map() && !main_game_loaded_pregame());

	if (debug_load_panic_to_main_menu)
	{
		static bool recursion_lock = false;

		if (recursion_lock)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2287).c_str());
#else
			error(_error_log, "### ERROR main_game_load_panic: recursion lock triggered (we must have failed to load the main menu from a panic state)");
#endif
		}
		else
		{
			game_options options;

			recursion_lock = true;
			main_menu_build_game_options(_main_menu_entry_point_default, &options);
			main_game_change_immediate(&options);

			match_assert(THIS_FILE, __LINE__Var + 41, main_game_loaded_map() || main_game_loaded_pregame());

			recursion_lock = false;
			recovered = true;
		}
	}

	if (!recovered)
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2288).c_str());
#else
		error(_error_log, "### ERROR main game load failed, unable to recover, aborting to pregame");
#endif
		main_game_internal_pregame_load();
		main_halt_and_display_errors();
	}

	match_assert(THIS_FILE, __LINE__Var + 61, main_game_loaded_map() || main_game_loaded_pregame());
}

void main_game_launch_set_map_name(char const *map_name)
{
	match_line_base(2158);

	match_assert(THIS_FILE, __LINE__Var + 1, map_name);

	if (!MultiByteToWideChar(CP_UTF8, 0, map_name, -1, main_game_globals.launch_game_options.scenario_path, NUMBEROF(main_game_globals.launch_game_options.scenario_path)))
	{
		match_assert(THIS_FILE, __LINE__Var + 5, false);
	}
}

void main_game_launch_set_difficulty(long difficulty)
{
	match_line_base(2171);

	match_assert(THIS_FILE, __LINE__Var + 1, difficulty>=0 && difficulty<k_campaign_difficulty_levels_count);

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
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2289).c_str(), coop_player_count, k_maximum_cooperative_players);
#else
		error(_error_silent, "main_game_launch_set_coop_player_count: invalid player count %d (must be from 1-%d)", coop_player_count, k_maximum_cooperative_players);
#endif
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
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2290).c_str(), splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
#else
		error(_error_silent, "main_game_launch_set_multiplayer_splitscreen_count: invalid player count %d (must be from 1-%d)", splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
#endif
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
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2291).c_str(), c_string_converter(variant_name).get_wide());
#else
		error(_error_silent, "invalid variant name [%s] provided, defaulting to slayer", variant_name);
#endif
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
#ifndef TAG_BUILD
	damaged_media_clear_error();
#endif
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
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2292).c_str(), main_game_globals.launch_game_options.game_mode);
#else
		error(_error_silent, "main_game_launch: unknown game mode %d!", main_game_globals.launch_game_options.game_mode);
#endif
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
	if (main_menu_launched_from_startup)
	{
#ifndef TAG_BUILD
		XNotifyDelayUI(120000);
#endif
		main_menu_launch_from_startup();
		main_menu_launched_from_startup = false;
	}
	else
	{
		main_menu_launch_internal(_main_menu_entry_point_default);
	}
}

void main_menu_launch_from_startup(void)
{
	main_menu_launch_internal(_main_menu_entry_point_startup);
}

#ifndef TAG_BUILD
/* nothing calls it; the name is a guess */
void main_menu_launch_main_menu(void)
{
	main_menu_launch_internal(_main_menu_entry_point_main_menu);
}

#endif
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
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2293).c_str());
#else
		error(_error_silent, "Failed to get game options from core (so I can't load it!)");
#endif
	}
}

void main_game_load_from_core(void)
{
	main_game_load_from_core_name("core");
}

static bool main_game_start(game_options const *options)
{
	bool success = false;

	main_game_profile_mark("entering main_game_start()");
#ifndef TAG_BUILD
	achievement_manager::get()->handle_main_game_start(options);
#endif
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

	main_game_profile_mark("leaving main_game_start()");

	return success;
}

static void main_game_campaign_loaded(game_options const *options)
{
	match_line_base(2495);

	match_assert(THIS_FILE, __LINE__Var + 1, options);
	match_assert(THIS_FILE, __LINE__Var + 2, game_in_progress() && game_is_campaign());

#ifndef TAG_BUILD
	if (options->game_mode == _game_mode_campaign && options->map_id != _map_id_none)
	{
		user_interface_set_last_campaign_level(options->map_id);
	}

	if (!options->campaign_is_cooperative && user_interface_get_reload_from_persistent_storage())
	{
		long profile_index = user_interface_get_solo_campaign_player_profile_index();

		game_state_try_and_load_from_persistent_storage(profile_index);
	}
#endif
}

static bool main_game_load_blocking(wchar_t const *scenario_path)
{
	bool success = main_game_internal_pregame_load();

	success = success && main_load_map(scenario_path, _map_load_type_immediate);
	main_game_internal_pregame_unload();

	return success;
}

static void main_menu_build_game_options(e_main_menu_entry_point entry_point, game_options *options)
{
	match_line_base(2539);

	match_assert(THIS_FILE, __LINE__Var + 1, options);

	game_options_new(options);
	options->game_mode = _game_mode_ui_shell;
	csstrnzcpy(options->scenario_path, L"scenarios\\ui\\mainmenu\\mainmenu", NUMBEROF(options->scenario_path));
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
#ifndef TAG_BUILD
	user_interface_enter_game_shell(entry_point);
#endif
}

/* the name is in the text that it writes */
void main_slow_loading_callback(void)
{
	main_game_profile_mark("main_slow_loading_callback");
	shell_idle_while_loading();
}

void loading_screen_fade_to_white(void)
{
	main_game_globals.loading_screen_fade_to_white = true;
}

static void main_game_profile_start(void)
{
	main_game_profile_start_time = GetTickCount();
	main_game_profile_file = fopen(".\\reports\\map_profile.txt", "w");
}

static void main_game_profile_mark(char const *description)
{
	if (main_game_profile_file)
	{
		unsigned long time = GetTickCount();
		real seconds = (time - main_game_profile_start_time) / 1000.0f;

		fprintf(main_game_profile_file, "%8.3f: %s\n", seconds, description);
	}
}

static void main_game_profile_stop(void)
{
	if (main_game_profile_file)
	{
		fclose(main_game_profile_file);
		main_game_profile_file = NULL;
	}
}
