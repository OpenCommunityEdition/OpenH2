#ifndef __EDITOR_RENDER_STUBS_H__
#define __EDITOR_RENDER_STUBS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_window_index;
union rectangle2d;

/* ---------- prototypes */

void editor_render_debug(void);
void editor_render_scene(long render_mode);
void editor_render_ui(e_window_index window, rectangle2d const *bounds);

#endif // __EDITOR_RENDER_STUBS_H__
