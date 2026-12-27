#ifndef __EDIT_GRID_FIELD_RENDERER_H__
#define __EDIT_GRID_FIELD_RENDERER_H__
#pragma once

/* ---------- constants */

/* field_information::get_field_render_flags; the names are not known */
enum
{
	_field_render_read_only_bit = 0,
	_field_render_default_bit,
	_field_render_highlight_bit,
	_field_render_unused_bit,
	_field_render_color_name_bit,
	k_field_render_flag_count
};

/* ---------- types */

class edit_grid_ui_state;
class field_information;

/* ---------- prototypes */

bool should_edit_cell_as_custom(long row, long column, field_information* field, void* data, CRect const& cell_rect, CPoint point);
void render_cell_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state);

#endif // __EDIT_GRID_FIELD_RENDERER_H__
