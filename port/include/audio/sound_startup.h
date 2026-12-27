#ifndef __SOUND_STARTUP_H__
#define __SOUND_STARTUP_H__
#pragma once

/* ---------- prototypes */

struct s_sound_preferences;

/* sep27 sound_dsound_xbox.h. The game link still requires the MCPX provider. */
bool platform_sound_initialize(s_sound_preferences const *preferences);
void platform_sound_dispose(void);
void sound_dispose_after_fault(void);

#endif
