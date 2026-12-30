#pragma once

/* ---------- headers */

#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "cseries/allocation.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include <stdarg.h>
#include <stdio.h>

/* ---------- macros */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- code */

bool profile_global_enable = false;

#ifndef OPENH2_TEST_RESTART
/* Only the restart test links the TU memory pool for voice. */
long memory_pool_allocation_size(long) { abort(); }
void memory_pool_initialize(s_memory_pool *, char const *, long, c_allocation_base *) { abort(); }
#endif
