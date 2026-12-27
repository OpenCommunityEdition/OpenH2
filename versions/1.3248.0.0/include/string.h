#pragma once
#include <stddef.h>
extern "C" {
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
int _stricmp(const char *, const char *);
int _strnicmp(const char *, const char *, size_t);
char *strcpy(char *, const char *);
char *strncpy(char *, const char *, size_t);
char *strcat(char *, const char *);
char *strncat(char *, const char *, size_t);
size_t strlen(const char *);
size_t wcslen(const wchar_t *);
char *strchr(const char *, int);
char *strrchr(const char *, int);
char *strstr(const char *, const char *);
char *strtok(char *, const char *);
}
extern "C" __declspec(dllimport) int strncpy_s(char *, size_t, const char *, size_t);
extern "C" char *strtok_s(char *, const char *, char **);
#include <wchar.h>
extern "C" int strncat_s(char *,size_t,char const *,size_t);
extern "C" char *strpbrk(const char *, const char *);
extern "C" __declspec(dllimport) wchar_t *wcspbrk(const wchar_t *, const wchar_t *);
extern "C" int memcpy_s(void *, size_t, void const *, size_t);
template<size_t N> inline int strncpy_s(char (&dest)[N], char const *src, size_t count)
{
	return strncpy_s(dest, N, src, count);
}
