#ifndef __TAG_FIELD_GRID_CELL_H__
#define __TAG_FIELD_GRID_CELL_H__
#pragma once

/* ---------- headers */

#include "guerilla/GridCellBase.h"

/* ---------- types */

class edit_grid_cell_listener;

class edit_grid_cell_parent
{
public:
	virtual void GetTextRect(int row, int column, CRect& rectangle) = 0;
	virtual BOOL DrawTagFieldCell(CDC* dc, int row, int column, CRect& rectangle, DWORD state, BOOL erase_background) const = 0;
	virtual BOOL DrawFixedRow(CDC* dc, int row, int column, CRect& rectangle, DWORD state, BOOL erase_background) const = 0;
	virtual void InvalidateCell(long row, long column) = 0;
};

class tag_field_grid_cell : public CGridCellBase
{
	DECLARE_DYNAMIC(tag_field_grid_cell)

public:
	tag_field_grid_cell(edit_grid_cell_listener* listener, edit_grid_cell_parent* parent, CSize cell_extent) :
		m_listener(listener),
		m_parent(parent),
		m_cell_extent(cell_extent)
	{
	}

	virtual void SetCoords(int row, int column) {}
	virtual CString GetTipText() const { return ""; }
	virtual LPARAM GetData() const { match_afx_assert("e:\\h2v\\main\\source\\h2guerilla\\tag_field_grid_cell.h", 42, FALSE); return 0; }
	virtual void operator=(const CGridCellBase& cell) { match_afx_assert("e:\\h2v\\main\\source\\h2guerilla\\tag_field_grid_cell.h", 80, FALSE); }

	virtual void Reset();
	virtual BOOL Draw(CDC* dc, int row, int column, CRect rectangle, BOOL erase_background = TRUE);
	virtual BOOL GetTextRect(int row, int column, LPRECT rectangle);
	virtual BOOL GetTipTextRect(LPRECT rectangle);
	virtual CSize GetTextExtent(int row, int column, CString text, CDC* dc);
	virtual CSize GetCellExtent(int row, int column, CDC* dc);
	virtual BOOL HitTest(int row, int column, POINT point, LPRECT rectangle);

	virtual BOOL Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character);
	virtual BOOL ValidateEdit(CString text);

	virtual BOOL PrintCell(CDC* dc, int row, int column, CRect rectangle);

protected:
	virtual void OnEndEdit();
	virtual void OnMouseEnter(int row, int column, CPoint point);
	virtual void OnMouseOver(int row, int column, CPoint point);
	virtual void OnMouseLeave(int row, int column, CPoint point);
	virtual void OnClick(int row, int column, CPoint point);
	virtual void OnClickDown(int row, int column, CPoint point);
	virtual void OnRClick(int row, int column, CPoint point);
	virtual void OnDblClick(int row, int column, CPoint point);
	virtual BOOL OnSetCursor();

	edit_grid_cell_listener* m_listener;
	edit_grid_cell_parent* m_parent;
	CSize m_cell_extent;
};

#endif // __TAG_FIELD_GRID_CELL_H__
