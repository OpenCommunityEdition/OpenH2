#ifndef __TYPE_LIST_INTERFACE_H__
#define __TYPE_LIST_INTERFACE_H__
#pragma once

/* ---------- types */

/* The dialog with the palettes of the scenario, for those who only choose the palette. */
class __declspec(novtable) type_list_interface
{
public:
	virtual void set_active_palette(unsigned long group_tag) = 0;
};

/* ---------- globals */

extern type_list_interface *global_type_list;

#endif // __TYPE_LIST_INTERFACE_H__
