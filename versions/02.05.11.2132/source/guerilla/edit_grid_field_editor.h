#ifndef __EDIT_GRID_FIELD_EDITOR_H__
#define __EDIT_GRID_FIELD_EDITOR_H__
#pragma once

/* ---------- types */

struct tag_field;
class CGridCtrl;
class field_information;
class edit_grid_ui_state;
class edit_grid_visual_state;

class edit_grid_field_editor
{
public:
	virtual ~edit_grid_field_editor()
	{
	}

	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character) = 0;
	virtual bool active() const = 0;
	virtual void end_editing(bool cancel) = 0;
	virtual bool can_edit_cell(bool read_only, unsigned int character) const;
	virtual bool can_handle_field(const tag_field* field, bool custom) const;
};

/* ---------- prototypes */

edit_grid_field_editor* get_grid_field_editor(const tag_field* field, bool custom);

#endif // __EDIT_GRID_FIELD_EDITOR_H__
