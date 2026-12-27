#ifndef __TEST_VIDEO_H__
#define __TEST_VIDEO_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

#ifdef _XBOX
void test_display_video_standard(void);
#else
inline void test_display_video_standard(void) {}
#endif

#endif // __TEST_VIDEO_H__
