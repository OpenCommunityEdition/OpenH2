/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "main/main.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

#include <stdlib.h>
#include <xtl.h>
#include <xbdm.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shell\\shell_xbox.cpp"

/* ---------- prototypes */

#ifdef DEBUG
static void write_protect_code(void);
#endif

/* ---------- globals */

window_data window_globals;

static char faked_xbox_command_line[8] = { 0 };

/* ---------- public code */

void *WINAPI XMemAlloc(SIZE_T dwSize, DWORD dwAllocAttributes)
{
	return XMemAlloc_Internal(dwSize, dwAllocAttributes);
}

void WINAPI XMemFree(void *pAddress, DWORD dwAllocAttributes)
{
	XMemFree_Internal(pAddress, dwAllocAttributes);
}

SIZE_T WINAPI XMemSize(void *pAddress, DWORD dwAllocAttributes)
{
	return XMemSize_Internal(pAddress, dwAllocAttributes);
}

int main(void)
{
	system_debug_memory("initial call into main()");
	system_debug_memory("before code write protection");
#ifdef DEBUG
	write_protect_code();
#endif
	system_debug_memory("before ditching persistent buffer");
	rasterizer_preinitialize();
	system_debug_memory("before physical_memory_allocate()");
	physical_memory_initialize();
	system_debug_memory("physical_memory_allocate()");
	physical_memory_stage_push(_memory_stage_game_initialize);

	if (shell_initialize())
	{
		main_loop();
		shell_dispose();
	}

	physical_memory_stage_pop(_memory_stage_game_initialize);
	physical_memory_dispose();
	system_exit(EXIT_SUCCESS);

	return EXIT_SUCCESS;
}

unsigned char shell_platform_initialize(void)
{
	DWORD launch_type;
	LAUNCH_DATA hurl;
	DWORD get_launch_info_result;

	get_launch_info_result = XGetLaunchInfo(&launch_type, &hurl);
	if (get_launch_info_result == ERROR_SUCCESS)
	{
		switch (launch_type)
		{
		case LDT_TITLE:
			if (strcmp((char const *)hurl.Data, "XDEMOS") == 0)
			{
				strncat_debug(faked_xbox_command_line, "xdemo ", NUMBEROF(faked_xbox_command_line) - 1);
				faked_xbox_command_line[NUMBEROF(faked_xbox_command_line) - 1] = '\0';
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

void shell_screen_pause(unsigned char paused)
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

#ifdef DEBUG
/* A stray write into the code raises an exception at once. */
static void write_protect_code(void)
{
	PDM_WALK_MODSECT walk_sect = NULL;
	DMN_SECTIONLOAD sect_load;
	PDM_WALK_MODULES walk_mod = NULL;
	DMN_MODLOAD mod_load;
	DWORD old_protect;

	while (DmWalkLoadedModules(&walk_mod, &mod_load) != XBDM_ENDOFLIST)
	{
		debug_track_nonheap_alloc(mod_load.BaseAddress, mod_load.Size, _debug_memory_type_normal, THIS_FILE, 215, "code", mod_load.Name, NULL);

		walk_sect = NULL;
		while (DmWalkModuleSections(&walk_sect, mod_load.Name, &sect_load) != XBDM_ENDOFLIST)
		{
			if (sect_load.BaseAddress < write_protect_code &&
				(byte *)sect_load.BaseAddress + sect_load.Size > (void *)write_protect_code)
			{
				VirtualProtect(sect_load.BaseAddress, sect_load.Size, PAGE_READONLY, &old_protect);
			}
		}
		DmCloseModuleSections(walk_sect);
	}
	DmCloseLoadedModules(walk_mod);
}
#endif
