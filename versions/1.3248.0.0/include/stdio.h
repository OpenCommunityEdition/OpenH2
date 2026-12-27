#pragma once
#include <stddef.h>
#include <stdarg.h>
extern "C" {
int printf(const char *, ...);
int sscanf(const char *, const char *, ...);
int sprintf(char *, const char *, ...);
int _snprintf(char *, size_t, const char *, ...);
int _vsnprintf(char *, size_t, const char *, va_list);
}
typedef struct _iobuf FILE;
extern "C" int fprintf(FILE *, const char *, ...);
extern "C" int _snprintf_s(char *, size_t, size_t, const char *, ...);
extern "C" __declspec(dllimport) int fopen_s(FILE **, const char *, const char *);
extern "C" __declspec(dllimport) FILE *fopen(const char *, const char *);
extern "C" __declspec(dllimport) int fclose(FILE *);
extern "C" __declspec(dllimport) char *fgets(char *, int, FILE *);
#define FILENAME_MAX 260
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
extern "C" {
int sprintf_s(char *, size_t, const char *, ...);
__declspec(dllimport) int fseek(FILE *, long, int);
__declspec(dllimport) long ftell(FILE *);
__declspec(dllimport) size_t fread(void *, size_t, size_t, FILE *);
size_t fwrite(const void *, size_t, size_t, FILE *);
}
extern "C" int wprintf(wchar_t const *, ...);
extern "C" __declspec(dllimport) wchar_t *fgetws(wchar_t *, int, FILE *);
extern "C" int fwscanf(FILE *, const wchar_t *, ...);
extern "C" int fscanf(FILE *, const char *, ...);
extern "C" int vfprintf(FILE *, const char *, va_list);
