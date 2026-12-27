/* ---------- headers */

#include "stdafx.h"
#include "guerilla/edit_grid_canvas.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/tag_information.h"
#include "cseries/cseries.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\edit_grid_canvas.cpp"

enum
{
	/* the button of the header cell that is under the mouse is held down */
	HEADER_BUTTON_PRESSED_BIT = 31,

	MAXIMUM_FIELD_NAME_LENGTH = 256
};

/* ---------- code */

long physical_row_to_logical_row(const CGridCtrl* grid, long physical_row)
{
	match_assert(THIS_FILE, 11, physical_row>=grid->GetFixedRowCount());

	return physical_row - grid->GetFixedRowCount();
}

long physical_column_to_logical_column(const CGridCtrl* grid, long physical_column)
{
	match_assert(THIS_FILE, 17, physical_column>=grid->GetFixedColumnCount());

	return physical_column - grid->GetFixedColumnCount();
}

edit_grid_header_canvas::edit_grid_header_canvas(CGridCtrl* grid, CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button, int minimum_width) :
	m_grid(grid),
	m_header(image_list, first_button, last_button, minimum_width)
{
}

CSize edit_grid_header_canvas::GetColumnHeaderSize() const
{
	return m_header.get_header_size();
}

DWORD edit_grid_header_canvas::OnColumnHeaderButtonDown(int row, int column, CPoint point, DWORD valid_buttons)
{
	DWORD active_buttons = 0;
	int button = m_header.button_from_point(point.x, point.y);

	if (button != NONE && TEST_FLAG(valid_buttons, button))
	{
		SET_FLAG(active_buttons, button, TRUE);
		SET_FLAG(active_buttons, HEADER_BUTTON_PRESSED_BIT, TRUE);
	}

	return active_buttons;
}

DWORD edit_grid_header_canvas::OnColumnHeaderButtonUp(int row, int column, CPoint point, DWORD valid_buttons)
{
	DWORD active_buttons = 0;
	int button = m_header.button_from_point(point.x, point.y);

	if (button != NONE && TEST_FLAG(valid_buttons, button))
	{
		SET_FLAG(active_buttons, button, TRUE);
		m_grid->PostMessage(m_header.command_from_button(button), column);
	}

	return active_buttons;
}

DWORD edit_grid_header_canvas::OnColumnHeaderMouseOver(int row, int column, CPoint point, DWORD valid_buttons, DWORD active_buttons)
{
	DWORD new_active_buttons = 0;
	int button = m_header.button_from_point(point.x, point.y);

	if (button != NONE && TEST_FLAG(valid_buttons, button))
	{
		SET_FLAG(new_active_buttons, button, TRUE);
	}

	SET_FLAG(new_active_buttons, HEADER_BUTTON_PRESSED_BIT, TEST_FLAG(active_buttons, HEADER_BUTTON_PRESSED_BIT));

	return new_active_buttons;
}

BOOL edit_grid_header_canvas::DrawColumnHeader(CDC* dc, int row, int column, CRect& rectangle, DWORD active_buttons, DWORD valid_buttons, BOOL erase_background) const
{
	bool pressed = TEST_FLAG(active_buttons, HEADER_BUTTON_PRESSED_BIT);

	SET_FLAG(active_buttons, HEADER_BUTTON_PRESSED_BIT, FALSE);

	int selected_button = NONE;

	if (DWORD buttons = valid_buttons & active_buttons)
	{
		while (buttons)
		{
			selected_button++;
			buttons >>= 1;
		}
	}

	m_header.render_buttons(dc, rectangle, valid_buttons, selected_button, pressed);

	return FALSE;
}

void edit_grid_header_canvas::InvalidateCell(long row, long column)
{
	m_grid->InvalidateCellRect(row, column);
}

edit_grid_cell_canvas::edit_grid_cell_canvas(CGridCtrl* grid, edit_grid_ui_state* ui_state, edit_grid_edit_state* edit_state, const CFont* font, const CFont* bold_font) :
	m_grid(grid),
	m_ui_state(ui_state),
	m_cell_renderer(m_ui_state, edit_state, font, bold_font)
{
}

void edit_grid_cell_canvas::GetTextRect(int row, int column, CRect& rectangle)
{
	long logical_row = physical_row_to_logical_row(m_grid, row);
	long logical_column = column - m_grid->GetFixedColumnCount();

	if (logical_column < 0)
	{
		CGridCellBase* default_cell = m_grid->GetDefaultCell(FALSE, FALSE);

		m_cell_renderer.get_cell_render_rect(logical_row, logical_column, rectangle);

		field_information* field_info = m_ui_state->get_field_info(logical_row);
		CString text;

		if (field_info)
		{
			field_info->get_visible_name(text.GetBuffer(MAXIMUM_FIELD_NAME_LENGTH), MAXIMUM_FIELD_NAME_LENGTH - 1);
			text.ReleaseBuffer();

			CSize size = default_cell->GetTextExtent(0, 0, text);

			rectangle.right += size.cx - rectangle.Width();
			rectangle.bottom += size.cy;
		}
	}
	else
	{
		m_cell_renderer.get_cell_render_rect(logical_row, logical_column, rectangle);
	}
}

BOOL edit_grid_cell_canvas::DrawTagFieldCell(CDC* dc, int row, int column, CRect& rectangle, DWORD state, BOOL erase_background) const
{
	return m_cell_renderer.render_tag_cell_data(dc, physical_row_to_logical_row(m_grid, row), physical_column_to_logical_column(m_grid, column), rectangle, state, erase_background);
}

BOOL edit_grid_cell_canvas::DrawFixedRow(CDC* dc, int row, int column, CRect& rectangle, DWORD state, BOOL erase_background) const
{
	return m_cell_renderer.render_fixed_row(dc, physical_row_to_logical_row(m_grid, row), NONE, rectangle, state, erase_background);
}

void edit_grid_cell_canvas::InvalidateCell(long row, long column)
{
	m_grid->InvalidateCellRect(row, column);
}
