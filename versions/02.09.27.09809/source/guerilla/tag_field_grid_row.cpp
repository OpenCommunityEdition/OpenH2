/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_field_grid_row.h"
#include "guerilla/edit_grid_canvas.h"

/* ---------- code */

IMPLEMENT_DYNAMIC(tag_field_grid_row, CGridCell)

tag_field_grid_row::tag_field_grid_row(edit_grid_cell_listener* listener, CGridCtrl* grid, edit_grid_cell_parent* parent) :
	m_listener(listener),
	m_parent(parent)
{
	SetGrid(grid);
}

BOOL tag_field_grid_row::Draw(CDC* dc, int row, int column, CRect rect, BOOL erase_background)
{
	return m_parent->DrawFixedRow(dc, row, column, rect, GetState(), erase_background);
}

BOOL tag_field_grid_row::GetTextRect(int row, int column, LPRECT rect)
{
	m_parent->GetTextRect(row, NONE, *(CRect*)rect);
	return TRUE;
}

CSize tag_field_grid_row::GetCellExtent(int row, int column, CDC* dc)
{
	return GetTextExtent(row, column, NULL, dc);
}

CSize tag_field_grid_row::GetTextExtent(int row, int column, LPCTSTR text, CDC* dc)
{
	CRect rect(0, 0, 0, 0);

	m_parent->GetTextRect(row, NONE, rect);
	return rect.Size();
}
