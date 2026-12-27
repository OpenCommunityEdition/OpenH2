/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "cache/animation_cache.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/async.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "editor/editor_flags.h"
#include "editor/editor_stubs.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/debug_keys.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "render/render_debug_commands.h"
#include "tag_files/files.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\main\\debug_keys.cpp"

#define DEBUG_GAME_SPEED_MINOR_STEP 0.1f
#define DEBUG_GAME_SPEED_MAJOR_STEP 1.0f
#define MAXIMUM_DEBUG_GAME_SPEED 5.0f

enum
{
	_debug_key_no_modifier = 0,
	_debug_key_shift,
	_debug_key_ctrl,
	_debug_key_shift_ctrl,
	k_debug_key_modifier_count
};

enum
{
	k_maximum_screenshots = 100
};

/* ---------- types */

typedef void (*debug_keypress_function)(byte key_is_down);

struct debug_key
{
	char const *name;
	short key_code;
	short modifier;
	debug_keypress_function function;
	bool allow_out_of_game;
	bool allow_in_editor;
	bool toggle_variable;
	bool *variable;
};

struct s_debug_button
{
	char const *name;
	short gamepad_button;
	debug_keypress_function function;
	bool allow_out_of_game;
	bool allow_in_editor;
	bool toggle_variable;
	bool *variable;
};

/* ---------- prototypes */

static void debug_key_select_this_actor(byte key_is_down);
static void debug_key_select_next_encounter(byte key_is_down);
static void debug_key_select_prev_encounter(byte key_is_down);
static void debug_key_select_next_actor(byte key_is_down);
static void debug_key_select_prev_actor(byte key_is_down);
static void debug_key_render_spray(byte key_is_down);
static void debug_key_profile_prev_mode(byte key_is_down);
static void debug_key_profile_next_mode(byte key_is_down);
static void debug_key_profile_off(byte key_is_down);
static void debug_key_profile_summary(byte key_is_down);
static void debug_key_profile_summary_off(byte key_is_down);
static void debug_key_profile_freeze(byte key_is_down);
static void debug_key_profile_reset(byte key_is_down);
static void debug_key_profile_dump_frame(byte key_is_down);
static void debug_key_erase_all_actors(byte key_is_down);
static void debug_key_rotate_units(byte key_is_down);
static void debug_key_rotate_all_units(byte key_is_down);
static void debug_key_ninja_rope(byte key_is_down);
#ifdef _XBOX
static void debug_key_reload_map_tutorial(byte key_is_down);
static void debug_key_reload_map(byte key_is_down);
#else
static void debug_key_exit_game_tutorial(byte key_is_down);
static void debug_key_exit_game(byte key_is_down);
static void debug_key_toggle_mouse_focus(byte key_is_down);
#endif
static void debug_key_play_animation(byte key_is_down);
static void debug_key_teleport_to_camera(byte key_is_down);
static void debug_key_load_xsync_camera(byte key_is_down);
static void debug_key_save_camera(byte key_is_down);
static void debug_key_load_camera(byte key_is_down);
static void debug_key_clear_screen(byte key_is_down);
static void debug_key_toggle_pause(byte key_is_down);
static void debug_key_print_screen(byte key_is_down);
static void debug_button_drop_flag_at_camera(byte button_is_down);
static void debug_button_drop_flag_as_projectile(byte button_is_down);
static void debug_key_increment_minor(byte key_is_down);
static void debug_key_decrement_minor(byte key_is_down);
static void debug_key_increment_major(byte key_is_down);
static void debug_key_decrement_major(byte key_is_down);

/* ---------- globals */

debug_key global_debug_key_list[] =
{
#ifdef DEBUG
	{ "Select This Actor", _key_f1, _debug_key_no_modifier, debug_key_select_this_actor, false, true, false, NULL },
	{ "Select Prev Encounter", _key_f2, _debug_key_no_modifier, debug_key_select_prev_encounter, false, true, false, NULL },
	{ "Select Next Encounter", _key_f3, _debug_key_no_modifier, debug_key_select_next_encounter, false, true, false, NULL },
	{ "Select Next Actor", _key_f4, _debug_key_no_modifier, debug_key_select_next_actor, false, true, false, NULL },
	{ "Select Prev Actor", _key_f4, _debug_key_shift, debug_key_select_prev_actor, false, true, false, NULL },
#endif
	{ "Show Actor Spray", _key_f5, _debug_key_no_modifier, debug_key_render_spray, false, true, false, NULL },
	{ "Erase All Actors", _key_f6, _debug_key_no_modifier, debug_key_erase_all_actors, false, true, false, NULL },
	{ "Rotate Units", _key_backslash, _debug_key_no_modifier, debug_key_rotate_units, false, true, false, NULL },
	{ "Rotate All Units", _key_right_bracket, _debug_key_no_modifier, debug_key_rotate_all_units, false, true, false, NULL },
	{ "Ninja Rope", _key_left_bracket, _debug_key_no_modifier, debug_key_ninja_rope, false, true, false, NULL },
#if defined(DEBUG) && defined(_XBOX)
	{ "Breakpoint", _key_b, _debug_key_no_modifier, NULL, false, true, false, &ai_debug.enter_debugger },
#endif
	{ "Play Animation", _key_k, _debug_key_no_modifier, debug_key_play_animation, false, true, false, NULL },
	{ "Profile Next Mode", _key_f7, _debug_key_no_modifier, debug_key_profile_next_mode, false, true, false, NULL },
	{ "Profile Prev Mode", _key_f7, _debug_key_shift, debug_key_profile_prev_mode, false, true, false, NULL },
	{ "Profile Off", _key_f7, _debug_key_ctrl, debug_key_profile_off, false, true, false, NULL },
	{ "Profile Freeze", _key_f8, _debug_key_no_modifier, debug_key_profile_freeze, false, true, false, NULL },
	{ "Profile Reset", _key_f9, _debug_key_no_modifier, debug_key_profile_reset, false, true, false, NULL },
	{ "Profile Summary", _key_f10, _debug_key_no_modifier, debug_key_profile_summary, false, true, false, NULL },
	{ "Profile Summary Off", _key_f10, _debug_key_ctrl, debug_key_profile_summary_off, false, true, false, NULL },
	{ "Profile Dump Frame", _key_f11, _debug_key_no_modifier, debug_key_profile_dump_frame, false, true, false, NULL },
#ifdef _XBOX
	{ "Reload Map (tutorial)", _key_escape, _debug_key_no_modifier, debug_key_reload_map_tutorial, true, true, false, NULL },
	{ "Reload Map", _key_escape, _debug_key_shift, debug_key_reload_map, false, false, false, NULL },
#else
	{ "Exit Game (tutorial)", _key_escape, _debug_key_no_modifier, debug_key_exit_game_tutorial, true, true, false, NULL },
	{ "Exit Game", _key_escape, _debug_key_shift, debug_key_exit_game, true, false, false, NULL },
	{ "Toggle mouse focus", _key_m, _debug_key_ctrl, debug_key_toggle_mouse_focus, false, false, false, NULL },
#endif
	{ "clear screen", _key_return, _debug_key_shift, debug_key_clear_screen, false, false, false, NULL },
	{ "deathless player", _key_c, _debug_key_ctrl, NULL, false, false, true, &cheat.deathless_player },
	{ "infinite ammo", _key_c, _debug_key_shift_ctrl, NULL, false, false, true, &cheat.infinite_ammo },
	{ "display framerate", _key_f, _debug_key_ctrl, NULL, false, false, true, &display_framerate },
	{ "infinite framerate", _key_f, _debug_key_shift_ctrl, NULL, false, false, true, &render_debug_infinite_framerate },
	{ "render model vertex", _key_r, _debug_key_ctrl, NULL, false, false, true, &debug_render_model_vertex_counts },
	{ "render model names", _key_r, _debug_key_shift_ctrl, NULL, false, false, true, &debug_render_model_names },
	{ "save camera", _key_j, _debug_key_ctrl, debug_key_save_camera, false, false, false, NULL },
	{ "load camera", _key_k, _debug_key_ctrl, debug_key_load_camera, false, false, false, NULL },
	{ "teleport to Camera", _key_l, _debug_key_ctrl, debug_key_teleport_to_camera, false, false, false, NULL },
	{ "load xsync camera", _key_o, _debug_key_ctrl, debug_key_load_xsync_camera, false, false, false, NULL },
	{ "animation cache status", _key_5, _debug_key_ctrl, NULL, false, false, true, &animation_cache_debug_options.status },
	{ "animation cache graph", _key_5, _debug_key_shift, NULL, false, false, true, &animation_cache_debug_options.graph },
	{ "animation cache list", _key_5, _debug_key_shift_ctrl, NULL, false, false, true, &animation_cache_debug_options.list },
	{ "texture cache usage", _key_6, _debug_key_ctrl, NULL, false, false, true, &texture_cache_debug_options.usage },
	{ "texture cache debug mip", _key_6, _debug_key_shift, NULL, false, false, true, &texture_cache_debug_options.display_mipmap_bias },
	{ "texture cache status", _key_7, _debug_key_ctrl, NULL, false, false, true, &texture_cache_debug_options.status },
	{ "texture cache graph", _key_7, _debug_key_shift, NULL, false, false, true, &texture_cache_debug_options.display_cache_graph },
	{ "texture cache list", _key_7, _debug_key_shift_ctrl, NULL, false, false, true, &texture_cache_debug_options.display_cache_list },
	{ "geometry cache status", _key_8, _debug_key_ctrl, NULL, false, false, true, &geometry_cache_debug_options.status },
	{ "geometry cache graph", _key_8, _debug_key_shift, NULL, false, false, true, &geometry_cache_debug_options.display_cache_graph },
	{ "geometry cache list", _key_8, _debug_key_shift_ctrl, NULL, false, false, true, &geometry_cache_debug_options.display_cache_list },
	{ "toggle pause", _key_pause, _debug_key_no_modifier, debug_key_toggle_pause, false, false, false, NULL },
	{ "print screen", _key_print_screen, _debug_key_no_modifier, debug_key_print_screen, false, false, false, NULL },
	{ "game speed minor +", _key_right_arrow, _debug_key_ctrl, debug_key_increment_minor, false, false, false, NULL },
	{ "game speed minor -", _key_left_arrow, _debug_key_ctrl, debug_key_decrement_minor, false, false, false, NULL },
	{ "game speed major +", _key_right_arrow, _debug_key_shift_ctrl, debug_key_increment_major, false, false, false, NULL },
	{ "game speed major -", _key_left_arrow, _debug_key_shift_ctrl, debug_key_decrement_major, false, false, false, NULL },
#ifndef TAG_BUILD
	{ "async status", _key_9, _debug_key_ctrl, NULL, false, false, true, &g_async_display_statistics },
#endif
	{ NULL, NONE, _debug_key_no_modifier, NULL, false, false, false, NULL }
};

s_debug_button g_debug_button_list[] =
{
	{ "drop flag at camera", _gamepad_analog_button_y, debug_button_drop_flag_at_camera, false, false, false, NULL },
	{ "drop flag as bullet", _gamepad_analog_button_x, debug_button_drop_flag_as_projectile, false, false, false, NULL }
};

long *global_debug_key_down;
unsigned long g_debug_button_down_flags;

/* ---------- public code */

void debug_keys_initialize(void)
{
	debug_key *key;
	long key_count = 0;

	for (key = global_debug_key_list; key->name; key++, key_count++)
	{
		if (key->variable)
		{
			*key->variable = false;
		}
	}

	if (!global_debug_key_down)
	{
		global_debug_key_down = (long *)match_malloc(THIS_FILE, 246, BIT_VECTOR_SIZE_IN_LONGS(key_count) * sizeof(long));
		match_assert(THIS_FILE, 247, global_debug_key_down);

		csmemset(global_debug_key_down, 0, BIT_VECTOR_SIZE_IN_LONGS(key_count) * sizeof(long));
	}

	g_debug_button_down_flags = 0;
}

void debug_keys_dispose(void)
{
	if (global_debug_key_down)
	{
		match_free(THIS_FILE, 261, global_debug_key_down);
		global_debug_key_down = NULL;
	}
}

void debug_keys_update(void)
{
	bool shift_down = input_key_frames_down(_key_shift) > 0 ? true : false;
	bool ctrl_down = input_key_frames_down(_key_control) > 0 ? true : false;
	bool modifier_down[k_debug_key_modifier_count];
	long itr;
	debug_key *key;

	random_seed_allow_use();

	modifier_down[_debug_key_no_modifier] = (!shift_down && !ctrl_down) ? true : false;
	modifier_down[_debug_key_shift] = (shift_down && !ctrl_down) ? true : false;
	modifier_down[_debug_key_ctrl] = (!shift_down && ctrl_down) ? true : false;
	modifier_down[_debug_key_shift_ctrl] = (shift_down && ctrl_down) ? true : false;

	for (itr = 0, key = global_debug_key_list; key->name; key++, itr++)
	{
		if (!game_in_progress() && !key->allow_out_of_game)
		{
		}
		else if (game_in_editor() && !key->allow_in_editor)
		{
		}
		else
		{
			bool down = input_key_frames_down(key->key_code) > 0 && modifier_down[key->modifier];

			if (!key->toggle_variable && key->variable)
			{
				*key->variable = down;
			}

			if (BIT_VECTOR_TEST_FLAG(global_debug_key_down, itr))
			{
				if (!down)
				{
					BIT_VECTOR_SET_FLAG(global_debug_key_down, itr, false);

					if (key->toggle_variable && key->variable)
					{
						bool new_value = !*key->variable;

						console_printf("%s = %s", key->name, new_value ? "ON" : "OFF");
						*key->variable = new_value;
					}

					if (key->function)
					{
						key->function(false);
					}
				}
			}
			else if (down)
			{
				BIT_VECTOR_SET_FLAG(global_debug_key_down, itr, true);

				if (key->function)
				{
					key->function(true);
				}
			}
		}
	}

	{
		e_controller_index controller_index = k_no_controller;
		long first_user_index = players_first_active_user();

		if (first_user_index != NONE)
		{
			controller_index = player_get(player_index_from_user_index(first_user_index))->controller_index;
		}

		if (controller_index != k_no_controller)
		{
			unsigned long old_button_state = g_debug_button_down_flags;
			unsigned long new_button_state = 0;
			gamepad_state const *input_state = input_get_gamepad_state(controller_index);

			if (input_state)
			{
				for (long button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
				{
					SET_BIT(new_button_state, button_index, input_state->button_frames[button_index]);
				}

				for (long debug_button_index = 0; debug_button_index < NUMBEROF(g_debug_button_list); debug_button_index++)
				{
					s_debug_button *debug_button = &g_debug_button_list[debug_button_index];

					if (!game_in_progress() && !debug_button->allow_out_of_game)
					{
					}
					else if (game_in_editor() && !debug_button->allow_in_editor)
					{
					}
					else
					{
						bool was_down = TEST_BIT(old_button_state, debug_button->gamepad_button);
						bool is_down = TEST_BIT(new_button_state, debug_button->gamepad_button);

						if (debug_button->variable)
						{
							if (debug_button->toggle_variable)
							{
								if (debug_button->variable && is_down)
								{
									*debug_button->variable = !*debug_button->variable;
								}
							}
							else if (debug_button->variable)
							{
								*debug_button->variable = is_down;
							}
						}

						if (was_down != is_down && debug_button->function)
						{
							debug_button->function(is_down);
						}
					}
				}

				g_debug_button_down_flags = new_button_state;
			}
		}
	}

	random_seed_disallow_use();
}

/* ---------- private code */

static void debug_key_select_this_actor(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_debug.select_this_actor = true;
	}
}

static void debug_key_select_next_encounter(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_debug_change_selected_squad(true);
	}
}

static void debug_key_select_prev_encounter(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_debug_change_selected_squad(false);
	}
}

static void debug_key_select_next_actor(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_debug_change_selected_actor(true);
	}
}

static void debug_key_select_prev_actor(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_debug_change_selected_actor(false);
	}
}

static void debug_key_render_spray(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_profile_change_render_spray();
	}
}

static void debug_key_profile_prev_mode(byte key_is_down)
{
	if (key_is_down)
	{
		profile_mode_cycle(-1);
	}
}

static void debug_key_profile_next_mode(byte key_is_down)
{
	if (key_is_down)
	{
		profile_mode_cycle(1);
	}
}

static void debug_key_profile_off(byte key_is_down)
{
	if (key_is_down)
	{
		profile_global_enable = false;
	}
}

static void debug_key_profile_summary(byte key_is_down)
{
	if (key_is_down)
	{
		profile_summary_cycle();
	}
}

static void debug_key_profile_summary_off(byte key_is_down)
{
	if (key_is_down)
	{
		profile_summary_enabled = false;
	}
}

static void debug_key_profile_freeze(byte key_is_down)
{
	if (key_is_down)
	{
		profile_freeze_toggle();
	}
}

static void debug_key_profile_reset(byte key_is_down)
{
	if (key_is_down)
	{
		profile_reset();
	}
}

static void debug_key_profile_dump_frame(byte key_is_down)
{
	if (key_is_down)
	{
		profile_dump_frame();
	}
}

static void debug_key_erase_all_actors(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		ai_scripting_erase_all();
	}
}

static void debug_key_rotate_units(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;
			long new_unit_index = units_debug_get_closest_unit(unit_index);

			if (new_unit_index != NONE)
			{
				player_set_unit_index(player_index_from_user_index(user_index), new_unit_index);
			}
		}
	}
}

static void debug_key_rotate_all_units(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;
			long new_unit_index = NONE;

			if (unit_index != NONE)
			{
				new_unit_index = units_debug_get_next_unit(unit_index);
			}

			if (new_unit_index != NONE)
			{
				player_set_unit_index(player_index_from_user_index(user_index), new_unit_index);
			}
		}
	}
}

static void debug_key_ninja_rope(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

			if (unit_index != NONE)
			{
				unit_debug_ninja_rope(unit_index);
			}
		}
	}
}

#ifdef _XBOX
static void debug_key_reload_map_tutorial(byte key_is_down)
{
	if (key_is_down)
	{
		console_printf("press shift and escape to reload the map");
	}
}

static void debug_key_reload_map(byte key_is_down)
{
	if (key_is_down && game_in_progress() && !game_is_networked())
	{
		main_game_reset_map();
	}
}
#else
static void debug_key_exit_game_tutorial(byte key_is_down)
{
	if (key_is_down)
	{
		console_printf("press shift and escape to exit the game");
	}
}

static void debug_key_exit_game(byte key_is_down)
{
	if (key_is_down)
	{
		main_exit_game();
	}
}

static void debug_key_toggle_mouse_focus(byte key_is_down)
{
	if (!game_in_editor())
	{
		if (key_is_down)
		{
			if (input_get_mouse_state())
			{
				input_unacquire_mouse();
			}
			else
			{
				input_acquire_mouse();
			}
		}

		if (!input_get_mouse_state())
		{
			input_suppress();
		}
	}
}
#endif

static void debug_key_play_animation(byte key_is_down)
{
}

static void debug_key_teleport_to_camera(byte key_is_down)
{
	if (key_is_down)
	{
		cheat_teleport_to_camera();
	}
}

static void debug_key_load_xsync_camera(byte key_is_down)
{
	if (key_is_down)
	{
		director_load_camera_named(k_xsync_camera_save_filename);
	}
}

static void debug_key_save_camera(byte key_is_down)
{
	if (key_is_down)
	{
		director_save_camera();
	}
}

static void debug_key_load_camera(byte key_is_down)
{
	if (key_is_down)
	{
		director_load_camera();
	}
}

static void debug_key_clear_screen(byte key_is_down)
{
	if (key_is_down)
	{
		terminal_clear();
	}
}

static void debug_key_toggle_pause(byte key_is_down)
{
	if (key_is_down)
	{
		if (debug_game_speed == 0.0f)
		{
			debug_game_speed = 1.0f;
		}
		else
		{
			debug_game_speed = 0.0f;
		}
	}
}

static void debug_key_print_screen(byte key_is_down)
{
	if (key_is_down)
	{
		for (long index = 0; index < k_maximum_screenshots; index++)
		{
			c_static_string<128> path;
			c_static_string<128> file_name_tif;
			c_static_string<128> file_name_tga;
			s_file_reference file_tif;
			s_file_reference file_tga;

#ifdef _XBOX
			path.print("d:\\screenshot_%d", index);
#else
			path.print("screenshot_%d", index);
#endif
			file_name_tif.print("%s.tif", path.get_string());
			file_name_tga.print("%s.tga", path.get_string());
			file_reference_create_from_path(&file_tif, file_name_tif.get_string(), false);
			file_reference_create_from_path(&file_tga, file_name_tga.get_string(), false);

			if (!file_exists(&file_tif) && !file_exists(&file_tga))
			{
				screenshot_single(path.get_string());
				console_printf("screenshot taken '%s'", path.get_string());
				break;
			}
		}
	}
}

static void debug_button_drop_flag_at_camera(byte button_is_down)
{
	if (button_is_down)
	{
		editor_flag_new_at_camera();
	}
}

static void debug_button_drop_flag_as_projectile(byte button_is_down)
{
	if (button_is_down)
	{
		editor_flag_new_at_look_at_point();
	}
}

static void debug_key_increment_minor(byte key_is_down)
{
	if (key_is_down)
	{
		debug_game_speed += DEBUG_GAME_SPEED_MINOR_STEP;
	}

	debug_game_speed = PIN(debug_game_speed, 0.0f, MAXIMUM_DEBUG_GAME_SPEED);
	console_printf("game speed = %.2f", debug_game_speed);
}

static void debug_key_decrement_minor(byte key_is_down)
{
	if (key_is_down)
	{
		debug_game_speed -= DEBUG_GAME_SPEED_MINOR_STEP;
	}

	debug_game_speed = PIN(debug_game_speed, 0.0f, MAXIMUM_DEBUG_GAME_SPEED);
	console_printf("game speed = %.2f", debug_game_speed);
}

static void debug_key_increment_major(byte key_is_down)
{
	if (key_is_down)
	{
		debug_game_speed += DEBUG_GAME_SPEED_MAJOR_STEP;
	}

	debug_game_speed = (real)real_to_long_round(debug_game_speed);
	debug_game_speed = PIN(debug_game_speed, 0.0f, MAXIMUM_DEBUG_GAME_SPEED);
	console_printf("game speed = %.2f", debug_game_speed);
}

static void debug_key_decrement_major(byte key_is_down)
{
	if (key_is_down)
	{
		debug_game_speed -= DEBUG_GAME_SPEED_MAJOR_STEP;
	}

	debug_game_speed = (real)real_to_long_round(debug_game_speed);
	debug_game_speed = PIN(debug_game_speed, 0.0f, MAXIMUM_DEBUG_GAME_SPEED);
	console_printf("game speed = %.2f", debug_game_speed);
}
