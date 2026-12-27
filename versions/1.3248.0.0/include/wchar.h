#pragma once
#include <stddef.h>
extern "C" {
size_t wcslen(const wchar_t *);
int wcscmp(const wchar_t *, const wchar_t *);
__declspec(dllimport) int wcsncmp(const wchar_t *, const wchar_t *, size_t);
__declspec(dllimport) int _wcsicmp(const wchar_t *, const wchar_t *);
__declspec(dllimport) int wcscpy_s(wchar_t *, size_t, const wchar_t *);
__declspec(dllimport) int wcscat_s(wchar_t *, size_t, const wchar_t *);
__declspec(dllimport) int wcsncpy_s(wchar_t *, size_t, const wchar_t *, size_t);
wchar_t *wcschr(const wchar_t *, wchar_t);
wchar_t *wcsstr(const wchar_t *, const wchar_t *);
int swprintf_s(wchar_t *, size_t, const wchar_t *, ...);
}
extern "C" __declspec(dllimport) long wcstol(const wchar_t *, wchar_t **, int);
extern "C" wchar_t *wcsrchr(wchar_t const *, wchar_t);
template<size_t N> inline int wcscpy_s(wchar_t (&dest)[N], wchar_t const *src)
{
	return wcscpy_s(dest, N, src);
}
template<size_t N> inline int wcsncpy_s(wchar_t (&dest)[N], wchar_t const *src, size_t count)
{
	return wcsncpy_s(dest, N, src, count);
}
