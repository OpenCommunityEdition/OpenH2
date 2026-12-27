/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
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
#include "sapien/hierarchy_frame.h"
#include "sapien/property_frame.h"
#include "sapien/child_frame.h"
#include "sapien/options_frame.h"
#include "sapien/output_frame.h"
#include "sapien/ide_frame.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_ugly_startup_wtl.cpp"

/* ---------- prototypes */

void editor_initialize(void);
void editor_initialize_for_new_map(void);
bool editor_save_tag_scenario(bool save_as);
void editor_set_exit_requested(bool requested);

void sapien_progress_show(void);

int CALLBACK HaloWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpCmdLine, int nCmdShow);
static void save_on_premature_exit(void);

/* ---------- globals */

CAppModule _Module;

static HANDLE shell_mutex;
static char *shell_command_line;

window_data window_globals;

CMainFrame *main_frame;

/* written, never read */
static bool fuzzing;

DWORD main_thread_id;

static bool save_on_exit = true;

/* ---------- code */

int Run(wchar_t *lpstrCmdLine, int nCmdShow)
{
	match_line_base(66);
	main_thread_id = GetCurrentThreadId();

	CMessageLoop theLoop;

	_Module.AddMessageLoop(&theLoop);

	CMainFrame ideMain;

	main_frame = &ideMain;
	editor_globals.no_render = _wcsicmp(lpstrCmdLine, L"SAPIEN_NO_RENDER") == 0;
	editor_globals.options.game_mode = 1;
	if (lpstrCmdLine && (wcsstr(lpstrCmdLine, L"-fuzz") || wcsstr(lpstrCmdLine, L"/fuzz")))
	{
		fuzzing = true;

		CString temp_filename(lpstrCmdLine);

		temp_filename.Delete(0, 6);
		temp_filename.Remove('"');
		if (temp_filename.Find(L".scenario") <= 0)
		{
			temp_filename += L".scenario";
		}
		editor_set_scenario(c_string_converter(temp_filename).get_wide());
		editor_set_exit_requested(true);
	}
	else if (lpstrCmdLine && wcsstr(lpstrCmdLine, L".scenario"))
	{
		editor_set_scenario(c_string_converter(lpstrCmdLine).get_wide());
	}
	else
	{
		editor_get_scenario(false);
	}
	if (wcscmp(editor_globals.options.scenario_path, L"") != 0)
	{
		int nRet = 0;

		main_frame->CreateEx();
		main_frame->ShowWindow(SW_SHOW);
		sapien_progress_show();
		if (editor_globals.no_render)
		{
			shell_initialize(shell_get_command_line());
			game_initialize();

			char scenario_path_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, editor_globals.options.scenario_path, -1, scenario_path_char, sizeof(scenario_path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, __LINE__Var + 64, false);
			}

			bool done = false;

			for (long index = 0; !done; index++)
			{
				scenario_tags_load(scenario_path_char, index, &done);
			}
			editor_initialize();
			editor_initialize_for_new_map();

			MSG message;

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

			char resolvedCmdLine[260] = "";

			strcpy_s(resolvedCmdLine, sizeof(resolvedCmdLine), c_string_converter(lpstrCmdLine).get_utf8());
			nRet = HaloWinMain(_Module.GetModuleInstance(), NULL, resolvedCmdLine, nCmdShow);
		}
		_Module.RemoveMessageLoop();

		return nRet;
	}
	else
	{
		debug_memory_manager_initialize();

		return NONE;
	}
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, wchar_t *lpstrCmdLine, int nCmdShow)
{
	match_line_base(181);
	int nRet = 0;

	if (shell_check_version())
	{
		HRESULT hRes = ::OleInitialize(NULL);
		match_atlassert(THIS_FILE, __LINE__Var + 13, (((HRESULT)(hRes)) >= 0));

		INITCOMMONCONTROLSEX iccx;

		iccx.dwSize = sizeof(iccx);
		iccx.dwICC = ICC_COOL_CLASSES | ICC_BAR_CLASSES;

		BOOL bRet = ::InitCommonControlsEx(&iccx);
		match_atlassert(THIS_FILE, __LINE__Var + 21, bRet);

		hRes = _Module.Init(NULL, hInstance);
		match_atlassert(THIS_FILE, __LINE__Var + 27, (((HRESULT)(hRes)) >= 0));
		editor_initialize_registry();
		nRet = Run(lpstrCmdLine, nCmdShow);
		_Module.Term();
		::OleUninitialize();
		do { } while (0); // some macro that is empty in this build
	}

	return nRet;
}

int CALLBACK HaloWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *lpCmdLine, int nCmdShow)
{
	SetLastError(ERROR_SUCCESS);
	shell_command_line = lpCmdLine;
	window_globals.hInstance = hInstance;
	atexit(save_on_premature_exit);
	if (shell_initialize(shell_get_command_line()))
	{
		main_loop();
		save_on_exit = false;
		main_frame->DestroyWindow();
		shell_dispose();
	}
	save_on_exit = false;
	mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, 0);

	return 0;
}

/* The scenario is not saved any more when the program ends. */
void editor_cancel_save_on_exit(void)
{
	save_on_exit = false;
}

/* Called when an assertion fails, before the program ends. */
void editor_save_progress(void)
{
	save_on_premature_exit();
	save_on_exit = false;
}

static void save_on_premature_exit(void)
{
	if (save_on_exit && global_scenario_index != NONE)
	{
		save_on_exit = false;

		CString temp_name = editor_globals.options.scenario_path;
		CString time_str;
		int length;

		length = GetDateFormat(LOCALE_USER_DEFAULT, 0, NULL, c_string_resource(2128).c_str(), NULL, 0);
		GetDateFormat(LOCALE_USER_DEFAULT, 0, NULL, c_string_resource(2128).c_str(), time_str.GetBuffer(length + 1), length);
		time_str.ReleaseBuffer();
		temp_name += time_str;
		length = GetTimeFormat(LOCALE_USER_DEFAULT, 0, NULL, c_string_resource(2129).c_str(), NULL, 0);
		GetTimeFormat(LOCALE_USER_DEFAULT, 0, NULL, c_string_resource(2129).c_str(), time_str.GetBuffer(length + 1), length);
		time_str.ReleaseBuffer();
		temp_name += time_str;
		temp_name += "$";
		tag_rename(global_scenario_index, c_string_converter(temp_name).get_utf8());
		editor_save_tag_scenario(false);
	}
}

bool shell_platform_initialize(void)
{
	bool success = false;
	wchar_t mutex_name[1024];
	wchar_t current_directory[1024];

	csstrnzcpy(mutex_name, c_string_converter(window_globals.class_name).get_wide(), NUMBEROF(mutex_name));
	if (GetCurrentDirectory(NUMBEROF(current_directory), current_directory))
	{
		wchar_t *slash;

		csstrnzcat(mutex_name, L" in ", NUMBEROF(mutex_name));
		csstrnzcat(mutex_name, current_directory, NUMBEROF(mutex_name));
		slash = mutex_name;
		while (slash = wcschr(slash, '\\'))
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
		system_alert(c_string_resource(2130).c_str());
	}

	return success;
}

void shell_platform_verify(void)
{
}

void shell_platform_dispose(void)
{
	CloseHandle(shell_mutex);
}

void shell_screen_pause(bool pause)
{
}

char *shell_get_command_line(void)
{
	return shell_command_line;
}

void *operator new(size_t size)
{
	match_line_base(397);

	return debug_malloc(size, 0, THIS_FILE, __LINE__Var + 1, NULL, NULL, NULL);
}

void operator delete(void *pointer)
{
	match_line_base(402);

	if (pointer)
	{
		debug_free(pointer, THIS_FILE, __LINE__Var + 3);
	}
}

void *operator new[](size_t size)
{
	return operator new(size);
}

void operator delete[](void *pointer)
{
	operator delete(pointer);
}
