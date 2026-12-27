/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "ime/ime_interface.h"
#endif
#include "main/main.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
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

#define THIS_FILE "..\\rasterizer\\rasterizer_settings.cpp"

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

/* How a setting is kept in the registry, which only the game does. One entry behind the last is empty. */
struct s_video_setting
{
	char name[16];
	unsigned long type;
	unsigned long size;
	long *value;
	void (*set)(long const *value);
};

/* ---------- prototypes */

#ifndef TAG_BUILD
void ImeUi_SetScreenDimension(unsigned int width, unsigned int height);
#endif
static void enumerate_resolution_modes(void);
static bool resolution_is_supported(long width, long height);
static int __cdecl compare_display_modes(void const *a, void const *b);
static void position_window(void);
static void validate_video_settings(void);

/* ---------- globals */

#ifndef TAG_BUILD
static char k_video_settings_registry_key[] = "Software\\Microsoft\\Halo 2\\Video Settings";
#endif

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

static s_video_setting g_video_setting_table[k_video_setting_count] =
{
	{ "ScreenResX", REG_DWORD, sizeof(long), &g_video_settings.width, rasterizer_settings_set_screen_width },
	{ "ScreenResY", REG_DWORD, sizeof(long), &g_video_settings.height, rasterizer_settings_set_screen_height },
	{ "ScreenRefresh", REG_DWORD, sizeof(long), &g_video_settings.refresh_rate, rasterizer_settings_set_refresh_rate },
	{ "AspectRatio", REG_DWORD, sizeof(long), &g_video_settings.aspect_ratio, rasterizer_settings_set_aspect_ratio },
	{ "DisplayMode", REG_DWORD, sizeof(long), &g_video_settings.display_mode, rasterizer_settings_set_display_mode },
	{ "Brightness", REG_DWORD, sizeof(long), &g_video_settings.brightness, rasterizer_settings_set_brightness },
	{ "Gamma", REG_DWORD, sizeof(long), &g_video_settings.gamma, rasterizer_settings_set_gamma },
	{ "AntiAliasing", REG_DWORD, sizeof(long), &g_video_settings.antialiasing, rasterizer_settings_set_antialiasing },
	{ "HudSize", REG_DWORD, sizeof(long), &g_video_settings.hud_size, rasterizer_settings_set_hud_size },
	{ "SafeArea", REG_DWORD, sizeof(long), &g_video_settings.safe_area, rasterizer_settings_set_safe_area },
	{ "LevelOfDetail", REG_DWORD, sizeof(long), &g_video_settings.level_of_detail, rasterizer_settings_set_level_of_detail }
};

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

static D3DFORMAT g_depth_stencil_formats[k_depth_stencil_format_count] =
{
	D3DFMT_D24S8,
	D3DFMT_D24X4S4
};

/* ---------- code */

static void enumerate_resolution_modes(void)
{
	UINT adapter;
	long mode_index;
	D3DFORMAT format;
	D3DDISPLAYMODE mode;

	if (g_resolution_modes_enumerated)
	{
		return;
	}
	g_resolution_modes_enumerated = true;

	adapter = rasterizer_get_adapter();
	if (FAILED(global_d3d_object->GetAdapterDisplayMode(adapter, &mode)))
	{
		error(_error_silent, "### ERROR failed to find current adapter display mode");
		main_exit_game();
		return;
	}
	format = mode.Format;

	long format_index;

	for (format_index = 0; format_index < k_depth_stencil_format_count; format_index++)
	{
		if (SUCCEEDED(global_d3d_object->CheckDepthStencilMatch(adapter, D3DDEVTYPE_HAL, format, format, g_depth_stencil_formats[format_index])))
		{
			rasterizer_globals.depth_stencil_format = g_depth_stencil_formats[format_index];
			break;
		}
	}

	if (format_index == k_depth_stencil_format_count)
	{
		error(_error_silent, "### rasterizer: couldn't find a depth-stencil format we like");
		main_exit_game();
		return;
	}

	UINT mode_count = global_d3d_object->GetAdapterModeCount(adapter, format);

	match_assert(THIS_FILE, 333, mode_count);

	D3DDISPLAYMODE *modes = new D3DDISPLAYMODE[mode_count];

	if (!modes)
	{
		error(_error_silent, "### OUT OF MEMORY enumerating adapter modes");
		main_exit_game();
		return;
	}

	long filtered_mode_count = 0;

	for (UINT adapter_mode_index = 0; adapter_mode_index < mode_count; adapter_mode_index++)
	{
		if (FAILED(global_d3d_object->EnumAdapterModes(adapter, format, adapter_mode_index, &mode)))
		{
			continue;
		}

		modes[filtered_mode_count] = mode;
		filtered_mode_count++;
	}

	if (!filtered_mode_count)
	{
		error(_error_silent, "### found no usable video modes!!!");
		main_exit_game();
		delete[] modes;
		return;
	}

	qsort(modes, filtered_mode_count, sizeof(D3DDISPLAYMODE), compare_display_modes);
	g_resolution_modes = new s_resolution_mode[filtered_mode_count];

	s_resolution_mode *work_mode = NULL;

	g_resolution_modes_count = 0;
	g_video_settings.resolution_index = 0;

	bool first_mode = true;

	for (mode_index = 0; mode_index < filtered_mode_count; mode_index++)
	{
		if (!resolution_is_supported(modes[mode_index].Width, modes[mode_index].Height))
		{
			continue;
		}

		if (first_mode || modes[mode_index].Width != modes[mode_index - 1].Width || modes[mode_index].Height != modes[mode_index - 1].Height)
		{
			work_mode = &g_resolution_modes[g_resolution_modes_count];
			g_resolution_modes_count++;
			match_assert(THIS_FILE, 390, g_resolution_modes_count <= filtered_mode_count);

			work_mode->width = modes[mode_index].Width;
			work_mode->height = modes[mode_index].Height;
			work_mode->refresh_rate_count = 1;
			work_mode->refresh_rates[0] = modes[mode_index].RefreshRate;
		}
		else if (modes[mode_index].RefreshRate != modes[mode_index - 1].RefreshRate)
		{
			match_assert(THIS_FILE, 399, work_mode);

			if (work_mode->refresh_rate_count < NUMBEROF(work_mode->refresh_rates))
			{
				work_mode->refresh_rates[work_mode->refresh_rate_count] = modes[mode_index].RefreshRate;
				work_mode->refresh_rate_count++;

				/* 59 and 60 Hz are the same to the player */
				if (work_mode->refresh_rate_count >= 2 &&
					work_mode->refresh_rates[work_mode->refresh_rate_count - 2] == 59 &&
					work_mode->refresh_rates[work_mode->refresh_rate_count - 1] == 60)
				{
					work_mode->refresh_rate_count--;
					work_mode->refresh_rates[work_mode->refresh_rate_count - 1] = 60;
				}
			}
		}

		first_mode = false;
	}

	delete[] modes;
	modes = NULL;
}

static bool resolution_is_supported(long width, long height)
{
	for (long index = 0; index < NUMBEROF(g_supported_resolutions); index++)
	{
		if (width == g_supported_resolutions[index].width && height == g_supported_resolutions[index].height)
		{
			return true;
		}
	}

	return false;
}

static int __cdecl compare_display_modes(void const *a, void const *b)
{
	D3DDISPLAYMODE const *mode_a = (D3DDISPLAYMODE const *)a;
	D3DDISPLAYMODE const *mode_b = (D3DDISPLAYMODE const *)b;
	int result = mode_a->Width - mode_b->Width;

	if (result == 0)
	{
		result = mode_a->Height - mode_b->Height;
	}

	if (result == 0)
	{
		result = mode_a->RefreshRate - mode_b->RefreshRate;
	}

	return result;
}

void rasterizer_settings_restore_defaults(void)
{
	g_video_settings = g_default_video_settings;

	for (long index = 0; index < k_video_setting_count; index++)
	{
		if (g_video_setting_table[index].set)
		{
			g_video_setting_table[index].set(g_video_setting_table[index].value);
		}
	}

	rasterizer_settings_apply(false, false);
}

#ifndef TAG_BUILD
/* What this is called is not known. As in rasterizer_settings_initialize, the messages show the disposition instead of the error. */
void rasterizer_settings_save(void)
{
	HKEY key = NULL;
	DWORD disposition = 0;
	LONG result = RegCreateKeyExA(HKEY_CURRENT_USER, k_video_settings_registry_key, 0, NULL, 0, KEY_WRITE, NULL, &key, &disposition);

	if (result != ERROR_SUCCESS)
	{
		error(_error_silent, "failed to open video settings registry key for writing: 0x%x", result);
		return;
	}

	for (long index = 0; index < k_video_setting_count; index++)
	{
		if (RegSetValueExA(key, g_video_setting_table[index].name, 0, REG_DWORD, (BYTE const *)g_video_setting_table[index].value, g_video_setting_table[index].size) != ERROR_SUCCESS)
		{
			RegCloseKey(key);
			error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
			return;
		}
	}

	RegCloseKey(key);
}

#endif
void rasterizer_settings_initialize(bool borderless)
{
	long mode;
	long res_index;

	if (!shell_command_line_flag_is_set((e_shell_command_line_flag)28) &&
		(!g_system_capabilities.hardware_vertex_processing ||
		g_system_capabilities.video_memory_size < 100 * 1024 * 1024 ||
		g_system_capabilities.system_memory < 1200 ||
		g_system_capabilities.performance_rating < 3.6))
	{
		g_default_video_settings = g_low_video_settings;
	}

	g_initializing_video_settings = true;
#ifdef TAG_BUILD
	rasterizer_settings_restore_defaults();
#else
	HKEY key = NULL;
	DWORD type = 0;
	DWORD size = 0;
	DWORD disposition = 0;
	long value;
	LONG result = RegCreateKeyExA(HKEY_CURRENT_USER, k_video_settings_registry_key, 0, NULL, 0, KEY_QUERY_VALUE | KEY_WRITE, NULL, &key, &disposition);

	if (result != ERROR_SUCCESS)
	{
		error(_error_silent, "failed to open video settings registry key for writing: 0x%x", result);
		return;
	}

	if (disposition == REG_CREATED_NEW_KEY)
	{
		g_video_settings = g_default_video_settings;

		for (long index = 0; index < k_video_setting_count; index++)
		{
			if (RegSetValueExA(key, g_video_setting_table[index].name, 0, REG_DWORD, (BYTE const *)g_video_setting_table[index].value, g_video_setting_table[index].size) != ERROR_SUCCESS)
			{
				RegCloseKey(key);
				error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
				return;
			}
			if (g_video_setting_table[index].set)
			{
				g_video_setting_table[index].set(g_video_setting_table[index].value);
			}
		}
	}
	else if (disposition == REG_OPENED_EXISTING_KEY)
	{
		for (long index = 0; index < k_video_setting_count; index++)
		{
			type = REG_DWORD;
			size = g_video_setting_table[index].size;

			if (RegQueryValueExA(key, g_video_setting_table[index].name, NULL, &type, (BYTE *)&value, &size) == ERROR_SUCCESS &&
				type == REG_DWORD && size == g_video_setting_table[index].size)
			{
				if (g_video_setting_table[index].set)
				{
					g_video_setting_table[index].set(&value);
				}
			}
			else
			{
				g_video_settings = g_default_video_settings;
				if (RegSetValueExA(key, g_video_setting_table[index].name, 0, REG_DWORD, (BYTE const *)g_video_setting_table[index].value, g_video_setting_table[index].size) != ERROR_SUCCESS)
				{
					RegCloseKey(key);
					error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
					return;
				}
			}
		}
	}
	else
	{
		RegCloseKey(key);
		error(_error_silent, "unknown error openeing video settings registry key: 0x%x", disposition);
		g_video_settings = g_default_video_settings;
		return;
	}

	RegCloseKey(key);
#endif
	if (g_video_settings.display_mode == _rasterizer_settings_display_mode_funky_full_screen)
	{
		g_video_settings.display_mode = _rasterizer_settings_display_mode_fullscreen;
	}
	g_initializing_video_settings = false;

	validate_video_settings();
	if (borderless && g_video_settings.display_mode == _rasterizer_settings_display_mode_fullscreen)
	{
		g_video_settings.display_mode = _rasterizer_settings_display_mode_funky_full_screen;
	}

	mode = g_video_settings.display_mode;
	rasterizer_settings_set_display_mode(&mode);
	res_index = g_video_settings.resolution_index;
	rasterizer_settings_set_resolution(&res_index);
	rasterizer_settings_apply(true, false);
}

void rasterizer_settings_dispose(void)
{
}

void rasterizer_settings_update_bounds(void)
{
	rasterizer_set_resolution(g_video_settings.width, g_video_settings.height);
}

long rasterizer_settings_get_display_mode(void)
{
	return g_video_settings.display_mode;
}

long rasterizer_settings_get_aspect_ratio(void)
{
	return g_video_settings.aspect_ratio;
}

long rasterizer_settings_get_resolution(void)
{
	return g_video_settings.resolution_index;
}

long rasterizer_settings_get_brightness(void)
{
	return g_video_settings.brightness;
}

long rasterizer_settings_get_gamma(void)
{
	return g_video_settings.gamma;
}

long rasterizer_settings_get_antialiasing(void)
{
	return g_video_settings.antialiasing;
}

long rasterizer_settings_get_hud_size(void)
{
	return g_video_settings.hud_size;
}

long rasterizer_settings_get_safe_area(void)
{
	return g_video_settings.safe_area;
}

long rasterizer_settings_get_resolution_count(void)
{
	long count;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed)
	{
		count = NUMBEROF(g_supported_resolutions);
	}
	else
	{
		enumerate_resolution_modes();
		count = g_resolution_modes_count;
	}

	return count;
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

long rasterizer_settings_get_screen_height(void)
{
	return g_video_settings.height;
}

long rasterizer_settings_get_screen_width(void)
{
	return g_video_settings.width;
}

long rasterizer_settings_get_screen_aspect_ratio(void)
{
	unsigned long i;
	long aspect_ratio = _rasterizer_settings_aspect_ratio_4_by_3;

	for (i = 0; i < NUMBEROF(g_supported_resolutions); i++)
	{
		if (g_video_settings.width == g_supported_resolutions[i].width && g_video_settings.height == g_supported_resolutions[i].height)
		{
			aspect_ratio = g_supported_resolutions[i].aspect_ratio;
			break;
		}
	}

#ifndef TAG_BUILD
	match_assert(THIS_FILE, 723, i < NUMBEROF(g_supported_resolutions));
#endif

	return aspect_ratio;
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

long rasterizer_settings_get_level_of_detail(void)
{
	return g_video_settings.level_of_detail;
}

long rasterizer_settings_get_refresh_rate(void)
{
	return g_video_settings.refresh_rate;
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

void rasterizer_settings_set_aspect_ratio(long const *value)
{
	long aspect_ratio = *value;

	g_video_settings.aspect_ratio = aspect_ratio;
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

void rasterizer_settings_set_brightness(long const *value)
{
	long brightness = *value;

	switch (brightness)
	{
	case 0:
		rasterizer_globals.unknownC4 = -0.15f;
		break;
	case 1:
		rasterizer_globals.unknownC4 = -0.1f;
		break;
	case 2:
		rasterizer_globals.unknownC4 = -0.05f;
		break;
	case 3:
		rasterizer_globals.unknownC4 = 0.0f;
		break;
	case 4:
		rasterizer_globals.unknownC4 = 0.05f;
		break;
	case 5:
		rasterizer_globals.unknownC4 = 0.1f;
		break;
	case 6:
		rasterizer_globals.unknownC4 = 0.15f;
		break;
	case 7:
		rasterizer_globals.unknownC4 = 0.2f;
		break;
	case 8:
		rasterizer_globals.unknownC4 = 0.25f;
		break;
	case 9:
		rasterizer_globals.unknownC4 = 0.3f;
		break;
	default:
		rasterizer_globals.unknownC4 = 0.0f;
		brightness = 4;
		break;
	}

	g_video_settings.brightness = brightness;
}

void rasterizer_settings_set_gamma(long const *value)
{
	long gamma = *value;

	switch (gamma)
	{
	case 0:
		rasterizer_globals.unknownC0 = 1.0f;
		break;
	case 1:
		rasterizer_globals.unknownC0 = 1.0f / 1.2f;
		break;
	case 2:
		rasterizer_globals.unknownC0 = 1.0f / 1.3f;
		break;
	case 3:
		rasterizer_globals.unknownC0 = 1.0f / 1.4f;
		break;
	case 4:
		rasterizer_globals.unknownC0 = 1.0f / 1.6f;
		break;
	case 5:
		rasterizer_globals.unknownC0 = 1.0f / 1.8f;
		break;
	case 6:
		rasterizer_globals.unknownC0 = 1.0f / 2.0f;
		break;
	case 7:
		rasterizer_globals.unknownC0 = 1.0f / 2.2f;
		break;
	case 8:
		rasterizer_globals.unknownC0 = 1.0f / 2.4f;
		break;
	case 9:
		rasterizer_globals.unknownC0 = 1.0f / 2.6f;
		break;
	case 10:
		rasterizer_globals.unknownC0 = 1.0f / 2.8f;
		break;
	default:
		rasterizer_globals.unknownC0 = 1.0f;
		gamma = 0;
		break;
	}

	g_video_settings.gamma = gamma;
}

void rasterizer_settings_set_antialiasing(long const *value)
{
	long antialiasing = *value;
	D3DMULTISAMPLE_TYPE multisample_type;

	switch (antialiasing)
	{
	case 0:
		multisample_type = D3DMULTISAMPLE_NONE;
		break;
	case 1:
		multisample_type = D3DMULTISAMPLE_2_SAMPLES;
		break;
	case 2:
		multisample_type = D3DMULTISAMPLE_4_SAMPLES;
		break;
	default:
		multisample_type = D3DMULTISAMPLE_NONE;
		break;
	}

	DWORD quality1 = 0;
	DWORD quality2 = 0;

	if (multisample_type != D3DMULTISAMPLE_NONE &&
		SUCCEEDED(global_d3d_object->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, (D3DFORMAT)rasterizer_globals.back_buffer_format, rasterizer_globals.display_mode != _rasterizer_display_mode_fullscreen, multisample_type, &quality1)) &&
		SUCCEEDED(global_d3d_object->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, (D3DFORMAT)rasterizer_globals.depth_stencil_format, rasterizer_globals.display_mode != _rasterizer_display_mode_fullscreen, multisample_type, &quality2)))
	{
		g_rasterizer_multisample_type = multisample_type;
		g_rasterizer_multisample_quality = FLOOR(MIN(quality1 - 1, quality2 - 1), 0);
	}
	else
	{
		g_rasterizer_multisample_type = D3DMULTISAMPLE_NONE;
		g_rasterizer_multisample_quality = 0;
	}

	if (global_d3d_device)
	{
		rasterizer_globals.device_lost = true;
		rasterizer_reset_device(false);
	}

	g_video_settings.antialiasing = antialiasing;
}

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

void rasterizer_settings_set_screen_width(long const *value)
{
	g_video_settings.width = *value;
}

void rasterizer_settings_set_screen_height(long const *value)
{
	g_video_settings.height = *value;
}

void rasterizer_settings_set_refresh_rate(long const *value)
{
	g_video_settings.refresh_rate = *value;
}

void rasterizer_settings_set_level_of_detail(long const *value)
{
	long level_of_detail = *value;

	g_video_settings.level_of_detail = level_of_detail;
	render_set_quality(level_of_detail);
}

void rasterizer_settings_set_editor_screen_size(long width, long height)
{
	match_assert(THIS_FILE, 1015, shell_application_type() == _shell_application_editor);

	g_video_settings.resolution_index = NONE;
	g_video_settings.width = width;
	g_video_settings.height = height;
}

void rasterizer_settings_apply(bool force, bool unused)
{
	if (shell_application_type() == _shell_application_game)
	{
		validate_video_settings();
	}

#ifdef TAG_BUILD
	match_assert(THIS_FILE, 1038, g_video_settings.display_mode == _rasterizer_settings_display_mode_windowed);
#endif

	bool display_mode_changed = force ||
		g_video_settings.display_mode == _rasterizer_settings_display_mode_fullscreen && rasterizer_is_windowed() ||
		g_video_settings.display_mode != _rasterizer_settings_display_mode_fullscreen && !rasterizer_is_windowed();
	bool refresh_rate_changed = force || g_video_settings.refresh_rate != rasterizer_globals.refresh_rate;
	bool resolution_changed = force || display_mode_changed ||
		g_video_settings.width != rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0 ||
		g_video_settings.height != rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	bool windowed = g_video_settings.display_mode != _rasterizer_settings_display_mode_fullscreen;

	if (!display_mode_changed && !refresh_rate_changed && !resolution_changed)
	{
		return;
	}

	if (display_mode_changed)
	{
		switch (g_video_settings.display_mode)
		{
		case _rasterizer_settings_display_mode_fullscreen:
			rasterizer_globals.display_mode = _rasterizer_display_mode_fullscreen;
			break;
		case _rasterizer_settings_display_mode_windowed:
			rasterizer_globals.display_mode = _rasterizer_display_mode_windowed;
			break;
		case _rasterizer_settings_display_mode_funky_full_screen:
			rasterizer_globals.display_mode = _rasterizer_display_mode_borderless;
			break;
		default:
			match_assert(THIS_FILE, 1094, 0);
			rasterizer_globals.display_mode = _rasterizer_display_mode_fullscreen;
			break;
		}

		if (window_globals.hWnd)
		{
			DWORD ex_style = 0;
			DWORD style = rasterizer_get_window_style(rasterizer_globals.display_mode, &ex_style);

			SetWindowLongW(window_globals.hWnd, GWL_STYLE, style);
			SetWindowLongW(window_globals.hWnd, GWL_EXSTYLE, ex_style);
		}
	}

	if (refresh_rate_changed && !windowed)
	{
		rasterizer_globals.refresh_rate = (short)g_video_settings.refresh_rate;
	}

	if (resolution_changed)
	{
#ifndef TAG_BUILD
		if (c_ime_interface::exists())
		{
			ImeUi_SetScreenDimension(g_video_settings.width, g_video_settings.height);
		}
#endif
		rasterizer_set_resolution(g_video_settings.width, g_video_settings.height);
	}

	if (global_d3d_device)
	{
		rasterizer_globals.device_lost = true;
		rasterizer_reset_device(unused);
	}

	position_window();
}

static void position_window(void)
{
	if (window_globals.hWnd && global_d3d_object)
	{
		bool windowed = g_video_settings.display_mode != _rasterizer_settings_display_mode_fullscreen;
		UINT flags = SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOOWNERZORDER | 0x8;
		RECT window_rect;

		if (!windowed)
		{
			bool monitor_found = false;
			HMONITOR monitor = global_d3d_object->GetAdapterMonitor(rasterizer_get_adapter());

			if (monitor)
			{
				MONITORINFO info;

				info.cbSize = sizeof(info);
#ifdef TAG_BUILD
				if (GetMonitorInfoW(monitor, &info))
#else
				if (GetMonitorInfoA(monitor, &info))
#endif
				{
					monitor_found = true;
					window_rect = info.rcMonitor;
				}
			}

			if (!monitor_found)
			{
				match_assert(THIS_FILE, 1191, false);
				window_rect.top = 0;
				window_rect.left = 0;
				window_rect.bottom = g_video_settings.height;
				window_rect.right = g_video_settings.width;
			}

			LONG style = GetWindowLongW(window_globals.hWnd, GWL_STYLE);

			style &= ~WS_CAPTION;
			SetWindowLongW(window_globals.hWnd, GWL_STYLE, style);
			style = GetWindowLongW(window_globals.hWnd, GWL_EXSTYLE);
			style &= ~WS_EX_WINDOWEDGE;
			SetWindowLongW(window_globals.hWnd, GWL_EXSTYLE, style);
			AdjustWindowRectEx(&window_rect, GetWindowLongW(window_globals.hWnd, GWL_STYLE), FALSE, GetWindowLongW(window_globals.hWnd, GWL_EXSTYLE));
			flags &= ~(SWP_NOSIZE | SWP_NOMOVE);
		}
		else if (shell_application_type() == _shell_application_game)
		{
			window_rect.top = 0;
			window_rect.left = 0;
			window_rect.bottom = g_video_settings.height;
			window_rect.right = g_video_settings.width;
			AdjustWindowRectEx(&window_rect, GetWindowLongW(window_globals.hWnd, GWL_STYLE), FALSE, GetWindowLongW(window_globals.hWnd, GWL_EXSTYLE));
			flags &= ~SWP_NOSIZE;
		}
		else
		{
			csmemset(&window_rect, 0, sizeof(window_rect));
		}

		SetWindowPos(window_globals.hWnd, HWND_NOTOPMOST, window_rect.left, window_rect.top, window_rect.right - window_rect.left, window_rect.bottom - window_rect.top, flags);
	}
}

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
bool rasterizer_settings_resolution_modes_available(void)
{
	return g_resolution_modes_count != 0;
}
