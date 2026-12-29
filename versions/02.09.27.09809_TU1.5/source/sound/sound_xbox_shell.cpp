/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"
#include "sound/sound_xbox_shell.h"

#ifdef OPENH2_NATIVE
/* port: use the same allocation word as the TU shell. */
#include "xbox/tu_shell.h"
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_xbox_shell.cpp"

enum
{
	k_magic_xbox_sound_memory_size = 0xCC,
	k_magic_xbox_sound_memory_object_type = 1
};

/* ---------- globals */

void *g_shell_sound_memory;
bool g_shell_sound_memory_in_use;

/* ---------- public code */

void shell_sound_memory_initialize(void)
{
	match_assert(THIS_FILE, 22, g_shell_sound_memory==NULL);
	g_shell_sound_memory = runtime_state_malloc_aligned("dsound", NULL, k_magic_xbox_sound_memory_size, 4);
	match_assert(THIS_FILE, 24, g_shell_sound_memory);
	g_shell_sound_memory_in_use = false;
}

void shell_sound_memory_dispose(void)
{
	match_assert(THIS_FILE, 32, !g_shell_sound_memory_in_use);
	g_shell_sound_memory = NULL;
}

void *shell_sound_memory_allocate(unsigned long size, _XALLOC_ATTRIBUTES attributes)
{
	void *result = NULL;

	match_assert(THIS_FILE, 43, attributes.dwAllocatorId==eXALLOCAllocatorId_DSOUND);
	if (attributes.dwObjectType == k_magic_xbox_sound_memory_object_type)
	{
		match_assert(THIS_FILE, 47, g_shell_sound_memory);
		match_assert(THIS_FILE, 48, !g_shell_sound_memory_in_use);
		match_assert(THIS_FILE, 49, size<=k_magic_xbox_sound_memory_size);
		match_assert(THIS_FILE, 50, attributes.dwAlignment==XALLOC_ALIGNMENT_16);

#ifdef OPENH2_NATIVE
		/* port: the reserved object is unavailable until startup and cannot grow. */
		if (!g_shell_sound_memory || g_shell_sound_memory_in_use ||
			size > k_magic_xbox_sound_memory_size || attributes.dwAlignment != XALLOC_ALIGNMENT_16)
			return NULL;
#endif
		g_shell_sound_memory_in_use = true;
		if (attributes.dwZeroInitialize)
		{
			csmemset(g_shell_sound_memory, 0, k_magic_xbox_sound_memory_size);
		}
		result = g_shell_sound_memory;
	}
	else
	{
		result = XMemAllocDefault(size, *(unsigned long *)&attributes);
	}

	return result;
}

unsigned long shell_sound_memory_size(void *address, _XALLOC_ATTRIBUTES attributes)
{
	unsigned long size = 0;

	match_assert(THIS_FILE, 75, attributes.dwAllocatorId==eXALLOCAllocatorId_DSOUND);
	if (g_shell_sound_memory == address)
	{
		match_assert(THIS_FILE, 79, g_shell_sound_memory_in_use);
		match_assert(THIS_FILE, 80, g_shell_sound_memory);
		size = k_magic_xbox_sound_memory_size;
	}
	else
	{
		size = XMemSizeDefault(address, *(unsigned long *)&attributes);
	}

	return size;
}

void shell_sound_memory_free(void *address, _XALLOC_ATTRIBUTES attributes)
{
	match_assert(THIS_FILE, 96, attributes.dwAllocatorId==eXALLOCAllocatorId_DSOUND);
	if (g_shell_sound_memory == address)
	{
		match_assert(THIS_FILE, 100, g_shell_sound_memory_in_use);
		g_shell_sound_memory_in_use = false;
	}
	else
	{
		XMemFreeDefault(address, *(unsigned long *)&attributes);
	}
}
