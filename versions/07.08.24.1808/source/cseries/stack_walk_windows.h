#ifndef __STACK_WALK_WINDOWS_H__
#define __STACK_WALK_WINDOWS_H__
#pragma once

/* ---------- headers */

#include <stdio.h>
#include "cseries/system_headers.h"

#ifdef TAG_BUILD

/* ---------- inline code */

/* the tools walk no stacks: what is left of these functions is empty and in this header */

inline void stack_walk_initialize(void)
{
}

inline void stack_walk_dispose(void)
{
}

inline void stack_walk(short levels_to_ignore)
{
}

#else

/* ---------- forward declarations */

struct debug_symbol_table;

/* ---------- prototypes */

void stack_walk_initialize(void);
void stack_walk_dispose(void);
void stack_walk_disregard_symbol_names(bool disregard);
void stack_walk(short levels_to_ignore);
void stack_walk_to_buffer(short levels_to_ignore, long levels_to_walk, unsigned long *out_stack_walk_buffer);
void stack_walk_with_context(FILE *stream, short levels_to_ignore, CONTEXT *context);
void stack_walk_print(FILE *stream, CONTEXT *context, long levels_to_walk, unsigned long const *code_addresses);
bool load_symbol_table(char const *filename, debug_symbol_table *symbol_table);
void free_symbol_table(debug_symbol_table *symbol_table);
char const *symbol_name_from_address(unsigned long address, debug_symbol_table *symbol_table, long *out_fixup_offset);
unsigned long base_address_from_symbol_name(char const *name, debug_symbol_table *symbol_table);

#endif // TAG_BUILD

#endif // __STACK_WALK_WINDOWS_H__
