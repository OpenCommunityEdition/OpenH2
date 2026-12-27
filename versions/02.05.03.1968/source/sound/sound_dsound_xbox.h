#ifndef __SOUND_DSOUND_XBOX_H__
#define __SOUND_DSOUND_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries_platform.h"
#include "cseries/cseries.h"
#include "sound/platform_sound.h"

/* ---------- forward declarations */

struct _DSEFFECTIMAGEDESC;

/* ---------- prototypes */

void interrupt_time_error(long *result, char const *string);
_DSEFFECTIMAGEDESC *dsound_xbox_get_effect_image(void);
void *dsound_get(void);
bool dsound_paused(void);
void dsound_error_internal(long error_code, char *format);

/* ---------- globals */

extern long interrupt_result;

#endif // __SOUND_DSOUND_XBOX_H__
