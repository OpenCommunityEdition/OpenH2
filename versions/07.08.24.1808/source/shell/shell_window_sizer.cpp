/* The name of this file is ours: nothing in the program names it. Its functions lie between those of cinematics.cpp and of the exceptions. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/main.h"
#include "shell/shell_window_sizer.h"

#include <windows.h>

/* ---------- constants */

enum
{
	k_window_sizer_minimum_height = 480
};

/* ---------- globals */

c_shell_window_sizer *c_shell_window_sizer::m_singleton;

/* ---------- private code */

inline POINT message_position_get(LPARAM lParam)
{
	POINT position;

	position.x = (short)LOWORD(lParam);
	position.y = (short)HIWORD(lParam);

	return position;
}

/* ---------- public code */

c_shell_window_sizer::c_shell_window_sizer(HWND window) :
	m_window(window)
{
	reset();
}

bool c_shell_window_sizer::create(HWND window)
{
	bool success = false;

	if (window && !m_singleton)
	{
		m_singleton = new c_shell_window_sizer(window);
		success = true;
	}

	return success;
}

void c_shell_window_sizer::destroy(void)
{
	if (m_singleton)
	{
		delete m_singleton;
		m_singleton = NULL;
	}
}

bool c_shell_window_sizer::get(c_shell_window_sizer **window_sizer)
{
	bool success = false;

	if (window_sizer && m_singleton)
	{
		*window_sizer = m_singleton;
		success = true;
	}

	return success;
}

bool c_shell_window_sizer::process_message(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	POINT position = { 0 };
	bool handled = false;

	if (m_window == window)
	{
		switch (message)
		{
		case WM_NCRBUTTONDOWN:
			handled = true;
			break;
		case WM_NCLBUTTONDOWN:
			m_hit_test = wParam;
			position = message_position_get(lParam);

			switch (wParam)
			{
			case HTCAPTION:
				begin_move(position);
				break;
			case HTLEFT:
			case HTRIGHT:
			case HTTOP:
			case HTTOPLEFT:
			case HTTOPRIGHT:
			case HTBOTTOM:
			case HTBOTTOMLEFT:
			case HTBOTTOMRIGHT:
				begin_size(position);
				break;
			case HTMINBUTTON:
			case HTMAXBUTTON:
			case HTCLOSE:
				begin_button();
				break;
			}

			m_mouse_down = true;
			handled = true;
			break;
		case WM_NCLBUTTONUP:
			if (m_button_down)
			{
				end_button(wParam);
				handled = true;
			}
			reset();
			break;
		case WM_NCMOUSEMOVE:
		case WM_MOUSEMOVE:
			if (m_moving)
			{
				handled = true;
			}
			else if (m_sizing)
			{
				handled = true;
			}
			break;
		case WM_LBUTTONUP:
			if (GetCursorPos(&position))
			{
				if (m_moving)
				{
					end_move(position);
					handled = true;
				}
				else if (m_sizing)
				{
					end_size(position);
					handled = true;
				}
			}
			reset();
			break;
		case WM_CAPTURECHANGED:
			reset();
			break;
		default:
			handled = false;
			break;
		}
	}

	return handled;
}

/* ---------- private code */

void c_shell_window_sizer::reset(void)
{
	m_mouse_down = false;
	m_unknown5 = false;
	m_sizing = false;
	m_moving = false;
	m_button_down = false;
	m_start_position.x = 0;
	m_start_position.y = 0;
	m_hit_test = 0;
}

void c_shell_window_sizer::begin_move(POINT position)
{
	m_start_position = position;
	SetCapture(m_window);
	m_moving = true;
}

void c_shell_window_sizer::end_move(POINT position)
{
	RECT bounds = { 0 };

	if (GetWindowRect(m_window, &bounds))
	{
		long delta_y = position.y - m_start_position.y;
		long delta_x = position.x - m_start_position.x;

		bounds.left += delta_x;
		bounds.right += delta_x;
		bounds.top += delta_y;
		bounds.bottom += delta_y;
		MoveWindow(m_window, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top, TRUE);
	}

	ReleaseCapture();
	reset();
}

void c_shell_window_sizer::begin_size(POINT position)
{
	m_start_position = position;
	SetCapture(m_window);
	m_sizing = true;
}

void c_shell_window_sizer::end_size(POINT position)
{
	RECT bounds = { 0 };
	long edge = 0;

	if (GetWindowRect(m_window, &bounds))
	{
		long delta_y = position.y - m_start_position.y;
		long delta_x = position.x - m_start_position.x;

		switch (m_hit_test)
		{
		case HTBOTTOM:
			bounds.bottom += delta_y;
			edge = WMSZ_BOTTOM;
			break;
		case HTBOTTOMLEFT:
			bounds.bottom += delta_y;
			bounds.left += delta_x;
			edge = WMSZ_BOTTOMLEFT;
			break;
		case HTBOTTOMRIGHT:
			bounds.bottom += delta_y;
			bounds.right += delta_x;
			edge = WMSZ_BOTTOMRIGHT;
			break;
		case HTTOP:
			bounds.top += delta_y;
			edge = WMSZ_TOP;
			break;
		case HTTOPLEFT:
			bounds.top += delta_y;
			bounds.left += delta_x;
			edge = WMSZ_TOPLEFT;
			break;
		case HTTOPRIGHT:
			bounds.top += delta_y;
			bounds.right += delta_x;
			edge = WMSZ_TOPRIGHT;
			break;
		case HTLEFT:
			bounds.left += delta_x;
			edge = WMSZ_LEFT;
			break;
		case HTRIGHT:
			bounds.right += delta_x;
			edge = WMSZ_RIGHT;
			break;
		}

		constrain_bounds(m_window, edge, &bounds);
		MoveWindow(m_window, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top, TRUE);
	}

	ReleaseCapture();
	reset();
}

void c_shell_window_sizer::begin_button(void)
{
	m_button_down = true;
}

void c_shell_window_sizer::end_button(long hit_test)
{
	if (m_hit_test == hit_test)
	{
		switch (hit_test)
		{
		case HTMINBUTTON:
			ShowWindow(m_window, SW_MINIMIZE);
			break;
		case HTCLOSE:
			main_exit_game();
			break;
		}
	}

	reset();
}

/* Only the right and the lower edge can be moved: with the others the window gets its old bounds back. */
bool c_shell_window_sizer::constrain_bounds(HWND window, long edge, RECT *bounds)
{
	bool success = false;

	if (window == m_window && bounds)
	{
		long minimum_height;
		long minimum_width;
		RECT window_bounds;
		RECT client_bounds;
		RECT new_client_bounds;
		long border_width;
		long border_height;
		long width;
		long height;
		long new_width;
		long new_height;
		real aspect_ratio;
		real old_aspect_ratio;

		success = true;
		minimum_height = 3 * GetSystemMetrics(SM_CYMIN);
		minimum_width = GetSystemMetrics(SM_CXMIN);

		if (bounds->bottom - bounds->top < minimum_height)
		{
			bounds->bottom = bounds->top + minimum_height;
		}

		if (bounds->right - bounds->left < minimum_width)
		{
			bounds->right = bounds->left + minimum_width;
		}

		GetWindowRect(window, &window_bounds);
		GetClientRect(window, &client_bounds);
		border_width = (window_bounds.right - window_bounds.left) - (client_bounds.right - client_bounds.left);
		border_height = (window_bounds.bottom - window_bounds.top) - (client_bounds.bottom - client_bounds.top);
		new_client_bounds = *bounds;
		new_client_bounds.right -= border_width;
		new_client_bounds.bottom -= border_height;
		width = new_client_bounds.right - new_client_bounds.left;
		height = new_client_bounds.bottom - new_client_bounds.top;
		aspect_ratio = (real)width / (real)height;
		old_aspect_ratio = (real)(client_bounds.right - client_bounds.left) / (real)(client_bounds.bottom - client_bounds.top);

		new_width = new_client_bounds.right - new_client_bounds.left;
		new_height = new_client_bounds.bottom - new_client_bounds.top;

		if (new_height < k_window_sizer_minimum_height)
		{
			new_height = k_window_sizer_minimum_height;
		}

		switch (edge)
		{
		case WMSZ_BOTTOM:
			if (aspect_ratio > 16.0f / 9.0f)
			{
				new_height = (long)(new_width * (9.0f / 16.0f));
			}
			else if (aspect_ratio < 4.0f / 3.0f)
			{
				new_height = (long)(new_width * (3.0f / 4.0f));
			}

			bounds->right = bounds->left + new_width + border_width;
			bounds->bottom = bounds->top + new_height + border_height;
			break;
		case WMSZ_RIGHT:
			if (aspect_ratio > 16.0f / 9.0f)
			{
				new_width = (long)(new_height * (16.0f / 9.0f));
			}
			else if (aspect_ratio < 4.0f / 3.0f)
			{
				new_width = (long)(new_height * (4.0f / 3.0f));
			}

			bounds->right = bounds->left + new_width + border_width;
			bounds->bottom = bounds->top + new_height + border_height;
			break;
		case WMSZ_BOTTOMRIGHT:
			new_width = (long)(new_height * old_aspect_ratio);
			bounds->right = bounds->left + new_width + border_width;
			bounds->bottom = bounds->top + new_height + border_height;
			break;
		case WMSZ_LEFT:
		case WMSZ_TOP:
		case WMSZ_TOPLEFT:
		case WMSZ_TOPRIGHT:
		case WMSZ_BOTTOMLEFT:
			GetWindowRect(window, bounds);
			break;
		}
	}

	return success;
}
