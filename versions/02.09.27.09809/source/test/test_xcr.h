#ifndef __TEST_XCR_H__
#define __TEST_XCR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

#ifdef _XBOX
void test_xcr_monkey_enable(bool setting);
#else
inline void test_xcr_monkey_enable(bool setting) {}
#endif

#endif // __TEST_XCR_H__
