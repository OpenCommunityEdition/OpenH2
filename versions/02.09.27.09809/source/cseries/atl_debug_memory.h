#ifndef __ATL_DEBUG_MEMORY_H__
#define __ATL_DEBUG_MEMORY_H__
#pragma once

/* The inline functions of ATL get their memory from debug_malloc in the tag programs. Include this instead of the first header of ATL; the
file's own name is a guess. */

/* ---------- headers */

#include <winsock2.h>
#include <atldef.h>
#include <malloc.h>
#include <stdlib.h>

/* ---------- constants */

#define ATL_FOLDER "C:\\Program Files\\Microsoft Visual Studio .NET 2003\\VC7\\ATLMFC\\INCLUDE\\"

/* ---------- macros */

#define malloc(size) debug_malloc(size, false, ATL_FILE, __LINE__, NULL, NULL, NULL)
#define free(pointer) debug_free(pointer, ATL_FILE, __LINE__)

/* ---------- prototypes */

/* as in cseries/debug_memory.h, which brings the macros of cseries.h for memset and the like: ATL does not know them */
void *debug_malloc(unsigned int size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);

/* ---------- headers of ATL */

#define ATL_FILE ATL_FOLDER "atlalloc.h"
#include <atlalloc.h>
#undef ATL_FILE

#define ATL_FILE ATL_FOLDER "atlconv.h"
#include <atlconv.h>
#undef ATL_FILE

#define ATL_FILE ATL_FOLDER "atlmem.h"
#include <atlmem.h>
#undef ATL_FILE

#undef malloc
#undef free

#endif // __ATL_DEBUG_MEMORY_H__
