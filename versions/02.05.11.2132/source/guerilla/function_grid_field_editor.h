#ifndef __FUNCTION_GRID_FIELD_EDITOR_H__
#define __FUNCTION_GRID_FIELD_EDITOR_H__
#pragma once

/* ---------- headers */

#include "guerilla/edit_grid_field_editor.h"

/* ---------- types */

class c_function_grid_field_editor : public edit_grid_field_editor
{
private:
	virtual void start_editing(CGridCtrl* grid, const RECT& rect, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, UINT character);
	virtual bool active() const;
	virtual void end_editing(bool cancel);
	virtual bool can_handle_field(const tag_field* field, bool custom) const;
};

#endif // __FUNCTION_GRID_FIELD_EDITOR_H__
