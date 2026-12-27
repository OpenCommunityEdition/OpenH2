/* ---------- headers */

#include "cseries/cseries.h"

#ifdef _XBOX

#include "cache/physical_memory_map.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/debug_memory.h"
#include "main/main.h"
#include "networking/online/voice_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_xbox_shell.h"

#include <stdlib.h>
#include <xtl.h>
#include <xbdm.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shell\\shell_xbox.cpp"

/* ---------- prototypes */

static void kernel_initialize(void);
static void write_protect_code(void);

/* ---------- globals */

window_data window_globals;

static char faked_xbox_command_line[8] = { 0 };

/* ---------- public code */

int main(void)
{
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

	__try
	{
		if (shell_initialize())
		{
			main_loop();
			shell_dispose();
		}
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
		main_halt_and_catch_fire();
	}

	physical_memory_stage_pop(_memory_stage_game_initialize);
	physical_memory_dispose();
	system_exit(EXIT_SUCCESS);

	return EXIT_SUCCESS;
}

bool shell_platform_initialize(void)
{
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

#elif !defined(TAG_BUILD)

/* The game. Its assertions name shell_windows.cpp: the program has that file twice, here with the window and WinMain, in its library with shell_ask_user. Only the names of the functions of the tools
   below are known (MainWndProc, shell_idle_while_loading, ...); the others are ours. */

#include "bink/bink_playback.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cutscene/cinematics.h"
#include "ime/ime_interface.h"
#include "input/input_windows.h"
#include "input/input_xbox.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "main/main.h"
#include "main/main_time.h"
#include "networking/transport/transport.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_window_sizer.h"
#include "shell/shell_xbox.h"

#include <string.h>
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <psapi.h>
#include <shellapi.h>

/* ---------- constants */

#define THIS_FILE "..\\shell\\shell_windows.cpp"

/* the numbers of the texts in the resources of halo2.exe */
enum
{
	_shell_text_already_running = 0x66,
	_shell_text_caption = 0x67,
	_shell_text_remote_session = 0x6b,
	_shell_text_initialization_failed = 0x6c
};

#ifndef WM_WTSSESSION_CHANGE
#define WM_WTSSESSION_CHANGE 0x02B1
#endif

/* ---------- types */

/* The games folder of Windows Vista (gameux.h): the project has no header of it. */
struct IGameExplorer : public IUnknown
{
	virtual HRESULT __stdcall AddGame(BSTR module_path, BSTR install_directory, long install_scope, GUID *instance_id) = 0;
	virtual HRESULT __stdcall RemoveGame(GUID instance_id) = 0;
	virtual HRESULT __stdcall UpdateGame(GUID instance_id) = 0;
	virtual HRESULT __stdcall VerifyAccess(BSTR module_path, BOOL *has_access) = 0;
};

/* xlive.dll, ordinals 5001 and 5030 */
struct XLIVE_INPUT_INFO
{
	UINT cbSize;
	HWND hWnd;
	UINT uMSG;
	WPARAM wParam;
	LPARAM lParam;
	BOOL fHandled;
	LRESULT lRet;
};

/* ---------- prototypes */

extern "C"
{
	HRESULT __stdcall XLiveInput(XLIVE_INPUT_INFO *info);
	BOOL __stdcall XLivePreTranslateMessage(MSG const *message);
}

/* of the DirectX SDK's samples, as ime/ime_ui.h */
bool ImeUi_IgnoreHotKey(MSG const *message);
LRESULT ImeUi_ProcessMessage(HWND window, UINT message, WPARAM wParam, LPARAM &lParam, bool *trapped);

static LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
int WINAPI shell_main(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow);
bool shell_start_media_center(void);
wchar_t *shell_load_text(long text_id);
void shell_show_text(long text_id);
bool shell_already_running(void);
bool shell_verify_access(void);
static void shell_process_messages(void);

/* ---------- globals */

static GUID const k_game_explorer_class_id = { 0x9a5ea990, 0x3034, 0x4d6f, { 0x91, 0x28, 0x01, 0xf3, 0xc6, 0x10, 0x22, 0xbc } };
static GUID const k_game_explorer_interface_id = { 0xe7b2fb72, 0xd728, 0x49b3, { 0xa5, 0xf2, 0x18, 0xeb, 0xf5, 0xf1, 0x34, 0x9e } };

static HCURSOR shell_cursor;
static char *shell_command_line;
window_data window_globals;

/* the number of the text that tells why the game ends, or 0 */
long shell_exit_code;

static bool shell_idling_while_loading;
static bool shell_window_has_focus;

/* ---------- public code */

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	int result;
	bool started_by_media_center;

	if (FAILED(CoInitialize(NULL)))
	{
		return NONE;
	}

	if (FAILED(CoInitializeSecurity(NULL, 0, NULL, NULL, RPC_C_AUTHN_LEVEL_NONE, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL)))
	{
		return NONE;
	}

	started_by_media_center = strstr(lpCmdLine, "-mce") != NULL;
	result = shell_main(hInstance, hPrevInstance, lpCmdLine, nCmdShow);

	if (started_by_media_center && !shell_start_media_center())
	{
		match_assert(THIS_FILE, 318, 0);
	}

	CoUninitialize();

	return result;
}

/* ---------- private code */

bool shell_start_media_center(void)
{
	wchar_t path[MAX_PATH];

	if (!GetSystemMetrics(SM_MEDIACENTER))
	{
		return false;
	}

	if (!ExpandEnvironmentStringsW(L"%SystemRoot%\\ehome\\ehshell.exe", path, NUMBEROF(path)))
	{
		return false;
	}

	if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
	{
		return false;
	}

	return (long)ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL) > 32;
}

wchar_t *shell_load_text(long text_id)
{
	HMODULE module = GetModuleHandleW(NULL);
	HRSRC resource;
	unsigned long size;
	wchar_t *text;
	bool success = true;

	resource = FindResourceA(module, MAKEINTRESOURCEA((text_id >> 4) + 1), MAKEINTRESOURCEA(6)) /* RT_STRING */;
	if (!resource)
	{
		success = false;
	}

	if (success)
	{
		size = SizeofResource(module, resource);
		success = size != 0;
	}

	match_assert(THIS_FILE, 383, success);

	if (success)
	{
		unsigned long length = (size + 1) / 2;

		text = new wchar_t[length];
		if (text && !LoadStringW(module, text_id, text, length))
		{
			delete [] text;
			text = NULL;
		}
	}

	if (!success)
	{
		return L"Out of memory";
	}

	return text;
}

void shell_show_text(long text_id)
{
	wchar_t *caption = shell_load_text(_shell_text_caption);
	wchar_t *text = shell_load_text(text_id);

	match_assert(THIS_FILE, 416, caption);
	match_assert(THIS_FILE, 417, text);

	MessageBoxW(GetDesktopWindow(), text, caption, MB_ICONEXCLAMATION);

	delete [] caption;
	delete [] text;
}

bool shell_already_running(void)
{
	HANDLE mutex = CreateMutexW(NULL, FALSE, L"Global\\Halo2AlreadyRunning");

	return mutex == NULL || GetLastError() == ERROR_ALREADY_EXISTS;
}

/* the parental controls of Windows Vista */
bool shell_verify_access(void)
{
	BOOL has_access = TRUE;
	IGameExplorer *game_explorer = NULL;

	if (SUCCEEDED(CoInitialize(NULL)))
	{
		if (SUCCEEDED(CoCreateInstance(k_game_explorer_class_id, NULL, CLSCTX_INPROC_SERVER, k_game_explorer_interface_id, (void **)&game_explorer)) && game_explorer)
		{
			wchar_t path[MAX_PATH];

			if (GetModuleFileNameExW(GetCurrentProcess(), NULL, path, NUMBEROF(path)))
			{
				BSTR module_path = SysAllocString(path);

				game_explorer->VerifyAccess(module_path, &has_access);
				SysFreeString(module_path);
			}

			game_explorer->Release();
			game_explorer = NULL;
		}

		CoUninitialize();
	}

	return has_access != FALSE;
}

/* ---------- public code */

/* Nobody but MainWndProc calls it. */
HCURSOR shell_set_cursor(void)
{
	HCURSOR previous_cursor = GetCursor();

	SetCursor(shell_cursor);

	return previous_cursor;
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

char *shell_get_command_line(void)
{
	return shell_command_line;
}

void shell_screen_pause(bool paused)
{
}

static __forceinline BOOL shell_message_is_ours(MSG const *message)
{
	if (global_panorama_initialized && XLivePreTranslateMessage(message))
	{
		return FALSE;
	}

	if (!shell_idling_while_loading && c_ime_interface::exists())
	{
		return !ImeUi_IgnoreHotKey(message);
	}

	return TRUE;
}

static void shell_process_messages(void)
{
	MSG message;

	if (!shell_application_is_paused())
	{
		while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				main_exit_game();
			}
			else if (shell_message_is_ours(&message))
			{
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
		}
	}
	else
	{
		BOOL result = GetMessageW(&message, NULL, 0, 0);

		if (result != 0 && result != -1)
		{
			if (shell_message_is_ours(&message))
			{
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
		}
		else
		{
			main_exit_game();
		}
	}
}

void shell_idle_while_loading(void)
{
	shell_idling_while_loading = true;
	shell_process_messages();
	shell_idling_while_loading = false;
}

void shell_idle(void)
{
	shell_idling_while_loading = false;
	shell_process_messages();
}

/* the game does not run in a remote session */
static void shell_check_remote_session(void)
{
	if (shell_is_remote_session())
	{
		main_exit_game();
		shell_exit_code = _shell_text_remote_session;
	}
}

static LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	BOOL handled_by_panorama = FALSE;
	BOOL handled_by_sizer = FALSE;

	if (global_panorama_initialized)
	{
		XLIVE_INPUT_INFO input_info = { 0 };
		HRESULT panorama_result;

		input_info.cbSize = sizeof(input_info);
		input_info.hWnd = window;
		input_info.uMSG = message;
		input_info.wParam = wParam;
		input_info.lParam = lParam;
		panorama_result = XLiveInput(&input_info);
		handled_by_panorama = input_info.fHandled;
		match_assert(THIS_FILE, 614, SUCCEEDED(panorama_result));
	}

	if (shell_idling_while_loading)
	{
		LRESULT result = 0;

		if (!handled_by_panorama)
		{
			switch (message)
			{
			case WM_CLOSE:
				main_exit_game();
				break;
			case WM_KEYDOWN:
			case WM_CHAR:
			case WM_SYSKEYDOWN:
			case WM_SYSCHAR:
				break;
			case WM_DEVICECHANGE:
				input_request_device_enumeration();
				break;
			default:
				result = DefWindowProcW(window, message, wParam, lParam);
				break;
			}
		}

		return result;
	}
	else
	{
		bool handled_by_ime = false;
		LRESULT ime_result = 0;
		c_shell_window_sizer *window_sizer;

		if (!handled_by_panorama)
		{
			ime_result = c_ime_interface::exists() ? ImeUi_ProcessMessage(window, message, wParam, lParam, &handled_by_ime) : 0;
		}

		window_sizer = NULL;
		if (c_shell_window_sizer::get(&window_sizer))
		{
			handled_by_sizer = window_sizer->process_message(window, message, wParam, lParam);
		}

		input_set_cursor_locked(handled_by_panorama || handled_by_sizer);

		if (!handled_by_sizer)
		{
			switch (message)
			{
			case WM_SETFOCUS:
				shell_window_has_focus = true;
				break;
			case WM_KILLFOCUS:
			{
				s_event_record event;

				/* as if the start button had been pressed: the game pauses */
				shell_window_has_focus = false;
				event.type = _event_type_button_press;
				event.controller = _controller0;
				event.component = _controller_component_button_start;
				event.event_value = 0;

				if (user_interface_try_and_get_loaded_scenario_type() == _scenario_type_solo && !cinematic_in_progress())
				{
					unhandled_event(&event);
				}
				break;
			}
			case WM_SIZE:
				switch (wParam)
				{
				case SIZE_RESTORED:
				case SIZE_MAXIMIZED:
				{
					RECT client_bounds;
					RECT window_bounds;

					GetClientRect(window, &client_bounds);
					GetWindowRect(window, &window_bounds);

					if (rasterizer_globals.display_mode)
					{
						rasterizer_set_resolution(client_bounds.right - client_bounds.left, client_bounds.bottom - client_bounds.top);
					}
					else
					{
						rasterizer_settings_update_bounds();
					}

					if (global_d3d_device)
					{
						rasterizer_globals.device_lost = true;
					}

					if (c_ime_interface::exists())
					{
						ImeUi_SetScreenDimension(client_bounds.right - client_bounds.left, client_bounds.bottom - client_bounds.top);
					}

					if (!bink_playback_in_progress())
					{
						main_time_set_always_throttled(false);
					}
					break;
				}
				case SIZE_MINIMIZED:
					if (!bink_playback_in_progress())
					{
						main_time_set_always_throttled(true);
					}
					break;
				}

				bink_playback_resize(LOWORD(lParam), HIWORD(lParam));
				return 1;
			case WM_SETCURSOR:
				if (shell_window_has_focus && !shell_idling_while_loading)
				{
					input_refresh_cursor();
				}
				else
				{
					shell_set_cursor();
				}
				return 1;
			case WM_DESTROY:
				PostQuitMessage(0);
				break;
			case WM_ACTIVATE:
				if (c_ime_interface::exists())
				{
					ImeUi_ToggleLanguageBar(LOWORD(wParam) == WA_INACTIVE);
				}
				break;
			case WM_CLOSE:
				user_interface_controller_request_exit();
				break;
			case WM_KEYDOWN:
			case WM_CHAR:
			case WM_SYSKEYDOWN:
			case WM_SYSCHAR:
				if (!handled_by_ime)
				{
					input_add_key(message, wParam, lParam, handled_by_panorama);
				}
				break;
			case WM_LBUTTONDOWN:
			case WM_LBUTTONUP:
			case WM_RBUTTONDOWN:
			case WM_RBUTTONUP:
			case WM_MBUTTONDOWN:
			case WM_MBUTTONUP:
				if (!handled_by_panorama && !handled_by_ime)
				{
					input_mouse_button_message(message);
				}
				break;
			case WM_DEVICECHANGE:
				input_enumerate_devices();
				break;
			case WM_WTSSESSION_CHANGE:
				shell_check_remote_session();
				break;
			default:
				if (!handled_by_panorama && !handled_by_ime)
				{
					return DefWindowProcW(window, message, wParam, lParam);
				}
				break;
			}
		}

		if (handled_by_ime)
		{
			return ime_result;
		}
	}

	return 0;
}

int WINAPI shell_main(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	if (shell_is_remote_session())
	{
		shell_show_text(_shell_text_remote_session);
		return 1;
	}

	if (shell_already_running())
	{
		shell_show_text(_shell_text_already_running);
		return 1;
	}

	if (!shell_verify_access())
	{
		return 1;
	}

	if (!rasterizer_get_video_support())
	{
		return 1;
	}

	__try
	{
		SetLastError(0);
		shell_command_line = lpCmdLine;
		window_globals.hInstance = hInstance;
		window_globals.nCmdShow = nCmdShow;
		window_globals.MainWndProc = MainWndProc;
		window_globals.hWndPresentTarget = NULL;
		wcscpy_s(window_globals.class_name, NUMBEROF(window_globals.class_name), L"halo");
		wcscpy_s(window_globals.window_title, NUMBEROF(window_globals.window_title), L"Halo 2");
		shell_cursor = LoadCursorA(NULL, MAKEINTRESOURCEA(32512)); /* IDC_ARROW */
		global_panorama_enabled = true;

		if (shell_initialize())
		{
			main_loop();
			shell_dispose();
		}
		else if (shell_exit_code)
		{
			shell_show_text(shell_exit_code);
		}
		else if (!shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_unknown18))
		{
			shell_show_text(_shell_text_initialization_failed);
		}
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
		return NONE;
	}

	if (shell_exit_code)
	{
		if (window_globals.hWnd)
		{
			DestroyWindow(window_globals.hWnd);
		}

		if (window_globals.hWndPresentTarget)
		{
			DestroyWindow(window_globals.hWndPresentTarget);
		}

		shell_show_text(shell_exit_code);
		return 1;
	}

	return 0;
}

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
#ifdef TOOL_BUILD
static void shell_process_messages(void);
#endif

/* ---------- globals */

window_data window_globals;

/* nothing writes it, its name is ours */
static HCURSOR shell_cursor;

static char *shell_command_line;

#ifdef TOOL_BUILD
/* only written; its name is a guess, as are those of shell_process_messages and shell_flush */
static bool shell_idling_while_loading;
#endif

/* ---------- public code */

/* Nobody calls it, its name is ours. */
HCURSOR shell_set_cursor(void)
{
	HCURSOR previous_cursor = GetCursor();

	SetCursor(shell_cursor);

	return previous_cursor;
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

char *shell_get_command_line(void)
{
	return shell_command_line;
}

void shell_screen_pause(bool paused)
{
}

#ifdef TOOL_BUILD

static void shell_process_messages(void)
{
	MSG message;

	if (!shell_application_is_paused())
	{
		while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				main_exit_game();
			}
			else
			{
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
		}
	}
	else
	{
		BOOL result = GetMessageW(&message, NULL, 0, 0);

		if (result != 0 && result != -1)
		{
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		else
		{
			main_exit_game();
		}
	}
}

void shell_idle_while_loading(void)
{
	shell_idling_while_loading = true;
	shell_process_messages();
	shell_idling_while_loading = false;
}

void shell_idle(void)
{
	shell_idling_while_loading = false;
	shell_process_messages();
}

/* empty and without a caller, as in guerilla_frame.cpp */
void shell_flush(void)
{
}

#endif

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
		input_add_key(message, wParam, lParam, 0);
		break;
	default:
		return DefWindowProc(window, message, wParam, lParam);
	}

	return 0;
}

#endif // !defined(SAPIEN_BUILD)
