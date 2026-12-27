#ifndef __CHILD_DIALOG_LAYOUT_MANAGER_H__
#define __CHILD_DIALOG_LAYOUT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs_remote.h"

#include <stack>

/* ---------- types */

class c_child_dialog_layout_manager
{
public:
	c_child_dialog_layout_manager() :
		m_bounds(0, 0, 0, 0)
	{
		s_layout_group default_group;

		default_group.direction = _layout_direction_vertical;
		default_group.bounds = CRect(0, 0, 0, 0);
		m_layout_stack.push(default_group);
	}

	void update_position_and_bounds(const CRect& child_bounds, CSize* size, CPoint* position)
	{
		s_layout_group& group = m_layout_stack.top();

		switch (group.direction)
		{
		case _layout_direction_horizontal:
			position->x += child_bounds.Width();
			break;
		case _layout_direction_vertical:
			position->y += child_bounds.Height();
			break;
		default:
			match_vassert("..\\..\\source\\guerilla\\child_dialog_layout_manager.h", 37, false, "invalid layout direction");
			break;
		}
		group.bounds.UnionRect(&child_bounds, &group.bounds);
		m_bounds.UnionRect(&m_bounds, &child_bounds);
		*size = m_bounds.Size();
	}

	/* the name is a guess */
	void change_layout(long field_type, CPoint* position)
	{
		switch (field_type)
		{
		case _hs_remote_type_horizontal_layout:
			set_layout_to_horizontal();
			break;
		case _hs_remote_type_vertical_layout:
			set_layout_to_vertical();
			break;
		case _hs_remote_type_end_layout:
			reset_layout_direction(position);
			break;
		}
	}

protected:
	enum e_layout_direction
	{
		_layout_direction_horizontal = 0,
		_layout_direction_vertical
	};

	struct s_layout_group
	{
		e_layout_direction direction;
		CRect bounds;
	};

	void set_layout_to_horizontal()
	{
		s_layout_group last_group = m_layout_stack.top();
		s_layout_group next_group;

		next_group.direction = _layout_direction_horizontal;
		switch (last_group.direction)
		{
		case _layout_direction_horizontal:
			next_group.bounds = CRect(last_group.bounds.right, last_group.bounds.top, last_group.bounds.right, last_group.bounds.top);
			break;
		case _layout_direction_vertical:
			next_group.bounds = CRect(last_group.bounds.left, last_group.bounds.bottom, last_group.bounds.left, last_group.bounds.bottom);
			break;
		}
		m_layout_stack.push(next_group);
	}

	void set_layout_to_vertical()
	{
		s_layout_group last_group = m_layout_stack.top();
		s_layout_group next_group;

		next_group.direction = _layout_direction_vertical;
		switch (last_group.direction)
		{
		case _layout_direction_horizontal:
			next_group.bounds = CRect(last_group.bounds.right, last_group.bounds.top, last_group.bounds.right, last_group.bounds.top);
			break;
		case _layout_direction_vertical:
			next_group.bounds = CRect(last_group.bounds.left, last_group.bounds.bottom, last_group.bounds.left, last_group.bounds.bottom);
			break;
		}
		m_layout_stack.push(next_group);
	}

	void reset_layout_direction(CPoint* position)
	{
		s_layout_group last_group = m_layout_stack.top();

		m_layout_stack.pop();
		match_assert("..\\..\\source\\guerilla\\child_dialog_layout_manager.h", 96, !m_layout_stack.empty());

		s_layout_group& group = m_layout_stack.top();

		group.bounds.UnionRect(&group.bounds, &last_group.bounds);
		switch (group.direction)
		{
		case _layout_direction_horizontal:
			position->x = group.bounds.right;
			position->y = group.bounds.top;
			break;
		case _layout_direction_vertical:
			position->x = group.bounds.left;
			position->y = group.bounds.bottom;
			break;
		default:
			match_vassert("..\\..\\source\\guerilla\\child_dialog_layout_manager.h", 114, false, "invalid layout direction");
			break;
		}
	}

private:
	CRect m_bounds;
	std::stack<s_layout_group> m_layout_stack;
};

#endif // __CHILD_DIALOG_LAYOUT_MANAGER_H__
