/* ---------- headers */

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "tu_loop.inc"
#undef strcmp

/* ---------- macros */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

static bool paused;
static bool halted;
static bool active;

/* ---------- code */

#define CALL(name) void name(void) { puts(#name); }
CALL(main_loading_initialize)
CALL(main_game_initialize)
CALL(main_time_initialize)
CALL(console_initialize)
CALL(game_initialize)
CALL(console_execute_initial_commands)
CALL(main_game_launch_default)
CALL(main_game_change_update)
CALL(profile_frame_start)
CALL(collision_log_begin_frame)
CALL(input_update)
CALL(input_abstraction_update)
CALL(saved_game_files_update)
CALL(global_preferences_update)
CALL(font_idle)
CALL(async_idle)
CALL(shell_idle)
CALL(errors_idle)
CALL(tag_files_sync_idle)
CALL(cache_files_copy_do_work)
CALL(main_loading_idle)
CALL(async_statistics_display)
CALL(main_time_frame_rate_debug)
CALL(telnet_console_process)
CALL(xbox_connection_update)
CALL(remote_command_process)
CALL(debug_menu_update)
CALL(bink_playback_update)
CALL(network_receive)
CALL(network_update)
CALL(simulation_update)
CALL(network_life_cycle_update)
CALL(network_send)
CALL(simulation_update_pregame)
CALL(rumble_clear_all_now)
CALL(main_render)
CALL(sound_render)
CALL(collision_log_end_frame)
CALL(game_dispose)
CALL(console_dispose)
CALL(main_loading_dispose)
#undef CALL

#ifdef DEBUG
void system_debug_memory_internal(char const *, char const *, long) { puts("system_debug_memory_internal"); }
#endif
void profile_attribute_enter_private(long system, long subsystem)
{
	CHECK(system == _profile_system_frame && subsystem == _profile_frame_subsystem_frame);
	puts("profile_attribute_enter_private");
}

void profile_attribute_exit_private(long system, long subsystem)
{
	CHECK(system == _profile_system_frame && subsystem == _profile_frame_subsystem_frame);
	puts("profile_attribute_exit_private");
}

bool game_in_editor(void) { puts("game_in_editor"); return false; }
bool game_in_progress(void) { puts("game_in_progress"); return active; }
bool game_is_networked(void) { puts("game_is_networked"); return false; }
bool game_is_playback(void) { abort(); }
bool shell_application_is_paused(void) { puts("shell_application_is_paused"); return paused; }
bool console_is_active(void) { puts("console_is_active"); return halted; }
real main_time_update(void) { puts("main_time_update"); return 0.125f; }
bool simulation_in_progress(void) { puts("simulation_in_progress"); return active; }
long exceptions_update(void) { puts("exceptions_update"); return 0; }
void system_heap_validate(void) { abort(); }
void main_game_unload(game_options const *options) { CHECK(!options); puts("main_game_unload"); }
void profile_frame_end(void) { puts("profile_frame_end"); main_exit_game(); }

#define WORLD(name) void name(real dt) { CHECK(dt == (halted ? 0.0f : 0.125f)); puts(#name); }
bool terminal_update(real dt)
{
	CHECK(dt == (halted ? 0.0f : 0.125f));
	puts("terminal_update");
	return false;
}
WORLD(console_update)
WORLD(director_update)
WORLD(observer_update)
WORLD(rumble_update)
#undef WORLD

void user_interface_update(real dt) { CHECK(dt == 0.125f); puts("user_interface_update"); }

void game_time_update(real dt, real *seconds, long *ticks)
{
	CHECK(dt == (halted ? 0.0f : 0.125f));
	*seconds = halted ? 0.0f : 0.0625f;
	*ticks = halted ? 0 : 2;
	puts("game_time_update");
}

void player_control_update(real dt, real seconds)
{
	CHECK(dt == (halted ? 0.0f : 0.125f) && seconds == (halted ? 0.0f : 0.0625f));
	puts("player_control_update");
}

void game_update(long ticks, real *seconds)
{
	CHECK(ticks == (halted ? 0 : 2) && *seconds == (halted ? 0.0f : 0.0625f));
	puts("game_update");
}

void game_frame(real seconds)
{
	CHECK(seconds == (halted ? 0.0f : 0.0625f));
	puts("game_frame");
}

#define UNEXPECTED(name) static void name(void) { abort(); }
UNEXPECTED(main_revert_map_private)
UNEXPECTED(main_reset_map_private)
UNEXPECTED(main_skip_cinematic_private)
UNEXPECTED(main_save_map_private)
UNEXPECTED(main_save_map_and_exit_private)
UNEXPECTED(main_switch_structure_bsp_private)
UNEXPECTED(main_load_core_private)
UNEXPECTED(main_save_core_private)
UNEXPECTED(main_user_interface_save_files_private)
UNEXPECTED(main_run_demos_private)
#undef UNEXPECTED

int main(int argc, char **argv)
{
	CHECK(argc == 2);
#ifdef DEBUG
	puts("Debug");
#else
	puts("Release");
#endif
	paused = !strcmp(argv[1], "paused");
	halted = !strcmp(argv[1], "game-halted");
	active = halted || !strcmp(argv[1], "game");
	CHECK(active || paused || !strcmp(argv[1], "menu"));
	main_loop();
	CHECK(main_globals.exit_game && main_globals.startup_sequence);
	return 0;
}
