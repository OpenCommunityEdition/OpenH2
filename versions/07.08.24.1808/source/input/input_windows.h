#ifndef __INPUT_WINDOWS_H__
#define __INPUT_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void input_add_key(unsigned int message, unsigned int wParam, long lParam, unsigned long flags);

#endif // __INPUT_WINDOWS_H__
