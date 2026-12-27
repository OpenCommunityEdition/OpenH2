#ifndef __RASTERIZER_DX9_MAIN_H__
#define __RASTERIZER_DX9_MAIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx9/d3d9_interfaces.h"

/* ---------- prototypes */

/* All names here are ours. */
UINT rasterizer_get_adapter(void);
bool rasterizer_is_windowed(void);
DWORD rasterizer_get_window_style(long display_mode, DWORD *ex_style);
void rasterizer_set_resolution(long width, long height);
bool rasterizer_get_video_support(void); // the game asks before it starts
HRESULT rasterizer_get_adapter_memory_size(long *megabytes);
void rasterizer_preload_created_textures(void);
void rasterizer_preload_texture_later(struct bitmap_data *bitmap);
void rasterizer_preload_textures_for_time(unsigned long milliseconds);
void rasterizer_restore_windows_vertex_shader_constants(void);
real rasterizer_get_display_aspect_ratio(void);

/* It has the name of 2004 now (rasterizer_xbox_main.h). */
#define rasterizer_reset_device rasterizer_recreate_device

/* ---------- globals */

extern D3DMULTISAMPLE_TYPE g_rasterizer_multisample_type;
extern DWORD g_rasterizer_multisample_quality;

#endif // __RASTERIZER_DX9_MAIN_H__
