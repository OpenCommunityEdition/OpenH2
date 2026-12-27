/* No assertion names this file: its name and place are ours. It stands between cutscene/cinematics and
   cseries/cseries_windows_debug, and only shell_windows.cpp uses it. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/main.h"
#include "shell/window_frame_mouse.h"

/* ---------- constants */

enum
{
	k_minimum_window_height = 480
};

static real const k_widescreen_aspect_ratio = 16.0f / 9.0f;
static real const k_standard_aspect_ratio = 4.0f / 3.0f;

/* ---------- globals */

static c_window_frame_mouse *g_window_frame_mouse;

/* ---------- public code */

bool c_window_frame_mouse::get(c_window_frame_mouse **out_window_frame_mouse)
{
	bool success = false;

	if (out_window_frame_mouse && g_window_frame_mouse)
	{
		*out_window_frame_mouse = g_window_frame_mouse;
		success = true;
	}

	return success;
}

POINT point_from_lparam(LPARAM lparam)
{
	POINT point;

	point.x = (short)LOWORD(lparam);
	point.y = (short)HIWORD(lparam);

	return point;
}

c_window_frame_mouse::~c_window_frame_mouse()
{
}

void c_window_frame_mouse::reset()
{
	m_button_down = false;
	m_unknown5 = false;
	m_sizing = false;
	m_moving = false;
	m_frame_button_down = false;
	m_start_point.x = 0;
	m_start_point.y = 0;
	m_hit_test = 0;
}

void c_window_frame_mouse::begin_move(POINT point)
{
	m_start_point = point;
	SetCapture(m_window);
	m_moving = true;
}

void c_window_frame_mouse::end_move(POINT point)
{
	RECT bounds = { 0 };

	if (GetWindowRect(m_window, &bounds))
	{
		long delta_y = point.y - m_start_point.y;
		long delta_x = point.x - m_start_point.x;

		bounds.left += delta_x;
		bounds.right += delta_x;
		bounds.top += delta_y;
		bounds.bottom += delta_y;
		MoveWindow(m_window, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top, TRUE);
	}

	ReleaseCapture();
	reset();
}

void c_window_frame_mouse::begin_size(POINT point)
{
	m_start_point = point;
	SetCapture(m_window);
	m_sizing = true;
}

void c_window_frame_mouse::button_down()
{
	m_frame_button_down = true;
}

void c_window_frame_mouse::button_up(long hit_test)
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

bool c_window_frame_mouse::constrain_bounds(HWND window, WPARAM edge, RECT *bounds)
{
	bool success = false;

	if (window == m_window && bounds)
	{
		RECT window_bounds;
		RECT client_bounds;
		RECT new_client_bounds;
		long minimum_height;
		long minimum_width;
		long border_width;
		long border_height;
		long width;
		long height;
		long new_width;
		long new_height;
		real aspect_ratio;
		real client_aspect_ratio;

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
		aspect_ratio = (real)width / height;
		client_aspect_ratio = (real)(client_bounds.right - client_bounds.left) / (client_bounds.bottom - client_bounds.top);

		new_width = new_client_bounds.right - new_client_bounds.left;
		new_height = new_client_bounds.bottom - new_client_bounds.top;

		if (new_height < k_minimum_window_height)
		{
			new_height = k_minimum_window_height;
		}

		switch (edge)
		{
		case WMSZ_BOTTOM:
			if (aspect_ratio > k_widescreen_aspect_ratio)
			{
				new_height = new_width * (9.0f / 16.0f);
			}
			else if (aspect_ratio < k_standard_aspect_ratio)
			{
				new_height = new_width * (3.0f / 4.0f);
			}

			bounds->right = bounds->left + new_width + border_width;
			bounds->bottom = bounds->top + new_height + border_height;
			break;
		case WMSZ_RIGHT:
			if (aspect_ratio > k_widescreen_aspect_ratio)
			{
				new_width = new_height * k_widescreen_aspect_ratio;
			}
			else if (aspect_ratio < k_standard_aspect_ratio)
			{
				new_width = new_height * k_standard_aspect_ratio;
			}

			bounds->right = bounds->left + new_width + border_width;
			bounds->bottom = bounds->top + new_height + border_height;
			break;
		case WMSZ_BOTTOMRIGHT:
			new_width = new_height * client_aspect_ratio;
			bounds->right = bounds->left + new_width + border_width;
			bounds->bottom = bounds->top + new_height + border_height;
			break;
		case WMSZ_LEFT:
		case WMSZ_TOP:
		case WMSZ_TOPLEFT:
		case WMSZ_TOPRIGHT:
		case WMSZ_BOTTOMLEFT:
			/* the window cannot be sized at these edges */
			GetWindowRect(window, bounds);
			break;
		}
	}

	return success;
}

c_window_frame_mouse::c_window_frame_mouse(HWND window)
{
	m_window = window;
	reset();
}

void c_window_frame_mouse::end_size(POINT point)
{
	RECT bounds = { 0 };
	WPARAM edge = 0;

	if (GetWindowRect(m_window, &bounds))
	{
		long delta_y = point.y - m_start_point.y;
		long delta_x = point.x - m_start_point.x;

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

bool c_window_frame_mouse::create(HWND window)
{
	bool success = false;

	if (window && !g_window_frame_mouse)
	{
		g_window_frame_mouse = new c_window_frame_mouse(window);
		success = true;
	}

	return success;
}

void c_window_frame_mouse::dispose(void)
{
	if (g_window_frame_mouse)
	{
		delete g_window_frame_mouse;
		g_window_frame_mouse = NULL;
	}
}

bool c_window_frame_mouse::handle_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	POINT point = { 0 };
	bool handled = false;

	if (m_window == window)
	{
		switch (message)
		{
		case WM_NCRBUTTONDOWN:
			handled = true;
			break;
		case WM_NCLBUTTONDOWN:
			m_hit_test = wparam;
			point = point_from_lparam(lparam);

			switch (wparam)
			{
			case HTCAPTION:
				begin_move(point);
				break;
			case HTLEFT:
			case HTRIGHT:
			case HTTOP:
			case HTTOPLEFT:
			case HTTOPRIGHT:
			case HTBOTTOM:
			case HTBOTTOMLEFT:
			case HTBOTTOMRIGHT:
				begin_size(point);
				break;
			case HTMINBUTTON:
			case HTMAXBUTTON:
			case HTCLOSE:
				button_down();
				break;
			}

			m_button_down = true;
			handled = true;
			break;
		case WM_NCLBUTTONUP:
			if (m_frame_button_down)
			{
				button_up(wparam);
				handled = true;
			}

			reset();
			break;
		case WM_MOUSEMOVE:
		case WM_NCMOUSEMOVE:
			if (m_moving || m_sizing)
			{
				handled = true;
			}
			break;
		case WM_LBUTTONUP:
			if (GetCursorPos(&point))
			{
				if (m_moving)
				{
					end_move(point);
					handled = true;
				}
				else if (m_sizing)
				{
					end_size(point);
					handled = true;
				}
			}
			/* fall through */
		case WM_CAPTURECHANGED:
			m_start_point.x = m_start_point.y = m_hit_test = 0;
			m_button_down = m_unknown5 = m_sizing = m_moving = m_frame_button_down = false;
			break;
		}
	}

	return handled;
}
