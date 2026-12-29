#ifndef OPENH2_XBOX_PHYSICAL_MEMORY_H
#define OPENH2_XBOX_PHYSICAL_MEMORY_H
#pragma once

/* ---------- constants */

enum
{
	PAGE_NOACCESS = 0x01,
	PAGE_READONLY = 0x02,
	PAGE_READWRITE = 0x04,
	PAGE_GUARD = 0x100,
	PAGE_NOCACHE = 0x200,
	PAGE_WRITECOMBINE = 0x400
};

/* ---------- prototypes */

void *__stdcall XPhysicalAlloc(unsigned long size, unsigned long physical_address, unsigned long alignment, unsigned long protection);
void *__stdcall XPhysicalAllocEx(unsigned long size, unsigned long minimum, unsigned long maximum, unsigned long alignment, unsigned long protection);
unsigned long __stdcall XPhysicalSize(void *address);
bool __stdcall XPhysicalFree(void *address);
bool __stdcall XPhysicalProtect(void *address, unsigned long size, unsigned long protection);
unsigned long __stdcall XQueryMemoryProtect(void const *address);

#endif
