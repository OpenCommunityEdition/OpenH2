#ifndef __HAVOK_MEMORY_INTERFACE_H__
#define __HAVOK_MEMORY_INTERFACE_H__
#pragma once

/* Gives the headers of the SDK Bungie's hkMemory, whose virtual table differs from the one in the SDK.
   Files that use both have to include this before any header of hkbase. */

/* ---------- headers */

#include "physics/havok_memory_pool.h"

#include <hkbase/types/hkBaseTypes.h>
#include <hkbase/types/hkEnum.h>
#include <hkbase/types/hkBool.h>

/* The SDK's header still has the statistics and the macros that declare allocators. Its class and the
   functions that call it get other names. */
#define hkMemory hkMemory_sdk
#define hkAllocate hkAllocate_sdk
#define hkDeallocate hkDeallocate_sdk
#define hkAlignedAllocate hkAlignedAllocate_sdk
#define hkAlignedDeallocate hkAlignedDeallocate_sdk
#define hkAllocateChunk hkAllocateChunk_sdk
#define hkDeallocateChunk hkDeallocateChunk_sdk
#define hkAllocateStack hkAllocateStack_sdk
#define hkDeallocateStack hkDeallocateStack_sdk
#include <hkbase/memory/hkMemory.h>
#undef hkMemory
#undef hkAllocate
#undef hkDeallocate
#undef hkAlignedAllocate
#undef hkAlignedDeallocate
#undef hkAllocateChunk
#undef hkDeallocateChunk
#undef hkAllocateStack
#undef hkDeallocateStack

/* ---------- inlines */

template<typename t_type>
inline t_type *hkAllocate(int count, HK_MEMORY_CLASS memory_class)
{
	return static_cast<t_type *>(hkMemory::getInstance().allocate(count * hkSizeOf(t_type), memory_class));
}

template<typename t_type>
inline void hkDeallocate(t_type *data)
{
	hkMemory::getInstance().deallocate(static_cast<void *>(data));
}

template<typename t_type>
inline t_type *hkAlignedAllocate(int alignment, int count, HK_MEMORY_CLASS memory_class)
{
	return static_cast<t_type *>(hkMemory::getInstance().alignedAllocate(alignment, count * hkSizeOf(t_type), memory_class));
}

template<typename t_type>
inline void hkAlignedDeallocate(t_type *data)
{
	hkMemory::getInstance().alignedDeallocate(static_cast<void *>(data));
}

template<typename t_type>
inline t_type *hkAllocateChunk(int count, HK_MEMORY_CLASS memory_class)
{
	return static_cast<t_type *>(hkMemory::getInstance().allocateChunk(count * hkSizeOf(t_type), memory_class));
}

template<typename t_type>
inline void hkDeallocateChunk(t_type *data, int count, HK_MEMORY_CLASS memory_class)
{
	hkMemory &memory = hkMemory::getInstance();

	memory.deallocateChunk(static_cast<void *>(data), count * hkSizeOf(t_type), memory_class);
}

template<typename t_type>
inline t_type *hkAllocateStack(int count)
{
	hkMemory &memory = hkMemory::getInstance();

	return static_cast<t_type *>(memory.allocateStack(count * hkSizeOf(t_type)));
}

template<typename t_type>
inline void hkDeallocateStack(t_type *data, int count)
{
	hkMemory::getInstance().deallocateStack(static_cast<void *>(data), count * hkSizeOf(t_type));
}

#endif // __HAVOK_MEMORY_INTERFACE_H__
