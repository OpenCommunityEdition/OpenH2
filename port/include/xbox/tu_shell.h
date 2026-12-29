#ifndef OPENH2_XBOX_TU_SHELL_H
#define OPENH2_XBOX_TU_SHELL_H
#pragma once

#include "xbox/code_pages.h"

/* ---------- constants */

enum
{
	ERROR_SUCCESS = 0,
	LDT_TITLE = 0,
	/* TU xbox_allocator_type names for bits 16..23. */
	eXALLOCAllocatorId_D3D8 = 0x80,
	eXALLOCAllocatorId_D3DX8 = 0x81,
	eXALLOCAllocatorId_DSOUND = 0x82,
	eXALLOCAllocatorId_XAPI = 0x83,
	eXALLOCAllocatorId_XACT = 0x84,
	eXALLOCAllocatorId_XBOXKERNEL = 0x85,
	eXALLOCAllocatorId_XBDM = 0x86,
	eXALLOCAllocatorId_XGRAPHICS = 0x87,
	eXALLOCAllocatorId_XONLINE = 0x88,
	eXALLOCAllocatorId_XVOICE = 0x89,
	eXALLOCAllocatorId_XHV = 0x8a,
	eXALLOCAllocatorId_USB = 0x8b,
	eXALLOCAllocatorId_XMV = 0x8c,
	eXALLOCAllocatorId_SHADERCOMPILER = 0x8d,
	XALLOC_ALIGNMENT_16 = 4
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
	/* TU shell_sound_memory_allocate checks bits 0..12, 24..27 and 30.
	   Keep the other fields intact when forwarding the entire word. */
	unsigned short dwObjectType : 13;
	unsigned short low_flags : 3;
	unsigned char dwAllocatorId;
	unsigned char dwAlignment : 4;
	/* TU XMemAllocDefault selects page protection with bits 28..29 and physical memory with bit 31. */
	unsigned char protection_index : 2;
	unsigned char dwZeroInitialize : 1;
	unsigned char physical : 1;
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
