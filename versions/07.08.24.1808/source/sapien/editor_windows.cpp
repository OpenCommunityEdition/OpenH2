/* ---------- headers */

#include "stdafx.h"

#include "architect/h2alang/h2alang.h"
#include "sapien/editor_windows.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/ide_frame.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "main/main.h"
#include "math/real_math.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_windows.cpp"

enum
{
	_mouse_button_middle = 1,

	KEY_WAS_DOWN_BIT = 0x40000000, // of the lParam of WM_KEYDOWN

	/* the extra buttons of the mouse, which the headers only have for Windows 2000 */
	_message_extra_button_up = 0x20C,
	_extra_button_back = 1,
	_extra_button_forward
};

/* ---------- types */

struct editor_private_globals
{
	bool needs_idle;
	bool editor_has_focus;
	bool console_opened;
	long unknown_4;
	short middle_button_was_down;
	HWND previous_focus;
	POINT previous_cursor_position;
};

/* ---------- prototypes */

static void editor_set_globals_for_camera_focus(void);
static void editor_set_globals_for_editor_focus(void);
static bool editor_should_grab_focus(void);
static bool editor_translate_message(MSG *message);

/* ---------- globals */

static bool editor_processes_keys = true;
static HWND main_status_bar;
static editor_private_globals editor_private_globals = { true };

static profile_section profile_section_editor_translate_message = { "editor_translate_message", NONE, true };
static profile_section profile_section_editor_dispatch = { "editor_dispatch", NONE, true };
static profile_section profile_section_editor_translate = { "editor_translate", NONE, true };
static profile_section profile_section_editor_dispatch_present_target = { "editor_dispatch_present_target", NONE, true };
static profile_section profile_section_editor_message_pump = { "editor_message_pump", NONE, true };
static profile_section profile_section_shell_idle = { "shell_idle", NONE, true };

/* ---------- code */

bool editor_process_keys(bool process_keys)
{
	bool previous = editor_processes_keys;

	editor_processes_keys = process_keys;

	return previous;
}

bool editor_has_focus(void)
{
	return editor_private_globals.editor_has_focus;
}

/* nothing calls it, the name is a guess */
bool editor_console_has_focus(void)
{
	return console_is_active();
}

HWND editor_get_main_status_bar(void)
{
	return main_status_bar;
}

void editor_set_main_status_bar(HWND hwnd)
{
	match_line_base(86);

	match_assert(THIS_FILE, __LINE__Var + 1, !main_status_bar||!hwnd);

	main_status_bar = hwnd;
}

bool editor_is_key_down(int virtual_key)
{
	return (GetKeyState(virtual_key) & 0x8000) != 0;
}

void shell_idle(void)
{
	profile_enter(profile_section_shell_idle);

	if (!shell_application_is_paused())
	{
		static bool initialized = false;

		if (!initialized)
		{
			initialized = true;
		}

		if (editor_globals.input_deactivate_countdown == 0)
		{
			input_activate();
			editor_globals.input_deactivate_countdown--;
		}
		else if (editor_globals.input_deactivate_countdown > 0)
		{
			editor_globals.input_deactivate_countdown--;
		}
		else if (editor_globals.input_deactivate_countdown == NONE)
		{
			input_deactivate();
			editor_private_globals.editor_has_focus = true;
			input_flush();
			editor_globals.input_deactivate_countdown--;
		}

		bool reload_state = false;
		bool reload_from_disk = false;
		MSG message;

		/* draws into another window with every other tick */
		if (FALSE)
		{
			window_globals.hWndPresentTarget = TEST_FLAG(game_time_get(), 0) ? main_frame->m_child_frame.m_hWndClient : main_frame->m_options_frame.m_hWndClient;
		}

		if (editor_private_globals.needs_idle && !PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE))
		{
			_Module.GetMessageLoop()->OnIdle(0);
			editor_private_globals.needs_idle = false;
		}

		profile_enter(profile_section_editor_message_pump);

		while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE))
		{
			if (!editor_translate_message(&message))
			{
				if (message.message == _message_extra_button_up)
				{
					long button = HIWORD(message.wParam);

					if (button == _extra_button_back)
					{
						global_editor_facade->navigate_back();
					}
					else if (button == _extra_button_forward)
					{
						global_editor_facade->navigate_forward();
					}
				}
				else if (message.message == WM_MOUSEMOVE && message.hwnd == window_globals.hWndPresentTarget)
				{
					profile_enter(profile_section_editor_dispatch_present_target);
					DispatchMessage(&message);
					profile_exit(profile_section_editor_dispatch_present_target);
				}
				else if (!editor_private_globals.editor_has_focus || !_Module.GetMessageLoop()->PreTranslateMessage(&message))
				{
					profile_enter(profile_section_editor_translate);
					TranslateMessage(&message);
					profile_exit(profile_section_editor_translate);

					profile_enter(profile_section_editor_dispatch);
					DispatchMessage(&message);
					profile_exit(profile_section_editor_dispatch);
				}
			}
		}

		profile_exit(profile_section_editor_message_pump);

		editor_private_globals.needs_idle = _Module.GetMessageLoop()->IsIdleMessage(&message) != FALSE;

		CStatusBarCtrl status_bar(editor_get_main_status_bar());

		if (status_bar)
		{
			wchar_t buf[256];

			csnzprintf(buf, NUMBEROF(buf), c_string_resource(2131).c_str(), editor_render_camera.position.x, editor_render_camera.position.y, editor_render_camera.position.z);
			status_bar.SetText(1, buf);
			csnzprintf(buf, NUMBEROF(buf), c_string_resource(2132).c_str(), editor_camera_get_speed());
			status_bar.SetText(2, buf);
		}

		if (!editor_private_globals.editor_has_focus && editor_should_grab_focus())
		{
			input_deactivate();
			editor_set_globals_for_editor_focus();
			input_flush();
			mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, 0);
			SetFocus(editor_private_globals.previous_focus);
			SetCursorPos(editor_private_globals.previous_cursor_position.x, editor_private_globals.previous_cursor_position.y);
		}

		if (reload_state)
		{
			global_editor_facade->reload_to_current_state(reload_from_disk);
		}
	}
	else
	{
		MSG message;

		if (!PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE))
		{
			_Module.GetMessageLoop()->OnIdle(0);
		}

		if (GetMessage(&message, NULL, 0, 0))
		{
			TranslateMessage(&message);
			DispatchMessage(&message);
		}
	}

	global_editor_facade->perform_navigation();

	profile_exit(profile_section_shell_idle);

	if (editor_exit_requested())
	{
		main_exit_game();
	}
}

static void editor_set_globals_for_editor_focus(void)
{
	editor_private_globals.editor_has_focus = true;
	editor_private_globals.console_opened = false;
	editor_private_globals.unknown_4 = 0;
	editor_private_globals.middle_button_was_down = false;
}

/* empty, called by main_slow_loading_callback; the name is a guess */
void shell_idle_while_loading(void)
{
}

static bool editor_should_grab_focus(void)
{
	mouse_state const *mouse = input_get_mouse_state();
	bool released = false;

	if (mouse && editor_processes_keys)
	{
		released = input_mouse_button_ticks_down(_mouse_button_middle) <= 0;
		editor_private_globals.middle_button_was_down = input_mouse_button_ticks_down(_mouse_button_middle) > 0;
	}

	return director_get_mode() == _director_mode_editor && editor_processes_keys && released && !console_is_active();
}

void editor_set_game_focus(void)
{
	editor_set_globals_for_camera_focus();
	editor_private_globals.previous_focus = GetFocus();
	SetFocus(window_globals.hWndPresentTarget);
	input_activate();
	input_flush();
}

static void editor_set_globals_for_camera_focus(void)
{
	editor_private_globals.editor_has_focus = false;
	editor_private_globals.console_opened = false;
	editor_private_globals.unknown_4 = 0;
	editor_private_globals.middle_button_was_down = false;
}

void editor_release_game_focus(void)
{
	input_flush();
	input_deactivate();
	SetFocus(editor_private_globals.previous_focus);
	editor_set_globals_for_editor_focus();
}

static bool editor_translate_message(MSG *message)
{
	match_line_base(318);

	bool handled = false;
	byte const k_console_key = VK_OEM_3;
	byte const k_console_home_key = VK_HOME;

	if (!editor_processes_keys)
	{
		return handled;
	}

	profile_enter(profile_section_editor_translate_message);

	if (message->message == WM_MBUTTONDOWN && !console_is_active() && editor_private_globals.editor_has_focus)
	{
		match_assert(THIS_FILE, __LINE__Var + 16, editor_private_globals.editor_has_focus);

		editor_set_globals_for_camera_focus();
		editor_private_globals.previous_focus = GetFocus();
		GetCursorPos(&editor_private_globals.previous_cursor_position);
		SetFocus(window_globals.hWndPresentTarget);
		input_activate();
		input_flush();
		handled = true;
	}
	else if (message->message == WM_KEYDOWN)
	{
		if (!editor_private_globals.editor_has_focus && !console_is_active() && message->wParam == VK_SHIFT && !(message->lParam & KEY_WAS_DOWN_BIT))
		{
			editor_camera_bump_speed();
		}
		else if (editor_private_globals.editor_has_focus && !console_is_active() && message->wParam == VK_PAUSE && !(message->lParam & KEY_WAS_DOWN_BIT))
		{
			MessageBox(NULL, L"Pause!", L"Pause", MB_OK);
		}
		else if ((message->wParam == k_console_key || (message->wParam == VK_RETURN && console_is_active() && console_is_empty())) && !(message->lParam & KEY_WAS_DOWN_BIT))
		{
			if (editor_private_globals.editor_has_focus && !console_is_active())
			{
				editor_set_globals_for_camera_focus();
				editor_private_globals.previous_focus = GetFocus();
				SetFocus(window_globals.hWndPresentTarget);
				input_activate();
				input_flush();
				console_open(message->wParam == k_console_home_key);
				editor_private_globals.console_opened = true;
				handled = true;
			}
			else if (console_is_active() && !(input_mouse_button_ticks_down(_mouse_button_middle) > 0) && director_get_mode() == _director_mode_editor)
			{
				console_close();
				input_flush();
				input_deactivate();
				SetFocus(editor_private_globals.previous_focus);
				editor_set_globals_for_editor_focus();
			}
		}
	}

	profile_exit(profile_section_editor_translate_message);

	return handled;
}
