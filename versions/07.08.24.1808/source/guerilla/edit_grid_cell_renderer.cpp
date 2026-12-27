/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/edit_grid_cell_renderer.h"
#include "guerilla/edit_grid_edit_state.h"
#include "guerilla/GridCtrl.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "guerilla/edit_grid_field_renderer.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/tag_function_information_handler.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\edit_grid_cell_renderer.cpp";

/* ---------- constants */

enum
{
	INDENT_WIDTH = 8,
	STATUS_BOX_WIDTH = 8,
	NUMBER_OF_INDENT_COLORS = 14
};

/* ---------- globals */

const real_rgb_color* indent_colors[NUMBER_OF_INDENT_COLORS] =
{
	global_real_rgb_red,
	global_real_rgb_green,
	global_real_rgb_blue,
	global_real_rgb_yellow,
	global_real_rgb_cyan,
	global_real_rgb_magenta,
	global_real_rgb_pink,
	global_real_rgb_lightblue,
	global_real_rgb_orange,
	global_real_rgb_purple,
	global_real_rgb_aqua,
	global_real_rgb_darkgreen,
	global_real_rgb_salmon,
	global_real_rgb_violet
};

/* the brushes for the bars that show how deep a field lies in blocks */
class c_indent_brushes
{
public:
	c_indent_brushes()
	{
		for (unsigned long i = 0; i < NUMBER_OF_INDENT_COLORS; i++)
		{
			m_brushes[i].CreateSolidBrush(real_rgb_color_to_pixel32(indent_colors[i]));
		}
	}

	CBrush* get_brush(long index)
	{
		return &m_brushes[index];
	}

private:
	CBrush m_brushes[NUMBER_OF_INDENT_COLORS];
};

static c_indent_brushes indent_brushes;

/* ---------- code */

class edit_grid_cell_renderer::impl
{
public:
	impl(edit_grid_ui_state* ui_state, edit_grid_edit_state* edit_state, const CFont* font, const CFont* bold_font) :
		m_ui_state(ui_state),
		m_edit_state(edit_state),
		m_font(font),
		m_bold_font(bold_font)
	{
	}

	bool render_tag_cell_data(CDC* dc, int row, int column, CRect& rect, DWORD state, BOOL erase_background) const
	{
		cell_render_data render_data;

		initialize_render_data(&render_data, dc, row, column, &rect, state, erase_background);

		if (m_ui_state->get_field_info(render_data.row))
		{
			long indent = draw_field_indent(&render_data);

			draw_status_box(&render_data);
			draw_data_and_background(&render_data, indent);
		}

		return true;
	}

	bool render_fixed_row(CDC* dc, int row, int column, CRect& rect, DWORD state, BOOL erase_background) const
	{
		cell_render_data render_data;

		initialize_render_data(&render_data, dc, row, column, &rect, state, erase_background);

		if (m_ui_state->get_field_info(render_data.row))
		{
			draw_field_indent(&render_data);
			draw_data_and_background(&render_data, 0);
		}

		return true;
	}

	void get_cell_render_rect(int row, int column, CRect& rect)
	{
		cell_render_data render_data;

		initialize_render_data(&render_data, NULL, row, column, &rect, 0, FALSE);
		draw_field_indent(&render_data);
		draw_status_box(&render_data);
	}

private:
	struct cell_render_data
	{
		CDC* dc;
		long row;
		long column;
		CRect* rect;
		DWORD state;
		BOOL erase_background;
	};

	void initialize_render_data(cell_render_data* data, CDC* dc, long row, long column, CRect* rect, DWORD state, BOOL erase_background) const
	{
		data->dc = dc;
		data->row = row;
		data->column = column;
		data->rect = rect;
		data->state = state;
		data->erase_background = erase_background;
	}

	void draw_indent(cell_render_data* data, long extra_indent, bool is_block) const
	{
		field_information* field_info = m_ui_state->get_field_info(data->row);

		if (data->dc && data->column < 0)
		{
			long indent = field_info->get_indent() + extra_indent;

			while (indent--)
			{
				CBrush* brush = indent_brushes.get_brush(indent);
				long offset = indent * INDENT_WIDTH;
				CRect rc(data->rect);

				rc.left += offset;
				rc.right = rc.left + INDENT_WIDTH;
				rc.bottom++;
				data->dc->FillRect(rc, brush);
			}

			data->rect->left += (field_info->get_indent() + extra_indent) * INDENT_WIDTH;
		}
	}

	long draw_field_indent(cell_render_data* data) const
	{
		long extra_indent = 0;
		field_information* field_info = m_ui_state->get_field_info(data->row);
		bool is_block;

		if (field_info && field_info->field->type == _field_block)
		{
			is_block = true;
		}
		else
		{
			is_block = false;
		}

		draw_indent(data, extra_indent, is_block);

		return extra_indent;
	}

	void draw_status_box(cell_render_data* data) const
	{
		field_information* field_info = m_ui_state->get_field_info(data->row);

		if (field_info->field->type != _field_explanation)
		{
			CRect rc(data->rect);

			data->rect->left += STATUS_BOX_WIDTH + 1;

			if (data->dc)
			{
				CBrush brush;

				brush.Attach(GetSysColorBrush(COLOR_WINDOWTEXT));
				rc.right = rc.left + STATUS_BOX_WIDTH;
				rc.InflateRect(0, 0, 0, 1);
				data->dc->FrameRect(rc, &brush);
				brush.Detach();
			}
		}
	}

	void draw_data_and_background(cell_render_data* data, long indent) const
	{
		COLORREF text_color;
		COLORREF bk_color;
		field_information* field_info = m_ui_state->get_field_info(data->row);
		void* cell_data = data->column >= 0 ? m_ui_state->get_cell_data(data->row, data->column, _field_address_type_1) : NULL;
		c_field_information_handler* handler = c_field_information_handler::find_handler(field_info->field);

		if (!cell_data && data->column >= 0)
		{
			if (data->state & (GVIS_SELECTED | GVIS_DROPHILITED))
			{
				text_color = GetSysColor(COLOR_HIGHLIGHTTEXT);
			}
			else
			{
				text_color = GetSysColor(COLOR_WINDOWTEXT);
			}

			bk_color = GetSysColor(COLOR_INACTIVEBORDER);
		}
		else if (data->state & (GVIS_SELECTED | GVIS_DROPHILITED))
		{
			text_color = GetSysColor(COLOR_HIGHLIGHTTEXT);
			bk_color = GetSysColor(COLOR_HIGHLIGHT);
		}
		else
		{
			if (handler && handler->get_background_color(field_info->field, &bk_color, data->row, data->column, cell_data, m_ui_state))
			{
			}
			else
				switch (field_info->field->type)
				{
				case _field_block:
				{
					real_rgb_color color = *indent_colors[indent];

					rgb_colors_interpolate(&color, 0, &color, global_real_rgb_white, 0.5f);
					bk_color = real_rgb_color_to_pixel32(&color);
					break;
				}
				case _field_tag_reference:
				{
					real_rgb_color color = *indent_colors[1];

					rgb_colors_interpolate(&color, 0, &color, global_real_rgb_white, 0.75f);
					bk_color = real_rgb_color_to_pixel32(&color);
					bk_color = RGB(220, 180, 180);
					break;
				}
				case _field_explanation:
					bk_color = GetSysColor(COLOR_INFOBK);
					break;
				default:
					bk_color = GetSysColor(COLOR_WINDOW);
					break;
				}

			text_color = data->column >= 0 && m_ui_state->is_cell_read_only(data->row, data->column) ? RGB(96, 96, 96) : GetSysColor(COLOR_WINDOWTEXT);
		}

		data->dc->SetBkMode(TRANSPARENT);
		data->dc->SetTextColor(text_color);
		data->dc->SetBkColor(bk_color);

		{
			CBrush brush(bk_color);
			static CPen grid_color(PS_SOLID, 1, RGB(224, 224, 224));

			data->dc->SelectObject(&grid_color);
			data->rect->InflateRect(1, 0, 1, 1);
			data->dc->Rectangle(data->rect);
			data->rect->DeflateRect(1, 1, 1, 1);
			data->dc->FillRect(data->rect, &brush);
		}

		if (cell_data || data->column < 0 || m_edit_state->can_edit_cell(data->row, data->column, m_ui_state->is_cell_read_only(data->row, data->column), false))
		{
			bool is_block = field_info->field->type == _field_block;
			UINT format = DT_PATH_ELLIPSIS;

			data->rect->OffsetRect(2, 1);
			data->rect->DeflateRect(0, 0, 2, 1);

			if (field_info->field->type == _field_explanation)
			{
				if (data->column < 0)
				{
					{
						CString title_string(field_info->field->name);

						title_string.MakeUpper();
						data->dc->SelectObject(const_cast<CFont*>(m_bold_font));
						data->dc->DrawText(title_string, -1, data->rect, format);
					}

					data->dc->SelectObject(const_cast<CFont*>(m_font));

					if (field_info->field->definition)
					{
						CRect text_rect(data->rect);

						data->dc->DrawText(c_string_resource((long)field_info->field->definition).c_str(), -1, text_rect, format | DT_CALCRECT | DT_END_ELLIPSIS);
						text_rect.top += data->rect->bottom - text_rect.bottom;
						text_rect.bottom = data->rect->bottom;
						data->dc->DrawText(c_string_resource((long)field_info->field->definition).c_str(), -1, text_rect, format | DT_END_ELLIPSIS);
					}
				}
			}
			else
			{
				data->dc->SelectObject(const_cast<CFont*>(is_block ? m_bold_font : m_font));

				CString str;

				if (data->column < 0)
				{
					format |= DT_RIGHT;
					field_info->get_visible_name(str.GetBuffer(256), 255);
					str.ReleaseBuffer();
					data->dc->DrawText(str, -1, data->rect, format);
				}
				else
				{
					render_cell_data(data->dc, data->rect, data->row, data->column, field_info, cell_data, m_ui_state);
				}
			}

			data->rect->InflateRect(0, 0, 2, 1);
			data->rect->OffsetRect(-2, -1);
		}

		if (data->state & GVIS_FOCUSED)
		{
			CBrush brush(text_color);

			data->dc->FrameRect(data->rect, &brush);
		}
	}

	edit_grid_ui_state* m_ui_state;
	edit_grid_edit_state* m_edit_state;
	const CFont* m_font;
	const CFont* m_bold_font;
};

edit_grid_cell_renderer::edit_grid_cell_renderer(edit_grid_ui_state* ui_state, edit_grid_edit_state* edit_state, const CFont* font, const CFont* bold_font) :
	m_impl(match_debug_new(369) impl(ui_state, edit_state, font, bold_font))
{
}

edit_grid_cell_renderer::~edit_grid_cell_renderer()
{
}

void edit_grid_cell_renderer::get_cell_render_rect(int row, int column, CRect& rect)
{
	m_impl->get_cell_render_rect(row, column, rect);
}

bool edit_grid_cell_renderer::render_tag_cell_data(CDC* dc, int row, int column, CRect& rect, DWORD state, BOOL erase_background) const
{
	return m_impl->render_tag_cell_data(dc, row, column, rect, state, erase_background);
}

bool edit_grid_cell_renderer::render_fixed_row(CDC* dc, int row, int column, CRect& rect, DWORD state, BOOL erase_background) const
{
	return m_impl->render_fixed_row(dc, row, column, rect, state, erase_background);
}
