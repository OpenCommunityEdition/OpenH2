#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "ime/ime_interface.h"
#endif
#include "main/main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "render/render.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

#ifdef TAG_BUILD
#include <new>
#endif
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_settings.cpp"

enum
{
	k_maximum_refresh_rates_per_resolution = 8,
	k_video_setting_count = 12,
	k_depth_stencil_format_count = 2
};

/* ---------- types */

struct s_video_settings
{
	long display_mode;
	long aspect_ratio;
	long width;
	long height;
	long refresh_rate;
	long resolution_index;
	long brightness;
	long gamma;
	long antialiasing;
	long hud_size;
	long safe_area;
	long level_of_detail;
};

struct s_supported_resolution
{
	unsigned long width;
	unsigned long height;
	long aspect_ratio;
};

struct s_resolution_mode
{
	unsigned long width;
	unsigned long height;
	unsigned long refresh_rate_count;
	long refresh_rates[k_maximum_refresh_rates_per_resolution];
};

/* ---------- prototypes */

#ifndef TAG_BUILD
void ImeUi_SetScreenDimension(unsigned int width, unsigned int height);
#endif
void enumerate_resolution_modes(void);
bool resolution_is_supported(long width, long height);
int __cdecl compare_display_modes(void const *a, void const *b);
void position_window(void);
static void validate_video_settings(void);

/* ---------- globals */

static s_video_settings g_low_video_settings =
{
	_rasterizer_settings_display_mode_fullscreen, 0, 800, 600, 60, 0, 3, 2, 0, 2, 0, 2
};

static s_video_settings g_default_video_settings =
{
#ifdef TAG_BUILD
	_rasterizer_settings_display_mode_windowed, 0, 800, 600, 60, 0, 3, 2, 0, 2, 0, 0
#else
	_rasterizer_settings_display_mode_fullscreen, 0, 1024, 768, 60, 0, 3, 2, 1, 2, 0, 0
#endif
};

static bool g_initializing_video_settings;
static s_resolution_mode *g_resolution_modes;
static long g_resolution_modes_count;
s_video_settings g_video_settings = g_default_video_settings;
static bool g_resolution_modes_enumerated;

static s_supported_resolution g_supported_resolutions[] =
{
	{ 800, 600, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1024, 768, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1152, 720, _rasterizer_settings_aspect_ratio_16_by_10 },
	{ 1280, 720, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1280, 960, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1280, 1024, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1440, 900, _rasterizer_settings_aspect_ratio_16_by_10 },
	{ 1600, 1200, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1680, 1050, _rasterizer_settings_aspect_ratio_16_by_10 },
	{ 1920, 1080, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1920, 1200, _rasterizer_settings_aspect_ratio_16_by_10 }
};

/* ---------- code */

void enumerate_resolution_modes(void);

bool resolution_is_supported(long width, long height);

int __cdecl compare_display_modes(void const *a, void const *b);

#ifndef TAG_BUILD
/* What this is called is not known. As in rasterizer_settings_initialize, the messages show the disposition instead of the error. */
void rasterizer_settings_save(void);

#endif
void rasterizer_settings_initialize(bool borderless);

void rasterizer_settings_update_bounds(void);

long rasterizer_settings_get_display_mode(void)
{
	return g_video_settings.display_mode;
}

long rasterizer_settings_get_resolution_width(long index)
{
	long width = 0;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed || rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_funky_full_screen)
	{
		match_assert(THIS_FILE, 662, index < NUMBEROF(g_supported_resolutions));
		width = g_supported_resolutions[index].width;
	}
	else
	{
		match_assert(THIS_FILE, 667, index < g_resolution_modes_count);
		width = g_resolution_modes[index].width;
	}

	return width;
}

long rasterizer_settings_get_resolution_height(long index)
{
	long height = 0;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed || rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_funky_full_screen)
	{
		match_assert(THIS_FILE, 685, index < NUMBEROF(g_supported_resolutions));
		height = g_supported_resolutions[index].height;
	}
	else
	{
		match_assert(THIS_FILE, 690, index < g_resolution_modes_count);
		height = g_resolution_modes[index].height;
	}

	return height;
}

long rasterizer_settings_get_resolution_refresh_rate(unsigned long resolution_index, unsigned long refresh_rate_index)
{
	if (resolution_index >= g_resolution_modes_count)
	{
		resolution_index = 0;
	}

	if (refresh_rate_index >= g_resolution_modes[resolution_index].refresh_rate_count)
	{
		refresh_rate_index = 0;
	}

	return g_resolution_modes[resolution_index].refresh_rates[refresh_rate_index];
}

long rasterizer_settings_get_resolution_refresh_rate_count(unsigned long resolution_index)
{
	if (resolution_index >= g_resolution_modes_count)
	{
		resolution_index = 0;
	}

	return g_resolution_modes[resolution_index].refresh_rate_count;
}

void rasterizer_settings_set_display_mode(long const *value)
{
#ifdef TAG_BUILD
	/* the tools always run in a window */
	long display_mode = _rasterizer_settings_display_mode_windowed;
#else
	long display_mode = *value;
#endif

	g_video_settings.display_mode = display_mode;
	validate_video_settings();
}

void rasterizer_settings_set_resolution(long const *value)
{
	long resolution_index = 0;

	if (value)
	{
		resolution_index = *value;
	}

	g_video_settings.resolution_index = resolution_index;
	rasterizer_settings_set_screen_size(rasterizer_settings_get_resolution_width(resolution_index), rasterizer_settings_get_resolution_height(resolution_index));
}

void rasterizer_settings_set_screen_size(long width, long height)
{
	g_video_settings.width = width;
	g_video_settings.height = height;
}

void rasterizer_settings_set_antialiasing(long const *value);

void rasterizer_settings_set_hud_size(long const *value)
{
	long hud_size = *value;

	g_video_settings.hud_size = hud_size;
	rasterizer_globals_unused(hud_size, NONE);
}

void rasterizer_settings_set_safe_area(long const *value)
{
	long safe_area = *value;

	g_video_settings.safe_area = safe_area;
	rasterizer_globals_unused(NONE, safe_area);
}

void rasterizer_settings_set_level_of_detail(long const *value)
{
	long level_of_detail = *value;

	g_video_settings.level_of_detail = level_of_detail;
	render_set_quality(level_of_detail);
}

void rasterizer_settings_apply(bool force, bool unused);

void position_window(void);

/* moves the resolution to the closest one below that the computer has */
static void validate_video_settings(void)
{
	long closest_mode = NONE;
	long closest_refresh_rate_index = NONE;
	long closest_refresh_rate = 0;

	enumerate_resolution_modes();

	if (g_video_settings.display_mode == _rasterizer_settings_display_mode_fullscreen)
	{
		if (g_video_settings.refresh_rate == 0)
		{
			g_video_settings.refresh_rate = 60;
		}

		for (long mode_index = g_resolution_modes_count - 1; closest_mode == NONE && mode_index >= 0; mode_index--)
		{
			s_resolution_mode *mode = &g_resolution_modes[mode_index];

			if (mode->width <= g_video_settings.width && mode->height <= g_video_settings.height)
			{
				for (closest_refresh_rate_index = mode->refresh_rate_count - 1; closest_refresh_rate_index >= 0; closest_refresh_rate_index--)
				{
					if ((unsigned long)(mode->refresh_rates[closest_refresh_rate_index] - 1) <= g_video_settings.refresh_rate)
					{
						closest_refresh_rate = mode->refresh_rates[closest_refresh_rate_index];
						closest_mode = mode_index;
						break;
					}
				}
			}
		}

		if (closest_mode == NONE)
		{
			closest_mode = NONE;
			closest_refresh_rate_index = NONE;
			g_video_settings.display_mode = _rasterizer_settings_display_mode_windowed;
		}
	}

	if (g_video_settings.display_mode == _rasterizer_settings_display_mode_windowed || g_video_settings.display_mode == _rasterizer_settings_display_mode_funky_full_screen)
	{
		for (closest_mode = NUMBEROF(g_supported_resolutions) - 1; closest_mode > 0; closest_mode--)
		{
			if (g_supported_resolutions[closest_mode].width <= g_video_settings.width && g_supported_resolutions[closest_mode].height <= g_video_settings.height)
			{
				break;
			}
		}

		match_assert(THIS_FILE, 1347, closest_mode >= 0);
	}

	match_assert(THIS_FILE, 1352, closest_mode != NONE);

	g_video_settings.width = rasterizer_settings_get_resolution_width(closest_mode);
	g_video_settings.height = rasterizer_settings_get_resolution_height(closest_mode);
	g_video_settings.refresh_rate = closest_refresh_rate;
	g_video_settings.resolution_index = closest_mode;
}

/* Nothing in the tools calls it; the name is ours. */

void rasterizer_settings_set_aspect_ratio(long const *value)
{
	long aspect_ratio = *value;

	g_video_settings.aspect_ratio = aspect_ratio;
}

void rasterizer_settings_set_screen_width(long const *value)
{
	g_video_settings.width = *value;
}

void rasterizer_settings_set_screen_height(long const *value)
{
	g_video_settings.height = *value;
}

long rasterizer_settings_get_resolution(void)
{
	return g_video_settings.resolution_index;
}

long rasterizer_settings_get_refresh_rate(void)
{
	return g_video_settings.refresh_rate;
}

void rasterizer_settings_set_refresh_rate(long const *value)
{
	g_video_settings.refresh_rate = *value;
}

bool rasterizer_settings_resolution_modes_available(void)
{
	return g_resolution_modes_count != 0;
}
