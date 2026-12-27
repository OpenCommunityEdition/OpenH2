/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_update.h"
#include "sapien/utility_wrappers.h"

/* ---------- globals */

editor_output_function output_function = NULL;
HWND output_window = NULL;

dynamic_array_wrapper<editor_update_function> update_funcs;

/* ---------- code */

void editor_update(void)
{
	for (long index = 0; index < update_funcs.size(); index++)
	{
		update_funcs[index]();
	}

	if (output_function && output_window)
	{
		output_function(output_window);
	}
}

void editor_update_register_function(editor_update_function function)
{
	update_funcs.push_back(function);
}

/* nothing calls it, the name is a guess; without a function the window is cleared */
void editor_set_output_function(editor_output_function function)
{
	output_function = function;

	if (!function && output_window)
	{
		CClientDC dc(output_window);
		RECT rect;

		::GetClientRect(output_window, &rect);
		dc.Rectangle(&rect);
	}
}
