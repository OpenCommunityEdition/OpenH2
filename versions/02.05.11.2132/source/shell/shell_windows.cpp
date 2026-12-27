/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "input/input_windows.h"
#include "main/main.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

/* ---------- prototypes */

#ifdef BLAM_BUILD
LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
#endif

/* ---------- globals */

window_data window_globals;
static char *shell_command_line;

/* ---------- code */

unsigned char shell_platform_initialize(void)
{
	runtime_debug_initialize();

	return true;
}

void shell_platform_dispose(void)
{
	runtime_debug_dispose();
}

char *shell_get_command_line(void)
{
	return shell_command_line;
}

void shell_platform_verify(void)
{
}

#ifdef BLAM_BUILD
void shell_screen_pause(unsigned char paused)
{
	if (window_globals.hWnd)
	{
		ShowWindow(window_globals.hWnd, paused ? SW_MINIMIZE : SW_RESTORE);
	}
}

void shell_idle(void)
{
	MSG message;

	if (!shell_application_is_paused())
	{
		while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&message);
			DispatchMessage(&message);
		}
	}
	else if (GetMessage(&message, NULL, 0, 0))
	{
		TranslateMessage(&message);
		DispatchMessage(&message);
	}
}

LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_ACTIVATEAPP:
		shell_application_pause(wParam == 0);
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
		strcpy(window_globals.class_name, "halo");
		strcpy(window_globals.window_title, "halo");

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
