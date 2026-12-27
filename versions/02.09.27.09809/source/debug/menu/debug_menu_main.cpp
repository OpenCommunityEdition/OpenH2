/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "debug/menu/debug_menu_main.h"
#include "debug/menu/debug_menu_parse.h"
#include "debug/menu/debug_menu_scroll.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_debug.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\debug\\menu\\debug_menu_main.cpp"

#ifdef _XBOX
#define DEBUG_MENU_INIT_FILENAME "d:\\debug_menu_init.txt"
#define DEBUG_MENU_USER_INIT_FILENAME "d:\\debug_menu_user_init.txt"
#else
#define DEBUG_MENU_INIT_FILENAME "bin\\debug_menu_init.txt"
#define DEBUG_MENU_USER_INIT_FILENAME "bin\\debug_menu_user_init.txt"
#endif

/* ---------- classes */

class c_main_menu :
	public c_debug_menu_scroll
{
public:
	c_main_menu() :
		c_debug_menu_scroll(NULL, 12, "Main")
	{
	}
};

/* ---------- types */

struct s_debug_menu_globals
{
	enum
	{
		k_str_length = 127
	};

	c_debug_menu *m_main_menu;
	c_debug_menu *m_active_menu;
	char m_caption[DEBUG_MENU_NUM_GLOBAL_CAPTIONS][k_str_length + 1];
	bool m_do_render;
	gamepad_state m_current_gamepad;
	gamepad_state m_last_gamepad;
	unsigned long open_menu_time;
};

/* ---------- prototypes */

static gamepad_state const *get_debug_menu_gamepad(void);
static c_debug_menu *debug_menu_get_main_menu(void);

/* ---------- globals */

static real_argb_color const instance_debug_real_argb_grey = { 1.0f, 0.3f, 0.42f, 0.33f };
static real_argb_color const instance_debug_real_argb_white = { 1.0f, 0.9f, 0.9f, 0.8f };
static real_argb_color const instance_debug_real_argb_tv_white = { 1.0f, 0.8f, 0.8f, 0.75f };
static real_argb_color const instance_debug_real_argb_tv_blue = { 1.0f, 0.2f, 0.2f, 0.45f };
static real_argb_color const instance_debug_real_argb_tv_magenta = { 1.0f, 0.7f, 0.05f, 0.7f };
static real_argb_color const instance_debug_real_argb_tv_orange = { 1.0f, 1.0f, 0.5f, 0.0f };
static real_argb_color const instance_debug_real_argb_tv_green = { 1.0f, 0.05f, 0.65f, 0.05f };

real_argb_color const *debug_real_argb_grey = &instance_debug_real_argb_grey;
real_argb_color const *debug_real_argb_white = &instance_debug_real_argb_white;
real_argb_color const *debug_real_argb_tv_white = &instance_debug_real_argb_tv_white;
real_argb_color const *debug_real_argb_tv_blue = &instance_debug_real_argb_tv_blue;
real_argb_color const *debug_real_argb_tv_magenta = &instance_debug_real_argb_tv_magenta;
real_argb_color const *debug_real_argb_tv_orange = &instance_debug_real_argb_tv_orange;
real_argb_color const *debug_real_argb_tv_green = &instance_debug_real_argb_tv_green;

bool debug_menu_enabled = true;
s_debug_menu_globals g_debug_menu_globals;

/* ---------- code */

void debug_menu_draw_rect(short x0, short y0, short x1, short y1, real alpha, real_argb_color const *color)
{
	point2d points[4];

	rasterizer_debug_end();
	rasterizer_debug_begin_screenspace();
	set_point2d(&points[0], x0, y1);
	set_point2d(&points[1], x1, y1);
	set_point2d(&points[2], x1, y0);
	set_point2d(&points[3], x0, y0);
	rasterizer_debug_quad_screenspace(points, color, 1);
	rasterizer_debug_end_screenspace();
	rasterizer_debug_begin(true);
}

bool debug_menu_get_active(void)
{
	return g_debug_menu_globals.m_active_menu != NULL;
}

void debug_menu_initialize(void)
{
	g_debug_menu_globals.m_do_render = false;
	g_debug_menu_globals.m_main_menu = NULL;
	g_debug_menu_globals.m_active_menu = NULL;

	g_debug_menu_globals.m_main_menu = new c_main_menu();
	csmemset(&g_debug_menu_globals.m_current_gamepad, 0, sizeof(g_debug_menu_globals.m_current_gamepad));

	debug_menu_parse(debug_menu_get_main_menu(), DEBUG_MENU_INIT_FILENAME);
	debug_menu_parse(debug_menu_get_main_menu(), DEBUG_MENU_USER_INIT_FILENAME);
}

void debug_menu_dispose(void)
{
	if (g_debug_menu_globals.m_main_menu)
	{
		delete g_debug_menu_globals.m_main_menu;
		g_debug_menu_globals.m_main_menu = NULL;
	}
}

void debug_menu_initialize_for_new_map(void)
{
}

void debug_menu_dispose_from_old_map(void)
{
}

void debug_menu_update(void)
{
	gamepad_state const &state = debug_menu_get_gamepad_state();

	if (!state.button_frames[_gamepad_binary_button_left_thumb])
	{
		bool toggle_open = false;

		if (!console_is_active())
		{
			toggle_open = input_key_frames_down(_key_home) == 1
				|| (state.button_frames[_gamepad_binary_button_back] == 1 && state.button_frames[_gamepad_binary_button_start])
				|| (state.button_frames[_gamepad_binary_button_back] && state.button_frames[_gamepad_binary_button_start] == 1);
		}
		else
		{
			toggle_open = input_key_frames_down(_key_home) == 1
				|| state.button_frames[_gamepad_binary_button_back] == 1;
		}

		if (!console_is_active() && !debug_menu_enabled)
		{
			toggle_open = false;
		}

		if (console_is_active())
		{
			if (toggle_open)
			{
				debug_menu_close();
			}
		}
		else if (toggle_open)
		{
			debug_menu_open();
		}

		if (debug_menu_get_active())
		{
			debug_menu_get_active_menu()->update();
		}

		g_debug_menu_globals.m_do_render = true;
	}
	else
	{
		g_debug_menu_globals.m_do_render = false;
	}

	g_debug_menu_globals.m_last_gamepad = debug_menu_get_gamepad_state();
}

void debug_menu_open(void)
{
	if (debug_menu_get_main_menu() && !debug_menu_get_active())
	{
		debug_menu_set_active_menu(debug_menu_get_main_menu(), false);
		g_debug_menu_globals.open_menu_time = system_milliseconds();
	}
}

void debug_menu_close(void)
{
	if (debug_menu_get_main_menu()
		&& debug_menu_get_active()
		&& system_milliseconds() - g_debug_menu_globals.open_menu_time > 100)
	{
		debug_menu_set_active_menu(NULL, false);
	}
}

void render_debug_debug_menu_game(void)
{
	if (debug_menu_get_active())
	{
		debug_menu_get_active_menu()->game_render();
	}
}

void render_debug_debug_menu(void)
{
	if (debug_menu_get_active() && g_debug_menu_globals.m_do_render)
	{
		point2d position;

		set_point2d(&position, 120, 120);
		debug_menu_get_active_menu()->render(position);
	}
}

gamepad_state const &debug_menu_get_gamepad_state(void)
{
	gamepad_state const *gamepad = get_debug_menu_gamepad();

	return gamepad ? *gamepad : g_debug_menu_globals.m_current_gamepad;
}

static gamepad_state const *get_debug_menu_gamepad(void)
{
	gamepad_state const *gamepad = NULL;
	e_controller_index controller_index;

	for (controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		if (player_index_from_controller_index(controller_index) != NONE)
		{
			gamepad = input_get_gamepad_state((short)controller_index);
			break;
		}
	}

	return gamepad;
}

gamepad_state const &debug_menu_get_last_gamepad_state(void)
{
	gamepad_state const *gamepad = get_debug_menu_gamepad();

	return gamepad ? g_debug_menu_globals.m_last_gamepad : g_debug_menu_globals.m_current_gamepad;
}

c_debug_menu *debug_menu_get_active_menu(void)
{
	return g_debug_menu_globals.m_active_menu;
}

void debug_menu_set_active_menu(c_debug_menu *active_menu, bool dont_open)
{
	bool parent = g_debug_menu_globals.m_active_menu
		&& active_menu
		&& g_debug_menu_globals.m_active_menu->get_parent()
		&& g_debug_menu_globals.m_active_menu->get_parent() == active_menu;
	c_debug_menu *old = g_debug_menu_globals.m_active_menu;

	g_debug_menu_globals.m_active_menu = active_menu;

	if (g_debug_menu_globals.m_active_menu)
	{
		if (!parent && !dont_open)
		{
			g_debug_menu_globals.m_active_menu->open();
		}
	}
	else if (old)
	{
		old->notify_closed();
	}

	for (short caption_index = 0; caption_index < DEBUG_MENU_NUM_GLOBAL_CAPTIONS; caption_index++)
	{
		debug_menu_set_caption(caption_index, "");
	}
}

void debug_menu_set_caption(short caption_index, char const *caption)
{
	match_assert(THIS_FILE, 330, caption_index >= 0 && caption_index < DEBUG_MENU_NUM_GLOBAL_CAPTIONS);

	csstrnzcpy(g_debug_menu_globals.m_caption[caption_index], caption, sizeof(g_debug_menu_globals.m_caption[caption_index]));
}

char const *debug_menu_get_caption(short caption_index)
{
	match_assert(THIS_FILE, 337, caption_index >= 0 && caption_index < DEBUG_MENU_NUM_GLOBAL_CAPTIONS);

	return g_debug_menu_globals.m_caption[caption_index];
}

long debug_menu_get_time(void)
{
	return real_to_long_round(system_milliseconds() * 30.0f / 1000.0f);
}

static c_debug_menu *debug_menu_get_main_menu(void)
{
	return g_debug_menu_globals.m_main_menu;
}
