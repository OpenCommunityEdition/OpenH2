#ifndef __SHELL_WINDOW_SIZER_H__
#define __SHELL_WINDOW_SIZER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include <windows.h>

/* ---------- classes */

/* Moves and sizes a window itself, without the loop of messages of Windows, and keeps its proportions between 4:3 and 16:9. Nothing in the program creates it.
   No assertion and no text names the file, the class or its members: all names are ours. */
class c_shell_window_sizer
{
public:
	static bool create(HWND window);
	static void destroy(void);
	static bool get(c_shell_window_sizer **window_sizer);

	bool process_message(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

private:
	c_shell_window_sizer(HWND window);

	~c_shell_window_sizer(void)
	{
	}

	void reset(void);
	void begin_move(POINT position);
	void end_move(POINT position);
	void begin_size(POINT position);
	void end_size(POINT position);
	void begin_button(void);
	void end_button(long hit_test);
	bool constrain_bounds(HWND window, long edge, RECT *bounds);

	HWND m_window;
	bool m_mouse_down;
	bool m_unknown5;
	bool m_sizing;
	bool m_moving;
	bool m_button_down;
	POINT m_start_position;
	long m_hit_test;

	static c_shell_window_sizer *m_singleton;
};

#endif // __SHELL_WINDOW_SIZER_H__
