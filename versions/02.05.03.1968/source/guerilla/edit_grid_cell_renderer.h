#ifndef __EDIT_GRID_CELL_RENDERER_H__
#define __EDIT_GRID_CELL_RENDERER_H__
#pragma once

/* ---------- headers */

#include <boost/scoped_ptr.hpp>

/* ---------- types */

class edit_grid_ui_state;
class edit_grid_edit_state;

class edit_grid_cell_renderer
{
public:
	edit_grid_cell_renderer(edit_grid_ui_state* ui_state, edit_grid_edit_state* edit_state, const CFont* font, const CFont* bold_font);
	~edit_grid_cell_renderer();

	bool render_tag_cell_data(CDC* dc, int row, int column, CRect& rect, DWORD state, BOOL erase_background) const;
	bool render_fixed_row(CDC* dc, int row, int column, CRect& rect, DWORD state, BOOL erase_background) const;
	void get_cell_render_rect(int row, int column, CRect& rect);

private:
	class impl;

	boost::scoped_ptr<impl> m_impl;
};

#endif // __EDIT_GRID_CELL_RENDERER_H__
