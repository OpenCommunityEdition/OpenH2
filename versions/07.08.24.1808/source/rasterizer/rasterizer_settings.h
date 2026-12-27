#ifndef __RASTERIZER_SETTINGS_H__
#define __RASTERIZER_SETTINGS_H__
#pragma once

/* The video settings of the Windows version. Only the names that assertions show are the program's own: g_video_settings, g_resolution_modes_count, g_supported_resolutions and
_rasterizer_settings_display_mode_windowed. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_rasterizer_settings_display_mode_fullscreen = 0,
	_rasterizer_settings_display_mode_windowed,
	_rasterizer_settings_display_mode_borderless,
	k_rasterizer_settings_display_mode_count,

	/* names of the program */
	_rasterizer_settings_display_mode_last_user_selectable = _rasterizer_settings_display_mode_windowed,
	_rasterizer_settings_display_mode_funky_full_screen = _rasterizer_settings_display_mode_borderless
};

enum
{
	_rasterizer_settings_aspect_ratio_4_by_3 = 0,
	_rasterizer_settings_aspect_ratio_16_by_9,
	_rasterizer_settings_aspect_ratio_16_by_10,
	k_rasterizer_settings_aspect_ratio_count
};

/* ---------- types */

/* What the computer can do. The game asks PCCompat.dll (rasterizer_get_video_support), whose names of the values are in the comments; the tools never set it. */
struct s_system_capabilities
{
	long hardware_vertex_processing; /* VideoDeviceSupportsHardwareTnL */
	long pixel_shader_version; /* VideoDeviceSupportedPixelShaderVersion */
	unsigned long video_memory_size;
	long system_memory; /* SystemMemory */
	long cpu_speed; /* CpuMaxSpeed, times CpuLogicalCores */
	long cinematic_shadow; /* CinematicShadow */
	long allow_vsync; /* AllowVsync */
	double performance_rating; /* CPUScore */
	double d3d_score; /* D3DScore */
	double disk_score; /* DiskScore */
	double graphics_score; /* GraphicsScore */
	double memory_score; /* MemoryScore */
	double system_score; /* SystemScore */
};

/* ---------- prototypes */

void rasterizer_settings_restore_defaults(void);
void rasterizer_settings_save(void);
bool rasterizer_settings_resolution_modes_available(void);
void rasterizer_settings_initialize(bool borderless);
void rasterizer_settings_dispose(void);
void rasterizer_settings_update_bounds(void);

long rasterizer_settings_get_display_mode(void);
long rasterizer_settings_get_aspect_ratio(void);
long rasterizer_settings_get_resolution(void);
long rasterizer_settings_get_brightness(void);
long rasterizer_settings_get_gamma(void);
long rasterizer_settings_get_antialiasing(void);
long rasterizer_settings_get_hud_size(void);
long rasterizer_settings_get_safe_area(void);
long rasterizer_settings_get_resolution_count(void);
long rasterizer_settings_get_resolution_width(long index);
long rasterizer_settings_get_resolution_height(long index);
long rasterizer_settings_get_screen_height(void);
long rasterizer_settings_get_screen_width(void);
long rasterizer_settings_get_screen_aspect_ratio(void);
long rasterizer_settings_get_resolution_refresh_rate(unsigned long resolution_index, unsigned long refresh_rate_index);
long rasterizer_settings_get_resolution_refresh_rate_count(unsigned long resolution_index);
long rasterizer_settings_get_level_of_detail(void);
long rasterizer_settings_get_refresh_rate(void);

void rasterizer_settings_set_display_mode(long const *value);
void rasterizer_settings_set_aspect_ratio(long const *value);
void rasterizer_settings_set_resolution(long const *value);
void rasterizer_settings_set_screen_size(long width, long height);
void rasterizer_settings_set_brightness(long const *value);
void rasterizer_settings_set_gamma(long const *value);
void rasterizer_settings_set_antialiasing(long const *value);
void rasterizer_settings_set_hud_size(long const *value);
void rasterizer_settings_set_safe_area(long const *value);
void rasterizer_settings_set_screen_width(long const *value);
void rasterizer_settings_set_screen_height(long const *value);
void rasterizer_settings_set_refresh_rate(long const *value);
void rasterizer_settings_set_level_of_detail(long const *value);
void rasterizer_settings_set_editor_screen_size(long width, long height);
void rasterizer_settings_apply(bool force, bool unused);

/* ---------- globals */

extern s_system_capabilities g_system_capabilities;

#endif // __RASTERIZER_SETTINGS_H__
