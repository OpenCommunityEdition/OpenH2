#ifndef __RASTERIZER_PREINITIALIZE_H__
#define __RASTERIZER_PREINITIALIZE_H__
#pragma once

/* ---------- prototypes */

void rasterizer_determine_display_parameters(unsigned long video_standard, unsigned long video_flags);
bool vulkan_preinitialize(int width, int height, bool *presented);

#endif // __RASTERIZER_PREINITIALIZE_H__
