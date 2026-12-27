#ifndef __PLATFORM_SOUND_EFFECTS_XBOX_H__
#define __PLATFORM_SOUND_EFFECTS_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct _DSMIXBINVOLUMEPAIR;

/* ---------- prototypes */

bool platform_sound_xbox_build_mixbins(bool surround_enabled, long output_effect, long channel_type, real gain, _DSMIXBINVOLUMEPAIR *mixbins, long *in_out_mixbin_count);

#endif // __PLATFORM_SOUND_EFFECTS_XBOX_H__
