#ifndef __SHELL_XBOX_H__
#define __SHELL_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct HINSTANCE__;
struct HWND__;

/* ---------- types */

/* Left over from Windows: an Xbox has no windows, and all of it stays zero. */
struct window_data
{
	HINSTANCE__ *hInstance;
	HWND__ *hWnd;
	HWND__ *hWndPresentTarget;
	int nCmdShow;
	void *MainWndProc;
	char class_name[64];
	char window_title[64];
};

/* ---------- globals */

extern window_data window_globals;

#endif // __SHELL_XBOX_H__
