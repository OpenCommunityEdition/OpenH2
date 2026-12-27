#ifndef __UNDO_REDO_H__
#define __UNDO_REDO_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"

#include <stack>

/* ---------- types */

/* Something that the editor can undo and do again. RTTI names the classes; the names of their functions and of the globals are not in the program. */
class c_undo_redo
{
public:
	c_undo_redo(long name_string_resource_id);

	virtual bool can_undo() = 0;
	virtual bool can_redo() = 0;
	virtual bool undo() = 0;
	virtual bool redo() = 0;

	/* what the menu calls it */
	CString m_name;
};

/* ---------- prototypes */

bool undo_redo_can_undo();
bool undo_redo_can_redo();
bool undo_redo_undo();
bool undo_redo_redo();
bool undo_redo_push(boost::shared_ptr<c_undo_redo> action);

/* ---------- globals */

extern std::stack<boost::shared_ptr<c_undo_redo> > g_undo_stack;
extern std::stack<boost::shared_ptr<c_undo_redo> > g_redo_stack;

#endif // __UNDO_REDO_H__
