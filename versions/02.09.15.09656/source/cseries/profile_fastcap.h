#ifndef __PROFILE_FASTCAP_H__
#define __PROFILE_FASTCAP_H__
#pragma once

/* ---------- prototypes */

bool profile_fastcap_instrumented(void);
void profile_fastcap_reset(void);
void profile_fastcap_start_profiling(char const *path, long buffer_size);
void profile_fastcap_stop_profiling(bool save);

#endif // __PROFILE_FASTCAP_H__
