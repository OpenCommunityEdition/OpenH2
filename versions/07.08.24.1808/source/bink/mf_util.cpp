/* The name of this file is a guess, see mf_util.h. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/mf_util.h"

#include <windows.h>
#include <objbase.h>

/* ---------- globals */

static HANDLE g_trace_file = INVALID_HANDLE_VALUE;

/* ---------- code */

inline HRESULT hresult_from_win32(unsigned long error)
{
	return HRESULT_FROM_WIN32(error);
}

HRESULT mf_trace_open(wchar_t const *filename)
{
	if (g_trace_file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(g_trace_file);
		g_trace_file = INVALID_HANDLE_VALUE;
	}

	HRESULT hr = S_OK;

	if (filename)
	{
		g_trace_file = CreateFileW(filename, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
		if (g_trace_file == INVALID_HANDLE_VALUE)
		{
			hr = hresult_from_win32(GetLastError());
		}
	}

	return hr;
}

void mf_trace(wchar_t const *format, ...)
{
}

void mf_trace_close(void)
{
	CloseHandle(g_trace_file);
}

/* The caller frees the text with CoTaskMemFree. */
HRESULT mf_get_window_text(HWND window, wchar_t **out_text, DWORD *out_length)
{
	if (out_text == NULL)
	{
		return E_POINTER;
	}

	*out_text = NULL;

	int length = GetWindowTextLengthA(window);
	if (length < 0)
	{
		return E_UNEXPECTED;
	}

	wchar_t *text = (wchar_t *)CoTaskMemAlloc(sizeof(wchar_t) * (length + 1));
	if (text == NULL)
	{
		return E_OUTOFMEMORY;
	}

	if (length == 0)
	{
		text[0] = L'\0';
	}
	else
	{
		if (!GetWindowTextW(window, text, length + 1))
		{
			CoTaskMemFree(text);
			return HRESULT_FROM_WIN32(GetLastError());
		}
	}

	*out_text = text;
	if (out_length)
	{
		*out_length = length;
	}

	return S_OK;
}
