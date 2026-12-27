#ifndef __CSERIES_WINDOWS_DEBUG_H__
#define __CSERIES_WINDOWS_DEBUG_H__
#pragma once

/* ---------- forward declarations */

struct _EXCEPTION_POINTERS;

/* ---------- prototypes */

void runtime_debug_initialize(void);
void runtime_debug_dispose(void);
bool runtime_debug_dump_information(_EXCEPTION_POINTERS *exception_pointers, bool interactive);

#endif // __CSERIES_WINDOWS_DEBUG_H__
