#ifndef __DAMAGED_MEDIA_H__
#define __DAMAGED_MEDIA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void damaged_media_halt_and_display_error(void);
void damaged_media_clear_error(void);
void damaged_media_update(void);
void damaged_media_render(void);

#endif // __DAMAGED_MEDIA_H__
