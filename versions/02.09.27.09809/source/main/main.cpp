/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "cseries/stack_walk_windows.h"
#include "cseries/upload_debug.h"
#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "debug/menu/debug_menu_main.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/hud.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/terminal.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_render.h"
#include "main/main_time.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/tools/remote_command.h"
#include "networking/tools/telnet_console.h"
#include "networking/tools/xbox_connection_manager.h"
#include "networking/transport/transport.h"
#include "physics/collision_usage.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "simulation/simulation.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_files_sync.h"
#include "text/draw_string.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\main\\main.cpp"

enum
{
	k_main_status_type_length = 256,
	k_main_status_data_length = 512,
	k_maximum_main_status_values = 32
};

/* ---------- types */

struct s_main_globals
{
	bool startup_sequence;
	bool halted_with_errors;
	bool run_xdemos;
	bool exit_game;
	bool save_core;
	bool load_core;
	c_static_string<64> core_file_name;
	bool reset_map;
	bool revert_map;
	bool save_map;
	bool save_map_and_exit;
	bool skip_cinematic;
	bool switch_structure_bsp;
	bool reverted_by_scripting;
	bool keep_playing_cinematic_outros_on_revert;
	bool ui_saving_files;
	short switch_to_structure_bsp_index;
};

struct s_main_status_value
{
	char status_type[k_main_status_type_length];
	char status_data[k_main_status_data_length];
};

/* ---------- prototypes */

static void main_loop_enter(void);
static void main_loop_body(void);
static void main_loop_exit(void);
static void main_revert_map_private(void);
static void main_reset_map_private(void);
static void main_skip_cinematic_private(void);
static void main_save_map_private(void);
static void main_save_map_and_exit_private(void);
static void main_switch_structure_bsp_private(void);
static void main_load_core_private(void);
static void main_save_core_private(void);
static void main_user_interface_save_files_private(void);
static void main_run_demos_private(void);

/* ---------- globals */

bool debug_console_pauses_game = true;
s_main_status_value g_status_values[k_maximum_main_status_values] = { 0 };
bool debug_no_drawing = false;
bool check_system_heap = false;

static s_main_globals main_globals = { false };

/* ---------- code */

void main_loop(void)
{
	main_loop_enter();
	while (!main_globals.exit_game)
	{
		main_loop_body();
	}
	main_loop_exit();
}

static void main_loop_enter(void)
{
	main_globals.startup_sequence = true;

	main_loading_initialize();
	system_debug_memory_internal("after main_loading_initialize()", THIS_FILE, 138);
	main_game_initialize();
	system_debug_memory_internal("after main_game_initialize()", THIS_FILE, 140);
	main_time_initialize();
	system_debug_memory_internal("after main_time_initialize()", THIS_FILE, 142);
	console_initialize();
	system_debug_memory_internal("after console_initialize()", THIS_FILE, 144);
	game_initialize();
	system_debug_memory_internal("after game_initialize()", THIS_FILE, 146);
	console_execute_initial_commands();
	system_debug_memory_internal("after console_execute_initial_commands()", THIS_FILE, 148);

	system_debug_memory_internal("finished initialization, ready to launch main loop", THIS_FILE, 150);
}

static void main_loop_body(void)
{
	if (game_in_editor())
	{
		main_game_change_update();

		if (main_globals.skip_cinematic)
		{
			main_globals.skip_cinematic = false;
		}
		if (main_globals.revert_map)
		{
			main_globals.revert_map = false;
		}
		if (main_globals.reset_map)
		{
			main_reset_map_private();
		}
		if (main_globals.switch_structure_bsp)
		{
			main_switch_structure_bsp_private();
		}
		if (main_globals.save_map)
		{
			main_globals.save_map = false;
		}
		if (main_globals.save_map_and_exit)
		{
			main_globals.save_map_and_exit = false;
		}
		if (main_globals.save_core)
		{
			main_globals.save_core = false;
		}
		if (main_globals.load_core)
		{
			main_globals.load_core = false;
		}
		if (main_globals.ui_saving_files)
		{
			main_globals.ui_saving_files = false;
		}
	}
	else
	{
		if (main_globals.run_xdemos)
		{
			main_run_demos_private();
		}

		main_game_launch_default();
		main_game_change_update();

		if (main_globals.skip_cinematic)
		{
			main_skip_cinematic_private();
		}
		if (main_globals.revert_map)
		{
			main_revert_map_private();
		}
		if (main_globals.reset_map)
		{
			main_reset_map_private();
		}
		if (main_globals.switch_structure_bsp)
		{
			main_switch_structure_bsp_private();
		}
		if (main_globals.save_map)
		{
			main_save_map_private();
		}
		if (main_globals.save_map_and_exit)
		{
			main_save_map_and_exit_private();
		}
		if (main_globals.save_core)
		{
			main_save_core_private();
		}
		if (main_globals.load_core)
		{
			main_load_core_private();
		}
		if (main_globals.ui_saving_files)
		{
			main_user_interface_save_files_private();
		}
	}

	profile_frame_start();
	profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_frame);
	collision_log_begin_frame();
	input_update();
	input_abstraction_update();
	saved_game_files_update();
	global_preferences_update();
	font_idle();
	async_idle();
	shell_idle();
	errors_idle();
	tag_files_sync_idle();
	cache_files_copy_do_work();
	main_loading_idle();
	async_statistics_display();
	main_verify_memory();

	if (!shell_application_is_paused())
	{
		real shell_seconds_elapsed = 0.0f;
		real world_seconds_elapsed = 0.0f;
		real game_seconds_elapsed = 0.0f;
		long game_ticks_elapsed = 0;

		shell_seconds_elapsed = main_time_update();
		world_seconds_elapsed = main_time_halted() ? 0.0f : shell_seconds_elapsed;

		main_time_frame_rate_debug();
		terminal_update(world_seconds_elapsed);
		console_update(world_seconds_elapsed);
		telnet_console_process();
		xbox_connection_update();
		remote_command_process();
		debug_menu_update();
		user_interface_update(shell_seconds_elapsed);
		bink_playback_update();
		network_receive();
		network_update();
		simulation_update();
		network_life_cycle_update();

		if (simulation_in_progress())
		{
			game_time_update(world_seconds_elapsed, &game_seconds_elapsed, &game_ticks_elapsed);
			player_control_update(world_seconds_elapsed, game_seconds_elapsed);
			game_update(game_ticks_elapsed, &game_seconds_elapsed);
			network_send();
			game_frame(game_seconds_elapsed);
			director_update(world_seconds_elapsed);
			observer_update(world_seconds_elapsed);
			rumble_update(world_seconds_elapsed);
		}
		else
		{
			simulation_update_pregame();
			network_send();
			rumble_clear_all_now();
		}

		main_render();
		main_verify_memory();
		sound_render();
	}

	main_verify_memory();
	exceptions_update();
	collision_log_end_frame();
	profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_frame);
	profile_frame_end();
}

static void main_loop_exit(void)
{
	main_game_unload(NULL);
	game_dispose();
	console_dispose();
	main_loading_dispose();
}

void main_loop_pregame(e_main_pregame_frame pregame_frame, char const *text)
{
	network_receive();
	network_update();
	network_send();

	if (pregame_frame != _main_pregame_frame_none)
	{
		main_render_pregame(pregame_frame, text);
		main_time_throttle();
		render_frame_present(NULL);
	}
}

void main_loop_blocking_load(real progress)
{
	network_receive();
	network_update();
	network_send();

	main_render_blocking_load(progress);
	main_time_throttle();
	render_frame_present(NULL);
}

void main_exit_game(void)
{
	main_globals.exit_game = true;
}

void main_reset_map(void)
{
	main_globals.reset_map = true;
}

void main_revert_map(void)
{
	main_globals.revert_map = true;
}

void main_revert_map_scripting(void)
{
	main_revert_map();
	main_globals.keep_playing_cinematic_outros_on_revert = true;
	main_globals.reverted_by_scripting = true;
}

void main_save_and_exit_campaign(void)
{
	main_globals.save_map_and_exit = true;
}

void main_skip_cinematic(void)
{
	main_globals.switch_structure_bsp = false;
	main_globals.save_map = false;
	main_globals.skip_cinematic = true;
}

bool main_save_map_pending(void)
{
	return main_globals.save_map;
}

void main_save_map(void)
{
	main_globals.save_map = true;
	hud_autosave(true);
}

void main_save_core(void)
{
	main_save_core_name("core");
}

void main_save_core_name(char const *core_name)
{
	main_globals.save_core = true;
	main_globals.core_file_name.set(core_name);
}

void main_load_core(void)
{
	main_load_core_name("core");
}

void main_load_core_name(char const *core_name)
{
	main_globals.load_core = true;
	main_globals.core_file_name.set(core_name);
}

void main_switch_structure_bsp(short new_structure_bsp_index)
{
	struct scenario *scenario = global_scenario_get();

	if (new_structure_bsp_index < 0 || new_structure_bsp_index >= scenario->structure_bsp_references.count)
	{
		console_warning("tried to switch to invalid structure-bsp %d", new_structure_bsp_index);
	}
	else if (new_structure_bsp_index == global_structure_bsp_index)
	{
		if (main_globals.switch_structure_bsp)
		{
			main_globals.switch_structure_bsp = false;
			main_globals.switch_to_structure_bsp_index = new_structure_bsp_index;
			hud_load(false);
		}
		else
		{
			console_warning("tried to switch to current structure-bsp %d", new_structure_bsp_index);
		}
	}
	else
	{
		main_globals.switch_structure_bsp = true;
		main_globals.switch_to_structure_bsp_index = new_structure_bsp_index;
		hud_load(true);
	}
}

void main_user_interface_save_files(void)
{
	if (!main_globals.ui_saving_files)
	{
		main_globals.ui_saving_files = true;
		if (game_in_progress())
		{
			hud_saving(true);
		}
	}
}

void main_run_demos(void)
{
#ifdef _XBOX
	main_globals.run_xdemos = true;
#endif
}

static void main_revert_map_private(void)
{
	unsigned long revert_flags = 0;

	SET_FLAG(revert_flags, _game_state_revert_by_scripting_bit, main_globals.reverted_by_scripting);
	SET_FLAG(revert_flags, _game_state_revert_keep_playing_cinematic_outros_bit, main_globals.keep_playing_cinematic_outros_on_revert);

	if (main_globals.switch_structure_bsp)
	{
		main_globals.switch_structure_bsp = false;
		main_globals.switch_to_structure_bsp_index = NONE;
	}

	game_state_revert(revert_flags);

	if (data_mine_tracking_event(_event_sp_game_checkpoint_load))
	{
		data_mine_insert_sp_checkpoint_load();
	}

	main_globals.reverted_by_scripting = false;
	main_globals.keep_playing_cinematic_outros_on_revert = false;
	main_globals.revert_map = false;
}

static void main_reset_map_private(void)
{
	if (game_in_progress() && !game_time_get_paused())
	{
		main_game_reset_map();
		main_globals.reset_map = false;
	}
}

static void main_skip_cinematic_private(void)
{
	if (cinematic_can_be_skipped())
	{
		main_revert_map_scripting();
		main_globals.keep_playing_cinematic_outros_on_revert = false;
	}
	main_globals.skip_cinematic = false;
}

static void main_save_map_private(void)
{
	if (game_in_progress())
	{
		game_state_save();
		if (data_mine_tracking_event(_event_sp_game_checkpoint_save))
		{
			data_mine_insert_sp_checkpoint_save();
		}
	}

	hud_autosave(false);
	main_globals.save_map = false;
}

static void main_save_map_and_exit_private(void)
{
	user_interface_save_progress();
	user_interface_networking_set_xbox_voluntarily_left_session(true);

	if (game_is_cooperative())
	{
		main_menu_launch_coop_lobby();
	}
	else
	{
		main_menu_launch();
	}

	main_globals.save_map_and_exit = false;
}

static void main_switch_structure_bsp_private(void)
{
	bool success;

	if (game_in_editor())
	{
		success = editor_switch_structure_bsp(main_globals.switch_to_structure_bsp_index);
	}
	else
	{
		success = scenario_switch_structure_bsp(main_globals.switch_to_structure_bsp_index);
		hud_load(false);
	}

	if (!success)
	{
		error(
			_error_log,
			"### ERROR main_switch_structure_bsp() failed for '%s' bsp %d, must abort game",
			game_options_get()->scenario_path,
			main_globals.switch_to_structure_bsp_index);
		main_game_load_panic();
	}

	main_globals.switch_structure_bsp = false;
	main_globals.switch_to_structure_bsp_index = NONE;
}

static void main_load_core_private(void)
{
	if (game_in_progress())
	{
		game_state_load_core(main_globals.core_file_name.get_string());
		main_globals.load_core = false;
	}
}

static void main_save_core_private(void)
{
	if (game_in_progress())
	{
		game_state_save_core(main_globals.core_file_name.get_string());
		main_globals.save_core = false;
	}
}

static void main_user_interface_save_files_private(void)
{
	user_interface_save_pending_changes_blocking();
	main_globals.ui_saving_files = false;
	if (game_in_progress())
	{
		hud_saving(false);
	}
}

static void main_run_demos_private(void)
{
	main_globals.run_xdemos = false;
#ifdef _XBOX
	xbox_demos_launch();
#endif
}

bool main_time_halted(void)
{
	bool halted = shell_application_is_paused();

	if (debug_console_pauses_game &&
		console_is_active() &&
		(!game_in_progress() || !game_is_networked() || game_is_playback()))
	{
		halted = true;
	}

	return halted;
}

void main_events_reset(void)
{
	main_globals.switch_structure_bsp = false;
	main_globals.reset_map = false;
	main_globals.revert_map = false;
	main_globals.skip_cinematic = false;
	main_globals.save_map = false;
	main_globals.save_map_and_exit = false;
}

bool main_events_pending(void)
{
	bool events_pending = false;

	if (main_game_change_in_progress())
	{
		events_pending = true;
	}

	if (game_in_editor())
	{
		if (main_globals.switch_structure_bsp || main_globals.reset_map)
		{
			events_pending = true;
		}
	}
	else if (main_globals.switch_structure_bsp ||
		main_globals.reset_map ||
		main_globals.revert_map ||
		main_globals.skip_cinematic ||
		main_globals.save_map ||
		main_globals.save_map_and_exit ||
		main_globals.ui_saving_files ||
		texture_cache_is_blocking() ||
		geometry_cache_is_blocking())
	{
		events_pending = true;
	}

	return events_pending;
}

void main_halt_and_display_errors(void)
{
	main_globals.halted_with_errors = true;
	main_game_change(NULL);
}

bool main_halted_with_errors(void)
{
	return main_globals.halted_with_errors;
}

void main_verify_memory(void)
{
	if (check_system_heap)
	{
		system_heap_validate();
	}
}

void main_crash(char const *str)
{
	stack_walk(0);

	if (csstricmp(str, "test_fatal_error") == 0)
	{
		handle_fatal_error(NONE, "testing fatal error yay!");
	}
	else if (csstricmp(str, "assert") == 0)
	{
		match_vassert(THIS_FILE, 828, false, "asserting on command");
	}
	else if (csstricmp(str, "now") == 0)
	{
		*(char const **)NULL = "chucky was here!  NULL belongs to me!!!!!";
	}
	else if (csstricmp(str, "gpu") == 0)
	{
		rasterizer_crash_gpu();
	}
	else if (csstricmp(str, "halt") == 0)
	{
		main_halt_and_catch_fire();
	}
}

void main_halt_and_catch_fire(void)
{
	static bool x_recursion_lock = false;

	if (!x_recursion_lock)
	{
#ifdef _XBOX
		char messagebuf[24576];
		long messagebuf_newline_count_to_skip = 0;
		long messagebuf_offset = 0;
		long messagebuf_offset_max = 0;
		unsigned long last_milliseconds = system_milliseconds();
		bool uploading_debug = false;
		bool upload_complete = false;
		bool uploading_user_crash_input = false;
#endif

		x_recursion_lock = true;

		NETWORK_EVENT(_network_event_level_message, ("lifecycle: CRASH"));

		main_status_dump();
		font_initialize_emergancy();
		draw_string_reset_state();
		rasterizer_reset_state();
		transport_initialize();
		input_clear_all_rumblers();
		progress_set_default_callbacks(NULL);
#ifdef _XBOX
		console_close();

		if (game_state_debug_server_file_uploading_enabled())
		{
			data_mine_insert_game_crash();
			uploading_debug = upload_debug_start();
			uploading_user_crash_input = true;
		}

		while (!is_debugger_present())
		{
			unsigned long current_milliseconds = system_milliseconds();
			real elapsed_dt = (real)(long)(current_milliseconds - last_milliseconds) / 1000.0f;
			last_milliseconds = current_milliseconds;

			csstrnzcpy(messagebuf, error_get(), NUMBEROF(messagebuf));
			messagebuf_offset_max = strlen(messagebuf);

			if (uploading_debug)
			{
				char textbuf[1024];

				if (upload_debug_get_output(textbuf, NUMBEROF(textbuf)))
				{
					csstrnzcat(messagebuf, textbuf, NUMBEROF(messagebuf));
				}
			}

			if (uploading_user_crash_input)
			{
				crash_user_input_update(messagebuf, NUMBEROF(messagebuf), &messagebuf_newline_count_to_skip);
				messagebuf_offset = crash_user_input_get_offset(messagebuf_newline_count_to_skip, &messagebuf_newline_count_to_skip, messagebuf, NUMBEROF(messagebuf));
				messagebuf_offset = PIN(messagebuf_offset, 0, messagebuf_offset_max);
			}

			{
				e_main_pregame_frame pregame_frame = _main_pregame_frame_crash_uploading;

				if (upload_complete)
				{
					pregame_frame = _main_pregame_frame_crash_done;
				}

				main_render_pregame(pregame_frame, &messagebuf[messagebuf_offset]);
				render_frame_present(NULL);
			}

			input_update();
			terminal_update(elapsed_dt);
			transport_global_update();

			if (uploading_debug && !upload_complete)
			{
				upload_complete = upload_debug_complete();
			}
		}

		{
			static bool return_to_application = false;

			while (!return_to_application)
			{
				__debugbreak();
			}
		}
#else
		if (game_state_debug_server_file_uploading_enabled())
		{
			upload_debug_create_crash_archive();
			crash_user_input_prompt();
			upload_debug_launch_tool();
		}
#endif

		x_recursion_lock = false;
	}
	else
	{
		static bool x_fatal_recursion_lock = false;

		if (!x_fatal_recursion_lock)
		{
			x_fatal_recursion_lock = true;

			error(_error_log, "halt_and_catch_fire: recursion lock triggered!");

#ifdef _XBOX
			while (!is_debugger_present())
			{
				__asm nop
			}
			__debugbreak();
#else
			exit(NONE);
#endif
		}
		else
		{
			error(_error_log, "### CATASTROPHIC ERROR: halt_and_catch_fire: recursion lock triggered while exiting! (Someone probably smashed memory all to bits)");
			abort();
		}
	}
}

void main_status(char const *status_type, char const *status_format, ...)
{
	long status_value_index = NONE;
	char status_data[k_main_status_data_length];

	match_assert(THIS_FILE, 1021, status_type!=NULL);

	{
		va_list argument_list;

		va_start(argument_list, status_format);
		if (status_format == NULL)
		{
			csstrnzcpy(status_data, "", NUMBEROF(status_data));
		}
		else
		{
			cvsnzprintf(status_data, NUMBEROF(status_data), status_format, argument_list);
		}
		va_end(argument_list);
	}

	for (long test_status_value_index = 0; test_status_value_index < NUMBEROF(g_status_values); test_status_value_index++)
	{
		s_main_status_value const *status_value = &g_status_values[test_status_value_index];

		if (strncmp(status_value->status_type, status_type, NUMBEROF(status_value->status_type)) == 0)
		{
			status_value_index = test_status_value_index;
			break;
		}
	}

	if (status_format == NULL)
	{
	}
	else if (status_value_index == NONE)
	{
		for (long test_status_value_index = 0; test_status_value_index < NUMBEROF(g_status_values); test_status_value_index++)
		{
			s_main_status_value *status_value = &g_status_values[test_status_value_index];

			if (csstrnlen(status_value->status_type, NUMBEROF(status_value->status_type)) == 0)
			{
				status_value_index = test_status_value_index;
				csstrnzcpy(status_value->status_type, status_type, NUMBEROF(status_value->status_type));
				break;
			}
		}
	}

	if (status_value_index != NONE)
	{
		s_main_status_value *status_value = &g_status_values[status_value_index];

		match_assert(THIS_FILE, 1083, strncmp(status_value->status_type, status_type, NUMBEROF(status_value->status_type))==0);

		if (status_format != NULL)
		{
			csstrnzcpy(status_value->status_data, status_data, NUMBEROF(status_value->status_data));
		}
		else
		{
			csstrnzcpy(status_value->status_type, "", NUMBEROF(status_value->status_type));
			csstrnzcpy(status_value->status_data, "", NUMBEROF(status_value->status_data));
		}
	}
}

void main_status_print(void)
{
	for (long status_value_index = 0; status_value_index < NUMBEROF(g_status_values); status_value_index++)
	{
		s_main_status_value const *status_value = &g_status_values[status_value_index];

		if (csstrnlen(status_value->status_type, NUMBEROF(status_value->status_type)) > 0)
		{
			console_printf("%s: %s", status_value->status_type, status_value->status_data);
		}
	}
}

void main_status_dump(void)
{
	error(_error_silent, "\nfatal error detected, current status was:");

	for (long status_value_index = 0; status_value_index < NUMBEROF(g_status_values); status_value_index++)
	{
		s_main_status_value const *status_value = &g_status_values[status_value_index];

		if (csstrnlen(status_value->status_type, NUMBEROF(status_value->status_type)) > 0)
		{
			error(_error_silent, "    %s: %s", status_value->status_type, status_value->status_data);
		}
	}
}

void main_print_version(void)
{
	console_printf(shell_get_version());

	{
		long minor_version_number = 0;
		e_language language = get_map_language();
		char const *language_name = get_language_display_name(language);
#ifdef _XBOX
		s_cache_file_header const *header = cache_files_get_header();

		minor_version_number = header->minor_version_number;
#endif
		console_printf("minor version %d cache file language %s", minor_version_number, language_name);
	}
}

void main_prepare_for_xlaunch_new_image(void)
{
	error(_error_silent, "preparing for XLaunchNewImage()...");
#ifdef _XBOX
	cache_files_copy_halt();
#endif
	saved_game_files_finish_pending_io();
}

void main_kick_startup_masking_sequence(bool starting_for_blocking_map_load)
{
	if (main_globals.startup_sequence)
	{
		if (starting_for_blocking_map_load)
		{
			input_kick();
		}

		c_static_string<256> movie_path;

		if (attract_mode_get_built_in_movie_path(_bink_intro_movie, &movie_path))
		{
			bink_playback_start(
				movie_path,
				(starting_for_blocking_map_load ? FLAG(_bink_playback_starting_before_a_map_load_bit) : 0) |
				(FLAG(_bink_playback_button_click_stops_movie_bit) |
				FLAG(_bink_playback_prevent_events_to_ui_bit) |
				FLAG(_bink_playback_dont_allow_skipping_if_filesystem_check_thread_is_active_bit) |
				FLAG(_bink_playback_unused7_bit) |
				FLAG(_bink_playback_mask_loading_times_bit)));
		}

		main_globals.startup_sequence = false;
	}
}

bool main_startup_sequence(void)
{
	bool suppress_main_menu_ui = false;

	if (main_globals.startup_sequence)
	{
		char const *command_line = shell_get_command_line();

		if (command_line != NULL && csstricmp(command_line, "xdemo") == 0)
		{
			error(_error_silent, "xbox command line= '%s'", command_line);
		}
		else
		{
			if (!bink_playback_active())
			{
				main_kick_startup_masking_sequence(false);
			}
			suppress_main_menu_ui = bink_playback_active();
		}

		input_abstraction_reset_controller_detection_timer();
		main_globals.startup_sequence = false;
	}

	return suppress_main_menu_ui;
}
