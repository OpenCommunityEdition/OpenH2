/* ---------- headers */

#include "stdafx.h"
#include "guerilla/GridCtrl.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "guerilla/edit_grid_canvas.h"
#include "guerilla/edit_grid_edit_state.h"
#include "guerilla/edit_grid_field_cell.h"
#include "guerilla/edit_grid_field_renderer.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/idle_handler.h"
#include "guerilla/resource.h"
#include "guerilla/self_iterator.h"
#include "guerilla/structured_resource.h"
#include "guerilla/tag_block_path.h"
#include "guerilla/tag_edit_grid.h"
#include "guerilla/tag_field_grid_cell.h"
#include "guerilla/tag_field_grid_row.h"
#include "guerilla/tag_header_grid_cell.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_select_dialog.h"
#include "guerilla/tag_template_information.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_group_template_list.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "tool/tags_interface.h"
#include "toolbox/misc_helpers.h"

#include <algorithm>
#include <boost/bind.hpp>
#include <boost/scoped_ptr.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/utility.hpp>
#include <deque>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_edit_grid_impl.cpp";

#define SOURCE_FILE ".\\tag_edit_grid_impl.cpp"

// MFC's TRACE0 with the line of the original
#define match_trace0(line, text) ATL::CTraceFileAndLineInfo(SOURCE_FILE, line)(_T("%s"), _T(text))

enum
{
	_edit_cell_as_custom_bit = 31,
	k_minimum_column_width = 100,
	k_tag_header_minimum_width = 100,
	k_navigation_header_minimum_width = 80
};

/* the mouse button which clicked a cell */
enum
{
	_cell_click_left_button = 1,
	_cell_click_right_button
};

/* the messages which the buttons of a column's header send to the grid; the parameter is the column */
enum
{
	WM_BLOCK_ADD = WM_USER,
	WM_BLOCK_INSERT_BEFORE,
	WM_BLOCK_DUPLICATE,
	WM_BLOCK_DELETE,
	WM_CLOSE_TAG,
	WM_NAVIGATE_UP = WM_CLOSE_TAG
};

/* ---------- prototypes */

long tag_block_duplicate_element(tag_block* block, long index);

CString get_cell_tip_text(edit_grid_ui_state* ui_state, long row, long column, field_information* field, CRect const& cell_rect, CPoint point);

/* ---------- globals */

static const button_initializer tag_buttons[] =
{
	{ 0, WM_CLOSE_TAG }
};

static const button_initializer block_buttons[] =
{
	{ 0, WM_BLOCK_DELETE },
	{ 1, WM_BLOCK_DUPLICATE },
	{ 2, WM_BLOCK_INSERT_BEFORE }
};

static const button_initializer nav_buttons[] =
{
	{ 0, WM_NAVIGATE_UP },
	{ 1, WM_BLOCK_ADD }
};

const char* tag_button_names[] =
{
	"Close"
};

const char* block_button_names[] =
{
	"Delete",
	"Duplicate",
	"Insert Before"
};

const char* nav_button_names[] =
{
	"Up",
	"Add Item"
};

/* ---------- types */

class edit_grid_impl_base :
	public CGridCtrl,
	public edit_grid,
	public edit_grid_visual_state,
	public edit_grid_cell_listener,
	public idle_handler,
	public boost::noncopyable
{
public:
	edit_grid_impl_base(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, edit_grid_ui_state* ui_state, CImageList& button_images, const button_initializer* buttons_begin, const button_initializer* buttons_end, const char** button_names) :
		frame(frame),
		header_canvas(this, button_images, buttons_begin, buttons_end, k_tag_header_minimum_width),
		edit_state(this, ui_state, this)
	{
		BOOL created = Create(rect, parent, id, style);

		match_assert(SOURCE_FILE, 95, created);

		ShowScrollBar(SB_VERT);
		SetGridLines(GVL_NONE);
		SetRowResize(FALSE);
		ModifyStyleEx(WS_EX_CLIENTEDGE, 0);

		initialize_grid_info(ui_state, button_images, buttons_begin, buttons_end, button_names);

		guerilla.add_idle_handler(this);

		tool_tip.Create(this);
		tool_tip.AddTool(this, c_string_resource(583).c_str());
		tool_tip.SetDelayTime(TTDT_INITIAL, 0);

		EnableDragAndDrop(TRUE);
	}

	virtual ~edit_grid_impl_base()
	{
		guerilla.remove_idle_handler(this);

		if (::IsWindow(GetSafeHwnd()))
		{
			m_DropTarget.Revoke();
			::DestroyWindow(UnsubclassWindow());
		}
	}

	virtual void set_template_block_offset(__int64 block_offset)
	{
	}

	virtual long get_height() const
	{
		return const_cast<edit_grid_impl_base*>(this)->GetVirtualHeight();
	}

	virtual void initialize_grid_info(edit_grid_ui_state* ui_state, CImageList& button_images, const button_initializer* buttons_begin, const button_initializer* buttons_end, const char** button_names)
	{
		match_assert(SOURCE_FILE, 229, ui_state != NULL);

		normal_font = m_cellDefault.GetFontObject();
		match_assert(SOURCE_FILE, 235, normal_font != NULL);

		LOGFONT lf;
		normal_font->GetLogFont(&lf);
		lf.lfWeight = FW_BOLD;
		bold_font.CreateFontIndirect(&lf);

		m_cellDefault.SetFormat((m_cellDefault.GetFormat() & ~DT_SINGLELINE) | DT_WORDBREAK);

		cell_canvas.reset(match_debug_new(245) edit_grid_cell_canvas(this, ui_state, &edit_state, normal_font, &bold_font));

		SetVirtualMode(TRUE);
		SetAutoSizeStyle(GVS_BOTH);

		row_cell.reset(match_debug_new(253) tag_field_grid_row(this, this, cell_canvas.get()));
		header_cell.reset(match_debug_new(254) tag_header_grid_cell(&header_canvas, button_names, buttons_end - buttons_begin));
		field_cell.reset(match_debug_new(255) tag_field_grid_cell(this, cell_canvas.get(), header_canvas.GetColumnHeaderSize()));

		InsertColumn("");
		SetColumnWidth(0, 1);
		SetFixedColumnCount(1);
		SetFixedRowCount(1);
		initialize_field_rows(ui_state);
		AutoSizeColumn(0, GVS_BOTH);
	}

	void initialize_field_rows(edit_grid_ui_state* ui_state)
	{
		if (GetRowCount() > GetFixedRowCount())
		{
			m_nRows = GetFixedRowCount();
			SetRowCount(GetFixedRowCount());
			row_tip_texts.clear();
		}

		long field_info_index;
		field_information* field_info;

		for (field_info_index = 0, field_info = ui_state->get_field_info(field_info_index); field_info; field_info_index++, field_info = ui_state->get_field_info(field_info_index))
		{
			match_assert(SOURCE_FILE, 287, ui_state->get_field_info(field_info_index));

			int row = InsertRow("");
			int height = edit_grid_get_cell_height(*this, field_info, NULL, m_cellDefault);

			SetRowHeight(row, height);

			CString help_text;
			field_info->get_help(help_text.GetBuffer(256), 256);
			help_text.ReleaseBuffer();
			row_tip_texts.push_back(help_text);
		}
	}

	/* gives every row the height which its largest cell needs */
	void resize_rows()
	{
		if (GetRowCount())
		{
			long field_info_index = 0;
			field_information* field_info;
			CCellID focus_cell = GetFocusCell();

			for (field_info = get_ui_state()->get_field_info(field_info_index); field_info && field_info_index < GetRowCount(); field_info_index++, field_info = get_ui_state()->get_field_info(field_info_index))
			{
				match_assert(SOURCE_FILE, 314, get_ui_state()->get_field_info(field_info_index));

				unsigned long render_flags = field_info->get_field_render_flags(NULL, NULL);
				long row = logical_row_to_physical_row(field_info_index);
				int old_height = GetRowHeight(row);
				int height = edit_grid_get_cell_height(*this, field_info, NULL, m_cellDefault);

				if (TEST_FLAG(render_flags, _field_render_variable_height_bit))
				{
					for (int column = GetFixedColumnCount(); column < GetColumnCount(); column++)
					{
						long logical_column = physical_column_to_logical_column(column);
						const void* data = get_ui_state()->get_cell_data(field_info_index, logical_column, _field_address_type_1);

						height = MAX(height, edit_grid_get_cell_height(*this, field_info, data, m_cellDefault));
					}
				}

				if (old_height != height)
				{
					SetRowHeight(row, height);
				}
			}

			if (focus_cell.IsValid())
			{
				EnsureVisible(focus_cell);
			}
		}
	}

	/* edit_grid */

	virtual bool on_command_message(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info)
	{
		return OnCmdMsg(id, code, extra, handler_info) != FALSE;
	}

	virtual void copy_to_clipboard()
	{
		CString copied_text = edit_state.copy_text_from_selection();

		if (copied_text.GetLength())
		{
			copy_text_to_clipboard(copied_text);
		}
	}

	virtual void paste_from_clipboard()
	{
		edit_state.paste_text_to_selection(get_text_from_clipboard());
		frame->refresh();
		update_ui();
	}

	virtual void update_ui()
	{
		if (IsValid(GetSelectedCellRange()))
		{
			InvalidateCellRect(GetSelectedCellRange());
		}
	}

	virtual void set_size(int width, int height)
	{
		SetWindowPos(NULL, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
	}

	virtual void set_focus()
	{
		if (GetSelectedCount() == 0 || GetFocusCell() == CCellID(NONE, NONE))
		{
			CCellID initial_cell(GetFixedRowCount(), GetFixedColumnCount());

			SetSelectedRange(GetFixedRowCount(), GetFixedColumnCount(), GetFixedRowCount(), GetFixedColumnCount(), FALSE, FALSE);
			SetFocusCell(initial_cell);
		}

		SetFocus();
	}

	virtual void show_window(int show_command)
	{
		ShowWindow(show_command);
	}

	/* edit_grid_visual_state */

	virtual bool is_row_enabled(long row) const
	{
		return GetRowHeight(logical_row_to_physical_row(row)) != 0;
	}

	virtual bool is_cell_selected(long row, long column) const
	{
		return does_cell_exist(row, column) && GetItemState(logical_row_to_physical_row(row), logical_column_to_physical_column(column), GVIS_SELECTED);
	}

	virtual bool does_cell_exist(long row, long column) const
	{
		long physical_row = logical_row_to_physical_row(row);
		long physical_column = logical_column_to_physical_column(column);

		return GetCell(physical_row, physical_column) != NULL;
	}

	virtual edit_grid_cell get_focus_cell() const
	{
		CCellID id = GetFocusCell();
		edit_grid_cell cell;

		cell.row = physical_row_to_logical_row(id.row);
		cell.column = physical_column_to_logical_column(id.col);

		return cell;
	}

	virtual long get_row_count() const
	{
		return physical_row_to_logical_row(GetRowCount());
	}

	virtual long get_column_count() const
	{
		return physical_column_to_logical_column(GetColumnCount());
	}

	virtual long get_min_selected_row() const
	{
		return physical_row_to_logical_row(GetSelectedCellRange().GetMinRow());
	}

	virtual long get_max_selected_row() const
	{
		return physical_row_to_logical_row(GetSelectedCellRange().GetMaxRow());
	}

	virtual long get_min_selected_col() const
	{
		return physical_column_to_logical_column(GetSelectedCellRange().GetMinCol());
	}

	virtual long get_max_selected_col() const
	{
		return physical_column_to_logical_column(GetSelectedCellRange().GetMaxCol());
	}

	virtual long get_selected_count() const
	{
		return GetSelectedCount();
	}

	virtual long logical_row_to_physical_row(long logical_row) const
	{
		return logical_row + GetFixedRowCount();
	}

	virtual long logical_column_to_physical_column(long logical_column) const
	{
		return logical_column + GetFixedColumnCount();
	}

	virtual long physical_row_to_logical_row(long physical_row) const
	{
		match_assert(SOURCE_FILE, 806, physical_row==NONE || physical_row>=GetFixedRowCount());

		return physical_row != NONE ? physical_row - GetFixedRowCount() : NONE;
	}

	virtual long physical_column_to_logical_column(long physical_column) const
	{
		match_assert(SOURCE_FILE, 812, physical_column==NONE || physical_column>=GetFixedColumnCount());

		return physical_column != NONE ? physical_column - GetFixedColumnCount() : NONE;
	}

	/* edit_grid_cell_listener */

	virtual void OnCellLButtonDown(long row, long column, CPoint point)
	{
		button_down_cell.row = row;
		button_down_cell.column = column;
	}

	virtual void OnCellLButtonUp(long row, long column, CPoint point)
	{
		CRect cell_rect;

		GetCellRect(row, column, &cell_rect);

		CPoint true_point = cell_rect.TopLeft() + point;
		CCellID cell = GetCellFromPt(true_point);

		if (button_down_cell.row == cell.row && button_down_cell.column == cell.col)
		{
			on_cell_click(row, column, point, _cell_click_left_button);
		}
	}

	virtual void OnCellRButtonDown(long row, long column, CPoint point)
	{
	}

	virtual void OnCellRButtonUp(long row, long column, CPoint point)
	{
		on_cell_click(row, column, point, _cell_click_right_button);
	}

	/* idle_handler */

	virtual bool update_idle()
	{
		return true;
	}

	/* CGridCtrl */

	virtual BOOL PreTranslateMessage(MSG* message)
	{
		tool_tip.RelayEvent(message);

		return CGridCtrl::PreTranslateMessage(message);
	}

	virtual BOOL SetColumnWidth(int column, int width)
	{
		int minimum_width = MAX(header_canvas.GetColumnHeaderSize().cx, k_minimum_column_width);

		return CGridCtrl::SetColumnWidth(column, MAX(minimum_width, width));
	}

	virtual BOOL GetCellRect(int row, int column, LPRECT rect)
	{
		BOOL result = CGridCtrl::GetCellRect(row, column, rect);

		if (row >= GetFixedRowCount())
		{
			long logical_row = physical_row_to_logical_row(row);
			field_information* field_info = get_ui_state()->get_field_info(logical_row);

			if (field_info && field_info->field->type == _field_explanation)
			{
				if (column == 0)
				{
					CRect client_rect;

					GetClientRect(client_rect);
					rect->right = client_rect.right;
				}
				else
				{
					rect->left = rect->right = 0;
				}
			}
		}

		return result;
	}

	BOOL GetCellRect(const CCellID& cell, LPRECT rect)
	{
		return GetCellRect(cell.row, cell.col, rect);
	}

	virtual CString GetCellTipText(int row, int column)
	{
		CString tip_text;

		if (row >= GetFixedRowCount())
		{
			long logical_row = physical_row_to_logical_row(row);

			if (PIN(logical_row, 0, row_tip_texts.size() - 1) == logical_row && column == 0)
			{
				tip_text = row_tip_texts[logical_row];
			}
		}

		if (tip_text.IsEmpty())
		{
			tip_text = CGridCtrl::GetCellTipText(row, column);
		}

		return tip_text;
	}

	virtual BOOL GetCellTipTextRect(int row, int column, LPRECT rect)
	{
		if (column == 0)
		{
			return TRUE;
		}
		else
		{
			return CGridCtrl::GetCellTipTextRect(row, column, rect);
		}
	}

	virtual BOOL SetItemText(int row, int column, CString text)
	{
		if (row >= GetFixedRowCount() && column >= GetFixedColumnCount() && !text.IsEmpty())
		{
			OnEndEditCell(row, column, text, NONE);

			return TRUE;
		}
		else
		{
			return CGridCtrl::SetItemText(row, column, text);
		}
	}

	virtual void ClearCells(CCellRange selection)
	{
		tags_interface::suspend_notifications();
		CGridCtrl::ClearCells(selection);
		tags_interface::resume_notifications();
	}

	virtual BOOL PasteTextToGrid(CCellID cell, COleDataObject* data_object)
	{
		return FALSE;
	}

	virtual void OnBeginDrag()
	{
	}

	virtual void OnEditCopy()
	{
		copy_to_clipboard();
	}

	virtual void OnEditPaste()
	{
		paste_from_clipboard();
	}

	virtual void ValidateAndModifyCellContents(int row, int column, CString text)
	{
		if (text.GetLength() > 0)
		{
			SetItemText(row, column, text);
		}
		else
		{
			long logical_row = physical_row_to_logical_row(row);
			long logical_column = physical_column_to_logical_column(column);

			edit_state.reset_cell(logical_row, logical_column);
			frame->refresh();
			InvalidateCellRect(row, column);
		}
	}

	virtual BOOL IgnoreCellForSettingFocus(const CCellID& cell)
	{
		return cell.row == 1;
	}

	virtual void OnFixedRowClick(CCellID& cell)
	{
		if (cell.row != 1)
		{
			CGridCtrl::OnFixedRowClick(cell);
		}
	}

	virtual void OnEditCell(int row, int column, CPoint point, UINT character)
	{
		m_TitleTip.Hide();

		CCellID cell(row, column);

		if (!IsValid(cell))
		{
			return;
		}

		EnsureVisible(row, column);

		if (!IsCellVisible(row, column))
		{
			return;
		}

		CRect rect;

		if (!GetCellRect(cell, rect))
		{
			return;
		}

		CRect rc;

		GetTextRect(row, column, &rc);

		CRect row_header_rect;

		GetTextRect(row, 0, &row_header_rect);
		rc.top = row_header_rect.top;

		long logical_row = physical_row_to_logical_row(row);
		long logical_column = physical_column_to_logical_column(column);
		field_information* field_info = get_ui_state()->get_field_info(logical_row);

		if (TEST_FLAG(character, _edit_cell_as_custom_bit))
		{
			switch (field_info->field->type)
			{
			case _field_block:
				edit_state.begin_editing(logical_row, logical_column, rc, character, true);
				break;
			default:
				if (edit_state.can_edit_cell(logical_row, logical_column, character, (GetKeyState(VK_CONTROL) & 0x8000) != 0))
				{
					edit_state.begin_editing(logical_row, logical_column, rc, character, true);
				}
				break;
			}
		}
		else if (field_info->field->type != _field_block)
		{
			if (field_info->field->type == _field_block || edit_state.can_edit_cell(logical_row, logical_column, character, (GetKeyState(VK_CONTROL) & 0x8000) != 0))
			{
				edit_state.begin_editing(logical_row, logical_column, rc, character, (GetKeyState(VK_CONTROL) & 0x8000) != 0);
			}
		}
		else if (get_ui_state()->get_tag_index_from_column(logical_column) != NONE)
		{
			frame->open_block(create_block_path(logical_column, static_cast<block_information*>(field_info)), (GetKeyState(VK_CONTROL) & 0x8000) != 0);
		}
	}

	virtual void OnEndEditCell(int row, int column, CString text, long item_data)
	{
		long logical_row = physical_row_to_logical_row(row);
		long logical_column = physical_column_to_logical_column(column);

		edit_state.apply_editing(logical_row, logical_column, text, item_data);
		frame->refresh();
		Invalidate();
	}

	virtual void EndEditing()
	{
		edit_state.end_editing();
		SetFocus();
	}

	virtual CWnd* get_window()
	{
		return this;
	}

	CString get_tip_text(const CCellID& cell, CPoint point)
	{
		CRect cell_rect;

		GetCellRect(cell.row, cell.col, cell_rect);

		if (cell.row >= GetFixedRowCount() && cell.col >= GetFixedColumnCount())
		{
			long logical_row = physical_row_to_logical_row(cell.row);
			long logical_column = physical_column_to_logical_column(cell.col);

			return get_cell_tip_text(get_ui_state(), logical_row, logical_column, get_ui_state()->get_field_info(logical_row), cell_rect, point);
		}

		return CString();
	}

	void update_tip_text(CPoint point)
	{
		CPoint pt(GetMessagePos());
		ScreenToClient(&pt);

		CCellID cell = GetCellFromPt(pt);
		CGridCellBase* grid_cell = GetCell(cell.row, cell.col);
		tag_header_grid_cell* header = dynamic_cast<tag_header_grid_cell*>(grid_cell);
		CString value;

		if (header)
		{
			value = header->GetButtonTipText();
		}
		else
		{
			value = get_tip_text(cell, point);
		}

		if (!value.IsEmpty())
		{
			if (value != tip_text)
			{
				match_trace0(167, "Showing header tip\n");

				CToolInfo info;

				tool_tip.GetToolInfo(info, this);
				info.lpszText = value.GetBuffer(255);
				tool_tip.SetToolInfo(&info);
				value.ReleaseBuffer();

				tool_tip.Activate(value.GetLength() != 0);
				tool_tip.Update();

				tip_text = value;
				tip_cell = cell;
			}
		}
		else
		{
			tool_tip.Activate(FALSE);
			tip_text.Empty();
		}
	}

	afx_msg void update_menu_copy(CCmdUI* command_ui)
	{
		command_ui->Enable(TRUE);
	}

	afx_msg void update_menu_paste(CCmdUI* command_ui)
	{
		command_ui->Enable(TRUE);
	}

	afx_msg void OnMouseMove(UINT flags, CPoint point)
	{
		CGridCtrl::OnMouseMove(flags, point);
		update_tip_text(point);
	}

	afx_msg LRESULT OnXButtonDown(WPARAM wParam, LPARAM lParam)
	{
		return frame->on_x_button_down((WORD)((wParam >> 16) & 0xffff));
	}

protected:
	virtual CGridCellBase* GetCell(int row, int column) const
	{
		if (row < 0 || row >= m_nRows || column < 0 || column >= m_nCols)
		{
			return NULL;
		}

		DWORD state = get_virtual_cell_state(row, column);

		if (column == 0 && row >= GetFixedRowCount())
		{
			row_cell->SetState(state);

			return row_cell.get();
		}

		if (GetFixedRowCount() > 0 && row == 0 && column >= GetFixedColumnCount())
		{
			CGridCellBase* cell = GetDefaultCell(row < m_nFixedRows, column < m_nFixedCols);

			cell->SetText(get_column_header_text(physical_column_to_logical_column(column)));
		}

		if (row >= GetFixedRowCount() && column >= GetFixedColumnCount())
		{
			field_cell->SetState(state);

			return field_cell.get();
		}

		return GetDefaultCell(row < m_nFixedRows, column < m_nFixedCols);
	}

	virtual void on_cell_click(int row, int column, CPoint point, long button)
	{
		CRect cell_rect;

		GetCellRect(row, column, cell_rect);

		CPoint true_point = cell_rect.TopLeft() + point;
		long logical_row = physical_row_to_logical_row(row);
		long logical_column = physical_column_to_logical_column(column);
		long character = get_cell_click_character(get_ui_state(), logical_row, logical_column, get_ui_state()->get_field_info(logical_row), get_ui_state()->get_cell_data(logical_row, logical_column, _field_address_type_4), cell_rect, true_point, button);

		if (character != NONE)
		{
			button_down_cell.row = NONE;
			button_down_cell.column = NONE;

			OnEditCell(row, column, point, (character & ~FLAG(_edit_cell_as_custom_bit)) | FLAG(_edit_cell_as_custom_bit));
		}
	}

	virtual CString get_column_header_text(long column) const = 0;
	virtual DWORD get_header_valid_buttons(int column) const = 0;
	virtual edit_grid_ui_state* get_ui_state() = 0;
	virtual const edit_grid_ui_state* get_ui_state() const = 0;
	virtual boost::shared_ptr<tag_block_path> create_block_path(long column, block_information* block_info) = 0;

	void add_column(const wchar_t* heading, long column, bool reset_scroll, bool redraw)
	{
		int new_column = InsertColumn(heading, DT_CENTER | DT_VCENTER | DT_SINGLELINE, logical_column_to_physical_column(column), FALSE);

		match_assert(SOURCE_FILE, 1031, new_column!=NONE);

		GV_ITEM item;

		item.mask = GVIF_FORMAT;
		item.col = new_column;
		item.row = 0;
		GetItem(&item);
		item.mask = GVIF_FORMAT;
		item.nFormat = DT_RIGHT | DT_PATH_ELLIPSIS;
		SetItem(&item);

		AutoSizeColumn(logical_column_to_physical_column(column), GVS_DEFAULT, reset_scroll);

		if (redraw)
		{
			Invalidate();
		}

		get_frame()->refresh();
	}

	/* own name */
	tag_grid_frame_facade* get_frame()
	{
		return frame;
	}

	DWORD get_virtual_cell_state(int row, int column) const
	{
		DWORD state = 0;

		if (IsCellSelected(row, column))
		{
			state |= GVIS_SELECTED;
		}

		if (row < GetFixedRowCount())
		{
			state |= GVIS_FIXED | GVIS_FIXEDROW;
		}

		if (column < GetFixedColumnCount())
		{
			state |= GVIS_FIXED | GVIS_FIXEDCOL;
		}

		if (GetFocusCell() == CCellID(row, column))
		{
			state |= GVIS_FOCUSED;
		}

		return state;
	}

	afx_msg void OnSetFocus(CWnd* old_window)
	{
		Invalidate();
	}

	DECLARE_MESSAGE_MAP()

	CCellID tip_cell;
	CString tip_text;
	edit_grid_cell button_down_cell;
	boost::scoped_ptr<tag_field_grid_row> row_cell;
	boost::scoped_ptr<tag_header_grid_cell> header_cell;
	boost::scoped_ptr<tag_field_grid_cell> field_cell;
	std::deque<CString> row_tip_texts;
	tag_grid_frame_facade* frame;
	boost::scoped_ptr<edit_grid_cell_canvas> cell_canvas;
	edit_grid_header_canvas header_canvas;
	edit_grid_edit_state edit_state;
	CToolTipCtrl tool_tip;
	CFont* normal_font;
	CFont bold_font;
};

class tag_edit_grid_impl :
	public edit_grid_impl_base,
	public tag_edit_grid
{
public:
	tag_edit_grid_impl(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, tag_edit_grid_ui_state* ui_state, unsigned long group_tag) :
		edit_grid_impl_base(frame, rect, parent, id, style, extended_style, ui_state, guerilla.m_tag_image_list, tag_buttons, tag_buttons + NUMBEROF(tag_buttons), tag_button_names),
		group_tag(group_tag),
		tag_ui_state(ui_state)
	{
		wcscpy_s(root_directory, MAX_PATH, architect_personal_directory());
	}

	virtual ~tag_edit_grid_impl()
	{
		long tag_count = tag_ui_state->get_tag_count();

		for (long column = 0; column < tag_count; ++column)
		{
			long tag_index = tag_ui_state->get_tag_index_from_column(column);

			remove_notification(tag_index);
		}
	}

	virtual void set_template_block_offset(__int64 block_offset)
	{
		get_ui_state()->set_template_block_offset(block_offset);
	}

	/* tag_edit_grid */

	virtual void save_preferences(structured_resource_node& node) const
	{
		tag_ui_state->save_preferences(node[L"UI_STATE"]);

		node[L"HORZ_SCROLL_POSITION"] << GetScrollPos(SB_HORZ);
		node[L"VERT_SCROLL_POSITION"] << GetScrollPos(SB_VERT);
	}

	virtual void load_preferences(const structured_resource_node& node)
	{
		try
		{
			tag_ui_state->load_preferences(node[L"UI_STATE"]);

			long start_index = tag_ui_state->get_tag_count() && tag_ui_state->get_tag_index_from_column(0) == NONE;

			std::for_each(make_self_iterator<long>(start_index), make_self_iterator<long>(tag_ui_state->get_tag_count()), boost::bind(&tag_edit_grid_impl::sync_to_ui_state, this, _1));
		}
		catch (...)
		{
		}

		try
		{
			int scroll_pos;

			node[L"HORZ_SCROLL_POSITION"] >> scroll_pos;
			SetScrollPos(SB_HORZ, scroll_pos);
			node[L"VERT_SCROLL_POSITION"] >> scroll_pos;
			SetScrollPos(SB_VERT, scroll_pos);
		}
		catch (...)
		{
		}
	}

	virtual void open_tag(const wchar_t* name)
	{
		if (tag_ui_state->open_tag(name))
		{
			long column = tag_ui_state->get_tag_count() - 1;

			sync_to_ui_state(column);
			wcscpy_s(root_directory, MAX_PATH, name);
			architect_set_override_directory(c_string_converter(root_directory).get_wide());
			architect_set_root_directory(c_string_converter(root_directory).get_wide());
		}
	}

	virtual void try_save_modified_tags()
	{
		bool saved_as = false;

		if (get_valid_tag_count() == 1)
		{
			long tag_index = get_first_valid_tag_index();

			if (!tag_file_exists(tag_get_group_tag(tag_index), tag_get_name(tag_index)))
			{
				OnFileSaveAs();
				saved_as = true;
			}
		}

		if (!saved_as)
		{
			tag_select_dialog dlg;
			long modified_tag_count = 0;
			long tag_count = tag_ui_state->get_tag_count();

			for (long column = 0; column < tag_count; ++column)
			{
				long tag_index = tag_ui_state->get_tag_index_from_column(column);

				if (tags_interface::tag_get_modified(tag_index))
				{
					++modified_tag_count;
					dlg.m_tags.push_back(tag_index);
				}
			}

			if (modified_tag_count >= 1 && (modified_tag_count == 1 || dlg.DoModal() == IDOK))
			{
				long saved_tag_count = dlg.m_tags.size();
				long column_count = tag_ui_state->get_tag_count();
				long next_column = 0;
				long saved_tag;
				CString failed_to_save_tags;

				for (saved_tag = 0; saved_tag < saved_tag_count; ++saved_tag)
				{
					long saved_tag_index = dlg.m_tags[saved_tag];

					while (saved_tag_index != tag_ui_state->get_tag_index_from_column(next_column))
					{
						++next_column;
					}

					match_assert(SOURCE_FILE, 1291, saved_tag_index==tag_ui_state->get_tag_index_from_column(next_column));

					if (tags_interface::tag_get_modified(saved_tag_index) && !tag_ui_state->save_tag(next_column))
					{
						failed_to_save_tags += get_tag_name(saved_tag_index);
						failed_to_save_tags += "\n";
					}
				}

				if (failed_to_save_tags.GetLength())
				{
					MessageBox(c_string_resource(584).c_str() + failed_to_save_tags, c_string_resource(585).c_str(), MB_ICONWARNING);
				}
			}

			get_frame()->refresh();
		}
	}

	virtual bool try_to_close()
	{
		long column;
		long tag_count = tag_ui_state->get_tag_count();

		for (column = 0; column < tag_count; ++column)
		{
			if (!try_to_close_column(column))
			{
				return false;
			}
		}

		return true;
	}

	/* edit_grid */

	virtual CString get_title() const
	{
		const tag_group* group = tag_group_get(group_tag);

		return CString(group ? group->name : "<unknown>") + " tags";
	}

	virtual boost::shared_ptr<tag_block_path> get_parent_path() const
	{
		match_warn(SOURCE_FILE, 1373, false);

		return boost::shared_ptr<tag_block_path>();
	}

	virtual boost::shared_ptr<const tag_block_path> get_current_path() const
	{
		match_warn(SOURCE_FILE, 1379, false);

		return boost::shared_ptr<tag_block_path>();
	}

	/* idle_handler */

	virtual bool update_idle()
	{
		if (::IsWindow(*this))
		{
			int column;
			int column_count = GetColumnCount();

			for (column = 0; column < column_count; ++column)
			{
				InvalidateCellRect(0, column);
			}
		}

		return true;
	}

	virtual long get_valid_tag_count()
	{
		return tag_ui_state->get_tag_count();
	}

	virtual long get_first_valid_tag_index()
	{
		return tag_ui_state->get_tag_index_from_column(0);
	}

	virtual long get_valid_tag_index(long column)
	{
		return tag_ui_state->get_tag_index_from_column(column);
	}

protected:
	virtual CString GetCellTipText(int row, int column)
	{
		CString tip_text;

		if (row == 0 && column >= GetFixedColumnCount())
		{
			long logical_column = physical_column_to_logical_column(column);
			long tag_index = tag_ui_state->get_tag_index_from_column(logical_column);

			if (tag_index != NONE)
			{
				tip_text = tag_get_name(tag_index);
			}
		}

		if (tip_text.IsEmpty())
		{
			tip_text = edit_grid_impl_base::GetCellTipText(row, column);
		}

		return tip_text;
	}

	virtual BOOL GetCellTipTextRect(int row, int column, LPRECT rect)
	{
		if (row == 0)
		{
			return TRUE;
		}

		return edit_grid_impl_base::GetCellTipTextRect(row, column, rect);
	}

	virtual CString get_column_header_text(long column) const
	{
		long tag_index = tag_ui_state->get_tag_index_from_column(column);
		CString header("");

		switch (column)
		{
		case 0:
			header += "Template";
			break;
		case 1:
			if (tag_index != NONE && tag_get_root_block(tag_index))
			{
				CString desc(tag_get_root_block(tag_index)->definition->name);
				CString FirstLetter(desc[0]);

				header += FirstLetter.MakeUpper();
				desc.Delete(0, 1);
				header += desc;
				header += ": ";
			}
			break;
		}

		if (tag_index != NONE)
		{
			header += tag_name_strip_path(c_string_converter(get_tag_name(tag_index)).get_utf8());
		}
		if (tags_interface::tag_get_modified(tag_index))
		{
			header += "*";
		}

		return header;
	}

	virtual DWORD get_header_valid_buttons(int column) const
	{
		long logical_column = physical_column_to_logical_column(column);
		DWORD valid_buttons = 0;

		return valid_buttons;
	}

	virtual tag_edit_grid_ui_state* get_ui_state()
	{
		return tag_ui_state.get();
	}

	virtual const tag_edit_grid_ui_state* get_ui_state() const
	{
		return tag_ui_state.get();
	}

	virtual void handle_tag_notification(long tag_index, long notification)
	{
		Refresh();
	}

	void sync_to_ui_state(long column)
	{
		long tag_index = tag_ui_state->get_tag_index_from_column(column);

		add_column(get_tag_name(tag_index), column, true, true);
		add_notification(tag_index);
	}

	afx_msg void OnSetFocus(CWnd* old_window)
	{
		if (get_valid_tag_count() == 1)
		{
			long tag_index = get_first_valid_tag_index();

			if (tag_index != NONE)
			{
				path_set_relative_path(c_string_converter(path_from_name_and_group(tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index)))).get_wide());
			}
		}

		if (wcsstr(root_directory, L"tags"))
		{
			architect_set_override_directory(c_string_converter(root_directory).get_wide());
			architect_set_root_directory(c_string_converter(root_directory).get_wide());
		}

		edit_grid_impl_base::OnSetFocus(old_window);
	}

	afx_msg LRESULT OnCloseTag(WPARAM wParam, LPARAM lParam)
	{
		long column = physical_column_to_logical_column(wParam);

		if (try_to_close_column(column))
		{
			tag_ui_state->close_tag(column);
			DeleteColumn(wParam);
			Invalidate();
		}

		return 0;
	}

	DECLARE_MESSAGE_MAP()

	/* the folder with the tags folder of the open tag; the name is a guess */
	wchar_t root_directory[MAX_PATH];
	unsigned long group_tag;
	boost::scoped_ptr<tag_edit_grid_ui_state> tag_ui_state;

private:
	friend class c_tag_with_template_edit_grid_impl;

	virtual boost::shared_ptr<tag_block_path> create_block_path(long column, block_information* block_info)
	{
		return boost::shared_ptr<tag_block_path>(match_debug_new(1661) tag_block_path(tag_ui_state->get_tag_index_from_column(column), block_info));
	}

	static void update_on_ss_notification(void* context, long tag_index, long notification)
	{
		static_cast<tag_edit_grid_impl*>(context)->handle_tag_notification(tag_index, notification);
	}

	/* own names */
	void add_notification(long tag_index)
	{
		tags_interface::tag_add_notify_callback(tag_index, update_on_ss_notification, this);
	}

	void remove_notification(long tag_index)
	{
		tags_interface::tag_remove_notify_callback(tag_index, update_on_ss_notification, this);
	}

	static CString get_tag_name(long tag_index)
	{
		return tag_index != NONE ? tag_get_name(tag_index) : "";
	}

	bool try_to_close_column(long column)
	{
		bool closed = true;
		long tag_index = tag_ui_state->get_tag_index_from_column(column);

		if (column < tag_ui_state->get_tag_count() && tags_interface::tag_get_modified(tag_index))
		{
			CString msg(c_string_resource(586).c_str());

			msg += get_tag_name(tag_index);
			msg += "'?";

			int choice = MessageBox(msg, c_string_resource(587).c_str(), MB_YESNOCANCEL | MB_ICONWARNING);

			switch (choice)
			{
			case IDYES:
				{
					bool save = true;

					if (!tag_exists(tag_get_group_tag(tag_index), tag_get_name(tag_index)))
					{
						CString new_tag_name;
						CString new_tag_path;

						if (tag_get_new_name(tag_get_group_tag(tag_index), tag_get_name(tag_index), new_tag_name, new_tag_path))
						{
							if (tag_rename_open_tag(tag_index, c_string_converter(new_tag_name).get_wide()))
							{
							}
							else
							{
								guerilla_application::display_error(NULL);
								save = false;
							}
						}
					}

					if (save && !tags_interface::tag_save(tag_index))
					{
						closed = false;

						CString failed_to_save_tags('\'');

						failed_to_save_tags += get_tag_name(tag_index);
						failed_to_save_tags += '\'';
						failed_to_save_tags += c_string_resource(588).c_str();
						MessageBox(failed_to_save_tags, c_string_resource(585).c_str(), MB_ICONWARNING);
					}
				}
				break;

			case IDNO:
				closed = true;
				break;

			case IDCANCEL:
				closed = false;
				break;

			default:
				match_unreachable(SOURCE_FILE, 1646);
				break;
			}
		}

		if (closed)
		{
			remove_notification(tag_index);
		}

		return closed;
	}

	afx_msg void OnUpdateFileSaveAs(CCmdUI* command_ui)
	{
		BOOL enable = get_valid_tag_count() == 1;

		command_ui->Enable(enable);
	}

	afx_msg void OnFileSaveAs()
	{
		if (get_valid_tag_count() == 1)
		{
			long tag_index = get_first_valid_tag_index();
			CString new_tag_name;
			CString new_tag_path;

			if (tag_get_new_name(tag_get_group_tag(tag_index), tag_get_name(tag_index), new_tag_name, new_tag_path))
			{
				wcscpy_s(root_directory, MAX_PATH, c_string_converter(new_tag_path.GetBuffer(MAX_PATH)).get_wide());
				new_tag_path.ReleaseBuffer();
				architect_set_override_directory(c_string_converter(root_directory).get_wide());
				architect_set_root_directory(c_string_converter(root_directory).get_wide());

				if (tags_interface::tag_save(tag_index, c_string_converter(new_tag_name).get_wide()))
				{
					CString new_document_name = path_from_name_and_group(tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index)));

					get_frame()->set_document_name(new_document_name);
				}
				else
				{
					guerilla_application::display_error(NULL);
				}
			}
		}

		get_frame()->refresh();
	}

	afx_msg void OnEditHoldTag()
	{
		if (get_valid_tag_count() == 1)
		{
			long tag_index = get_first_valid_tag_index();

			tags_interface::tag_hold(tag_index);
		}
	}

	afx_msg void OnEditFetchTag()
	{
		if (get_valid_tag_count() == 1)
		{
			long tag_index = get_first_valid_tag_index();

			if (tags_interface::tag_fetch(tag_index))
			{
				Invalidate(FALSE);
			}
		}
	}

	afx_msg void OnEditPlaceTag()
	{
	}
};

class block_edit_grid_impl : public edit_grid_impl_base
{
public:
	block_edit_grid_impl(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, edit_grid_ui_state* ui_state, const boost::shared_ptr<tag_block_path>& path) :
		edit_grid_impl_base(frame, rect, parent, id, style, extended_style, ui_state, guerilla.m_unknown_image_list, block_buttons, block_buttons + NUMBEROF(block_buttons), block_button_names),
		ui_state(ui_state),
		path(path),
		navigation_canvas(this, guerilla.m_source_control_image_list, nav_buttons, nav_buttons + NUMBEROF(nav_buttons), k_navigation_header_minimum_width),
		navigation_cell(&navigation_canvas, nav_button_names, NUMBEROF(nav_button_names)),
		updating(false)
	{
		tag_block* block = this->path->get_block();

		std::for_each(make_self_iterator<long>(0), make_self_iterator<long>(block->count), boost::bind(&block_edit_grid_impl::add_column, this, (const wchar_t*)NULL, _1, false, false));

		AutoSizeColumns();
		Invalidate();
		ResetScrollBars();
		tags_interface::tag_add_notify_callback(this->path->get_tag_index(), update_on_tag_notification, this);
	}

	virtual ~block_edit_grid_impl()
	{
		tags_interface::tag_remove_notify_callback(path->get_tag_index(), update_on_tag_notification, this);
	}

	/* edit_grid */

	virtual CString get_title() const
	{
		CString str;

		for (block_information* block_info = path->get_block_info(); block_info; block_info = block_info->get_parent_field())
		{
			CString block_name;

			block_info->get_visible_name(block_name.GetBuffer(256), 255);
			block_name.ReleaseBuffer();
			str = block_name + "\\" + str;
		}

		str = CString(tags_interface::tag_get_modified(path->get_tag_index()) ? "*" : "") + tag_name_strip_path(tag_get_name(path->get_tag_index())) + CString("\\") + str;

		return str;
	}

	virtual boost::shared_ptr<tag_block_path> get_parent_path() const
	{
		return boost::shared_ptr<tag_block_path>(path->has_parent_block() ? match_debug_new(2353) tag_block_path(*path, _dummy_block_path_param) : NULL);
	}

	virtual boost::shared_ptr<const tag_block_path> get_current_path() const
	{
		return path;
	}

	/* CGridCtrl */

	virtual BOOL SetColumnWidth(int column, int width)
	{
		int minimum_width = MAX(header_canvas.GetColumnHeaderSize().cx, k_minimum_column_width);

		return CGridCtrl::SetColumnWidth(column, MAX(minimum_width, width));
	}

	virtual CGridCellBase* GetCell(int row, int column) const
	{
		if (row == 1 && column == 0)
		{
			navigation_cell.set_valid_buttons(get_header_valid_buttons(0));

			return &navigation_cell;
		}

		return edit_grid_impl_base::GetCell(row, column);
	}

	afx_msg void OnKeyDown(UINT character, UINT repeat_count, UINT flags)
	{
		if (character == VK_BACK)
		{
			frame->on_x_button_down(0);
		}
		else
		{
			CGridCtrl::OnKeyDown(character, repeat_count, flags);
		}
	}

	afx_msg LRESULT OnBlockAdd(WPARAM wParam, LPARAM lParam)
	{
		c_reentrancy_guard update_lock(&updating);
		long element_index = tag_block_add_element(path->get_block());

		if (element_index != NONE)
		{
			tags_interface::tag_set_modified(path->get_tag_index(), true);
			add_column(NULL, element_index, true, true);
			CCellRange range = GetVisibleNonFixedCellRange();

			EnsureVisible(range.GetMinRow(), logical_column_to_physical_column(element_index));
		}

		return 0;
	}

	afx_msg LRESULT OnBlockInsertBefore(WPARAM wParam, LPARAM lParam)
	{
		c_reentrancy_guard update_lock(&updating);
		long element_index = tag_block_insert_element_and_adjust_indexes(path->get_tag_index(), path->get_block(), physical_column_to_logical_column(wParam));

		if (element_index != NONE)
		{
			tags_interface::tag_set_modified(path->get_tag_index(), true);
			add_column(NULL, element_index, true, true);
			CCellRange range = GetVisibleNonFixedCellRange();

			EnsureVisible(range.GetMinRow(), logical_column_to_physical_column(element_index));
		}

		return 0;
	}

	afx_msg LRESULT OnBlockDuplicate(WPARAM wParam, LPARAM lParam)
	{
		c_reentrancy_guard update_lock(&updating);
		long element_index = tag_block_duplicate_element(path->get_block(), physical_column_to_logical_column(wParam));

		if (element_index != NONE)
		{
			tags_interface::tag_set_modified(path->get_tag_index(), true);
			add_column(NULL, element_index, true, true);
			CCellRange range = GetVisibleNonFixedCellRange();

			EnsureVisible(range.GetMinRow(), logical_column_to_physical_column(element_index));
		}

		return 0;
	}

	afx_msg LRESULT OnBlockDelete(WPARAM wParam, LPARAM lParam)
	{
		c_reentrancy_guard update_lock(&updating);

		tag_block_delete_element_and_adjust_indexes(path->get_tag_index(), path->get_block(), physical_column_to_logical_column(wParam));
		tags_interface::tag_set_modified(path->get_tag_index(), true);
		DeleteColumn(wParam);
		Invalidate();

		return 0;
	}

	afx_msg LRESULT OnNavigateUp(WPARAM wParam, LPARAM lParam)
	{
		frame->on_x_button_down(0);

		return 0;
	}

protected:
	virtual CString get_column_header_text(long column) const
	{
		CString str;

		format_block_element_name(ui_state->get_tag_index_from_column(column), path->get_block(), column, str.GetBuffer(256), 256);
		str.ReleaseBuffer();

		return str;
	}

	virtual DWORD get_header_valid_buttons(int column) const
	{
		DWORD valid_buttons = 0;
		tag_block* block = path->get_block();
		long tag_index = path->get_tag_index();

		if (!tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index)) && block)
		{
			bool full = block->count == block->definition->maximum_element_count;

			if (column > 0)
			{
				SET_FLAG(valid_buttons, 0, block->count != 0);
				SET_FLAG(valid_buttons, 1, !full);
				SET_FLAG(valid_buttons, 2, !full);
			}
			else
			{
				SET_FLAG(valid_buttons, 0, true);
				SET_FLAG(valid_buttons, 1, !full);
			}
		}
		else if (column > 0)
		{
			SET_FLAG(valid_buttons, 0, false);
			SET_FLAG(valid_buttons, 1, false);
			SET_FLAG(valid_buttons, 2, false);
		}
		else
		{
			SET_FLAG(valid_buttons, 0, true);
			SET_FLAG(valid_buttons, 1, false);
		}

		return valid_buttons;
	}

	/* the tag changed: other windows may have added or deleted elements */
	virtual void update_columns(long tag_index, long notification)
	{
		if (!updating)
		{
			tag_block* block = path->get_block();
			long element_count = block ? block->count : 0;

			if (GetColumnCount() - GetFixedColumnCount() != element_count)
			{
				SetColumnCount(GetFixedColumnCount());

				if (block)
				{
					std::for_each(make_self_iterator<long>(0), make_self_iterator<long>(block->count), boost::bind(&block_edit_grid_impl::add_column, this, (const wchar_t*)NULL, _1, false, false));
				}

				AutoSizeColumns();
				Invalidate();
				ResetScrollBars();
			}
			else
			{
				Invalidate();
			}
		}
	}

	DECLARE_MESSAGE_MAP()

private:
	static void update_on_tag_notification(void* context, long tag_index, long notification)
	{
		static_cast<block_edit_grid_impl*>(context)->update_columns(tag_index, notification);
	}

	virtual edit_grid_ui_state* get_ui_state()
	{
		return ui_state.get();
	}

	virtual const edit_grid_ui_state* get_ui_state() const
	{
		return ui_state.get();
	}

	virtual boost::shared_ptr<tag_block_path> create_block_path(long column, block_information* block_info)
	{
		return boost::shared_ptr<tag_block_path>(match_debug_new(2426) tag_block_path(*path, column, block_info));
	}

	boost::scoped_ptr<edit_grid_ui_state> ui_state;
	boost::shared_ptr<tag_block_path> path;
	edit_grid_header_canvas navigation_canvas;
	mutable tag_header_grid_cell navigation_cell;
	bool updating;
};

class c_tag_with_template_edit_grid_impl : public tag_edit_grid_impl
{
public:
	c_tag_with_template_edit_grid_impl(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, tag_edit_grid_ui_state* ui_state, unsigned long group_tag, boost::shared_ptr<c_tag_template_interface> template_interface) :
		tag_edit_grid_impl(frame, rect, parent, id, style, extended_style, ui_state, group_tag),
		m_template_interface(template_interface),
		m_template_block_offset(NONE),
		m_template_index(NONE),
		m_fields_need_reset(false)
	{
		match_assert(SOURCE_FILE, 2475, m_template_interface);

		sync_to_ui_state(0);
	}

	virtual ~c_tag_with_template_edit_grid_impl()
	{
		remove_notification(m_template_index);
		tags_interface::tag_close_weak(m_template_index);
		m_template_index = NONE;
	}

	virtual void set_template_block_offset(__int64 block_offset)
	{
		tag_edit_grid_impl::set_template_block_offset(block_offset);

		if (m_template_block_offset != block_offset)
		{
			m_template_block_offset = block_offset;
			reset_fields();
		}
	}

	virtual CString get_title() const
	{
		long tag_index = NONE;

		if (get_ui_state()->get_tag_count() == 2)
		{
			tag_index = get_ui_state()->get_tag_index_from_column(1);
		}

		return tag_index != NONE ?
			CString(tag_get_name(tag_index)) + "." + tag_group_get(tag_get_group_tag(tag_index))->name + (tags_interface::tag_get_modified(tag_index) ? "*" : "") :
			tag_edit_grid_impl::get_title();
	}

	virtual void load_preferences(const structured_resource_node& node)
	{
		tag_edit_grid_impl::load_preferences(node);

		if (get_ui_state()->get_tag_count() == 2 && get_ui_state()->get_tag_index_from_column(1) != NONE && initialize_display())
		{
			return;
		}

		get_frame()->close();
	}

	virtual void open_tag(const wchar_t* name)
	{
		tag_edit_grid_impl::open_tag(name);

		if (initialize_display())
		{
			return;
		}

		get_frame()->close();
	}

	virtual long get_valid_tag_count()
	{
		return 1;
	}

	virtual long get_first_valid_tag_index()
	{
		return tag_ui_state->get_tag_index_from_column(1);
	}

	virtual long get_valid_tag_index(long column)
	{
		return column == 0 ? get_first_valid_tag_index() : NONE;
	}

	/* CGridCtrl */

	virtual BOOL DisplayTipText(int row, int column)
	{
		if (row < GetFixedRowCount())
		{
			return FALSE;
		}

		field_information* field_info = get_ui_state()->get_field_info(physical_row_to_logical_row(row));
		c_tag_template_parameter_information* parameter_info = dynamic_cast<c_tag_template_parameter_information*>(field_info);
		BOOL displayed = FALSE;

		if (!m_fields_need_reset && (GetKeyState(VK_SHIFT) & 0x8000) && (GetKeyState(VK_CONTROL) & 0x8000) && column != NONE && parameter_info)
		{
			e_tag_template_help_type help_type = (e_tag_template_help_type)0;

			switch (column)
			{
			case 0:
				help_type = (e_tag_template_help_type)0;
				break;
			case 1:
				help_type = (e_tag_template_help_type)1;
				break;
			case 2:
				help_type = (e_tag_template_help_type)2;
				break;
			default:
				match_vwarn(SOURCE_FILE, 2579, false, NULL);
				break;
			}

			const s_tag_template_parameter_help* help = parameter_info->get_cell_help(help_type);

			if (help && help->flags)
			{
				CRect cell_rect;

				GetCellRect(row, column, cell_rect);

				const char* text = TEST_FLAG(help->flags, 0) ? help->text : "";
				void* bits = NULL;
				BITMAPINFO* bitmap_info = NULL;
				RECT* bitmap_rect = NULL;
				CRect local_bitmap_rect;
				struct
				{
					BITMAPINFOHEADER header;
					DWORD masks[3];
				} bmi = { { sizeof(BITMAPINFOHEADER), 0, 0, 1, 32, BI_BITFIELDS, 0 }, { 0xFF0000, 0xFF00, 0xFF } };

				if (TEST_FLAG(help->flags, 1))
				{
					const bitmap_data* bitmap = help->bitmap;

					bmi.header.biWidth = bitmap->width;
					bmi.header.biHeight = -bitmap->height * bitmap->depth;

					long height = 96;
					long width = height * bitmap->width / MAX(bitmap->height, 1);

					local_bitmap_rect = CRect(CPoint(5, 5), CSize(width, height));
					bitmap_info = (BITMAPINFO*)&bmi;
					bits = bitmap_2d_address(help->bitmap, 0, 0, 0);
					bitmap_rect = &local_bitmap_rect;
				}

				match_trace0(2636, "Showing TitleTip\n");
				m_TitleTip.Show(cell_rect, c_string_converter(text).get_wide(), 0, cell_rect, m_cellDefault.GetFont(), GetTitleTipTextClr(), GetTitleTipBackClr(), bits, bitmap_info, bitmap_rect, TRUE);
				displayed = TRUE;
			}
		}

		if (!displayed)
		{
			displayed = CGridCtrl::DisplayTipText(row, column);
		}

		return displayed;
	}

	virtual void OnDraw(CDC* dc)
	{
		if (!m_fields_need_reset)
		{
			CGridCtrl::OnDraw(dc);
		}
	}

	afx_msg void OnSize(UINT type, int width, int height)
	{
		resize_columns(width, height);
		CGridCtrl::OnSize(type, width, height);
	}

	afx_msg void OnSizing(UINT side, LPRECT new_rect)
	{
		CRect rect(new_rect);

		resize_columns(rect.Width(), rect.Height());
		CGridCtrl::OnSizing(side, new_rect);
	}

protected:
	virtual CString GetCellTipText(int row, int column)
	{
		return edit_grid_impl_base::GetCellTipText(row, column);
	}

	virtual DWORD get_header_valid_buttons(int column) const
	{
		return tag_edit_grid_impl::get_header_valid_buttons(column) & ~FLAG(0);
	}

	virtual void handle_tag_notification(long tag_index, long notification)
	{
		bool template_changed = false;

		if (tag_index == m_template_index)
		{
			template_changed = true;
		}
		else
		{
			long template_owner_index = get_ui_state()->get_tag_index_from_column(1);

			if (tag_index == template_owner_index)
			{
				tag_reference* reference = m_template_interface->get_template_reference(NULL);
				wchar_t name_wide[MAX_PATH];

				if (!MultiByteToWideChar(CP_UTF8, 0, reference->name, -1, name_wide, NUMBEROF(name_wide)))
				{
					match_assert(SOURCE_FILE, 2772, false);
				}
				set_template(reference ? tags_interface::tag_open_weak(reference->group_tag, name_wide) : NONE);
				get_ui_state()->reset();

				CString new_document_name = path_from_name_and_group(tag_get_name(template_owner_index), tag_group_get(tag_get_group_tag(template_owner_index)));

				get_frame()->set_document_name(new_document_name);
				template_changed = true;
			}

			tag_edit_grid_impl::handle_tag_notification(template_owner_index, notification);
			Invalidate();
		}

		if (template_changed)
		{
			if (::GetFocus() != GetSafeHwnd() && notification != _tag_notify_reloaded)
			{
				set_fields_need_reset();
			}
			else
			{
				reset_fields();
			}
		}

		resize_rows();
		get_frame()->refresh();
	}

	virtual void reset_fields()
	{
		m_fields_need_reset = false;
		get_ui_state()->reset();
		initialize_field_rows(get_ui_state());
		SetColumnWidth(0, 1);
		AutoSizeColumn(0, GVS_BOTH);
		resize_rows();
	}

	virtual void set_fields_need_reset()
	{
		m_fields_need_reset = true;
	}

	bool initialize_display()
	{
		bool success = true;

		match_assert(SOURCE_FILE, 2697, get_ui_state()->get_tag_count()<=2);

		if (get_ui_state()->get_tag_count() == 2)
		{
			SetRowCount(GetRowCount() - GetFixedRowCount() + 1);

			long tag_index = get_ui_state()->get_tag_index_from_column(1);

			match_assert(SOURCE_FILE, 2704, tag_index!=NONE);

			tag_reference* reference = m_template_interface->get_template_reference(NULL);

			if (reference)
			{
				wchar_t name_wide[MAX_PATH];

				if (!MultiByteToWideChar(CP_UTF8, 0, reference->name, -1, name_wide, NUMBEROF(name_wide)))
				{
					match_assert(SOURCE_FILE, 2713, false);
				}
				set_template(tags_interface::tag_open_weak(reference->group_tag, name_wide));
				reset_fields();

				CRect client_rect;

				GetClientRect(client_rect);
				resize_columns(client_rect.Width(), client_rect.Height());
				get_frame()->refresh();
			}
		}

		return success;
	}

	void resize_columns(int width, int height)
	{
		CCellRange range = GetVisibleNonFixedCellRange();

		if (range.GetMinCol() == 1 && range.GetMaxCol() == 2)
		{
			int column_width = width - GetVirtualWidth() + GetColumnWidth(2);

			SetColumnWidth(2, column_width);
		}
	}

	void set_template(long template_index)
	{
		bool changed = m_template_index != template_index;

		if (changed)
		{
			remove_notification(m_template_index);
			tags_interface::tag_close_weak(m_template_index);
			m_template_index = template_index;
			add_notification(m_template_index);
			reset_fields();
		}
		else
		{
			tags_interface::tag_close_weak(template_index);
		}
	}

	afx_msg void OnSetFocus(CWnd* old_window)
	{
		if (m_fields_need_reset)
		{
			reset_fields();
		}

		tag_edit_grid_impl::OnSetFocus(old_window);
	}

	DECLARE_MESSAGE_MAP()

	boost::shared_ptr<c_tag_template_interface> m_template_interface;
	__int64 m_template_block_offset;
	long m_template_index;
	bool m_fields_need_reset;
};

/* ---------- message maps */

BEGIN_MESSAGE_MAP(edit_grid_impl_base, CGridCtrl)
	ON_UPDATE_COMMAND_UI(ID_EDIT_PASTE, update_menu_paste)
	ON_UPDATE_COMMAND_UI(ID_EDIT_COPY, update_menu_copy)
	ON_COMMAND(ID_EDIT_PASTE, OnEditPaste)
	ON_COMMAND(ID_EDIT_COPY, OnEditCopy)
	ON_WM_SETFOCUS()
	ON_WM_MOUSEMOVE()
	ON_MESSAGE(WM_XBUTTONDOWN, OnXButtonDown)
END_MESSAGE_MAP()

BEGIN_MESSAGE_MAP(tag_edit_grid_impl, edit_grid_impl_base)
	ON_MESSAGE(WM_CLOSE_TAG, OnCloseTag)
	ON_WM_SETFOCUS()
	ON_UPDATE_COMMAND_UI(ID_FILE_SAVE_AS, OnUpdateFileSaveAs)
	ON_COMMAND(ID_FILE_SAVE_AS, OnFileSaveAs)
	ON_COMMAND(ID_EDIT_HOLD_TAG, OnEditHoldTag)
	ON_COMMAND(ID_EDIT_FETCH_TAG, OnEditFetchTag)
	ON_COMMAND(ID_EDIT_PLACE_TAG, OnEditPlaceTag)
END_MESSAGE_MAP()

BEGIN_MESSAGE_MAP(block_edit_grid_impl, edit_grid_impl_base)
	ON_MESSAGE(WM_NAVIGATE_UP, OnNavigateUp)
	ON_MESSAGE(WM_BLOCK_ADD, OnBlockAdd)
	ON_MESSAGE(WM_BLOCK_INSERT_BEFORE, OnBlockInsertBefore)
	ON_MESSAGE(WM_BLOCK_DUPLICATE, OnBlockDuplicate)
	ON_MESSAGE(WM_BLOCK_DELETE, OnBlockDelete)
	ON_WM_KEYDOWN()
END_MESSAGE_MAP()

BEGIN_MESSAGE_MAP(c_tag_with_template_edit_grid_impl, tag_edit_grid_impl)
	ON_WM_SETFOCUS()
	ON_WM_SIZE()
	ON_WM_SIZING()
END_MESSAGE_MAP()

/* ---------- code */

tag_edit_grid_impl* create_tag_with_template_edit_grid(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, const s_tag_grid_definition* definition, const s_tag_template_definition* template_definition)
{
	c_tag_template_interface* new_interface = template_definition && template_definition->create_interface ? template_definition->create_interface() : NULL;
	boost::shared_ptr<c_tag_template_interface> template_interface_ref(new_interface);

	return new_interface ?
		match_debug_new(2888) c_tag_with_template_edit_grid_impl(frame, rect, parent, id, style, extended_style, create_tag_with_template_ui_state(definition, template_interface_ref), definition->group_tag, template_interface_ref) :
		NULL;
}

tag_edit_grid* create_tag_edit_grid(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, const s_tag_grid_definition* definition)
{
	unsigned long template_group_tag = definition->template_group_tag != NONE ? definition->template_group_tag : definition->group_tag;
	const s_tag_template_definition* template_definition = tag_template_definition_get(template_group_tag);

	return template_definition && (definition->force_template || TEST_FLAG(template_definition->flags, 0)) ?
		create_tag_with_template_edit_grid(frame, rect, parent, id, style, extended_style, definition, template_definition) :
		match_debug_new(2907) tag_edit_grid_impl(frame, rect, parent, id, style, extended_style, create_tag_ui_state(definition), definition->group_tag);
}

edit_grid* create_block_edit_grid(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, boost::shared_ptr<tag_block_path> path)
{
	return match_debug_new(2919) block_edit_grid_impl(frame, rect, parent, id, style, extended_style, create_block_ui_state(path), path);
}
