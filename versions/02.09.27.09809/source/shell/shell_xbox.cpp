/* ---------- headers */

#include "cseries/cseries.h"

#ifdef _XBOX

#include "cache/physical_memory_map.h"
#ifdef OPENH2_NATIVE
/* port: use the host's launch and exception services. */
#include "xbox/shell.h"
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
#ifndef OPENH2_NATIVE
/* port: the native shell does not use the Xbox debug monitor. */
#include <xtl.h>
#include <xbdm.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shell\\shell_xbox.cpp"

/* ---------- prototypes */

static void kernel_initialize(void);
#ifndef OPENH2_NATIVE
/* port: code protection belongs to the host. */
static void write_protect_code(void);
#endif

/* ---------- globals */

window_data window_globals;

static char faked_xbox_command_line[8] = { 0 };

/* ---------- public code */

int main(void)
{
	system_debug_memory_internal("initial call into main()", THIS_FILE, 101);
	system_debug_memory_internal("before write_protect_code()", THIS_FILE, 103);
	write_protect_code();
#ifdef OPENH2_NATIVE
	/* port: the Xbox supplies the title drive before cseries starts. */
	if (!shell_platform_mount())
		return EXIT_FAILURE;
#endif
	system_debug_memory_internal("before kernel_initialize()", THIS_FILE, 105);
	kernel_initialize();
	system_debug_memory_internal("before ditching persistent buffer", THIS_FILE, 107);
	rasterizer_preinitialize();
	system_debug_memory_internal("before physical_memory_allocate()", THIS_FILE, 109);
	physical_memory_initialize();
#ifdef OPENH2_NATIVE
	/* port: a failed desktop reservation leaves no memory stage to push. */
	if (!physical_memory_get_remaining())
	{
		shell_platform_unmount();
		return EXIT_FAILURE;
	}
#endif
	system_debug_memory_internal("after physical_memory_allocate()", THIS_FILE, 111);
	system_debug_memory_internal("after file_system_cache_initialize()", THIS_FILE, 113);
	physical_memory_stage_push(_memory_stage_game_initialize);

#ifdef OPENH2_NATIVE
	/* port: keep the same protected region on both desktops. */
	shell_platform_run([]()
#else
	__try
#endif
	{
		if (shell_initialize())
		{
			main_loop();
			shell_dispose();
		}
#ifdef OPENH2_NATIVE
	/* port: the platform invokes the halt handler on a trapped fault. */
	}, main_halt_and_catch_fire);
#else
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
		main_halt_and_catch_fire();
	}
#endif

	physical_memory_stage_pop(_memory_stage_game_initialize);
	physical_memory_dispose();
#ifdef OPENH2_NATIVE
	/* port: keep both drives available until the worker has joined. */
	shell_platform_unmount();
#endif
	system_exit(EXIT_SUCCESS);

	return EXIT_SUCCESS;
}

bool shell_platform_initialize(void)
{
#ifdef OPENH2_NATIVE
	/* port: a new native launch can follow a failed shell in the same process. */
	csmemset(faked_xbox_command_line, 0, sizeof(faked_xbox_command_line));
	char const *title = shell_platform_launch_title();
	if (title && strcmp(title, "XDEMOS") == 0)
	{
		csstrnzcat(faked_xbox_command_line, "xdemo ", NUMBEROF(faked_xbox_command_line));
	}
#else
	DWORD get_launch_info_result;
	LAUNCH_DATA launch_data;
	DWORD launch_data_type;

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

#endif
	return true;
}

void shell_platform_verify(void)
{
}

void shell_platform_dispose(void)
{
#ifdef OPENH2_NATIVE
	/* port: release the previous title's command line on shell shutdown. */
	csmemset(faked_xbox_command_line, 0, sizeof(faked_xbox_command_line));
#endif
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

#ifndef OPENH2_NATIVE
/* port: the debug monitor and XDK allocator callbacks are Xbox-only. */
/* A stray write into the code raises an exception at once. */
static void write_protect_code(void)
{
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
#endif

#elif !defined(SAPIEN_BUILD)

#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "input/input_windows.h"
#include "input/input_xbox.h"
#include "main/main.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

#include <windows.h>

/* ---------- prototypes */

static LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

/* ---------- globals */

window_data window_globals;

static char *shell_command_line;

/* ---------- public code */

char *shell_get_command_line(void)
{
	return shell_command_line;
}

bool shell_platform_initialize(void)
{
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

void shell_idle(void)
{
	MSG message;

	if (!shell_application_is_paused())
	{
		while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				main_exit_game();
			}
			else
			{
				TranslateMessage(&message);
				DispatchMessage(&message);
			}
		}
	}
	else
	{
		BOOL result = GetMessage(&message, NULL, 0, 0);

		if (result == 0 || result == -1)
		{
			main_exit_game();
		}
		else
		{
			TranslateMessage(&message);
			DispatchMessage(&message);
		}
	}
}

/* ---------- private code */

static LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_ACTIVATEAPP:
		if (input_get_mouse_state())
		{
			shell_application_pause(wParam == 0);
		}
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	case WM_KEYDOWN:
	case WM_CHAR:
	case WM_SYSKEYDOWN:
	case WM_SYSCHAR:
		input_add_key(message, wParam, lParam);
		break;
	default:
		return DefWindowProc(window, message, wParam, lParam);
	}

	return 0;
}

/* ---------- public code */

#if !defined(TOOL_BUILD) && !defined(GUERILLA_BUILD)

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	__try
	{
		SetLastError(0);
		shell_command_line = lpCmdLine;
		window_globals.hInstance = hInstance;
		window_globals.nCmdShow = nCmdShow;
		window_globals.MainWndProc = MainWndProc;
		window_globals.hWndPresentTarget = NULL;
		csstrnzcpy(window_globals.class_name, "halo", NUMBEROF(window_globals.class_name));
		csstrnzcpy(window_globals.window_title, "halo", NUMBEROF(window_globals.window_title));

		if (shell_initialize())
		{
			main_loop();
			shell_dispose();
		}
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
	}

	return 0;
}

#endif

#endif // !defined(SAPIEN_BUILD)
