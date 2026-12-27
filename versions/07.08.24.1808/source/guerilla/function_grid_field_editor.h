#ifndef __FUNCTION_GRID_FIELD_EDITOR_H__
#define __FUNCTION_GRID_FIELD_EDITOR_H__
#pragma once

/* ---------- headers */

#include "guerilla/edit_grid_field_editor.h"
#include "math/function_definitions.h"

/* ---------- constants */

/* the parts of the cell of a function; the names are not known */
enum e_function_cell_part
{
	_function_cell_part_dialog_button = 0,
	_function_cell_part_first_color,
	_function_cell_part_last_color = _function_cell_part_first_color + c_function_definition::k_maximum_colors_per_function_field - 1,
	_function_cell_part_ranged_button,
	_function_cell_part_range_input,
	_function_cell_part_graph,
	k_function_cell_part_count
};

enum
{
	_function_cell_layout_read_only_bit = 0
};

/* a cell with a function is edited with these commands: "fngr,part,..." */
#define FUNCTION_GRID_COMMAND_ID 'fngr'

/* ---------- types */

/* the rectangles of the parts of a cell with a function; the names are not known, the callers' variable is `edit_bounds` */
struct s_function_cell_layout
{
	CRect part_rects[k_function_cell_part_count];
};

class c_function_editor_definition;

class c_function_grid_field_editor : public edit_grid_field_editor
{
public:
	c_function_grid_field_editor();

private:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, UINT character);
	virtual bool active() const;
	virtual void end_editing(bool cancel);
	virtual bool can_edit_cell(bool read_only, unsigned int character) const
	{
		return true;
	}
	virtual bool can_handle_field(const tag_field* field, bool custom) const;

	bool m_active;
};

/* ---------- prototypes */

void get_function_cell_layout(long tag_index, c_function_editor_definition* editor_definition, c_function_definition* function, const CRect& cell_rect, unsigned long flags, s_function_cell_layout* layout);

#endif // __FUNCTION_GRID_FIELD_EDITOR_H__
