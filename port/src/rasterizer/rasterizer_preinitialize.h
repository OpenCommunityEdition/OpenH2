#ifndef __RASTERIZER_PREINITIALIZE_H__
#define __RASTERIZER_PREINITIALIZE_H__
#pragma once

/* ---------- prototypes */

struct SDL_Window;

void rasterizer_determine_display_parameters(unsigned long video_standard, unsigned long video_flags);
bool vulkan_preinitialize(int width, int height, bool *presented);
SDL_Window *vulkan_window_new(int width, int height, bool immediate, bool hidden);
void vulkan_window_delete(SDL_Window *window);

#endif // __RASTERIZER_PREINITIALIZE_H__
