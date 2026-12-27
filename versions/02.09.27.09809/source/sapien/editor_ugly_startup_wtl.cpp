/* ---------- headers */

#include "stdafx.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "main/main.h"
#include "math/real_math.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/generic_blackboard.inl"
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

/* ---------- constants */

#define THIS_FILE ".\\editor_ugly_startup_wtl.cpp"

/* ---------- prototypes */

void editor_initialize(void);
void editor_initialize_for_new_map(void);
bool editor_save_tag_scenario(bool save_as);
bool editor_set_scenario(char const *file_name);
void editor_set_exit_requested(bool requested);

void source_control_initialize(void);
void source_control_dispose(void);

int CALLBACK HaloWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpCmdLine, int nCmdShow);

/* ---------- globals */

CAppModule _Module;

static HANDLE shell_mutex;
static char *shell_command_line;

window_data window_globals;

CMainFrame *main_frame;

static bool save_on_exit = true;

/* ---------- code */

/* The scenario is not saved any more when the program ends. */
void editor_cancel_save_on_exit(void)
{
	save_on_exit = false;
}

bool shell_platform_initialize(void)
{
	bool success = false;
	char mutex_name[1024];
	char current_directory[1024];

	csstrnzcpy(mutex_name, window_globals.class_name, sizeof(mutex_name));
	if (GetCurrentDirectory(sizeof(current_directory), current_directory))
	{
		char *slash;

		csstrnzcat(mutex_name, " in ", sizeof(mutex_name));
		csstrnzcat(mutex_name, current_directory, sizeof(mutex_name));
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

	return success;
}

void shell_platform_dispose(void)
{
	CloseHandle(shell_mutex);
}

char *shell_get_command_line(void)
{
	return shell_command_line;
}

static void save_on_premature_exit(void)
{
	if (save_on_exit && global_scenario_index != NONE)
	{
		save_on_exit = false;

		CString temp_name = editor_globals.options.scenario_path;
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
		temp_name += "$";
		tag_rename(global_scenario_index, temp_name);
		editor_save_tag_scenario(false);
	}
}

/* Called when an assertion fails, before the program ends. */
void editor_save_progress(void)
{
	save_on_premature_exit();
	save_on_exit = false;
}

int CALLBACK HaloWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpCmdLine, int nCmdShow)
{
	__try
	{
		SetLastError(ERROR_SUCCESS);
		shell_command_line = lpCmdLine;
		window_globals.hInstance = hInstance;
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
	editor_globals.options.game_mode = 1;
	if (lpstrCmdLine && strcmp(lpstrCmdLine, "") != 0 && csstricmp(lpstrCmdLine, "SAPIEN_NO_RENDER") != 0)
	{
		editor_set_scenario(lpstrCmdLine);
		editor_set_exit_requested(true);
	}
	else
	{
		editor_get_scenario(false);
	}
	if (strcmp(editor_globals.options.scenario_path, "") != 0)
	{
		source_control_initialize();
		ideMain.CreateEx();
		ideMain.ShowWindow(SW_SHOW);
		if (editor_globals.no_render)
		{
			MSG message;

			shell_initialize();
			game_initialize();
			scenario_tags_load(editor_globals.options.scenario_path);
			editor_initialize();
			editor_initialize_for_new_map();
			while (!PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE) || message.message != WM_QUIT)
			{
				shell_idle();
			}
			game_dispose();
			shell_dispose();
			main_frame->DestroyWindow();
		}
		else
		{
			editor_globals.no_render = false;
			nRet = HaloWinMain(_Module.GetModuleInstance(), NULL, editor_globals.options.scenario_path, nCmdShow);
		}
		source_control_dispose();
		_Module.RemoveMessageLoop();

		return nRet;
	}

	return NONE;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpstrCmdLine, int nCmdShow)
{
	int nRet = 0;

	if (shell_check_version())
	{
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
	}

	return nRet;
}

void *operator new(size_t size)
{
	return debug_malloc(size, 0, THIS_FILE, 348, NULL, NULL, NULL);
}

void *operator new[](size_t size)
{
	return debug_malloc(size, 0, THIS_FILE, 348, NULL, NULL, NULL);
}

void operator delete(void *pointer)
{
	if (pointer)
	{
		debug_free(pointer, THIS_FILE, 355);
	}
}

void operator delete[](void *pointer)
{
	if (pointer)
	{
		debug_free(pointer, THIS_FILE, 355);
	}
}
