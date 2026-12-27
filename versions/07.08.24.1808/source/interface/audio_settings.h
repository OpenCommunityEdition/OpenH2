#ifndef __AUDIO_SETTINGS_H__
#define __AUDIO_SETTINGS_H__
#pragma once

/* The volume and the speaker configuration, which are kept in the registry. No assertion names this file and its functions: the names are ours. */

/* ---------- prototypes */

void audio_settings_read(void);
void audio_settings_write(void);

#endif // __AUDIO_SETTINGS_H__
