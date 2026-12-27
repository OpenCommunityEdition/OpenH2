#ifndef __WINDOW_FRAME_MOUSE_H__
#define __WINDOW_FRAME_MOUSE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"

/* ---------- types */

/* Moves, sizes, minimizes and closes the window of the game when the mouse is used on its frame, without the loop of
   Windows that would stop the game meanwhile. New in 2007. All names are ours. */
class c_window_frame_mouse
{
public:
	c_window_frame_mouse(HWND window);
	~c_window_frame_mouse();

	static bool create(HWND window);
	static void dispose(void);
	static bool get(c_window_frame_mouse **out_window_frame_mouse);

	bool handle_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
	bool constrain_bounds(HWND window, WPARAM edge, RECT *bounds);

private:
	void reset();
	void begin_move(POINT point);
	void end_move(POINT point);
	void begin_size(POINT point);
	void end_size(POINT point);
	void button_down();
	void button_up(long hit_test);

	HWND m_window;
	bool m_button_down;
	bool m_unknown5;
	bool m_sizing;
	bool m_moving;
	bool m_frame_button_down;
	POINT m_start_point;
	long m_hit_test;
};

#endif // __WINDOW_FRAME_MOUSE_H__
