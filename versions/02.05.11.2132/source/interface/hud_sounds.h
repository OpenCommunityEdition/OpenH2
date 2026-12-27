#ifndef __HUD_SOUNDS_H__
#define __HUD_SOUNDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct tag_block;

/* ---------- prototypes */

void hud_play_sound(long user_index, long type_flags, tag_block *sounds, long *sound_handles, word *sound_flags);

#endif // __HUD_SOUNDS_H__
