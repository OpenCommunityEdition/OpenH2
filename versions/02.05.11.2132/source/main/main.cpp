/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/stack_walk_windows.h"
#include "cseries/upload_debug.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_engine.h"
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
#include "main/console.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_render.h"
#include "main/main_time.h"
#include "networking/delivery/network_simulation.h"
#include "networking/network_game_globals.h"
#include "networking/network_globals.h"
#include "networking/tools/remote_command.h"
#include "networking/transport/transport.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_files_xbox.h"
#include "text/draw_string.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\main.cpp"

enum
{
	k_maximum_skip_ticks = 15
};

/* ---------- types */

struct s_main_globals
{
	bool exit_game;
	bool startup_sequence_done;
	bool reset_map;
	bool change_map;
	bool revert_map;
	bool unload_map;
	bool skip_cinematic;
	bool save_map;
	bool won_map;
	bool lost_map;
	bool halted_with_errors;
	bool roll_credits;
	bool save_core;
	bool load_core;
	bool switch_structure_bsp;
	short switch_to_structure_bsp_index;
	bool run_demos;
	bool time_stopped;
	bool start_time;
	bool skip_time;
	long skip_ticks;
	char core_file_name[64];
};

/* ---------- prototypes */

static void main_loop_enter(void);
static void main_loop_body(void);
static void main_loop_exit(void);
static void main_revert_map_private(void);
static void main_reset_map_private(void);
static void main_skip_cinematic_private(void);
static void main_skip_time_private(void);
static void main_save_map_private(void);
static void main_switch_structure_bsp_private(void);
static void main_lost_map_private(void);
static void main_won_map_private(void);
static void main_roll_credits_private(void);
static void main_load_core_private(void);
static void main_save_core_private(void);
static void main_run_demos_private(void);
static void main_start_time_private(void);

/* ---------- globals */

bool debug_console_pauses_game = true;
bool debug_no_drawing = false;

static s_main_globals main_globals;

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
	main_game_initialize();
	system_debug_memory("after main_game_initialize()");
	main_time_initialize();
	system_debug_memory("after main_time_initialize()");
	console_initialize();
	system_debug_memory("after console_initialize()");
	game_initialize();
	system_debug_memory("after game_initialize()");
	console_execute_initial_commands();
	system_debug_memory("after console_execute_initial_commands()");
	main_game_launch_default();
	system_debug_memory("after main_game_launch_default()");
	system_debug_memory("finished initialization, ready to launch main loop");
}

static void main_loop_body(void)
{
	if (game_in_editor())
	{
		main_game_change_update();

		if (main_globals.reset_map)
		{
			main_reset_map_private();
		}
		if (main_globals.start_time)
		{
			main_start_time_private();
		}
		if (main_globals.skip_time)
		{
			main_skip_time_private();
		}
	}
	else
	{
		if (main_globals.lost_map)
		{
			main_lost_map_private();
		}
		if (main_globals.won_map)
		{
			main_won_map_private();
		}
		if (main_globals.run_demos)
		{
			main_run_demos_private();
		}
		if (main_globals.unload_map)
		{
			main_game_unload();
		}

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
		if (main_globals.start_time)
		{
			main_start_time_private();
		}
		if (main_globals.skip_time)
		{
			main_skip_time_private();
		}
		if (main_globals.switch_structure_bsp)
		{
			main_switch_structure_bsp_private();
		}
		if (main_globals.save_map)
		{
			main_save_map_private();
		}
		if (main_globals.save_core)
		{
			main_save_core_private();
		}
		if (main_globals.load_core)
		{
			main_load_core_private();
		}
		if (main_globals.roll_credits)
		{
			main_roll_credits_private();
		}
	}

	profile_frame_start();
	profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_frame);
	input_update();
	input_abstraction_update();
	async_idle();
	shell_idle();
	tag_files_xbox_reload_changed_tags();
	cache_files_copy_do_work();
	async_statistics_display();

	if (!shell_application_is_paused())
	{
		real shell_seconds_elapsed = 0.0f;
		real world_seconds_elapsed = 0.0f;
		real game_seconds_elapsed = 0.0f;

		shell_seconds_elapsed = main_time_update();

		main_time_frame_rate_debug();
		terminal_update(shell_seconds_elapsed);
		console_update(shell_seconds_elapsed);
		telnet_console_process();
		remote_command_process();
		user_interface_update(shell_seconds_elapsed);
		bink_playback_update();
		network_receive();
		network_update();
		network_game_update();

		if (game_in_progress())
		{
			world_seconds_elapsed = main_time_halted() ? 0.0f : shell_seconds_elapsed;

			player_control_update(world_seconds_elapsed);
			network_game_process_input();
			network_send(1);
			network_receive();

			if (game_in_progress())
			{
				game_seconds_elapsed = game_time_update(world_seconds_elapsed);
				network_send(2);
				game_frame(game_seconds_elapsed);
				director_update(world_seconds_elapsed);
				observer_update(world_seconds_elapsed);
				rumble_update(world_seconds_elapsed);
				game_engine_update_non_deterministic(world_seconds_elapsed);
			}
		}
		else
		{
			network_send(0);
		}

		main_render(game_seconds_elapsed);
		sound_render();
	}

	profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_frame);
	profile_frame_end();
}

void telnet_console_process(void)
{
}

#ifdef TAG_BUILD
/* the Windows programs copy no cache files */
inline void cache_files_copy_do_work(void)
{
}
#endif

static void main_loop_exit(void)
{
	main_game_unload();
	game_dispose();
	console_dispose();
}

void main_loop_pregame_render(void)
{
	main_render_pregame();
	main_time_frame_rate_display();
	main_time_throttle();
	render_frame_present(NULL);
}

void main_exit_game(void)
{
	main_globals.exit_game = true;
}

void main_reset_map(void)
{
	main_globals.lost_map = false;
	main_globals.reset_map = true;
}

void main_revert_map(void)
{
	main_globals.lost_map = false;
	main_globals.revert_map = true;
}

void main_skip_cinematic(void)
{
	main_globals.switch_structure_bsp = false;
	main_globals.save_map = false;
	main_globals.skip_cinematic = true;
}

void main_skip_time(long ticks)
{
	if (ticks <= k_maximum_skip_ticks)
	{
		main_globals.skip_ticks = ticks;
		main_globals.skip_time = true;
	}
	else
	{
		error(_error_silent, "cannot skip more than 15 frames (half a second)");
	}
}

void main_save_map(void)
{
	main_globals.save_map = true;
	hud_autosave(true);
}

void main_won_map(void)
{
	main_globals.won_map = true;
}

void main_lost_map(void)
{
	main_globals.lost_map = true;
}

void main_save_core(void)
{
	main_save_core_name("core");
}

void main_save_core_name(char const *core_name)
{
	main_globals.save_core = true;
	csstrnzcpy(main_globals.core_file_name, core_name, sizeof(main_globals.core_file_name));
}

void main_load_core(void)
{
	main_load_core_name("core");
}

void main_load_core_name(char const *core_name)
{
	main_globals.load_core = true;
	csstrnzcpy(main_globals.core_file_name, core_name, sizeof(main_globals.core_file_name));
}

void main_switch_structure_bsp(short new_structure_bsp_index)
{
	scenario *scenario = global_scenario_get();

	if (new_structure_bsp_index < 0 || new_structure_bsp_index >= scenario->structure_bsp_references.count)
	{
		console_warning("tried to switch to invalid structure-bsp %d", new_structure_bsp_index);
	}
	else if (new_structure_bsp_index == global_structure_bsp_index)
	{
		console_warning("tried to switch to current structure-bsp %d", new_structure_bsp_index);
	}
	else
	{
		main_globals.switch_structure_bsp = true;
		main_globals.switch_to_structure_bsp_index = new_structure_bsp_index;
		hud_load(true);
	}
}

void main_run_demos(void)
{
#ifdef _XBOX
	main_globals.run_demos = true;
#endif
}

void main_roll_credits(void)
{
	main_menu_launch();
	main_globals.roll_credits = true;
}

static void main_revert_map_private(void)
{
	game_state_revert();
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
		main_revert_map();
	}
	main_globals.skip_cinematic = false;
}

static void main_skip_time_private(void)
{
	if (cinematic_in_progress())
	{
		real game_speed = game_time_get_speed();

		game_time_set_speed(1.0f);

		while (main_globals.skip_ticks > 0)
		{
			game_time_update(1.0f / 30.0f);
			main_globals.skip_ticks--;
		}

		game_time_set_speed(game_speed);
	}
	else
	{
		error(_error_silent, "time skipping doesn't work outside of cinematic start/stop...");
	}

	main_globals.skip_ticks = 0;
	main_globals.skip_time = false;
}

static void main_save_map_private(void)
{
	if (game_in_progress())
	{
		game_state_save();
	}

	hud_autosave(false);
	main_globals.save_map = false;
}

static void main_switch_structure_bsp_private(void)
{
	scenario_switch_structure_bsp(main_globals.switch_to_structure_bsp_index);
	main_globals.switch_structure_bsp = false;
	main_globals.switch_to_structure_bsp_index = NONE;
	hud_load(false);
}

static void main_lost_map_private(void)
{
	game_state_revert();
	main_globals.lost_map = false;
}

static void main_won_map_private(void)
{
	if (game_in_progress() && game_is_campaign())
	{
		game_options const *options = game_options_get();
		long level_number = campaign_level_name_to_level_number(options->map_name);

		if (options->game_mode == _game_mode_campaign && level_number != NONE)
		{
			for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
			{
				player_profile_save_level_completed(controller_index, level_number, options->campaign_difficulty);
			}
		}

		main_game_goto_next_level();
	}

	main_globals.won_map = false;
}

static void main_roll_credits_private(void)
{
	game_end_credits_start();
	main_globals.roll_credits = false;
}

static void main_load_core_private(void)
{
	if (game_in_progress())
	{
		game_state_load_core(main_globals.core_file_name);
		main_globals.load_core = false;
	}
}

static void main_save_core_private(void)
{
	if (game_in_progress())
	{
		game_state_save_core(main_globals.core_file_name);
		main_globals.save_core = false;
	}
}

static void main_run_demos_private(void)
{
	main_globals.run_demos = false;
	xbox_demos_launch();
}

void main_start_time(void)
{
	main_globals.start_time = true;
}

void main_stop_time(void)
{
	main_globals.time_stopped = true;
	main_globals.start_time = false;
}

bool main_time_halted(void)
{
	bool halted = main_globals.time_stopped;

	if (debug_console_pauses_game && console_is_active() && !game_is_networked())
	{
		halted = true;
	}

	return halted;
}

void main_events_reset(void)
{
	main_globals.switch_structure_bsp = false;
	main_globals.reset_map = false;
	main_globals.change_map = false;
	main_globals.revert_map = false;
	main_globals.unload_map = false;
	main_globals.skip_cinematic = false;
	main_globals.save_map = false;
	main_globals.won_map = false;
	main_globals.lost_map = false;
}

static void main_start_time_private(void)
{
	main_globals.time_stopped = false;
	main_time_reset();
	main_globals.start_time = false;
}

void main_halt_and_display_errors(void)
{
	main_globals.unload_map = true;
	main_globals.halted_with_errors = true;
}

bool main_halted_with_errors(void)
{
	return main_globals.halted_with_errors;
}

void main_halt_and_catch_fire(void)
{
	static bool x_recursion_lock = false;

	if (!x_recursion_lock)
	{
#ifdef _XBOX
		char messagebuf[8192];
#endif
		bool uploading_debug = false;
		bool upload_complete = false;
#ifdef _XBOX
		bool uploading_files = false;
		bool files_uploaded = false;
#endif

		x_recursion_lock = true;

		draw_string_reset_state();
		rasterizer_reset_state();
		input_clear_all_rumblers();
		x_recursion_lock = true;

#ifdef _XBOX
		if (game_state_debug_server_file_uploading_enabled())
		{
			uploading_debug = upload_debug_start();
			uploading_files = game_state_backups_upload_to_debug_server();
		}

		while (!is_debugger_present())
		{
			csstrnzcpy(messagebuf, error_get(), NUMBEROF(messagebuf));

			if (uploading_debug)
			{
				char textbuf[1024];

				if (upload_debug_get_output(textbuf, NUMBEROF(textbuf)))
				{
					csstrnzcat(messagebuf, textbuf, NUMBEROF(messagebuf));
				}
			}

			if (uploading_files)
			{
				char textbuf[1024];

				sprintf(textbuf, "\r\nuploading game state backups to server... %s", files_uploaded ? " done!" : "");
				csstrnzcat(messagebuf, textbuf, NUMBEROF(messagebuf));
			}

			main_render_blank_frame(_main_blank_frame_crash, messagebuf, NONE, 0);
			render_frame_present(NULL);
			input_update();
			transport_global_update();

			if (uploading_debug && !upload_complete)
			{
				upload_complete = upload_debug_complete();
			}

			if (uploading_files && !files_uploaded)
			{
				files_uploaded = game_state_backups_upload_complete();
			}
		}
#else
		uploading_debug = upload_debug_start();
		while (uploading_debug && !upload_complete)
		{
			upload_complete = upload_debug_complete();
		}
#endif

		x_recursion_lock = false;
	}
	else
	{
		error(_error_delayed, "halt_and_catch_fire: recursion lock triggered!");

#ifdef _XBOX
		while (true)
		{
			__asm nop
		}
#else
		exit(-1);
#endif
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
		match_vassert(THIS_FILE, 835, false, "asserting on command");
	}
	else if (csstricmp(str, "now") == 0)
	{
		*(char const **)NULL = "chucky was here!  NULL belongs to me!!!!!";
	}
}

void main_print_version(void)
{
	console_printf(shell_get_version());
}

void main_prepare_for_xlaunch_new_image(void)
{
	error(_error_silent, "preparing for XLaunchNewImage()...");
	saved_game_files_take_mutex();
#ifdef _XBOX
	cache_files_copy_halt();
#endif
}

bool main_startup_sequence(void)
{
	bool suppress_main_menu_ui = false;

	if (!main_globals.startup_sequence_done)
	{
		char const *command_line = shell_get_command_line();

		if (command_line != NULL && csstricmp(command_line, "xdemo") == 0)
		{
			error(_error_silent, "xbox command line= '%s'", command_line);
		}
		else
		{
			bink_playback_start(attract_mode_get_localized_movie_path(3), 0xE6);
			suppress_main_menu_ui = bink_playback_active();
		}

		input_abstraction_reset_controller_detection_timer();
		main_globals.startup_sequence_done = true;
	}

	return suppress_main_menu_ui;
}
