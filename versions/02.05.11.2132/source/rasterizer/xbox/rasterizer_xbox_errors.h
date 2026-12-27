#ifndef __RASTERIZER_XBOX_ERRORS_H__
#define __RASTERIZER_XBOX_ERRORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"

/* ---------- macros */

/* Both want a bool success and the THIS_FILE of the file that uses them. The result is only looked at in debug builds. */
#ifdef DEBUG
#define RASTERIZER_XBOX_CALL_STRING(line, call, string) \
	{ \
		HRESULT hr; \
		DEBUG_XBOX_MEMORY_CONSUMER(string, line); \
		hr= call; \
		xbox_memory_consumer_end(); \
		success= success && SUCCEEDED(hr); \
		if (!success) \
		{ \
			rasterizer_error(hr, string); \
		} \
	}
#else
#define RASTERIZER_XBOX_CALL_STRING(line, call, string) \
	do \
	{ \
		call; \
	} while (0)
#endif

#define RASTERIZER_XBOX_CALL(line, call) RASTERIZER_XBOX_CALL_STRING(line, call, #call)

/* ---------- prototypes */

void rasterizer_error(long hr, char const *format, ...);

#endif // __RASTERIZER_XBOX_ERRORS_H__
