#ifndef __EDIT_GRID_EDIT_STATE_H__
#define __EDIT_GRID_EDIT_STATE_H__
#pragma once

/* ---------- headers */

#include <boost/scoped_ptr.hpp>
#include <boost/utility.hpp>

/* ---------- types */

class CGridCtrl;
class edit_grid_ui_state;
class edit_grid_visual_state;

class edit_grid_edit_state : public boost::noncopyable
{
public:
	edit_grid_edit_state(CGridCtrl* grid, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state);
	~edit_grid_edit_state();

	void begin_editing(long row, long column, const CRect& rectangle, unsigned int first_character, bool custom);
	void end_editing();
	void apply_editing(long row, long column, CString text, long selection);
	void reset_cell(long row, long column);
	bool can_edit_cell(long row, long column, unsigned int first_character, bool custom) const;

	CString copy_text_from_selection() const;
	void paste_text_to_selection(CString text);
	void paste_text_to_cell(long row, long column, CString text);

private:
	class impl;

	boost::scoped_ptr<impl> m_impl;
};

#endif // __EDIT_GRID_EDIT_STATE_H__
