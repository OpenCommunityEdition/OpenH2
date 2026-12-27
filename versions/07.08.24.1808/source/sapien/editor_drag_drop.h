#ifndef __EDITOR_DRAG_DROP_H__
#define __EDITOR_DRAG_DROP_H__
#pragma once

/* ---------- types */

/* What a window takes, and what is dragged. Nothing in the program implements them, or calls the functions below: the names of both are ours. */
class editor_drop_target_interface;
class editor_drop_data_interface;

/* ---------- prototypes */

/* The first name is in an assertion, the other two follow it. */
void editor_register_drop_target(HWND window, editor_drop_target_interface *drop_target);
void editor_revoke_drop_target(HWND window);
void editor_do_drag_drop(editor_drop_data_interface *drop_data);

#endif // __EDITOR_DRAG_DROP_H__
