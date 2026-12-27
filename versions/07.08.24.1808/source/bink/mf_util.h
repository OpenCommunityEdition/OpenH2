#ifndef __MF_UTIL_H__
#define __MF_UTIL_H__
#pragma once

/* The helpers of the samples of Media Foundation. No assertion names the file, and the names of all this are guesses. */

/* ---------- headers */

#include <windows.h>

/* ---------- macros */

#define TRACE(format_and_arguments) mf_trace format_and_arguments

#define LOG_IF_FAILED(message, hr) \
	if (FAILED(hr)) \
	{ \
		TRACE((L"%s hr=0x%X", message, hr)); \
	}

#define CHECK_HR(hr, message) \
	LOG_IF_FAILED(message, hr) \
	if (FAILED(hr)) \
	{ \
		goto done; \
	}

#define SAFE_RELEASE(object) \
	if (object) \
	{ \
		(object)->Release(); \
		(object) = NULL; \
	}

/* ---------- prototypes */

HRESULT mf_trace_open(wchar_t const *filename);
void mf_trace(wchar_t const *format, ...);
void mf_trace_close(void);
HRESULT mf_get_window_text(HWND window, wchar_t **out_text, DWORD *out_length);

#endif // __MF_UTIL_H__
