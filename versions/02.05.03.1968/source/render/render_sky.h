#ifndef __RENDER_SKY_H__
#define __RENDER_SKY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void render_sky_prepare_for_window(void);
void render_sky(void);
void render_sky_submit_lens_flares(void);

#endif // __RENDER_SKY_H__
