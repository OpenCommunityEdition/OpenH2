#ifndef __RENDER_DEBUG_COMMANDS_H__
#define __RENDER_DEBUG_COMMANDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void render_update_debug_commands(void);

/* ---------- globals */

extern bool render_debug_infinite_framerate;
extern bool render_debug_no_sapien_textures;
extern long render_debug_toggle_default_lightmaps_texaccum;
extern bool render_debug_set_pix_profile_mode;

#endif // __RENDER_DEBUG_COMMANDS_H__
