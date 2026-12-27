#ifndef __HAVOK_DEBUG_H__
#define __HAVOK_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- macros */

#ifndef DEBUG
#define havok_debug_start() ((void)0)
#endif

/* ---------- prototypes */

void havok_debug_initialize_for_new_map();
void havok_debug_dispose_from_old_map();
void havok_debug_update();
bool havok_debug_force_malloc();

#ifdef DEBUG
void havok_debug_start();
#endif

#endif // __HAVOK_DEBUG_H__
