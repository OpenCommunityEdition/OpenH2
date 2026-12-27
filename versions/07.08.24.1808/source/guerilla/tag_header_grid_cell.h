#ifndef __TAG_HEADER_GRID_CELL_H__
#define __TAG_HEADER_GRID_CELL_H__
#pragma once

/* ---------- headers */

#include "guerilla/GridCell.h"

/* ---------- types */

class edit_grid_header_parent
{
public:
	virtual CSize GetColumnHeaderSize() const = 0;
	virtual DWORD OnColumnHeaderButtonDown(int row, int column, CPoint point, DWORD valid_buttons) = 0;
	virtual DWORD OnColumnHeaderButtonUp(int row, int column, CPoint point, DWORD valid_buttons) = 0;
	virtual DWORD OnColumnHeaderMouseOver(int row, int column, CPoint point, DWORD valid_buttons, DWORD active_buttons) = 0;
	virtual BOOL DrawColumnHeader(CDC* dc, int row, int column, CRect& rectangle, DWORD active_buttons, DWORD valid_buttons, BOOL erase_background) const = 0;
	virtual void InvalidateCell(long row, long column) = 0;
};

class tag_header_grid_cell : public CGridCell
{
	DECLARE_DYNAMIC(tag_header_grid_cell)

public:
	tag_header_grid_cell(edit_grid_header_parent* parent, char const** button_tips, long button_count);

	virtual BOOL Draw(CDC* dc, int row, int column, CRect rectangle, BOOL erase_background = TRUE);
	virtual CSize GetCellExtent(int row, int column, CDC* dc);
	virtual void set_valid_buttons(DWORD valid_buttons);
	virtual CString GetButtonTipText() const;

protected:
	virtual void OnMouseOver(int row, int column, CPoint point);
	virtual void OnMouseLeave(int row, int column, CPoint point);
	virtual void OnClick(int row, int column, CPoint point);
	virtual void OnClickDown(int row, int column, CPoint point);

	edit_grid_header_parent* m_parent;
	DWORD m_active_buttons;
	DWORD m_valid_buttons;
	CStringArray m_button_tips;
};

#endif // __TAG_HEADER_GRID_CELL_H__
