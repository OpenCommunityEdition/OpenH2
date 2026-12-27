/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/game_view_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\game_view_dialog.cpp";

enum
{
	k_game_view_width = 640,
	k_game_view_height = 480
};

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(c_game_view_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_game_view_dialog, field_dialog)
	ON_BN_CLICKED(IDC_GAME_VIEW_TOGGLE, OnToggle)
	ON_STN_DBLCLK(IDC_GAME_VIEW_TOP_INDENT, OnToggle)
	ON_STN_DBLCLK(IDC_GAME_VIEW_NAME, OnToggle)
END_MESSAGE_MAP()

/* ---------- code */

c_game_view_dialog::c_game_view_dialog() :
	m_view(NULL),
	m_view_definition(NULL)
{
}

c_game_view_dialog::~c_game_view_dialog()
{
	if (m_first_field_info)
	{
		tag_information::destroy_tag_field_information(m_first_field_info);
		m_first_field_info = NULL;
	}
	if (m_view && m_view_definition)
	{
		m_view_definition->destroy(m_view);
	}
	m_view = NULL;
	m_view_definition = NULL;
}

void c_game_view_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	DDX_Control(data_exchange, IDC_GAME_VIEW_NAME, m_name);
	DDX_Control(data_exchange, IDC_GAME_VIEW_FIELDS, m_fields_frame);
	DDX_Control(data_exchange, IDC_GAME_VIEW_TOP_INDENT, m_top_indent);
	DDX_Control(data_exchange, IDC_GAME_VIEW_LEFT_INDENT, m_left_indent);
}

int c_game_view_dialog::create(CWnd* parent, field_information* new_field_info)
{
	int result = field_dialog::create(parent, IDD, new_field_info, (short)new_field_info->field->type);

	if (result)
	{
		if (field_info->field->name)
		{
			wchar_t parsed_field_name[65];

			field_info->get_visible_name(parsed_field_name, 64);
			csstrnupr(parsed_field_name, NUMBEROF(parsed_field_name));
			m_name.SetWindowText(parsed_field_name);
		}

		m_name.set_single_line(TRUE);
	}

	return result;
}

BOOL c_game_view_dialog::OnInitDialog()
{
	return field_dialog::OnInitDialog();
}

int c_game_view_dialog::post_create_initialize(tag_view_interface* view)
{
	m_view_definition = (s_game_view_definition*)field_info->field->definition;

	if (m_view_definition)
	{
		CWnd* fields_frame = GetDlgItem(IDC_GAME_VIEW_FIELDS);
		CRect fields_bounds;
		CSize fields_size(0, 0);
		CPoint fields_position(0, 0);
		CRect dialog_bounds;

		GetWindowRect(&dialog_bounds);
		match_afx_assert(THIS_FILE, 106, fields_frame);

		CFont name_font;
		LOGFONT lf;

		GetFont()->GetLogFont(&lf);
		lf.lfWeight = FW_BOLD;
		name_font.CreateFontIndirect(&lf);
		m_name.SetFont(&name_font);

		fields_frame->GetWindowRect(&fields_bounds);
		ScreenToClient(&fields_bounds);
		fields_position = fields_bounds.TopLeft();

		m_game_view.Create(NULL, NULL, WS_CHILD | WS_VISIBLE, CRect(fields_position, CSize(k_game_view_width, k_game_view_height)), this, 0);

		if (m_game_view)
		{
			tag_field_set* field_set;

			m_view = m_view_definition->create(&m_game_view, field_info->tag_info->tag_index);
			if (m_view)
			{
				m_game_view.set_view(field_info->tag_info->tag_index, m_view);
				field_set = m_view->get_fields();
			}

			if (field_set)
			{
				m_first_field_info = field_info->tag_info->create_element_fields(field_info->tag_info->get_root_block(), field_set, m_view->get_fields_address());

				if (m_first_field_info)
				{
					CPoint original_field_origin = fields_position;

					if (view->create_children_recursive(m_first_field_info, this, &fields_size, &fields_position, &m_first_field_dialog))
					{
						m_game_view.SetWindowPos(NULL, original_field_origin.x, original_field_origin.y + fields_size.cy, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
					}
				}
			}
		}
	}

	return m_view && m_game_view;
}

int c_game_view_dialog::size_recursive(tag_view_interface* view, CPoint* position)
{
	CWnd* fields_frame = GetDlgItem(IDC_GAME_VIEW_FIELDS);
	CRect dialog_bounds;
	CRect top_indent_bounds;
	CRect left_indent_bounds;
	CRect fields_bounds;
	CSize indents_offset;
	CSize fields_offset;
	int result = FALSE;

	fields_frame->GetWindowRect(&fields_bounds);
	ScreenToClient(&fields_bounds);

	CRect child_field_rect = view->get_field_dialog_rect_recursive(m_first_field_dialog, this);
	CRect game_rect;

	m_game_view.GetWindowRect(&game_rect);
	ScreenToClient(&game_rect);

	CSize fields_size(MAX(game_rect.Width(), child_field_rect.Width()), child_field_rect.Height() + game_rect.Height());

	GetWindowRect(&dialog_bounds);
	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);
	m_left_indent.set_draw_top_line(FALSE);

	indents_offset.cx = dialog_bounds.Size().cx - top_indent_bounds.Size().cx;
	indents_offset.cy = dialog_bounds.Size().cy - left_indent_bounds.Size().cy - top_indent_bounds.Size().cy;
	fields_offset.cx = top_indent_bounds.Size().cx - fields_bounds.Size().cx;
	fields_offset.cy = left_indent_bounds.Size().cy - fields_bounds.Size().cy;

	m_top_indent.SetWindowPos(NULL, 0, 0, MAX(fields_size.cx + fields_offset.cx + 1, top_indent_bounds.Size().cx), top_indent_bounds.Size().cy, SWP_NOMOVE | SWP_NOZORDER);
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
	result = TRUE;

	return result;
}

void c_game_view_dialog::OnToggle()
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

	GetDlgItem(IDC_GAME_VIEW_TOGGLE)->SetWindowText(m_expanded ? L"-" : L"+");
	m_field_parent->on_child_size_change(this, old_size, new_size);
}

bool c_game_view_dialog::child_modified(field_information* child_field_info)
{
	if (m_view)
	{
		m_view->on_field_modified(child_field_info->field, child_field_info->address);
	}

	return false;
}
