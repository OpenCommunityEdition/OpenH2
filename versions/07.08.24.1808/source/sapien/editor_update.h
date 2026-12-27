#ifndef __EDITOR_UPDATE_H__
#define __EDITOR_UPDATE_H__
#pragma once

/* ---------- types */

typedef void (*editor_update_function)(void);

typedef void (*editor_output_function)(HWND window);

/* ---------- prototypes */

void editor_update(void);
void editor_update_register_function(editor_update_function function);
void editor_set_output_function(editor_output_function function);

/* ---------- globals */

extern editor_output_function output_function;
extern HWND output_window;

#endif // __EDITOR_UPDATE_H__
