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
	_field_render_variable_height_bit,
	k_field_render_flag_count
};

/* ---------- types */

class edit_grid_ui_state;
class field_information;
union real_rgb_color;

/* ---------- prototypes */

long get_cell_click_character(edit_grid_ui_state* ui_state, long row, long column, field_information* field, void* data, CRect const& cell_rect, CPoint point, long button);
CString get_cell_tip_text(edit_grid_ui_state* ui_state, long row, long column, field_information* field, CRect const& cell_rect, CPoint point);
void render_rgb_color(CDC* dc, CRect const& cell_rect, real_rgb_color const* color);
void render_cell_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state);

#endif // __EDIT_GRID_FIELD_RENDERER_H__
