#ifndef OPENH2_XBOX_TU_SHELL_H
#define OPENH2_XBOX_TU_SHELL_H
#pragma once

#include "xbox/code_pages.h"

/* ---------- constants */

enum
{
	ERROR_SUCCESS = 0,
	LDT_TITLE = 0,
	eXALLOCAllocatorId_DSOUND = 0x82,
	eXALLOCAllocatorId_XVOICE = 0x89,
	eXALLOCAllocatorId_XHV = 0x8a
};

/* ---------- types */

#define WINAPI __stdcall
typedef unsigned long DWORD;
typedef unsigned long SIZE_T;

/* TU shell_platform_initialize reserves 0xc00 bytes and compares the first string. */
struct LAUNCH_DATA
{
	unsigned char Data[0xc00];
};

/* TU XMemAlloc dispatches on bits 16..23. Preserve the whole word for the recipient. */
struct alignas(4) __attribute__((may_alias)) _XALLOC_ATTRIBUTES
{
	unsigned short low;
	unsigned char dwAllocatorId;
	unsigned char high;
};

typedef _XALLOC_ATTRIBUTES XALLOC_ATTRIBUTES;
static_assert(sizeof(XALLOC_ATTRIBUTES) == 4 && __builtin_offsetof(XALLOC_ATTRIBUTES, dwAllocatorId) == 2);

/* ---------- prototypes */

extern "C" DWORD WINAPI XGetLaunchInfo(DWORD *type, LAUNCH_DATA *data);
extern "C" void *WINAPI XMemAlloc(SIZE_T dwSize, DWORD dwAllocAttributes);
extern "C" void WINAPI XMemFree(void *pAddress, DWORD dwAllocAttributes);
extern "C" SIZE_T WINAPI XMemSize(void *pAddress, DWORD dwAllocAttributes);

/* The TU Release memory macros call the default recipients directly. */
extern "C" void *WINAPI XMemAllocDefault(SIZE_T size, DWORD attributes);
extern "C" void WINAPI XMemFreeDefault(void *address, DWORD attributes);
extern "C" SIZE_T WINAPI XMemSizeDefault(void *address, DWORD attributes);

#endif
