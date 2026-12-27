#ifndef __COLOR_GRID_FIELD_EDITOR_H__
#define __COLOR_GRID_FIELD_EDITOR_H__
#pragma once

/* ---------- headers */

#include "guerilla/edit_grid_field_editor.h"

/* ---------- types */

class color_grid_field_editor : public edit_grid_field_editor
{
private:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character);
	virtual bool active() const;
	virtual void end_editing(bool cancel);
};

#endif // __COLOR_GRID_FIELD_EDITOR_H__
