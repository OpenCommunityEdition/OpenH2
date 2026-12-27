/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_field_grid_cell.h"
#include "guerilla/edit_grid_visual_state.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_field_grid_cell.cpp"

/* ---------- code */

IMPLEMENT_DYNAMIC(tag_field_grid_cell, CGridCellBase)

BOOL tag_field_grid_cell::HitTest(int row, int column, POINT point, LPRECT rectangle)
{
	return static_cast<CRect*>(rectangle)->PtInRect(point);
}

void tag_field_grid_cell::Reset()
{
	match_afx_assert(THIS_FILE, 19, FALSE);
}

BOOL tag_field_grid_cell::Draw(CDC* dc, int row, int column, CRect rectangle, BOOL erase_background)
{
	return m_parent->DrawTagFieldCell(dc, row, column, rectangle, m_nState, erase_background);
}

BOOL tag_field_grid_cell::GetTextRect(int row, int column, LPRECT rectangle)
{
	m_parent->GetTextRect(row, column, *static_cast<CRect*>(rectangle));

	return TRUE;
}

BOOL tag_field_grid_cell::GetTipTextRect(LPRECT rectangle)
{
	match_afx_assert(THIS_FILE, 44, FALSE);

	return GetTextRect(0, 0, rectangle);
}

CSize tag_field_grid_cell::GetTextExtent(int row, int column, CString text, CDC* dc)
{
	match_afx_assert(THIS_FILE, 53, FALSE);

	return CSize(0, 0);
}

CSize tag_field_grid_cell::GetCellExtent(int row, int column, CDC* dc)
{
	return m_cell_extent;
}

BOOL tag_field_grid_cell::Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character)
{
	match_afx_assert(THIS_FILE, 73, FALSE);

	return TRUE;
}

BOOL tag_field_grid_cell::ValidateEdit(CString text)
{
	return TRUE;
}

BOOL tag_field_grid_cell::PrintCell(CDC* dc, int row, int column, CRect rectangle)
{
	match_afx_assert(THIS_FILE, 92, FALSE);

	return FALSE;
}

void tag_field_grid_cell::OnEndEdit()
{
}

void tag_field_grid_cell::OnMouseEnter(int row, int column, CPoint point)
{
}

void tag_field_grid_cell::OnMouseOver(int row, int column, CPoint point)
{
}

void tag_field_grid_cell::OnMouseLeave(int row, int column, CPoint point)
{
}

void tag_field_grid_cell::OnClick(int row, int column, CPoint point)
{
	m_listener->OnCellLButtonUp(row, column, point);
}

void tag_field_grid_cell::OnClickDown(int row, int column, CPoint point)
{
	m_listener->OnCellLButtonDown(row, column, point);
}

void tag_field_grid_cell::OnRClick(int row, int column, CPoint point)
{
	m_listener->OnCellRButtonUp(row, column, point);
}

void tag_field_grid_cell::OnDblClick(int row, int column, CPoint point)
{
}

BOOL tag_field_grid_cell::OnSetCursor()
{
	return FALSE;
}
