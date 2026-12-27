#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"

#include "cseries/debug_memory.h"
#include "cseries/profile.h"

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
#include "interface/terminal.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_render.h"
#include "main/main_time.h"
#include "main/map_manager.h"
#include "memory/static_arrays.h"
#include "physics/collision_usage.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_manager.h"
#include "text/font_group.h"

#include <windows.h>

#include "architect/h2alang/h2alang.h"

#ifndef TAG_BUILD
#include "achievements/achievement_manager.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/progress.h"
#include "cseries/upload_debug.h"
#include "interface/attract_mode.h"
#include "interface/hud.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_loading.h"
#include "networking/tools/remote_command.h"
#include "networking/tools/xbox_connection_manager.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "text/draw_string.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main.cpp"

#ifndef TAG_BUILD
enum
{
	k_main_status_type_length = 256,
	k_main_status_data_length = 512,
	k_maximum_main_status_values = 32
};
#endif

/* ---------- types */

struct s_main_globals
{
	unsigned long load_complete_start_time;
	bool load_complete_pending;
	bool startup_sequence;
	bool startup_sequence_started;
	bool halted_with_errors;
	bool exit_game;
	bool save_core;
	bool save_rally_point;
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
	bool unknown4F; /* it has a function to set and one to get it, which nothing calls */
	short switch_to_structure_bsp_index;
	bool cinematic_sound_sync_in_progress;
	bool cinematic_sound_sync_completed;
	bool save_map_silently;
	bool volatile debug_no_drawing_active;
	bool main_loop_running;
};

#ifndef TAG_BUILD
struct s_main_status_value
{
	char status_type[k_main_status_type_length];
	char status_data[k_main_status_data_length];
};
#endif

class c_main_thread
{
public:
	c_main_thread();
	~c_main_thread();
};

class c_localization_override_sub
{
public:
	virtual void pad_00(void) = 0; virtual void pad_01(void) = 0; virtual void pad_02(void) = 0; virtual void pad_03(void) = 0; virtual void pad_04(void) = 0;
	virtual void pad_05(void) = 0; virtual void pad_06(void) = 0; virtual void pad_07(void) = 0; virtual void pad_08(void) = 0; virtual void pad_09(void) = 0;
	virtual void pad_0a(void) = 0; virtual void pad_0b(void) = 0; virtual void pad_0c(void) = 0; virtual void pad_0d(void) = 0; virtual void pad_0e(void) = 0;
	virtual void pad_0f(void) = 0; virtual void pad_10(void) = 0; virtual void pad_11(void) = 0; virtual void pad_12(void) = 0; virtual void pad_13(void) = 0;
	virtual void pad_14(void) = 0; virtual void pad_15(void) = 0; virtual void pad_16(void) = 0; virtual void pad_17(void) = 0; virtual void pad_18(void) = 0;
	virtual void pad_19(void) = 0; virtual void pad_1a(void) = 0; virtual void pad_1b(void) = 0; virtual void pad_1c(void) = 0; virtual void pad_1d(void) = 0;
	virtual void pad_1e(void) = 0; virtual void pad_1f(void) = 0; virtual void pad_20(void) = 0; virtual void pad_21(void) = 0; virtual void pad_22(void) = 0;
	virtual void pad_23(void) = 0; virtual void pad_24(void) = 0; virtual void pad_25(void) = 0; virtual void pad_26(void) = 0; virtual void pad_27(void) = 0;
	virtual void pad_28(void) = 0; virtual void pad_29(void) = 0; virtual void pad_2a(void) = 0; virtual void pad_2b(void) = 0; virtual void pad_2c(void) = 0;
	virtual void pad_2d(void) = 0; virtual void pad_2e(void) = 0; virtual void pad_2f(void) = 0; virtual void pad_30(void) = 0; virtual void pad_31(void) = 0;
	virtual void pad_32(void) = 0; virtual void pad_33(void) = 0; virtual void pad_34(void) = 0; virtual void pad_35(void) = 0; virtual void pad_36(void) = 0;
	virtual void pad_37(void) = 0; virtual void pad_38(void) = 0; virtual void pad_39(void) = 0; virtual void pad_3a(void) = 0; virtual void pad_3b(void) = 0;
	virtual void pad_3c(void) = 0; virtual void pad_3d(void) = 0; virtual void pad_3e(void) = 0; virtual void pad_3f(void) = 0; virtual void pad_40(void) = 0;
	virtual void pad_41(void) = 0; virtual void pad_42(void) = 0; virtual void pad_43(void) = 0; virtual void pad_44(void) = 0; virtual void pad_45(void) = 0;
	virtual void pad_46(void) = 0; virtual void pad_47(void) = 0; virtual void pad_48(void) = 0; virtual void pad_49(void) = 0; virtual void pad_4a(void) = 0;
	virtual void pad_4b(void) = 0; virtual void pad_4c(void) = 0; virtual void pad_4d(void) = 0; virtual void pad_4e(void) = 0; virtual void pad_4f(void) = 0;
	virtual void pad_50(void) = 0; virtual void pad_51(void) = 0; virtual void pad_52(void) = 0; virtual void pad_53(void) = 0; virtual void pad_54(void) = 0;
	virtual void pad_55(void) = 0; virtual void pad_56(void) = 0; virtual void pad_57(void) = 0; virtual void pad_58(void) = 0; virtual void pad_59(void) = 0;
	virtual void pad_5a(void) = 0; virtual void pad_5b(void) = 0; virtual void pad_5c(void) = 0; virtual void pad_5d(void) = 0; virtual void pad_5e(void) = 0;
	virtual void pad_5f(void) = 0; virtual void pad_60(void) = 0; virtual void pad_61(void) = 0; virtual void pad_62(void) = 0; virtual void pad_63(void) = 0;
	virtual void pad_64(void) = 0; virtual void pad_65(void) = 0; virtual void pad_66(void) = 0; virtual void pad_67(void) = 0; virtual void pad_68(void) = 0;
	virtual void pad_69(void) = 0; virtual void pad_6a(void) = 0; virtual void pad_6b(void) = 0; virtual void pad_6c(void) = 0; virtual void pad_6d(void) = 0;
	virtual void pad_6e(void) = 0; virtual void pad_6f(void) = 0; virtual void pad_70(void) = 0; virtual void pad_71(void) = 0; virtual void pad_72(void) = 0;
	virtual void pad_73(void) = 0; virtual void pad_74(void) = 0; virtual void pad_75(void) = 0; virtual void pad_76(void) = 0; virtual void pad_77(void) = 0;
	virtual void pad_78(void) = 0; virtual void pad_79(void) = 0; virtual void pad_7a(void) = 0; virtual void pad_7b(void) = 0; virtual void pad_7c(void) = 0;
	virtual void pad_7d(void) = 0; virtual void pad_7e(void) = 0; virtual void pad_7f(void) = 0; virtual void pad_80(void) = 0; virtual void pad_81(void) = 0;
	virtual void pad_82(void) = 0; virtual void pad_83(void) = 0; virtual void pad_84(void) = 0; virtual void pad_85(void) = 0; virtual void pad_86(void) = 0;
	virtual void pad_87(void) = 0; virtual void pad_88(void) = 0; virtual void pad_89(void) = 0; virtual void pad_8a(void) = 0; virtual void pad_8b(void) = 0;
	virtual void pad_8c(void) = 0; virtual void pad_8d(void) = 0; virtual void pad_8e(void) = 0; virtual void pad_8f(void) = 0; virtual void pad_90(void) = 0;
	virtual void pad_91(void) = 0; virtual void pad_92(void) = 0; virtual void pad_93(void) = 0; virtual void pad_94(void) = 0;
	virtual void call_4a8(void) = 0;
};

class c_localization_override
{
public:
	virtual void pad_00(void) = 0; virtual void pad_01(void) = 0; virtual void pad_02(void) = 0;
	virtual void on_event(long event_id) = 0;
	virtual void pad_04(void) = 0; virtual void pad_05(void) = 0; virtual void pad_06(void) = 0; virtual void pad_07(void) = 0; virtual void pad_08(void) = 0; virtual void pad_09(void) = 0;
	virtual c_localization_override_sub *get_sub(void) = 0;
	virtual void pad_0b(void) = 0; virtual void pad_0c(void) = 0; virtual void pad_0d(void) = 0; virtual void pad_0e(void) = 0; virtual void pad_0f(void) = 0;
	virtual void pad_10(void) = 0; virtual void pad_11(void) = 0; virtual void pad_12(void) = 0; virtual void pad_13(void) = 0; virtual void pad_14(void) = 0;
	virtual void pad_15(void) = 0; virtual void pad_16(void) = 0; virtual void pad_17(void) = 0; virtual void pad_18(void) = 0; virtual void pad_19(void) = 0;
	virtual void pad_1a(void) = 0; virtual void pad_1b(void) = 0; virtual void pad_1c(void) = 0; virtual void pad_1d(void) = 0; virtual void pad_1e(void) = 0;
	virtual void pad_1f(void) = 0; virtual void pad_20(void) = 0; virtual void pad_21(void) = 0; virtual void pad_22(void) = 0; virtual void pad_23(void) = 0;
	virtual void pad_24(void) = 0; virtual void pad_25(void) = 0; virtual void pad_26(void) = 0; virtual void pad_27(void) = 0; virtual void pad_28(void) = 0;
	virtual void pad_29(void) = 0; virtual void pad_2a(void) = 0; virtual void pad_2b(void) = 0; virtual void pad_2c(void) = 0; virtual void pad_2d(void) = 0;
	virtual void pad_2e(void) = 0; virtual void pad_2f(void) = 0; virtual void pad_30(void) = 0; virtual void pad_31(void) = 0; virtual void pad_32(void) = 0;
	virtual void pad_33(void) = 0; virtual void pad_34(void) = 0; virtual void pad_35(void) = 0; virtual void pad_36(void) = 0; virtual void pad_37(void) = 0;
	virtual void pad_38(void) = 0; virtual void pad_39(void) = 0; virtual void pad_3a(void) = 0; virtual void pad_3b(void) = 0; virtual void pad_3c(void) = 0;
	virtual void pad_3d(void) = 0; virtual void pad_3e(void) = 0; virtual void pad_3f(void) = 0; virtual void pad_40(void) = 0; virtual void pad_41(void) = 0;
	virtual void pad_42(void) = 0; virtual void pad_43(void) = 0; virtual void pad_44(void) = 0; virtual void pad_45(void) = 0; virtual void pad_46(void) = 0;
	virtual void pad_47(void) = 0; virtual void pad_48(void) = 0; virtual void pad_49(void) = 0; virtual void pad_4a(void) = 0; virtual void pad_4b(void) = 0;
	virtual void pad_4c(void) = 0; virtual void pad_4d(void) = 0; virtual void pad_4e(void) = 0; virtual void pad_4f(void) = 0; virtual void pad_50(void) = 0;
	virtual void pad_51(void) = 0; virtual void pad_52(void) = 0; virtual void pad_53(void) = 0; virtual void pad_54(void) = 0; virtual void pad_55(void) = 0;
	virtual void pad_56(void) = 0; virtual void pad_57(void) = 0; virtual void pad_58(void) = 0; virtual void pad_59(void) = 0; virtual void pad_5a(void) = 0;
	virtual void call_2d8(long a, long b) = 0;
	virtual void pad_5c(void) = 0; virtual void pad_5d(void) = 0;
	virtual void call_2f0(void) = 0;
};

extern void (*g_async_profile_begin)(char const *name);
extern void (*g_async_profile_end)(void);

class c_telemetry_zone
{
public:
	c_telemetry_zone(char const *name)
	{
		if (g_async_profile_begin != NULL)
		{
			g_async_profile_begin(name);
		}
	}

	~c_telemetry_zone()
	{
		if (g_async_profile_end != NULL)
		{
			g_async_profile_end();
		}
	}
};

/* ---------- external declarations */

struct ID3D11Device;

#ifdef profile_enter
#undef profile_enter
#endif
#ifdef profile_exit
#undef profile_exit
#endif
#ifdef memset
#undef memset
#endif
void profile_enter(wchar_t const *name);
void profile_exit(void);
void telnet_console_process(void);
void stack_walk(short ignore_count);
void sound_cache_idle(void);
unsigned long network_time_get(void);
void player_control_update(real world_seconds_elapsed, real game_seconds_elapsed, long game_ticks_elapsed);
void game_state_save(bool a, bool b);
void shell_idle_and_update(void);
void *shell_get_game_engine(void);
bool shell_has_external_host(void);
void game_state_unknown_180cf80f0(void);
void h2a2_sub_180cd6d50(void);
void main_unknown_180d4f080(void);
void main_unknown_180dbe420(void);
void main_unknown_180cf9af0(void);
void main_unknown_180d5edb0(void);
void main_unknown_180ce4e80(void);
void main_unknown_180fe4d90(void);
void scripted_player_effect_screen_fade_in(real a, real b, real c, short d);
void halo_frame_interpolator_update_delta(void);
long network_check_181049660(void);
bool network_initialized(void);
void rasterizer_crash_gpu(void);
ID3D11Device **rasterizer_get_d3d_device(void);

extern bool g_h2a2_movie_needs_resume;
extern bool g_h2a2_movie_1835f7348;
extern bool g_h2a2_movie_1835f7223;
extern void (*g_h2a_callback_182dd6510)(bool);
extern void *g_h2a_callback_182dd6518;
extern __int64 g_183576c90;

/* ---------- prototypes */

void main_loop_enter(void);
void main_loop_body(void);
void main_loop_exit(void);
static void main_events_process(void);
static void main_reset_map_private(void);
static void main_switch_structure_bsp_private(void);

/* ---------- globals */

bool debug_no_drawing = false;
bool check_system_heap = false;
bool force_crash_uploads = false;
static bool main_debug_flags[1];
static long main_game_update_phase = 0;
static void (*main_loop_enter_callback)(void) = NULL;
static void (*main_game_update_callback)(char const *) = NULL;
static void (*main_loop_exit_callback)(void) = NULL;
static bool main_suppress_game_ticks = false;
static_assert(offsetof(s_main_globals, core_file_name) == 0x0C);
static_assert(offsetof(s_main_globals, switch_to_structure_bsp_index) == 0x56);
static_assert(offsetof(s_main_globals, main_loop_running) == 0x5C);
static_assert(sizeof(s_main_globals) == 0x60);

static s_main_globals main_globals = {};
bool debug_console_pauses_game = true;
static bool main_first_unattended_update = true;
static real main_unattended_seconds = 0.0f;

/* ---------- code */

void main_debug_flag_set(long index, bool value)
{
	main_debug_flags[index] = value;
}

bool main_debug_flag_get(long index)
{
	return main_debug_flags[index];
}

void main_cinematic_sound_sync_begin(void)
{
	match_vassert(THIS_FILE, 304, campaign_cinematic_in_progress(), "cinematic_in_progress_not_main_menu()");

	main_globals.cinematic_sound_sync_in_progress = true;
	main_globals.cinematic_sound_sync_completed = false;
}

bool main_cinematic_sound_sync_in_progress(void)
{
	if (main_globals.cinematic_sound_sync_in_progress)
	{
		match_assert(THIS_FILE, 314, !main_globals.cinematic_sound_sync_completed);
	}

	return main_globals.cinematic_sound_sync_in_progress;
}

bool main_cinematic_sound_sync_completed(void)
{
	if (main_globals.cinematic_sound_sync_completed)
	{
		match_assert(THIS_FILE, 324, !main_globals.cinematic_sound_sync_in_progress);
	}

	return main_globals.cinematic_sound_sync_completed;
}

void main_loop(void)
{
	main_loop_enter();
	while (!main_globals.exit_game)
	{
		profile_enter(L"main_loop_body");
		main_loop_body();
		profile_exit();
	}
	main_loop_exit();
}

void main_loop_enter(void)
{
	main_globals.startup_sequence = true;
	main_globals.startup_sequence_started = false;

	main_loading_initialize();
	system_debug_memory_internal("after main_loading_initialize()", THIS_FILE, 223);
	main_game_initialize();
	system_debug_memory_internal("after main_game_initialize()", THIS_FILE, 225);
	main_time_initialize();
	system_debug_memory_internal("after main_time_initialize()", THIS_FILE, 227);
	console_initialize();
	system_debug_memory_internal("after console_initialize()", THIS_FILE, 229);
	game_initialize();
	system_debug_memory_internal("after game_initialize()", THIS_FILE, 231);
	console_execute_initial_commands();
	system_debug_memory_internal("after console_execute_initial_commands()", THIS_FILE, 233);

	if (!shell_get_game_engine())
	{
		g_map_manager.initialize();
		g_map_manager.start_map_synchronize();
		system_debug_memory_internal("after starting map manager synchronize()", THIS_FILE, 239);
	}

	if (main_loop_enter_callback != NULL)
	{
		main_loop_enter_callback();
	}

	system_debug_memory_internal("finished initialization, ready to launch main loop", THIS_FILE, 243);
}

void main_loop_body(void)
{
	if (main_globals.load_complete_pending)
	{
		if ((real)(unsigned long)(system_milliseconds() - main_globals.load_complete_start_time) / 1000.0f > 2.0f)
		{
			main_globals.load_complete_pending = false;
			((c_localization_override *)shell_get_game_engine())->on_event(1);
			scripted_player_effect_screen_fade_in(0.0f, 0.0f, 0.0f, 20);
		}
	}

	c_main_thread guard;
	long tick_count = main_time_get_elapsed_ticks();
	static long const tick_limit = main_time_get_tick_limit_factor();

	if (!campaign_cinematic_in_progress())
	{
		main_globals.cinematic_sound_sync_completed = false;
	}
	main_globals.cinematic_sound_sync_in_progress = false;

	bool override_active = (g_h2a_callback_182dd6518 != NULL && game_in_progress() && game_time_get() > 1);

	{
		c_telemetry_zone zone("first_run_A");

		if (game_in_editor())
		{
			c_telemetry_zone editor_zone("game_in_editor");

			if (!main_game_change_update())
			{
				return;
			}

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
			if (main_globals.save_rally_point)
			{
				main_globals.save_rally_point = false;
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
			c_telemetry_zone game_zone("main_game_launch_default");

			main_game_launch_default();
			if (!main_game_change_update())
			{
				return;
			}

			main_events_process();
		}
	}

	if (main_time_was_reset())
	{
		main_time_clear_reset();
		return;
	}

	{
		c_telemetry_zone zone("first_run_B");
		collision_log_begin_frame();
	}

	bool deferred_input = shell_has_external_host();
	if (!deferred_input)
	{
		if (g_async_profile_begin != NULL)
		{
			g_async_profile_begin("input_update");
		}
		input_update();
		if (!main_time_is_throttled())
		{
			input_abstraction_update();
		}
		if (g_async_profile_end != NULL)
		{
			g_async_profile_end();
		}
	}

	{
		if (g_async_profile_begin != NULL)
		{
			g_async_profile_begin("first_run");
		}
		{
			c_telemetry_zone zone2("first_run_C");

			main_globals.main_loop_running = true;
			saved_game_files_update();
			global_preferences_update();
			font_idle();
			async_idle();
			shell_idle_and_update();
			errors_idle();
			cache_files_copy_do_work();
			main_loading_idle();
			async_statistics_display();
			g_map_manager.map_synchronize_process(true);
			main_verify_memory();
		}
		if (g_async_profile_end != NULL)
		{
			g_async_profile_end();
		}
	}

	bool override_rendered = false;

	if (!shell_application_is_paused())
	{
		real shell_seconds_elapsed = 0.0f;
		real world_seconds_elapsed = 0.0f;
		real game_seconds_elapsed = 0.0f;
		long game_ticks_elapsed = 0;

		shell_seconds_elapsed = main_time_update(false, 0.0f);
		world_seconds_elapsed = main_time_halted() ? 0.0f : shell_seconds_elapsed;

		if (deferred_input)
		{
			if (g_async_profile_begin != NULL)
			{
				g_async_profile_begin("input_update");
			}
			input_update();
			if (!main_time_is_throttled())
			{
				input_abstraction_update();
			}
			if (g_async_profile_end != NULL)
			{
				g_async_profile_end();
			}
		}

		{
			if (g_async_profile_begin != NULL)
			{
				g_async_profile_begin("debug_update");
			}
			main_time_frame_rate_debug();
			terminal_update(world_seconds_elapsed);
			console_update(world_seconds_elapsed);
			telnet_console_process();
			xbox_connection_update();
			remote_command_process();
			debug_menu_update();
			if (g_async_profile_end != NULL)
			{
				g_async_profile_end();
			}
		}

		main_unknown_180d4f080();

		if (!main_time_is_throttled())
		{
			if (g_async_profile_begin != NULL)
			{
				g_async_profile_begin("user_interface_update");
			}
			user_interface_update(shell_seconds_elapsed);
			bink_playback_update();
			if (g_async_profile_end != NULL)
			{
				g_async_profile_end();
			}
		}

		{
			if (g_async_profile_begin != NULL)
			{
				g_async_profile_begin("network_update");
			}
			if (shell_get_game_engine() && network_initialized() && network_check_181049660())
			{
				static unsigned long last_log_milliseconds = system_milliseconds();
				if (system_milliseconds() - last_log_milliseconds > 1000)
				{
					NETWORK_EVENT(_network_event_level_verbose, ("h2a2: network_update network_time_get(%d)", network_time_get()));
					last_log_milliseconds = system_milliseconds();
				}
			}
			network_receive();
			network_update();
			simulation_update();
			network_life_cycle_update();
			if (g_async_profile_end != NULL)
			{
				g_async_profile_end();
			}
		}

		if (simulation_in_progress())
		{
			if (shell_command_line_flag_is_set(_shell_command_line_flag_unknown18))
			{
				if (main_first_unattended_update)
				{
					main_first_unattended_update = false;
				}
				else
				{
					main_unattended_seconds += world_seconds_elapsed;
				}

				if (main_unattended_seconds > 20.0f)
				{
					main_globals.exit_game = true;
				}
			}

			game_time_update(world_seconds_elapsed, &game_seconds_elapsed, &game_ticks_elapsed);
			player_control_update(world_seconds_elapsed, game_seconds_elapsed, game_ticks_elapsed);

			if (main_suppress_game_ticks)
			{
				game_ticks_elapsed = 0;
			}
			else if (game_ticks_elapsed > 0)
			{
				memset(&g_183576c90, 0, 16);
			}

			if (main_game_update_callback != NULL)
			{
				main_game_update_callback("before game_update");
			}

			main_game_update_phase = 0x11;
			game_update(game_ticks_elapsed, &game_seconds_elapsed);
			main_game_update_phase = 0;
			network_send();

			{
				if (g_async_profile_begin != NULL)
				{
					g_async_profile_begin("game_frame");
				}
				if (game_seconds_elapsed > 0.0f)
				{
					game_frame(game_seconds_elapsed);
				}
				if (g_async_profile_end != NULL)
				{
					g_async_profile_end();
				}
			}

			{
				if (g_async_profile_begin != NULL)
				{
					g_async_profile_begin("halo_frame_interpolator_update_delta");
				}
				halo_frame_interpolator_update_delta();
				if (g_async_profile_end != NULL)
				{
					g_async_profile_end();
				}
			}

			{
				if (g_async_profile_begin != NULL)
				{
					g_async_profile_begin("director_update");
				}
				director_update(world_seconds_elapsed);
				if (g_async_profile_end != NULL)
				{
					g_async_profile_end();
				}
			}

			{
				if (g_async_profile_begin != NULL)
				{
					g_async_profile_begin("observer_update");
				}
				observer_update(world_seconds_elapsed);
				if (g_async_profile_end != NULL)
				{
					g_async_profile_end();
				}
			}

			if (g_h2a_callback_182dd6510 != NULL)
			{
				override_rendered = true;
				g_h2a_callback_182dd6510(!main_time_is_throttled() && override_active);
			}

			{
				if (g_async_profile_begin != NULL)
				{
					g_async_profile_begin("vibration_update");
				}
				rumble_update(world_seconds_elapsed);
				if (g_async_profile_end != NULL)
				{
					g_async_profile_end();
				}
			}
		}
		else
		{
			simulation_update_pregame();
			network_send();
			rumble_clear_all_now();
		}

		achievement_manager::get()->update();

		if (simulation_in_progress())
		{
			main_unknown_180cf9af0();
		}

		if (!main_time_is_throttled())
		{
			if (!shell_command_line_flag_is_set(_shell_command_line_flag_no_sound) && !override_active)
			{
				sound_render();
			}

			if (g_h2a_callback_182dd6510 != NULL && !override_rendered)
			{
				override_rendered = true;
				g_h2a_callback_182dd6510(override_active);
			}

			unsigned long render_milliseconds = system_milliseconds();
			if (!override_rendered)
			{
				main_render();
			}
			render_milliseconds = system_milliseconds() - render_milliseconds;

			if (!shell_command_line_flag_is_set(_shell_command_line_flag_no_sound) && !override_active)
			{
				sound_cache_idle();
			}

			if (main_cinematic_sound_sync_in_progress())
			{
				main_globals.cinematic_sound_sync_in_progress = false;
				main_globals.cinematic_sound_sync_completed = true;
				main_time_advance(render_milliseconds);
			}
		}
		else
		{
			rumble_clear_all_now();
		}
	}

	main_verify_memory();
	main_unknown_180dbe420();

	if (main_loop_exit_callback != NULL)
	{
		main_loop_exit_callback();
	}
}

void main_loop_exit(void)
{
	main_globals.main_loop_running = false;
	main_game_unload(NULL);
	game_dispose();
	console_dispose();
	main_loading_dispose();
}

void main_loop_pregame(e_main_pregame_frame pregame_frame, char const *text)
{
#ifndef TAG_BUILD
	if (!network_loading_initialized())
	{
		network_receive();
		network_update();
		network_send();
	}

#endif
	if (pregame_frame != _main_pregame_frame_none && pregame_frame != _main_pregame_frame_loading_debug)
	{
		main_render_pregame(pregame_frame, text);
		main_time_throttle();
		render_frame_present(NULL);
	}
}

void main_loop_blocking_load(real progress)
{
#ifndef TAG_BUILD
	if (!network_loading_initialized())
	{
		network_receive();
		network_update();
		network_send();
	}

#endif
	main_render_blocking_load(progress);
	main_time_throttle();
	render_frame_present(NULL);
}

void main_exit_game(void)
{
	main_globals.exit_game = true;
	c_localization_override *override_interface = (c_localization_override *)shell_get_game_engine();
	if (override_interface != NULL)
	{
		override_interface->on_event(10);
	}
}

bool main_exit_game_pending(void)
{
	return main_globals.exit_game;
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

void main_save_and_exit_unknown(void)
{
	main_globals.save_map_and_exit = true;
}

void main_unknown4F_set(bool value)
{
	main_globals.unknown4F = value;
}

bool main_unknown4F_get(void)
{
	return main_globals.unknown4F;
}

void main_skip_cinematic(void)
{
	main_globals.switch_structure_bsp = false;
	main_globals.save_map = false;
	main_globals.skip_cinematic = true;
	g_h2a2_movie_needs_resume = true;
	if (g_h2a2_movie_1835f7348)
	{
		g_h2a2_movie_1835f7223 = true;
		g_h2a2_movie_1835f7348 = false;
	}
}

bool main_save_map_pending(void)
{
	return main_globals.save_map;
}

void main_save_map(void)
{
#ifndef TAG_BUILD
	main_globals.save_map = true;
	hud_autosave(true);
#endif
}

void main_save_map_unknown_set(bool value)
{
	main_globals.save_map_silently = value;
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

void main_save_rally_point(char const *name)
{
	main_globals.save_rally_point = true;
	main_globals.core_file_name.set(name);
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
#ifndef TAG_BUILD
			hud_load(false);
#endif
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
#ifndef TAG_BUILD
		hud_load(true);
#endif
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

static void main_reset_map_private(void)
{
	if (game_in_progress() && !game_time_get_paused())
	{
		h2a2_sub_180cd6d50();
		c_localization_override *override_interface = (c_localization_override *)shell_get_game_engine();
		if (override_interface != NULL)
		{
			override_interface->call_2f0();
			override_interface->call_2d8(0, 0);
		}
		main_game_reset_map();
		main_globals.reset_map = false;
	}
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
		error(_error_log, "### ERROR main_switch_structure_bsp() failed for '%S' bsp %d, must abort game", game_options_get()->scenario_path, main_globals.switch_to_structure_bsp_index);
		main_game_load_panic();
	}

	main_globals.switch_structure_bsp = false;
	main_globals.switch_to_structure_bsp_index = NONE;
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
	g_h2a2_movie_needs_resume = false;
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
		main_globals.ui_saving_files)
	{
		events_pending = true;
	}

	return events_pending;
}

static void main_events_process(void)
{
	c_telemetry_zone zone("main_events_process");

	if (main_globals.skip_cinematic)
	{
		c_telemetry_zone skip_zone("main_skip_cinematic_private");
		if (cinematic_can_be_skipped())
		{
			main_revert_map_scripting();
			main_globals.keep_playing_cinematic_outros_on_revert = false;
		}
		main_globals.skip_cinematic = false;
	}

	if (main_globals.revert_map)
	{
		c_telemetry_zone revert_zone("main_revert_map_private");
		unsigned long revert_flags = 0;

		SET_FLAG(revert_flags, _game_state_revert_by_scripting_bit, main_globals.reverted_by_scripting);
		SET_FLAG(revert_flags, _game_state_revert_keep_playing_cinematic_outros_bit, main_globals.keep_playing_cinematic_outros_on_revert);

		if (main_globals.switch_structure_bsp)
		{
			main_globals.switch_structure_bsp = false;
			main_globals.switch_to_structure_bsp_index = NONE;
		}

		game_state_revert(revert_flags);
		game_state_unknown_180cf80f0();
		h2a2_sub_180cd6d50();
		c_localization_override *override_interface = (c_localization_override *)shell_get_game_engine();
		if (override_interface != NULL)
		{
			override_interface->call_2f0();
			override_interface->call_2d8(0, 0);
		}

		main_globals.reverted_by_scripting = false;
		main_globals.keep_playing_cinematic_outros_on_revert = false;
		main_globals.revert_map = false;
	}

	if (main_globals.reset_map)
	{
		c_telemetry_zone reset_zone("main_reset_map_private");
		main_reset_map_private();
	}

	if (main_globals.switch_structure_bsp)
	{
		c_telemetry_zone bsp_zone("main_switch_structure_bsp_private");
		main_switch_structure_bsp_private();
	}

	if (main_globals.save_map)
	{
		c_telemetry_zone save_zone("main_save_map_private");
		if (game_in_progress())
		{
			if (shell_get_game_engine() != NULL)
			{
				((c_localization_override *)shell_get_game_engine())->get_sub()->call_4a8();
			}
			game_state_save(main_globals.save_map_silently, true);
			main_globals.save_map_silently = false;
		}

		hud_autosave(false);
		main_globals.save_map = false;
	}

	if (main_globals.save_map_and_exit)
	{
		c_telemetry_zone save_exit_zone("main_save_map_and_exit_private");
		if (!main_globals.unknown4F)
		{
			user_interface_networking_set_xbox_voluntarily_left_session(true);
		}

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

	if (main_globals.save_core)
	{
		c_telemetry_zone save_core_zone("main_save_core_private");
		if (game_in_progress())
		{
			game_state_save_core(main_globals.core_file_name.get_string());
			main_globals.save_core = false;
		}
	}

	if (main_globals.save_rally_point)
	{
		c_telemetry_zone rally_zone("main_save_rally_point_private");
		if (game_in_progress())
		{
			main_unknown_180d5edb0();
			game_state_save_core(main_globals.core_file_name.get_string());
			main_globals.save_rally_point = false;
		}
	}

	if (main_globals.load_core)
	{
		c_telemetry_zone load_core_zone("main_load_core_private");
		if (game_in_progress())
		{
			game_state_load_core(main_globals.core_file_name.get_string());
			main_globals.load_core = false;
		}
	}

	if (main_globals.ui_saving_files)
	{
		c_telemetry_zone ui_zone("main_user_interface_save_files_private");
		user_interface_save_pending_changes_blocking();
		main_globals.ui_saving_files = false;
		if (game_in_progress())
		{
			hud_saving(false);
		}

		input_flush();
		main_time_reset();
	}
}

void main_update_pending_structure_bsp_switch(void)
{
	rasterizer_get_d3d_device();
	if (main_globals.switch_structure_bsp)
	{
		main_switch_structure_bsp_private();
	}
}

void main_halt_and_display_errors(void)
{
	main_globals.halted_with_errors = true;
	main_game_change(NULL);
}

bool main_startup_sequence_pending(void)
{
	return main_globals.startup_sequence;
}

bool main_halted_with_errors(void)
{
	return main_globals.halted_with_errors;
}

bool main_unknown_c66_get(void)
{
	return main_globals.startup_sequence_started;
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
		match_vassert(THIS_FILE, 1604, false, "asserting on command");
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
}

void main_print_version(void)
{
	console_printf(shell_get_version());

	s_cache_file_header const *header = cache_files_get_header();
	long minor_version_number = *(long const *)((byte const *)header + 0x44);
	e_language language = get_map_language();
	wchar_t const *language_name = get_language_display_name(language);
	console_printf("minor version %d cache file language %S", minor_version_number, language_name);
}

void main_prepare_for_xlaunch_new_image(void)
{
#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2280).c_str());
#else
	error(_error_silent, "preparing for XLaunchNewImage()...");
	cache_files_copy_halt();
#endif
	saved_game_files_finish_pending_io();
}

bool main_kick_startup_masking_sequence(bool starting_for_blocking_map_load)
{
	if (main_globals.startup_sequence)
	{
		if (starting_for_blocking_map_load)
		{
			input_update_devices();
		}
		main_globals.startup_sequence = false;
		main_globals.startup_sequence_started = true;
		return true;
	}

	main_globals.startup_sequence_started = true;
	return false;
}

bool main_startup_sequence(void)
{
	bool suppress_main_menu_ui = false;

	if (main_globals.startup_sequence)
	{
		if (!bink_playback_active())
		{
			main_globals.startup_sequence = false;
			main_globals.startup_sequence_started = true;
		}
		suppress_main_menu_ui = bink_playback_active();

		input_abstraction_reset_controller_detection_timer();
		main_globals.startup_sequence = false;
	}

	return suppress_main_menu_ui;
}

bool debug_no_drawing_active(void)
{
	return main_globals.debug_no_drawing_active;
}

void main_unknown_bb_set(bool value)
{
	main_globals.debug_no_drawing_active = value;
}

void main_unknown_bb_begin(void)
{
	main_globals.debug_no_drawing_active = true;
	((c_localization_override *)shell_get_game_engine())->on_event(3);
}

void main_unknown_bb_end(void)
{
	if (debug_no_drawing_active())
	{
		main_unknown_180ce4e80();
		main_unknown_180fe4d90();
		main_globals.debug_no_drawing_active = false;
		((c_localization_override *)shell_get_game_engine())->on_event(4);
	}
}

bool main_loop_running_get(void)
{
	return main_globals.main_loop_running;
}

void main_loop_running_set(bool value)
{
	main_globals.main_loop_running = value;
}

void main_unknown_c64_set(bool value)
{
	main_globals.load_complete_pending = value;
	main_globals.load_complete_start_time = system_milliseconds();
}

void main_sound_idle(void)
{
	sound_render();
	sound_cache_idle();
}

bool main_in_game_update(void)
{
	return main_game_update_phase == 0x11;
}
