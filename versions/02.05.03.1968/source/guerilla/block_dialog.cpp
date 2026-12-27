/* ---------- headers */

#include "stdafx.h"
#include "guerilla/block_dialog.h"

#include "cseries/cseries.h"
#include "guerilla/dialog_utilities.h"
#include "guerilla/tag_view.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"

/* ---------- constants */

enum
{
	k_maximum_block_name_length = 64
};

/* ---------- globals */

bool block_dialog::g_show_block_sizes;

/* ---------- message map */

IMPLEMENT_DYNCREATE(block_dialog, field_dialog)

BEGIN_MESSAGE_MAP(block_dialog, field_dialog)
	ON_CBN_DROPDOWN(IDC_BLOCK_LIST, OnBlockDropdown)
	ON_CBN_SELENDOK(IDC_BLOCK_LIST, OnBlockSelectionOK)
	ON_BN_CLICKED(IDC_BLOCK_ADD, OnAdd)
	ON_BN_CLICKED(IDC_BLOCK_INSERT, OnInsert)
	ON_BN_CLICKED(IDC_BLOCK_DUPLICATE, OnDuplicate)
	ON_BN_CLICKED(IDC_BLOCK_DELETE, OnDelete)
	ON_BN_CLICKED(IDC_BLOCK_DELETE_ALL, OnDeleteAll)
	ON_COMMAND(ID_VIEW_PREVIOUS_BLOCK_ELEMENT, OnPrevBlockElement)
	ON_COMMAND(ID_VIEW_NEXT_BLOCK_ELEMENT, OnNextBlockElement)
	ON_WM_DRAWITEM()
	ON_CBN_SELCHANGE(IDC_BLOCK_LIST, OnSelchangeBlock)
	ON_WM_MEASUREITEM()
	ON_WM_ENABLE()
	ON_STN_DBLCLK(IDC_BLOCK_NAME, OnToggleBlock)
	ON_BN_CLICKED(IDC_BLOCK_TOGGLE, OnToggleBlock)
	ON_WM_WINDOWPOSCHANGED()
END_MESSAGE_MAP()

/* ---------- code */

BOOL block_dialog::create(CWnd* parent, field_information* field)
{
	BOOL success = FALSE;

	if (field_dialog::create(parent, block_dialog::IDD, field, _field_block))
	{
		if (field_info->field->name)
		{
			char name[k_maximum_block_name_length + 1];

			field_info->get_visible_name(name, k_maximum_block_name_length);

			for (unsigned long character_index = 0; character_index < strlen(name); character_index++)
			{
				name[character_index] = toupper(name[character_index]);
			}

			m_block_name.SetWindowText(name);
			m_block_name.set_single_line(TRUE);
		}

		success = TRUE;
	}

	return success;
}

void block_dialog::OnWindowPosChanged(WINDOWPOS* window_position)
{
	if (m_expanded)
	{
		m_expanded_size.cy = window_position->cy;
	}
}

void block_dialog::SetModifiedFlag()
{
	field_info->tag_info->get_document()->set_modified();
}

void block_dialog::postprocess()
{
	field_information* child_field = get_block_information()->get_first_child_field();

	field_dialog::postprocess();

	if (get_block())
	{
		while (child_field)
		{
			if (child_field->dialog)
			{
				child_field->dialog->postprocess();
			}

			child_field = child_field->get_next_field();
		}
	}
}

void block_dialog::OnPrevBlockElement()
{
	long element_index = get_block_information()->get_element();

	if (get_block()->count && update(TRUE))
	{
		postprocess();
		get_block_information()->set_element(FLOOR(element_index - 1, 0));
		update(FALSE);
	}
}

void block_dialog::OnNextBlockElement()
{
	long element_index = get_block_information()->get_element();

	if (get_block()->count && update(TRUE))
	{
		postprocess();
		get_block_information()->set_element(MIN(get_block()->count - 1, element_index + 1));
		update(FALSE);
	}
}

void block_dialog::OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item)
{
	if (draw_item && control_id == IDC_BLOCK_LIST)
	{
		char block_name_string[k_maximum_block_name_length + 1] = "";
		tag_block* block = get_block();

		if (block && PIN(draw_item->itemID, 0, block->count - 1) == draw_item->itemID)
		{
			format_block_element_name(field_info->tag_info->get_tag_index(), block, draw_item->itemID, block_name_string, k_maximum_block_name_length);
		}

		draw_combo_box_item(draw_item, block_name_string);
	}
	else
	{
		field_dialog::OnDrawItem(control_id, draw_item);
	}
}

void block_dialog::OnMeasureItem(int control_id, LPMEASUREITEMSTRUCT measure_item)
{
	if (control_id == IDC_BLOCK_LIST)
	{
		measure_item->itemHeight -= GetSystemMetrics(SM_CYSIZEFRAME);
	}
	else
	{
		field_dialog::OnMeasureItem(control_id, measure_item);
	}
}

block_dialog::block_dialog() :
	m_last_child(NULL),
	m_expanded(true)
{
}

void block_dialog::update_block_list()
{
	long element_count = get_element_count();

	if (!m_block_list.GetCount())
	{
		m_block_list.InitStorage(get_element_count(), 0);
	}

	for (long item_index = m_block_list.GetCount(); item_index >= element_count; item_index--)
	{
		m_block_list.DeleteString(item_index);
	}

	for (long item_index2 = m_block_list.GetCount(); item_index2 < element_count; item_index2++)
	{
		m_block_list.AddString(NULL);
	}

	m_block_list.SetCurSel(get_block_information()->get_element());
	m_block_list.InvalidateRect(NULL, FALSE);
}

void block_dialog::check_blockname(field_information* field)
{
	m_block_list.InvalidateRect(NULL, FALSE);
}

BOOL block_dialog::post_create_initialize(tag_view_interface* tag_view)
{
	CWnd* fields_frame = GetDlgItem(IDC_BLOCK_FIELDS);
	CSize fields_size(0, 0);
	CPoint fields_position(0, 0);
	CRect fields_bounds;
	LOGFONT lf;
	CFont name_font;

	GetFont()->GetLogFont(&lf);
	lf.lfWeight = FW_BOLD;
	name_font.CreateFontIndirect(&lf);
	m_block_name.SetFont(&name_font);

	fields_frame->GetWindowRect(&fields_bounds);
	ScreenToClient(&fields_bounds);
	fields_position = fields_bounds.TopLeft();

	return tag_view->create_children_recursive(static_cast<block_information*>(field_info)->get_first_child_field(), this, &fields_size, &fields_position, &m_last_child);
}

BOOL block_dialog::size_recursive(tag_view_interface* tag_view, CPoint* position)
{
	CWnd* fields_frame = GetDlgItem(IDC_BLOCK_FIELDS);
	CRect fields_bounds;
	CRect dialog_bounds;
	CRect top_indent_bounds;
	CRect left_indent_bounds;

	fields_frame->GetWindowRect(&fields_bounds);
	ScreenToClient(&fields_bounds);

	CRect children_rect = tag_view->get_field_dialog_rect_recursive(m_last_child, this);
	CSize fields_size = children_rect.Size();

	GetWindowRect(&dialog_bounds);
	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);
	m_left_indent.set_draw_top_line(FALSE);

	CSize indents_offset;

	indents_offset.cx = dialog_bounds.Size().cx - top_indent_bounds.Size().cx;
	indents_offset.cy = dialog_bounds.Size().cy - left_indent_bounds.Size().cy - top_indent_bounds.Size().cy;

	{
		CSize fields_offset;

		fields_offset.cx = top_indent_bounds.Size().cx - fields_bounds.Size().cx;
		fields_offset.cy = left_indent_bounds.Size().cy - fields_bounds.Size().cy;

		m_top_indent.SetWindowPos(NULL, 0, 0, MAX(fields_offset.cx + fields_size.cx, top_indent_bounds.Size().cx), top_indent_bounds.Size().cy, SWP_NOMOVE | SWP_NOZORDER);
		m_left_indent.SetWindowPos(NULL, 0, 0, left_indent_bounds.Size().cx, fields_offset.cy + fields_size.cy, SWP_NOMOVE | SWP_NOZORDER);
	}

	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);

	if (top_indent_bounds.Size().cx + indents_offset.cx > dialog_bounds.Size().cx)
	{
		SetWindowPos(NULL, position->x, position->y, top_indent_bounds.Size().cx + indents_offset.cx, top_indent_bounds.Size().cy + left_indent_bounds.Size().cy + indents_offset.cy, SWP_NOZORDER | SWP_SHOWWINDOW);
	}
	else
	{
		SetWindowPos(NULL, position->x, position->y, dialog_bounds.Size().cx, top_indent_bounds.Size().cy + left_indent_bounds.Size().cy + indents_offset.cy, SWP_NOZORDER | SWP_SHOWWINDOW);
	}

	{
		CRect new_dialog_bounds;

		GetWindowRect(&new_dialog_bounds);
		m_expanded_size = new_dialog_bounds.Size();
		m_collapsed_size.cx = m_expanded_size.cx;
		m_collapsed_size.cy = fields_bounds.top;
	}

	return TRUE;
}

void block_dialog::OnToggleBlock()
{
	CSize old_size;
	CSize new_size;
	bool was_expanded = m_expanded;

	m_expanded = !m_expanded;

	if (was_expanded)
	{
		SetWindowPos(NULL, 0, 0, m_collapsed_size.cx, m_collapsed_size.cy, SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
		old_size = m_expanded_size;
		new_size = m_collapsed_size;
	}
	else
	{
		SetWindowPos(NULL, 0, 0, m_expanded_size.cx, m_expanded_size.cy, SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
		old_size = m_collapsed_size;
		new_size = m_expanded_size;
	}

	GetDlgItem(IDC_BLOCK_TOGGLE)->SetWindowText(m_expanded ? "-" : "+");
	m_field_parent->on_child_size_change(this, old_size, new_size);
}

void block_dialog::OnBlockDropdown()
{
	update_block_list();
}

void block_dialog::OnBlockSelectionOK()
{
	long element_count = get_block()->count;
	long element_index = MIN(m_block_list.GetCurSel(), element_count - 1);

	if (element_index != get_block_information()->get_element() && update(TRUE))
	{
		postprocess();
		get_block_information()->set_element(element_index);
		update(FALSE);
	}
}

void block_dialog::OnAdd()
{
	if (update(TRUE))
	{
		postprocess();

		if (get_block_information()->new_element())
		{
			if (get_block()->count == get_block_information()->get_block_definition()->maximum_element_count)
			{
				GotoDlgCtrl(&m_delete_button);
			}

			update(FALSE);
			SetModifiedFlag();
		}
		else
		{
			AfxMessageBox("error: unable to create element", MB_ICONERROR);
		}
	}
}

void block_dialog::OnInsert()
{
	if (update(TRUE))
	{
		postprocess();

		if (get_block_information()->insert_element())
		{
			if (get_block()->count == get_block_information()->get_block_definition()->maximum_element_count)
			{
				GotoDlgCtrl(&m_delete_button);
			}

			update(FALSE);
			SetModifiedFlag();
		}
		else
		{
			AfxMessageBox("error: unable to insert element", MB_ICONERROR);
		}
	}
}

void block_dialog::OnDuplicate()
{
	if (update(TRUE))
	{
		postprocess();

		if (get_block_information()->duplicate_element())
		{
			if (get_block()->count == get_block_information()->get_block_definition()->maximum_element_count)
			{
				GotoDlgCtrl(&m_delete_button);
			}

			update(FALSE);
			SetModifiedFlag();
		}
		else
		{
			AfxMessageBox("error: unable to duplicate element", MB_ICONERROR);
		}
	}
}

void block_dialog::OnDelete()
{
	get_block_information()->delete_element();

	if (!get_block()->count)
	{
		GotoDlgCtrl(&m_add_button);
	}

	update(FALSE);
	SetModifiedFlag();
}

void block_dialog::OnDeleteAll()
{
	if (AfxMessageBox("Are you sure you want to delete all block elements?", MB_YESNO) == IDYES)
	{
		get_block_information()->delete_all_elements();
		GotoDlgCtrl(&m_add_button);
		update(FALSE);
		SetModifiedFlag();
	}
}

void block_dialog::OnSelchangeBlock()
{
	long element_count = get_element_count();

	if (m_block_list.GetCurSel() >= element_count)
	{
		m_block_list.SetCurSel(get_element_count() - 1);
	}
}

void block_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	DDX_Control(data_exchange, IDC_BLOCK_NAME, m_block_name);
	DDX_Control(data_exchange, IDC_BLOCK_LIST, m_block_list);
	DDX_Control(data_exchange, IDC_BLOCK_ADD, m_add_button);
	DDX_Control(data_exchange, IDC_BLOCK_INSERT, m_insert_button);
	DDX_Control(data_exchange, IDC_BLOCK_DUPLICATE, m_duplicate_button);
	DDX_Control(data_exchange, IDC_BLOCK_DELETE, m_delete_button);
	DDX_Control(data_exchange, IDC_BLOCK_DELETE_ALL, m_delete_all_button);
	DDX_Control(data_exchange, IDC_BLOCK_FIELDS, m_fields_frame);
	DDX_Control(data_exchange, IDC_BLOCK_TOP_INDENT, m_top_indent);
	DDX_Control(data_exchange, IDC_BLOCK_LEFT_INDENT, m_left_indent);

	if (!data_exchange->m_bSaveAndValidate)
	{
		bool read_only = !can_be_modified();
		tag_block* block = get_block();

		m_block_list.EnableWindow(block && block->count > 0);
		m_add_button.EnableWindow(!read_only && get_block() && get_block()->count < get_block_information()->get_block_definition()->maximum_element_count);
		m_insert_button.EnableWindow(!read_only && get_block() && get_block()->count > 0 && get_block()->count < get_block_information()->get_block_definition()->maximum_element_count);
		m_duplicate_button.EnableWindow(!read_only && get_block() && get_block()->count > 0 && get_block()->count < get_block_information()->get_block_definition()->maximum_element_count);
		m_delete_button.EnableWindow(!read_only && get_block() && get_block()->count > 0);
		m_delete_all_button.EnableWindow(!read_only && get_block() && get_block()->count > 0);
		update_block_list();
	}
}

BOOL block_dialog::update(BOOL save)
{
	BOOL success = FALSE;

	if (!save)
	{
		update_block_list();

		char parsed_field_name[k_maximum_block_name_length + 1];
		CString old_name;

		m_block_name.GetWindowText(old_name);
		field_info->get_visible_name(parsed_field_name, k_maximum_block_name_length);

		if (g_show_block_sizes || old_name.GetLength() > strlen(parsed_field_name))
		{
			for (unsigned long character_index = 0; character_index < strlen(parsed_field_name); character_index++)
			{
				parsed_field_name[character_index] = toupper(parsed_field_name[character_index]);
			}

			CString header;
			CRect name_rect;

			if (g_show_block_sizes)
			{
				header.Format("%.1fkb: ", get_block() ? tag_block_size(get_block()) / 1024.0f : 0.0f);
			}

			m_block_name.SetWindowText(header + parsed_field_name);
			m_block_name.GetWindowRect(&name_rect);
			m_top_indent.ScreenToClient(&name_rect);
			m_top_indent.InvalidateRect(&name_rect, FALSE);
			m_block_name.InvalidateRect(NULL);
		}
	}

	if (UpdateData(save))
	{
		field_information* child_field = get_block_information()->get_first_child_field();

		success = TRUE;

		for (; child_field; child_field = child_field->get_next_field())
		{
			field_dialog* child_dialog = child_field->dialog;

			if (child_dialog && (!child_dialog->update(save) || !child_dialog->reset_field_info(child_field)))
			{
				success = FALSE;
				break;
			}
		}
	}

	return success;
}
