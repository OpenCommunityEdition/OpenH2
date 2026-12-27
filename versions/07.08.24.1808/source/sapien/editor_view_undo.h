#ifndef __EDITOR_VIEW_UNDO_H__
#define __EDITOR_VIEW_UNDO_H__
#pragma once

/* ---------- headers */

#include <typeinfo.h>
#include "boost/shared_ptr.hpp"

/* ---------- types */

class structured_resource_node;

/* What a view remembers for an undo step. */
class __declspec(novtable) editor_view_undo_state
{
public:
	virtual ~editor_view_undo_state()
	{
	}

	virtual void read_from_file(structured_resource_node const &node) = 0;
	virtual void write_to_file(structured_resource_node *node) const = 0;
};

/* The states of all views, by the type of the view. */
class __declspec(novtable) editor_view_persist_collection
{
public:
	virtual void add_undo_info(type_info const &view_type, boost::shared_ptr<editor_view_undo_state> undo_state) = 0;
	virtual boost::shared_ptr<editor_view_undo_state const> get_undo_info(type_info const &view_type) const = 0;
};

#endif // __EDITOR_VIEW_UNDO_H__
