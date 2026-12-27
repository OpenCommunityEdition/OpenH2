#ifndef __EDIT_GRID_CANVAS_H__
#define __EDIT_GRID_CANVAS_H__
#pragma once

/* ---------- headers */

#include "guerilla/edit_grid_cell_renderer.h"
#include "guerilla/edit_grid_tag_header.h"
#include "guerilla/tag_field_grid_cell.h"
#include "guerilla/tag_header_grid_cell.h"

/* ---------- types */

class CGridCtrl;
class edit_grid_edit_state;
class edit_grid_ui_state;

class edit_grid_header_canvas : public edit_grid_header_parent
{
public:
	edit_grid_header_canvas(CGridCtrl* grid, CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button, int minimum_width);

	virtual CSize GetColumnHeaderSize() const;
	virtual DWORD OnColumnHeaderButtonDown(int row, int column, CPoint point, DWORD valid_buttons);
	virtual DWORD OnColumnHeaderButtonUp(int row, int column, CPoint point, DWORD valid_buttons);
	virtual DWORD OnColumnHeaderMouseOver(int row, int column, CPoint point, DWORD valid_buttons, DWORD active_buttons);
	virtual BOOL DrawColumnHeader(CDC* dc, int row, int column, CRect& rectangle, DWORD active_buttons, DWORD valid_buttons, BOOL erase_background) const;
	virtual void InvalidateCell(long row, long column);

private:
	CGridCtrl* m_grid;
	edit_grid_tag_header m_header;
};

class edit_grid_cell_canvas : public edit_grid_cell_parent
{
public:
	edit_grid_cell_canvas(CGridCtrl* grid, edit_grid_ui_state* ui_state, edit_grid_edit_state* edit_state, const CFont* font, const CFont* bold_font);

	virtual void GetTextRect(int row, int column, CRect& rectangle);
	virtual BOOL DrawTagFieldCell(CDC* dc, int row, int column, CRect& rectangle, DWORD state, BOOL erase_background) const;
	virtual BOOL DrawFixedRow(CDC* dc, int row, int column, CRect& rectangle, DWORD state, BOOL erase_background) const;
	virtual void InvalidateCell(long row, long column);

private:
	CGridCtrl* m_grid;
	edit_grid_ui_state* m_ui_state;
	edit_grid_cell_renderer m_cell_renderer;
};

/* ---------- prototypes */

long physical_row_to_logical_row(const CGridCtrl* grid, long physical_row);
long physical_column_to_logical_column(const CGridCtrl* grid, long physical_column);

#endif // __EDIT_GRID_CANVAS_H__
