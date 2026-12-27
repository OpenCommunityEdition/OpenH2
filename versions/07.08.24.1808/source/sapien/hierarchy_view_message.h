#ifndef __HIERARCHY_VIEW_MESSAGE_H__
#define __HIERARCHY_VIEW_MESSAGE_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/generic_blackboard.h"

#include <deque>

/* ---------- constants */

/* The names are ours: only the values are known. */
enum
{
	_hierarchy_view_message_build_menu = 1,
	_hierarchy_view_message_menu_item_selected,
};

/* ---------- types */

class field_information_extractor;

struct s_hierarchy_view_message;

struct s_hierarchy_view_message_descriptor
{
	s_hierarchy_view_message_descriptor(field_information_extractor *new_extractor) :
		extractor(new_extractor)
	{
	}

	field_information_extractor *extractor;
};

typedef post_handler<s_hierarchy_view_message, s_hierarchy_view_message_descriptor> hierarchy_view_message_handler;

/* A line of the context menu, from the handler that wants to know when it is selected. */
struct s_hierarchy_menu_entry
{
	s_hierarchy_menu_entry(hierarchy_view_message_handler *handler, long priority, long command, CString text, long data) :
		handler(handler),
		priority(priority),
		command(command),
		text(text),
		data(data)
	{
	}

	bool operator<(s_hierarchy_menu_entry const &other) const
	{
		return priority < other.priority;
	}

	hierarchy_view_message_handler *handler;
	long priority;
	long command;
	CString text;
	long data;
};

typedef std::deque<s_hierarchy_menu_entry> hierarchy_menu_items;

/* the name that the files had in 2004, for those that are not converted yet */
typedef s_hierarchy_menu_entry s_hierarchy_menu_item;

struct s_hierarchy_view_message
{
	long type;
	long from_list_view;
	field_information_extractor *extractor;
	unsigned long node_tag;
	bit_vector selected_items;
	long focus_index;
	HWND window;
	CPoint point;
	hierarchy_menu_items *menu_items;
	s_hierarchy_menu_entry const *selected_menu_item;
};

#endif // __HIERARCHY_VIEW_MESSAGE_H__
