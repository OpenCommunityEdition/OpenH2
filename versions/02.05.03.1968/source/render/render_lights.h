#ifndef __RENDER_LIGHTS_H__
#define __RENDER_LIGHTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void render_lights(void);

/* ---------- globals */

extern bool debug_lights;
extern bool render_default_lighting;
extern bool render_default_lighting_at_console;
extern bool render_default_lighting_automatic;
extern long render_light_restrict_by_light_index;
extern bool render_light_traversal;

#endif // __RENDER_LIGHTS_H__
