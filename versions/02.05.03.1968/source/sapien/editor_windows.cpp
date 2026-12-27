/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_windows.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_persist.h"
#include "sapien/ide_frame.h"
#include "camera/editor_flying_camera.h"
#include "cseries/file_change_watch.h"
#include "cseries/profile.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/real_math.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

enum
{
	_mouse_button_middle = 1,

	KEY_WAS_DOWN_BIT = 0x40000000 // of the lParam of WM_KEYDOWN
};

/* ---------- types */

struct editor_private_globals
{
	WNDPROC window_proc;
	WNDPROC previous_window_proc;
	bool editor_has_focus;
	bool console_opened;
	long unknown_C;
	short middle_button_was_down;
	HWND previous_focus;
	POINT previous_cursor_position;
};

/* Keeps the position of the camera with the map. */
class editor_camera_point_proxy : public editor_scenario_data
{
public:
	editor_camera_point_proxy()
	{
		editor_register_scenario_data(this, _persist_data_type_configuration);
	}

	~editor_camera_point_proxy()
	{
		editor_deregister_scenario_data(this, _persist_data_type_configuration);
	}

	virtual char const *get_id()
	{
		return "map_editor_camera_point";
	}

	virtual void archive(obit_stream &stream)
	{
		real_euler_angles2d facing = { 0.0f, 0.0f };

		euler_angles2d_from_vector3d(&facing, &editor_render_camera.forward);
		stream.write(&editor_render_camera.position, sizeof(editor_render_camera.position));
		stream.write(&facing, sizeof(facing));
	}

	virtual void extract(ibit_stream *stream)
	{
		if (stream)
		{
			real_point3d position = { 0.0f, 0.0f, 0.0f };
			real_euler_angles2d facing = { 0.0f, 0.0f };

			stream->read(&position, sizeof(position));
			stream->read(&facing, sizeof(facing));
			render.camera.position = position;
			editor_camera_set_position(&position, &facing);

			if (global_structure_bsp_index_get() != NONE && scenario_leaf_index_from_point(&position) == NONE)
			{
				structure_bsp *structure_bsp = global_structure_bsp_get();

				if (structure_bsp->cluster_portals.count)
				{
					editor_camera_move_to_point(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, 0, cluster_portal)->centroid);
				}
				else
				{
					console_printf("Could not teleport camera into starting BSP");
				}
			}
		}
	}
};

/* ---------- prototypes */

static void editor_set_globals_for_camera_focus(void);
static void editor_set_globals_for_editor_focus(void);
static bool editor_should_grab_focus(void);
static bool editor_translate_message(MSG &message);

/* ---------- globals */

static bool editor_processes_keys = true;
static HWND main_status_bar;
static editor_private_globals editor_private_globals = { DefWindowProc };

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

HWND editor_get_main_status_bar(void)
{
	return main_status_bar;
}

void editor_set_main_status_bar(HWND hwnd)
{
	main_status_bar = hwnd;
}

static void editor_set_globals_for_camera_focus(void)
{
	editor_private_globals.previous_window_proc = editor_private_globals.window_proc;
	editor_private_globals.window_proc = DefWindowProc;
	editor_private_globals.editor_has_focus = false;
	editor_private_globals.console_opened = false;
	editor_private_globals.unknown_C = 0;
	editor_private_globals.middle_button_was_down = false;
}

static void editor_set_globals_for_editor_focus(void)
{
	editor_private_globals.window_proc = editor_private_globals.previous_window_proc;
	editor_private_globals.previous_window_proc = DefWindowProc;
	editor_private_globals.editor_has_focus = true;
	editor_private_globals.console_opened = false;
	editor_private_globals.unknown_C = 0;
	editor_private_globals.middle_button_was_down = false;
}

bool editor_is_key_down(int virtual_key)
{
	return (GetKeyState(virtual_key) & 0x8000) != 0;
}

static bool editor_should_grab_focus(void)
{
	bool released = false;

	if (input_get_mouse_state())
	{
		if (editor_processes_keys)
		{
			released = editor_private_globals.middle_button_was_down && !(input_mouse_button_ticks_down(_mouse_button_middle) > 0);
			editor_private_globals.middle_button_was_down = input_mouse_button_ticks_down(_mouse_button_middle) > 0;
		}
	}

	return editor_processes_keys && released && !console_is_active();
}

void editor_set_game_focus(void)
{
	editor_set_globals_for_camera_focus();
	editor_private_globals.previous_focus = GetFocus();
	SetFocus(window_globals.hWndPresentTarget);
	input_activate();
	input_flush();
}

void editor_release_game_focus(void)
{
	input_flush();
	input_deactivate();
	SetFocus(editor_private_globals.previous_focus);
	editor_set_globals_for_editor_focus();
}

static bool editor_translate_message(MSG &message)
{
	bool handled = false;

	if (!editor_processes_keys)
	{
		return false;
	}

	profile_function_enter(editor_translate_message);

	if (message.message == WM_MBUTTONDOWN && !console_is_active() && editor_private_globals.editor_has_focus)
	{
		editor_set_globals_for_camera_focus();
		editor_private_globals.previous_focus = GetFocus();
		GetCursorPos(&editor_private_globals.previous_cursor_position);
		SetFocus(window_globals.hWndPresentTarget);
		input_activate();
		input_flush();
		handled = true;
	}
	else if (message.message == WM_KEYDOWN)
	{
		if (!editor_private_globals.editor_has_focus && !console_is_active() && message.wParam == VK_SHIFT && !(message.lParam & KEY_WAS_DOWN_BIT))
		{
			editor_camera_bump_speed();
		}
		else if (editor_private_globals.editor_has_focus && !console_is_active() && message.wParam == VK_PAUSE && !(message.lParam & KEY_WAS_DOWN_BIT))
		{
			MessageBox(NULL, "Pause!", "Pause", MB_OK);
		}
		else if ((message.wParam == VK_OEM_3 || (message.wParam == VK_RETURN && console_is_active() && console_is_empty())) && !(message.lParam & KEY_WAS_DOWN_BIT))
		{
			if (editor_private_globals.editor_has_focus && !console_is_active())
			{
				editor_set_globals_for_camera_focus();
				editor_private_globals.previous_focus = GetFocus();
				SetFocus(window_globals.hWndPresentTarget);
				input_activate();
				input_flush();
				console_open();
				editor_private_globals.console_opened = true;
				handled = true;
			}
			else if (console_is_active() && !(input_mouse_button_ticks_down(_mouse_button_middle) > 0))
			{
				console_close();
				input_flush();
				input_deactivate();
				SetFocus(editor_private_globals.previous_focus);
				editor_set_globals_for_editor_focus();
			}
		}
	}

	profile_function_exit(editor_translate_message);

	return handled;
}

LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message)
	{
	case WM_CREATE:
	{
		CRect window_rect;

		SetClassLong(window, GCL_HCURSOR, (LONG)LoadCursor(NULL, IDC_ARROW));
		main_frame->SubclassWindow(window);
		{
			BOOL handled;

			main_frame->OnCreate(WM_CREATE, wparam, lparam, handled);
		}
		window_globals.hWndPresentTarget = main_frame->m_child_frame.m_hWndClient;
		GetWindowRect(window_globals.hWndPresentTarget, &window_rect);
		SetCursorPos(window_rect.CenterPoint().x, window_rect.CenterPoint().y);
		csmemset(&editor_private_globals, 0, sizeof(editor_private_globals));
		editor_private_globals.window_proc = DefWindowProc;

		return 0;
	}

	default:
		return editor_private_globals.window_proc(window, message, wparam, lparam);
	}
}

void shell_idle(void)
{
	profile_function_enter(shell_idle);

	if (!shell_application_is_paused())
	{
		static bool initialized = false;
		static editor_camera_point_proxy camera_point_proxy;
		bool tags_changed;
		bool reload_from_disk;

		if (!initialized)
		{
			initialized = true;
		}

		if (editor_globals.input_deactivate_countdown == 0)
		{
			editor_private_globals.window_proc = DefWindowProc;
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

		tags_changed = false;
		reload_from_disk = false;
		file_change_watch_update(&tags_changed, &reload_from_disk);

		profile_function_enter(editor_message_pump);
		{
			MSG message;
			BOOL message_available;

			profile_function_enter(editor_peek_message);
			message_available = PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
			profile_function_exit(editor_peek_message);

			while (message_available)
			{
				if (!editor_translate_message(message))
				{
					if (message.message == WM_MOUSEMOVE && message.hwnd == window_globals.hWndPresentTarget)
					{
						profile_function_enter(editor_dispatch_present_target);
						DispatchMessage(&message);
						profile_function_exit(editor_dispatch_present_target);
					}
					else if (!editor_private_globals.editor_has_focus || !_Module.GetMessageLoop()->PreTranslateMessage(&message))
					{
						profile_function_enter(editor_translate);
						TranslateMessage(&message);
						profile_function_exit(editor_translate);

						profile_function_enter(editor_dispatch);
						DispatchMessage(&message);
						profile_function_exit(editor_dispatch);
					}
				}

				profile_function_enter(editor_peek_message);
				message_available = PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
				profile_function_exit(editor_peek_message);
			}
		}
		profile_function_exit(editor_message_pump);

		HWND status_bar = main_status_bar;

		if (status_bar)
		{
			sprintf(temporary, "Camera - X : %.2f  Y : %.2f  Z : %.2f", editor_render_camera.position.x, editor_render_camera.position.y, editor_render_camera.position.z);
			SendMessage(status_bar, SB_SETTEXT, 1, (LPARAM)temporary);
			sprintf(temporary, "Camera Speed: %dx", editor_camera_get_speed());
			SendMessage(status_bar, SB_SETTEXT, 2, (LPARAM)temporary);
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

		if (tags_changed)
		{
			global_editor_facade->reload_to_current_state(reload_from_disk);
		}
	}
	else
	{
		MSG message;

		if (GetMessage(&message, NULL, 0, 0))
		{
			TranslateMessage(&message);
			DispatchMessage(&message);
		}
	}

	profile_function_exit(shell_idle);
}
