#pragma once
#include <stddef.h>
extern "C" {
int abs(int);
long labs(long);
__declspec(dllimport) double atof(const char *);
__declspec(dllimport) int atoi(const char *);
long atol(const char *);
int rand();
void srand(unsigned);
void *malloc(size_t);
void *realloc(void *, size_t);
void free(void *);
__declspec(dllimport) void qsort(void *, size_t, size_t, int (__cdecl *)(const void *, const void *));
}
extern "C" int atexit(void (__cdecl *)());
extern "C" __declspec(dllimport) int mbstowcs_s(size_t *, wchar_t *, size_t, char const *, size_t);
