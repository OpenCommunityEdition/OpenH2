/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main_time.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_debug_commands.h"
#include "render/render_layers.h"

/* ---------- constants */

enum
{
	_default_lightmaps_texaccum_all_layers = 0,
	_default_lightmaps_texaccum_lightmaps_only,
	_default_lightmaps_texaccum_texaccum_only,
	k_number_of_default_lightmaps_texaccum_modes
};

/* ---------- prototypes */

static bool render_debug_set_pix_profile_mode_setup(bool on, bool last);
static bool render_infinite_framerate_setup(bool on, bool last);
static void render_debug_toggle_default_lightmaps_texaccum_setup(long *mode, long *last_mode);

/* ---------- globals */

bool render_debug_no_sapien_textures = false;
bool render_debug_infinite_framerate = false;
long render_debug_toggle_default_lightmaps_texaccum = 0;
bool render_debug_set_pix_profile_mode = false;
bool g_last_render_debug_infinite_framerate = false;
long g_last_render_debug_toggle_default_lightmaps_texaccum = 0;
bool g_last_render_debug_set_pix_profile_mode = false;

/* ---------- public code */

void render_update_debug_commands(void)
{
	g_last_render_debug_infinite_framerate = render_infinite_framerate_setup(render_debug_infinite_framerate, g_last_render_debug_infinite_framerate);
	render_debug_toggle_default_lightmaps_texaccum_setup(&render_debug_toggle_default_lightmaps_texaccum, &g_last_render_debug_toggle_default_lightmaps_texaccum);
	g_last_render_debug_set_pix_profile_mode = render_debug_set_pix_profile_mode_setup(render_debug_set_pix_profile_mode, g_last_render_debug_set_pix_profile_mode);
}

/* ---------- private code */

static bool render_debug_set_pix_profile_mode_setup(bool on, bool last)
{
	if (on != last)
	{
		g_last_render_debug_infinite_framerate = render_infinite_framerate_setup(on, g_last_render_debug_infinite_framerate);
		rasterizer_debug_options.karma_events = on;
		rasterizer_debug_options.karma_events_detailed = on;
		debug_game_speed = on ? 0.0f : 1.0f;
		display_framerate = !on;
#ifndef TAG_BUILD
		scripted_show_hud(!on);
#endif

		if (!on)
		{
			console_clear();
			g_terminal_render_enable = false;
		}
		else
		{
			g_terminal_render_enable = true;
		}
	}

	return on;
}

static bool render_infinite_framerate_setup(bool on, bool last)
{
	if (on != last)
	{
		debug_disable_frame_rate_throttle = on;
		display_framerate = on;
		rasterizer_debug_options.vblank_interval = 1 - on;
	}

	return on;
}

static void render_debug_toggle_default_lightmaps_texaccum_setup(long *mode, long *last_mode)
{
	*mode = PIN(*mode, 0, k_number_of_default_lightmaps_texaccum_modes - 1);

	if (*mode != *last_mode)
	{
		switch (*mode)
		{
		case _default_lightmaps_texaccum_all_layers:
			render_layer_enable_all(true);
			console_printf("All layers");
			break;

		case _default_lightmaps_texaccum_lightmaps_only:
			render_layer_enable_all(false);
			render_layer_enable("lightmap", true);
			render_layer_enable("sh", true);
			console_printf("lightmaps only");
			break;

		case _default_lightmaps_texaccum_texaccum_only:
			render_layer_enable_all(false);
			render_layer_enable("tex", true);
			console_printf("texaccum only");
			break;
		}
	}

	*last_mode = *mode;
}
