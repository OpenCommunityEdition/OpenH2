#ifndef __RASTERIZER_DX8_ERRORS_H__
#define __RASTERIZER_DX8_ERRORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"

/* ---------- macros */

/* Both want a bool success. */
#define RASTERIZER_DX8_CALL_STRING(call, string) \
	{ \
		HRESULT hr= call; \
		success= success && SUCCEEDED(hr); \
		if (!success) \
		{ \
			rasterizer_error(hr, string); \
		} \
	}

#define RASTERIZER_DX8_CALL(call) RASTERIZER_DX8_CALL_STRING(call, #call)

/* ---------- prototypes */

void rasterizer_error(long hr, char const *format, ...);

#endif // __RASTERIZER_DX8_ERRORS_H__
