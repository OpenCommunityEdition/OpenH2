/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/tag_template_field_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_remote_command_builder.h"
#include "guerilla/tag_view.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_template_field_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(22)
IMPLEMENT_DYNCREATE(c_tag_template_field_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_tag_template_field_dialog, field_dialog)
	ON_BN_CLICKED(IDC_TAG_TEMPLATE_COLLAPSE, OnCollapse)
END_MESSAGE_MAP()

/* ---------- code */

void c_tag_template_field_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	DDX_Control(data_exchange, IDC_TAG_TEMPLATE_TITLE, m_title);
	DDX_Control(data_exchange, IDC_TAG_TEMPLATE_VIEW, m_template_view);
	DDX_Control(data_exchange, IDC_TAG_TEMPLATE_TITLE_INDENT, m_top_indent);
	DDX_Control(data_exchange, IDC_TAG_TEMPLATE_BODY_INDENT, m_left_indent);
}

int c_tag_template_field_dialog::create(CWnd* parent, field_information* new_field_info)
{
	int result = field_dialog::create(parent, IDD, new_field_info, (short)new_field_info->field->type);

	if (result)
	{
		if (field_info->field->name)
		{
			wchar_t parsed_field_name[65];

			field_info->get_visible_name(parsed_field_name, 64);
			csstrnupr(parsed_field_name, NUMBEROF(parsed_field_name));
			m_title.SetWindowText(parsed_field_name);
		}

		m_title.set_single_line(TRUE);
	}

	return result;
}

BOOL c_tag_template_field_dialog::OnInitDialog()
{
	return field_dialog::OnInitDialog();
}

bool c_tag_template_field_dialog::reset_field_info(field_information* new_field_info)
{
	bool result = field_dialog::reset_field_info(new_field_info);

	m_grid->set_template_block_offset(tag_remote_command_get_field_offset(field_info));
	refresh();

	return result;
}

void c_tag_template_field_dialog::set_modified(bool modified)
{
	if (modified)
	{
		SetModifiedFlag();
	}
}

/* the name is ours */
static HWND edit_grid_get_window_handle(edit_grid* grid)
{
	HWND grid_window = NULL;

	if (grid)
	{
		CWnd* window = grid->get_window();

		if (window)
		{
			grid_window = window->GetSafeHwnd();
		}
	}

	return grid_window;
}

BOOL c_tag_template_field_dialog::PreTranslateMessage(MSG* message)
{
	BOOL result = FALSE;
	HWND grid_window = edit_grid_get_window_handle(m_grid);

	if (message->message != WM_KEYDOWN || message->wParam != VK_RETURN || !grid_window || grid_window != message->hwnd)
	{
		result = field_dialog::PreTranslateMessage(message);
	}
	else
	{
		TranslateMessage(message);
		DispatchMessage(message);
		result = TRUE;
	}

	return result;
}

int c_tag_template_field_dialog::size_recursive(tag_view_interface* view, CPoint* position)
{
	CWnd* template_view = GetDlgItem(IDC_TAG_TEMPLATE_VIEW);
	CRect dialog_bounds;
	CRect top_indent_bounds;
	CRect left_indent_bounds;
	CRect fields_bounds;
	CSize indents_offset;
	CSize fields_offset;
	BOOL result = FALSE;

	template_view->GetWindowRect(&fields_bounds);
	ScreenToClient(&fields_bounds);

	m_grid_height = m_grid->get_height();

	CWnd* grid_window = m_grid->get_window();
	CRect grid_rect;

	grid_window->GetWindowRect(&grid_rect);
	ScreenToClient(&grid_rect);

	CSize fields_size(grid_rect.Width(), m_grid_height);

	GetWindowRect(&dialog_bounds);
	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);
	m_left_indent.set_draw_top_line(FALSE);

	indents_offset.cx = dialog_bounds.Size().cx - top_indent_bounds.Size().cx;
	indents_offset.cy = dialog_bounds.Size().cy - left_indent_bounds.Size().cy - top_indent_bounds.Size().cy;

	fields_offset.cx = top_indent_bounds.Size().cx - fields_bounds.Size().cx;
	fields_offset.cy = left_indent_bounds.Size().cy - fields_bounds.Size().cy;

	m_top_indent.SetWindowPos(NULL, 0, 0, MAX(fields_size.cx + fields_offset.cx, top_indent_bounds.Size().cx), top_indent_bounds.Size().cy, SWP_NOMOVE | SWP_NOZORDER);
	m_left_indent.SetWindowPos(NULL, 0, 0, left_indent_bounds.Size().cx, fields_size.cy + fields_offset.cy, SWP_NOMOVE | SWP_NOZORDER);

	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);

	SetWindowPos(NULL, position->x, position->y, MAX(top_indent_bounds.Size().cx + indents_offset.cx, dialog_bounds.Size().cx), top_indent_bounds.Size().cy + left_indent_bounds.Size().cy + indents_offset.cy, SWP_NOZORDER | SWP_SHOWWINDOW);

	if (m_color)
	{
		m_left_indent.set_colors(m_color, GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHILIGHT));
		m_top_indent.set_colors(m_color, GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHILIGHT));
	}

	CRect new_dialog_bounds;

	GetWindowRect(new_dialog_bounds);
	m_expanded_size = new_dialog_bounds.Size();
	m_collapsed_size.cx = m_expanded_size.cx;
	m_collapsed_size.cy = fields_bounds.top;

	CRect client_rect;

	GetClientRect(&client_rect);
	grid_window->SetWindowPos(NULL, grid_rect.left, grid_rect.top, MAX(top_indent_bounds.Size().cx + indents_offset.cx, dialog_bounds.Size().cx) - grid_rect.left - 2, fields_size.cy, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
	result = TRUE;

	return result;
}

void c_tag_template_field_dialog::initialize_everything()
{
}

void c_tag_template_field_dialog::open_block(boost::shared_ptr<tag_block_path> path, bool new_window)
{
	return;
}

void c_tag_template_field_dialog::refresh()
{
	if (m_grid)
	{
		long grid_height = m_grid->get_height();

		if (m_grid_height != grid_height)
		{
			long height_change = grid_height - m_grid_height;
			CSize old_expanded_size = m_expanded_size;

			m_expanded_size.cy += height_change;
			m_grid_height = grid_height;
			m_field_parent->on_child_size_change(this, old_expanded_size, m_expanded_size);

			CWnd* windows_to_resize[] = { this, &m_left_indent, m_grid->get_window() };

			for (unsigned long window_index = 0; window_index < NUMBEROF(windows_to_resize); window_index++)
			{
				CWnd* window = windows_to_resize[window_index];
				CRect window_rect;

				window->GetWindowRect(&window_rect);
				window->SetWindowPos(NULL, 0, 0, window_rect.Width(), window_rect.Height() + height_change, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
			}
		}
	}
}

void c_tag_template_field_dialog::set_document_name(const wchar_t* name)
{
}

bool c_tag_template_field_dialog::on_x_button_down(long button)
{
	return true;
}

void c_tag_template_field_dialog::close()
{
}

void c_tag_template_field_dialog::OnCollapse()
{
	CSize old_size;
	CSize new_size;

	bool was_expanded = m_expanded;

	m_expanded = !m_expanded;

	if (was_expanded)
	{
		SetWindowPos(NULL, 0, 0, m_collapsed_size.cx, m_collapsed_size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		old_size = m_expanded_size;
		new_size = m_collapsed_size;
	}
	else
	{
		SetWindowPos(NULL, 0, 0, m_expanded_size.cx, m_expanded_size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		old_size = m_collapsed_size;
		new_size = m_expanded_size;
	}

	GetDlgItem(IDC_TAG_TEMPLATE_COLLAPSE)->SetWindowText(m_expanded ? _T("-") : _T("+"));
	m_field_parent->on_child_size_change(this, old_size, new_size);
}

c_tag_template_field_dialog::c_tag_template_field_dialog() :
	m_grid(NULL)
{
}

int c_tag_template_field_dialog::post_create_initialize(tag_view_interface* view)
{
	bool result = false;
	CWnd* template_view = GetDlgItem(IDC_TAG_TEMPLATE_VIEW);
	CRect fields_bounds;
	CSize fields_size(0, 0);
	CPoint fields_position(0, 0);
	CRect dialog_bounds;

	GetWindowRect(&dialog_bounds);
	match_afx_assert(THIS_FILE, 129, template_view);

	CFont name_font;
	LOGFONT lf;

	GetFont()->GetLogFont(&lf);
	lf.lfWeight = FW_BOLD;
	name_font.CreateFontIndirect(&lf);
	m_title.SetFont(&name_font);

	template_view->GetWindowRect(&fields_bounds);
	ScreenToClient(&fields_bounds);
	fields_position = fields_bounds.TopLeft();

	tag_information* tag_info = field_info->tag_info;
	CRect grid_rect(fields_position, CSize(fields_bounds.Width(), 0));
	s_tag_grid_definition grid_definition = { tag_info->get_group_tag(), (unsigned long)field_info->field->definition, true };

	m_tag_grid.reset(create_tag_edit_grid(this, grid_rect, this, 0, WS_CHILD | WS_VISIBLE | WS_HSCROLL | WS_VSCROLL, 0, &grid_definition));

	if (m_tag_grid.get())
	{
		CString tag_path = path_from_name_and_group(tag_info->get_name(), tag_info->get_group());

		m_tag_grid->open_tag(c_string_converter(tag_path).get_wide());
		m_grid = dynamic_cast<edit_grid*>(m_tag_grid.get());
		result = true;
	}

	return result;
}
