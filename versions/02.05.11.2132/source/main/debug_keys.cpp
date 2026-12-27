/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/debug_keys.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\debug_keys.cpp"

enum
{
	_debug_key_no_modifier = 0,
	_debug_key_shift,
	_debug_key_ctrl,
	_debug_key_shift_ctrl,
	k_debug_key_modifier_count
};

/* ---------- types */

typedef void (*debug_keypress_function)(byte key_is_down);

struct debug_key
{
	char const *name;
	short key_code;
	short modifier;
	debug_keypress_function function;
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
static void debug_key_profile_summary(byte key_is_down);
static void debug_key_profile_freeze(byte key_is_down);
static void debug_key_profile_reset(byte key_is_down);
static void debug_key_erase_all_actors(byte key_is_down);
static void debug_key_rotate_units(byte key_is_down);
static void debug_key_rotate_all_units(byte key_is_down);
static void debug_key_ninja_rope(byte key_is_down);
#ifdef _XBOX
static void debug_key_reload_map(byte key_is_down);
#else
static void debug_key_exit_game(byte key_is_down);
#endif
static void debug_key_play_animation(byte key_is_down);

/* ---------- globals */

debug_key global_debug_key_list[] =
{
#ifdef DEBUG
	{ "Select This Actor", _key_f1, _debug_key_no_modifier, debug_key_select_this_actor, true, false, NULL },
	{ "Select Prev Encounter", _key_f2, _debug_key_no_modifier, debug_key_select_prev_encounter, true, false, NULL },
	{ "Select Next Encounter", _key_f3, _debug_key_no_modifier, debug_key_select_next_encounter, true, false, NULL },
	{ "Select Next Actor", _key_f4, _debug_key_no_modifier, debug_key_select_next_actor, true, false, NULL },
	{ "Select Prev Actor", _key_f4, _debug_key_shift, debug_key_select_prev_actor, true, false, NULL },
#endif
	{ "Show Actor Spray", _key_f5, _debug_key_no_modifier, debug_key_render_spray, true, false, NULL },
	{ "Erase All Actors", _key_f6, _debug_key_no_modifier, debug_key_erase_all_actors, true, false, NULL },
	{ "Rotate Units", _key_backslash, _debug_key_no_modifier, debug_key_rotate_units, true, false, NULL },
	{ "Rotate All Units", _key_right_bracket, _debug_key_no_modifier, debug_key_rotate_all_units, true, false, NULL },
	{ "Ninja Rope", _key_left_bracket, _debug_key_no_modifier, debug_key_ninja_rope, true, false, NULL },
#if defined(_XBOX) && defined(DEBUG)
	{ "Breakpoint", _key_b, _debug_key_no_modifier, NULL, true, false, &ai_debug.enter_debugger },
#endif
	{ "Play Animation", _key_k, _debug_key_no_modifier, debug_key_play_animation, true, false, NULL },
	{ "Profile Next Mode", _key_f7, _debug_key_no_modifier, debug_key_profile_next_mode, true, false, NULL },
	{ "Profile Prev Mode", _key_f7, _debug_key_shift, debug_key_profile_prev_mode, true, false, NULL },
	{ "Profile Freeze", _key_f8, _debug_key_no_modifier, debug_key_profile_freeze, true, false, NULL },
	{ "Profile Reset", _key_f9, _debug_key_no_modifier, debug_key_profile_reset, true, false, NULL },
	{ "Profile Summary", _key_f10, _debug_key_no_modifier, debug_key_profile_summary, true, false, NULL },
#ifdef _XBOX
	{ "Reload Map", _key_escape, _debug_key_no_modifier, debug_key_reload_map, false, false, NULL },
#else
	{ "Exit Game", _key_end, _debug_key_no_modifier, debug_key_exit_game, false, false, NULL },
	{ "Exit Game", _key_escape, _debug_key_no_modifier, debug_key_exit_game, false, false, NULL },
#endif
	{ NULL, NONE, _debug_key_no_modifier, NULL, false, false, NULL }
};

long *global_debug_key_down;

/* ---------- code */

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
		global_debug_key_down = (long *)match_malloc(THIS_FILE, 127, BIT_VECTOR_SIZE_IN_LONGS(key_count) * sizeof(long));
		match_assert(THIS_FILE, 128, global_debug_key_down);

		csmemset(global_debug_key_down, 0, BIT_VECTOR_SIZE_IN_LONGS(key_count) * sizeof(long));
	}
}

void debug_keys_dispose(void)
{
	if (global_debug_key_down)
	{
		match_free(THIS_FILE, 140, global_debug_key_down);
		global_debug_key_down = NULL;
	}
}

void debug_keys_update(void)
{
	bool shift_down = input_key_is_down(_key_shift) ? true : false;
	bool ctrl_down = input_key_is_down(_key_control) ? true : false;
	bool modifier_down[k_debug_key_modifier_count];
	long itr;
	debug_key *key;

	global_random_seed_allow_use();

	modifier_down[_debug_key_no_modifier] = (!shift_down && !ctrl_down) ? true : false;
	modifier_down[_debug_key_shift] = (shift_down && !ctrl_down) ? true : false;
	modifier_down[_debug_key_ctrl] = (!shift_down && ctrl_down) ? true : false;
	modifier_down[_debug_key_shift_ctrl] = (shift_down && ctrl_down) ? true : false;

	for (itr = 0, key = global_debug_key_list; key->name; key++, itr++)
	{
		if (key->allow_in_editor || !game_in_editor())
		{
			bool down = input_key_is_down(key->key_code) && modifier_down[key->modifier];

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

	global_random_seed_disallow_use();
}

/* ---------- private code */

static void debug_key_select_this_actor(byte key_is_down)
{
	if (key_is_down)
	{
		ai_debug.select_this_actor = true;
	}
}

static void debug_key_select_next_encounter(byte key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_squad(true);
	}
}

static void debug_key_select_prev_encounter(byte key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_squad(false);
	}
}

static void debug_key_select_next_actor(byte key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_actor(true);
	}
}

static void debug_key_select_prev_actor(byte key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_actor(false);
	}
}

static void debug_key_render_spray(byte key_is_down)
{
	if (key_is_down)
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

static void debug_key_profile_summary(byte key_is_down)
{
	if (key_is_down)
	{
		profile_summary_cycle();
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

static void debug_key_erase_all_actors(byte key_is_down)
{
	if (key_is_down)
	{
		ai_scripting_erase_all();
	}
}

static void debug_key_rotate_units(byte key_is_down)
{
	if (key_is_down)
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;
			long new_unit_index = NONE;

			if (unit_index != NONE)
			{
				new_unit_index = units_debug_get_closest_unit(unit_index);
			}

			if (new_unit_index != NONE)
			{
				player_control_set_unit_index(user_index, new_unit_index);
			}
		}
	}
}

static void debug_key_rotate_all_units(byte key_is_down)
{
	if (key_is_down)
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
				player_control_set_unit_index(user_index, new_unit_index);
			}
		}
	}
}

static void debug_key_ninja_rope(byte key_is_down)
{
	if (key_is_down)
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
static void debug_key_reload_map(byte key_is_down)
{
	if (key_is_down && game_in_progress() && !game_is_networked() && game_is_campaign())
	{
		main_game_reset_map();
	}
}
#else
static void debug_key_exit_game(byte key_is_down)
{
	if (key_is_down)
	{
		main_exit_game();
	}
}
#endif

static void debug_key_play_animation(byte key_is_down)
{
}
