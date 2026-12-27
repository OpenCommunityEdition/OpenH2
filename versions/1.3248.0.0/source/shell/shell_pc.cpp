#include "shell/shell_pc.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell_pc.cpp"

struct MSG
{
	HWND__ *hwnd;
	unsigned int message;
	size_t wParam;
	__int64 lParam;
	unsigned long time;
	long point[2];
	unsigned long lPrivate;
};

enum
{
	PM_REMOVE = 1,
	WM_QUIT = 0x12
};

extern "C"
{
	__declspec(dllimport) int PeekMessageW(MSG *, HWND__ *, unsigned int, unsigned int, unsigned int);
	__declspec(dllimport) int GetMessageW(MSG *, HWND__ *, unsigned int, unsigned int);
	__declspec(dllimport) int TranslateMessage(MSG const *);
	__declspec(dllimport) __int64 DispatchMessageW(MSG const *);
}

void main_exit_game(void);
bool shell_application_is_paused(void);
void shell_update_host_while_loading(void);
static void shell_process_messages(void);

window_data window_globals;
extern bool shell_suppress_messages;
bool shell_idling_while_loading;
extern char *shell_command_line;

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

void shell_idle_while_loading(void)
{
	shell_idling_while_loading = true;
	shell_process_messages();
	shell_update_host_while_loading();
	shell_idling_while_loading = false;
}

void shell_set_window(HWND__ *wnd, long width, long height, long unknown20, long unknown1c)
{
	match_assert(THIS_FILE, 71, window_globals.hWnd == 0 || wnd == 0);
	window_globals.hWnd = wnd;
	window_globals.width = width;
	window_globals.height = height;
	window_globals.unknown1c = unknown1c;
	window_globals.unknown10 = false;
	window_globals.unknown20 = unknown20;
}

void shell_set_window_size(long width, long height)
{
	window_globals.display_width = width;
	window_globals.display_height = height;
}

void shell_set_instance(HINSTANCE__ *hInstance)
{
	match_assert(THIS_FILE, 88, window_globals.hInstance == 0 || hInstance == 0);
	window_globals.hInstance = hInstance;
}

static void shell_process_messages(void)
{
	MSG message;
	if (shell_suppress_messages)
	{
		return;
	}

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
		int result = GetMessageW(&message, NULL, 0, 0);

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

void shell_idle(void)
{
	shell_idling_while_loading = false;
	shell_process_messages();
}
