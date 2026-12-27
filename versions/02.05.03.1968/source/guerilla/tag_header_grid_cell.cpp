/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_header_grid_cell.h"

#include <algorithm>

/* ---------- code */

IMPLEMENT_DYNAMIC(tag_header_grid_cell, CGridCell)

tag_header_grid_cell::tag_header_grid_cell(edit_grid_header_parent* parent, char const** button_tips, long button_count) :
	m_parent(parent),
	m_active_buttons(0),
	m_valid_buttons(0)
{
	m_button_tips.SetSize(button_count);
	std::copy(button_tips, button_tips + button_count, m_button_tips.GetData());
}

void tag_header_grid_cell::set_valid_buttons(DWORD valid_buttons)
{
	m_valid_buttons = valid_buttons;
}

CSize tag_header_grid_cell::GetCellExtent(int row, int column, CDC* dc)
{
	return m_parent->GetColumnHeaderSize();
}

BOOL tag_header_grid_cell::Draw(CDC* dc, int row, int column, CRect rectangle, BOOL erase_background)
{
	return m_parent->DrawColumnHeader(dc, row, column, rectangle, m_active_buttons, m_valid_buttons, erase_background);
}

void tag_header_grid_cell::OnClick(int row, int column, CPoint point)
{
	DWORD active_buttons = m_parent->OnColumnHeaderButtonUp(row, column, point, m_valid_buttons);

	if (active_buttons != m_active_buttons)
	{
		m_active_buttons = active_buttons;
		m_parent->InvalidateCell(row, column);
	}
}

void tag_header_grid_cell::OnMouseOver(int row, int column, CPoint point)
{
	DWORD active_buttons = m_parent->OnColumnHeaderMouseOver(row, column, point, 0xFFFFFFFF, m_active_buttons);

	if (active_buttons != m_active_buttons)
	{
		m_active_buttons = active_buttons;
		m_parent->InvalidateCell(row, column);
	}
}

void tag_header_grid_cell::OnClickDown(int row, int column, CPoint point)
{
	DWORD active_buttons = m_parent->OnColumnHeaderButtonDown(row, column, point, m_valid_buttons);

	if (active_buttons != m_active_buttons)
	{
		m_active_buttons = active_buttons;
		m_parent->InvalidateCell(row, column);
	}
}

void tag_header_grid_cell::OnMouseLeave(int row, int column, CPoint point)
{
	m_active_buttons = 0;
	m_parent->InvalidateCell(row, column);
}

CString tag_header_grid_cell::GetButtonTipText() const
{
	CString tip_text;

	if (m_active_buttons)
	{
		int button_index;

		for (button_index = 0; button_index < m_button_tips.GetSize(); button_index++)
		{
			if (m_active_buttons & (1 << button_index))
			{
				break;
			}
		}
		if (button_index < m_button_tips.GetSize())
		{
			tip_text = m_button_tips[button_index];
		}
	}

	return tip_text;
}
