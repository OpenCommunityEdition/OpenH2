/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "main/main.h"
#include "math/real_math.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/child_frame.h"
#include "sapien/options_frame.h"
#include "sapien/output_frame.h"
#include "sapien/hierarchy_frame.h"
#include "sapien/property_frame.h"
#include "sapien/ide_frame.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

/* ---------- prototypes */

void editor_initialize(void);
void editor_initialize_for_new_map(void);
bool editor_save_tag_scenario(void);

int CALLBACK HaloWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpCmdLine, int nCmdShow);

/* ---------- globals */

CAppModule _Module;

static HANDLE shell_mutex;
static char *shell_command_line;

window_data window_globals;

CMainFrame *main_frame;

static bool save_on_exit = true;

/* ---------- code */

unsigned char shell_platform_initialize(void)
{
	unsigned char success = false;
	char mutex_name[1024];
	char current_directory[1024];

	strncpy(mutex_name, window_globals.class_name, sizeof(mutex_name) - 1);
	if (GetCurrentDirectory(sizeof(current_directory), current_directory))
	{
		char *slash;

		strcat(mutex_name, " in ");
		strcat(mutex_name, current_directory);
		for (slash = strchr(mutex_name, '\\'); slash; slash = strchr(slash, '\\'))
		{
			*slash = '/';
		}
	}

	shell_mutex = CreateMutex(NULL, TRUE, mutex_name);
	if (shell_mutex && GetLastError() == ERROR_SUCCESS)
	{
		success = true;
	}
	else
	{
		system_alert("An instance of the game or one of the tools already exists.");
	}
	runtime_debug_initialize();

	return success;
}

void shell_platform_dispose(void)
{
	runtime_debug_dispose();
	CloseHandle(shell_mutex);
}

char *shell_get_command_line(void)
{
	return shell_command_line;
}

void shell_platform_verify(void)
{
}

void shell_screen_pause(unsigned char paused)
{
}

static void save_on_premature_exit(void)
{
	if (save_on_exit && global_scenario_index != NONE)
	{
		CString temp_name = editor_globals.options.map_name;
		CString time_str;
		int length;

		length = GetDateFormat(LOCALE_USER_DEFAULT, 0, NULL, "MMM_dd_yyyy_", NULL, 0);
		GetDateFormat(LOCALE_USER_DEFAULT, 0, NULL, "MMM_dd_yyyy_", time_str.GetBuffer(length + 1), length);
		time_str.ReleaseBuffer();
		temp_name += time_str;
		length = GetTimeFormat(LOCALE_USER_DEFAULT, 0, NULL, "hh_mm_ss_tt", NULL, 0);
		GetTimeFormat(LOCALE_USER_DEFAULT, 0, NULL, "hh_mm_ss_tt", time_str.GetBuffer(length + 1), length);
		time_str.ReleaseBuffer();
		temp_name += time_str;
		tag_rename(global_scenario_index, temp_name);
		editor_save_tag_scenario();
	}
}

int CALLBACK HaloWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpCmdLine, int nCmdShow)
{
	__try
	{
		SetLastError(ERROR_SUCCESS);
		shell_command_line = lpCmdLine;
		window_globals.hInstance = hInstance;
		window_globals.nCmdShow = nCmdShow;
		window_globals.hWndPresentTarget = NULL;
		window_globals.MainWndProc = MainWndProc;
		strcpy(window_globals.class_name, "halo");
		strcpy(window_globals.window_title, "Halo Engine");
		atexit(save_on_premature_exit);
		if (shell_initialize())
		{
			main_loop();
			save_on_exit = false;
			main_frame->DestroyWindow();
			shell_dispose();
		}
		save_on_exit = false;
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
	}

	mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, 0);

	return 0;
}

int Run(char *lpstrCmdLine, int nCmdShow)
{
	CMessageLoop theLoop;
	int nRet;

	_Module.AddMessageLoop(&theLoop);

	CMainFrame ideMain;

	main_frame = &ideMain;
	editor_globals.no_render = csstricmp(lpstrCmdLine, "SAPIEN_NO_RENDER") == 0;
	editor_globals.options.game_mode = 4;
	editor_get_scenario(false);
	if (strcmp(editor_globals.options.map_name, "") != 0)
	{
		if (editor_globals.no_render)
		{
			ideMain.CreateEx();
			ideMain.ShowWindow(SW_SHOWMAXIMIZED);
			tags_interface::initialize();
			global_scenario_index = tag_load(SCENARIO_GROUP_TAG, editor_globals.options.map_name, FLAG(_tag_load_without_children_bit));
			global_scenario = (scenario *)tag_get(SCENARIO_GROUP_TAG, global_scenario_index);
			global_structure_bsp = NULL;
			editor_initialize();
			editor_initialize_for_new_map();
			nRet = theLoop.Run();
			tags_interface::dispose();
		}
		else
		{
			editor_globals.no_render = false;
			nRet = HaloWinMain(_Module.GetModuleInstance(), NULL, editor_globals.options.map_name, nCmdShow);
		}

		_Module.RemoveMessageLoop();

		return nRet;
	}

	return NONE;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpstrCmdLine, int nCmdShow)
{
	int nRet = 0;

	__try
	{
		HRESULT hRes = ::OleInitialize(NULL);
		INITCOMMONCONTROLSEX iccx;

		iccx.dwSize = sizeof(iccx);
		iccx.dwICC = ICC_COOL_CLASSES | ICC_BAR_CLASSES;

		BOOL bRet = ::InitCommonControlsEx(&iccx);

		hRes = _Module.Init(NULL, hInstance);
		editor_initialize_registry();
		nRet = Run(lpstrCmdLine, nCmdShow);
		_Module.Term();
		::OleUninitialize();
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
	}

	return nRet;
}

void editor_save_progress(void)
{
	save_on_premature_exit();
	save_on_exit = false;
}
