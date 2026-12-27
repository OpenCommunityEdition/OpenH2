#ifndef __DEBUG_KEYS_H__
#define __DEBUG_KEYS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void debug_keys_enable(bool enable);
void debug_keys_initialize(void);
void debug_keys_dispose(void);
void debug_keys_update(void);

#endif // __DEBUG_KEYS_H__
