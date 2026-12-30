/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#ifdef OPENH2_NATIVE
/* port: the desktop supplies storage, launch data and executable mappings. */
#include "xbox/tu_shell.h"
#include "xbox/shell_storage.h"
/* port: drain outstanding work before releasing an interrupted shell's memory. */
#include "cache/animation_cache.h"
#include "cseries/async.h"
#include "cseries/runtime_state.h"
#include "saved_games/game_state.h"
#else
#include "cseries/cseries_windows_debug.h"
#endif
#include "cseries/debug_memory.h"
#include "main/main.h"
#include "networking/online/voice_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_xbox_shell.h"

#include <stdlib.h>
#ifdef OPENH2_NATIVE
/* port: report loader failures before TU error services start. */
#include <stdio.h>
#else
#include <xtl.h>
#include <xbdm.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\shell\\shell_xbox.cpp"

/* ---------- prototypes */

static void kernel_initialize(void);
static void write_protect_code(void);

/* ---------- globals */

window_data window_globals;

static char faked_xbox_command_line[8] = { 0 };

/* ---------- public code */

int main(void)
{
#ifdef OPENH2_NATIVE
	/* port: check the disc and acquire storage before starting any game services. */
	if (!shell_platform_mount())
		return EXIT_FAILURE;
#endif
	system_debug_memory_internal("initial call into main()", THIS_FILE, 101);
	system_debug_memory_internal("before write_protect_code()", THIS_FILE, 103);
	write_protect_code();
	system_debug_memory_internal("before kernel_initialize()", THIS_FILE, 105);
	kernel_initialize();
	system_debug_memory_internal("before ditching persistent buffer", THIS_FILE, 107);
	rasterizer_preinitialize();
	system_debug_memory_internal("before physical_memory_allocate()", THIS_FILE, 109);
	physical_memory_initialize();
	system_debug_memory_internal("after physical_memory_allocate()", THIS_FILE, 111);
	system_debug_memory_internal("after file_system_cache_initialize()", THIS_FILE, 113);
	physical_memory_stage_push(_memory_stage_game_initialize);

#ifdef OPENH2_NATIVE
	/* port: a rejected launch or a returning halt can skip normal disposal. */
	bool shell_disposed = false;
	/* port: handle native C++ exceptions without intercepting OS faults. */
	try
#else
	__try
#endif
	{
		if (shell_initialize())
		{
			main_loop();
			shell_dispose();
#ifdef OPENH2_NATIVE
			/* port: normal shutdown has already joined the worker. */
			shell_disposed = true;
#endif
		}
	}
#ifdef OPENH2_NATIVE
	/* port: preserve the TU switch that lets exceptions propagate. */
	catch (...)
	{
		if (!g_catch_exceptions)
			throw;
#else
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
#endif
		main_halt_and_catch_fire();
	}

#ifdef OPENH2_NATIVE
	/* port: queued callbacks can still own pointers into the runtime buffer. */
	if (!shell_disposed)
	{
		/* port: closing the game state files needs the running worker. */
		game_state_dispose();
		async_dispose();
		/* port: rejected startup and faults can skip shell_dispose. */
		animation_cache_delete();
		runtime_state_shell_dispose();
	}
	/* port: both paths have joined the file worker. */
	shell_platform_unmount();
#endif
	physical_memory_stage_pop(_memory_stage_game_initialize);
	physical_memory_dispose();
	system_exit(EXIT_SUCCESS);
#if defined(OPENH2_NATIVE) && defined(DEBUG)
	/* port: keep tracking available to the halt path until it returns. */
	debug_memory_manager_dispose();
#endif

	return EXIT_SUCCESS;
}

bool shell_platform_initialize(void)
{
	DWORD get_launch_info_result;
	LAUNCH_DATA launch_data;
	DWORD launch_data_type;

#ifdef OPENH2_NATIVE
	/* port: repeated launches share the same process on desktop. */
	faked_xbox_command_line[0] = 0;
#endif
	get_launch_info_result = XGetLaunchInfo(&launch_data_type, &launch_data);
	if (get_launch_info_result == ERROR_SUCCESS)
	{
		switch (launch_data_type)
		{
		case LDT_TITLE:
			if (strcmp((char const *)launch_data.Data, "XDEMOS") == 0)
			{
				csstrnzcat(faked_xbox_command_line, "xdemo ", NUMBEROF(faked_xbox_command_line));
			}
			break;
		}
	}

	return true;
}

void shell_platform_verify(void)
{
}

void shell_platform_dispose(void)
{
}

void shell_screen_pause(bool paused)
{
}

char *shell_get_command_line(void)
{
	return faked_xbox_command_line;
}

void shell_idle(void)
{
}

/* ---------- private code */

static void kernel_initialize(void)
{
}

/* A stray write into the code raises an exception at once. */
static void write_protect_code(void)
{
#ifdef OPENH2_NATIVE
	/* port: the loader already protects executable pages. Track the game image. */
	void const *base;
	unsigned long size;
	if (!shell_get_code_module((void const *)write_protect_code, &base, &size))
	{
		/* port: TU system_exit enters the halt path, which needs initialized devices. */
		fprintf(stderr, "OpenH2 could not verify read-only executable code at startup\n");
		exit(EXIT_FAILURE);
	}
	debug_track_nonheap_alloc(base, size, _debug_memory_type_normal, THIS_FILE, 253, "code", "OpenH2", NULL);
#else
	PDM_WALK_MODSECT walk_modsect = NULL;
	DWORD previous_protection;
	PDM_WALK_MODULES walk_modules = NULL;
	DMN_MODLOAD module_load;
	DMN_SECTIONLOAD module_section_load;

	while (DmWalkLoadedModules(&walk_modules, &module_load) != XBDM_ENDOFLIST)
	{
		debug_track_nonheap_alloc(module_load.BaseAddress, module_load.Size, _debug_memory_type_normal, THIS_FILE, 253, "code", module_load.Name, NULL);

		walk_modsect = NULL;
		while (DmWalkModuleSections(&walk_modsect, module_load.Name, &module_section_load) != XBDM_ENDOFLIST)
		{
			if (module_section_load.BaseAddress < write_protect_code &&
				(byte *)module_section_load.BaseAddress + module_section_load.Size > (void *)write_protect_code)
			{
				VirtualProtect(module_section_load.BaseAddress, module_section_load.Size, PAGE_READONLY, &previous_protection);
			}
		}
		DmCloseModuleSections(walk_modsect);
	}
	DmCloseLoadedModules(walk_modules);
#endif
}

/* ---------- public code */

void *WINAPI XMemAlloc(SIZE_T dwSize, DWORD dwAllocAttributes)
{
	XALLOC_ATTRIBUTES *attributes = (XALLOC_ATTRIBUTES *)&dwAllocAttributes;
	void *result = NULL;

	switch (attributes->dwAllocatorId)
	{
	case eXALLOCAllocatorId_DSOUND:
		result = shell_sound_memory_allocate(dwSize, *attributes);
		break;
	case eXALLOCAllocatorId_XVOICE:
	case eXALLOCAllocatorId_XHV:
		result = voice_memory_allocate(dwSize, *attributes);
		break;
	default:
		result = XMemAlloc_Internal(dwSize, dwAllocAttributes);
		break;
	}

	return result;
}

void WINAPI XMemFree(void *pAddress, DWORD dwAllocAttributes)
{
	XALLOC_ATTRIBUTES *attributes = (XALLOC_ATTRIBUTES *)&dwAllocAttributes;

	switch (attributes->dwAllocatorId)
	{
	case eXALLOCAllocatorId_DSOUND:
		shell_sound_memory_free(pAddress, *attributes);
		break;
	case eXALLOCAllocatorId_XVOICE:
	case eXALLOCAllocatorId_XHV:
		voice_memory_free(pAddress, *attributes);
		break;
	default:
		XMemFree_Internal(pAddress, dwAllocAttributes);
		break;
	}
}

SIZE_T WINAPI XMemSize(void *pAddress, DWORD dwAllocAttributes)
{
	SIZE_T result = 0;
	XALLOC_ATTRIBUTES *attributes = (XALLOC_ATTRIBUTES *)&dwAllocAttributes;

	switch (attributes->dwAllocatorId)
	{
	case eXALLOCAllocatorId_DSOUND:
		result = shell_sound_memory_size(pAddress, *attributes);
		break;
	case eXALLOCAllocatorId_XVOICE:
	case eXALLOCAllocatorId_XHV:
		result = voice_memory_size(pAddress, *attributes);
		break;
	default:
		result = XMemSize_Internal(pAddress, dwAllocAttributes);
		break;
	}

	return result;
}
