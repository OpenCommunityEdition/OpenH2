#ifndef __TAG_FIELD_GRID_ROW_H__
#define __TAG_FIELD_GRID_ROW_H__
#pragma once

/* ---------- headers */

#include "guerilla/GridCell.h"

/* ---------- types */

class edit_grid_cell_listener;
class edit_grid_cell_parent;

class tag_field_grid_row : public CGridCell
{
	DECLARE_DYNAMIC(tag_field_grid_row)

public:
	tag_field_grid_row(edit_grid_cell_listener* listener, CGridCtrl* grid, edit_grid_cell_parent* parent);

	virtual BOOL Draw(CDC* dc, int row, int column, CRect rect, BOOL erase_background = TRUE);
	virtual BOOL GetTextRect(int row, int column, LPRECT rect);
	virtual CSize GetCellExtent(int row, int column, CDC* dc);
	virtual CSize GetTextExtent(int row, int column, LPCTSTR text, CDC* dc);

private:
	edit_grid_cell_listener* m_listener;
	edit_grid_cell_parent* m_parent;
};

#endif // __TAG_FIELD_GRID_ROW_H__
