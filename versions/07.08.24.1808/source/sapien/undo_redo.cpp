/* ---------- headers */

#include "stdafx.h"
#include "sapien/undo_redo.h"

#include "architect/h2alang/h2alang.h"
#include "math/real_math.h"

/* ---------- globals */

std::stack<boost::shared_ptr<c_undo_redo> > g_undo_stack;
std::stack<boost::shared_ptr<c_undo_redo> > g_redo_stack;

/* ---------- code */

bool undo_redo_can_undo()
{
	if (g_undo_stack.empty())
	{
		return false;
	}

	return g_undo_stack.top()->can_undo();
}

bool undo_redo_can_redo()
{
	if (g_redo_stack.empty())
	{
		return false;
	}

	return g_redo_stack.top()->can_redo();
}

bool undo_redo_undo()
{
	if (!undo_redo_can_undo())
	{
		return false;
	}

	boost::shared_ptr<c_undo_redo> top = g_undo_stack.top();
	bool success = top->undo();

	g_undo_stack.pop();

	if (success)
	{
		g_redo_stack.push(top);
	}

	return success;
}

bool undo_redo_redo()
{
	if (!undo_redo_can_redo())
	{
		return false;
	}

	boost::shared_ptr<c_undo_redo> top = g_redo_stack.top();
	bool success = top->redo();

	g_redo_stack.pop();

	if (success)
	{
		g_undo_stack.push(top);
	}

	return success;
}

c_undo_redo::c_undo_redo(long name_string_resource_id)
{
	m_name = c_string_resource(name_string_resource_id).c_str();
}

bool undo_redo_push(boost::shared_ptr<c_undo_redo> action)
{
	g_undo_stack.push(action);

	return true;
}
