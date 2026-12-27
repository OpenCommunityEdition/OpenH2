#ifndef __SOUND_XBOX_SHELL_H__
#define __SOUND_XBOX_SHELL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct _XALLOC_ATTRIBUTES;

/* ---------- prototypes */

void shell_sound_memory_initialize(void);
void shell_sound_memory_dispose(void);
void *shell_sound_memory_allocate(unsigned long size, _XALLOC_ATTRIBUTES attributes);
unsigned long shell_sound_memory_size(void *address, _XALLOC_ATTRIBUTES attributes);
void shell_sound_memory_free(void *address, _XALLOC_ATTRIBUTES attributes);

#endif // __SOUND_XBOX_SHELL_H__
