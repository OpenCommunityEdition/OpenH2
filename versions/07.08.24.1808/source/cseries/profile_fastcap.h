#ifndef __PROFILE_FASTCAP_H__
#define __PROFILE_FASTCAP_H__
#pragma once

/* ---------- prototypes */

#ifdef _XBOX
bool profile_fastcap_instrumented(void);
void profile_fastcap_reset(void);
void profile_fastcap_start_profiling(char const *path, long buffer_size);
void profile_fastcap_stop_profiling(bool save);
#else
#define profile_fastcap_instrumented() false
#define profile_fastcap_reset()
#define profile_fastcap_start_profiling(path, buffer_size)
#define profile_fastcap_stop_profiling(save)
#endif

#endif // __PROFILE_FASTCAP_H__
