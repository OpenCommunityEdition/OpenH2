#pragma once

#include "cseries/cseries.h"

struct HINSTANCE__;
struct HWND__;

// Field names after hWnd are inferred from the two setters and their callers.
struct window_data
{
	HINSTANCE__ *hInstance;
	HWND__ *hWnd;
	bool unknown10;
	long width;
	long height;
	long unknown1c;
	long unknown20;
	long display_width;
	long display_height;
};

extern window_data window_globals;

static_assert(sizeof(window_data) == 0x30, "window_data");
