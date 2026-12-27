#ifndef __EDIT_GRID_VISUAL_STATE_H__
#define __EDIT_GRID_VISUAL_STATE_H__
#pragma once

/* ---------- types */

struct edit_grid_cell
{
	long row;
	long column;
};

class edit_grid_visual_state
{
public:
	virtual bool is_row_enabled(long row) const = 0;
	virtual bool is_cell_selected(long row, long column) const = 0;
	virtual bool does_cell_exist(long row, long column) const = 0;
	virtual edit_grid_cell get_focus_cell() const = 0;
	virtual long get_row_count() const = 0;
	virtual long get_column_count() const = 0;
	virtual long get_min_selected_row() const = 0;
	virtual long get_max_selected_row() const = 0;
	virtual long get_min_selected_col() const = 0;
	virtual long get_max_selected_col() const = 0;
	virtual long get_selected_count() const = 0;

	virtual long logical_row_to_physical_row(long logical_row) const = 0;
	virtual long logical_column_to_physical_column(long logical_column) const = 0;
	virtual long physical_row_to_logical_row(long physical_row) const = 0;
	virtual long physical_column_to_logical_column(long physical_column) const = 0;
};

class edit_grid_cell_listener
{
public:
	virtual void OnCellLButtonDown(long row, long column, CPoint point) = 0;
	virtual void OnCellLButtonUp(long row, long column, CPoint point) = 0;
	virtual void OnCellRButtonDown(long row, long column, CPoint point) = 0;
	virtual void OnCellRButtonUp(long row, long column, CPoint point) = 0;
};

#endif // __EDIT_GRID_VISUAL_STATE_H__
