/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/block_dialog.h"

#include "cseries/cseries.h"
#include "guerilla/dialog_utilities.h"
#include "guerilla/tag_view.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\block_dialog.cpp";

#define SOURCE_FILE ".\\block_dialog.cpp"

/* ---------- constants */

enum
{
	k_maximum_block_name_length = 64,
	k_maximum_element_name_length = 128,
	k_wide_block_id = 'wide',
	k_sorted_block_id = 'sort'
};

/* ---------- types */

typedef wchar_t block_element_name[k_maximum_element_name_length];

/* sorts the elements of a block by their names */
class block_dialog::c_tag_block_filter_proc_wrapper : public c_tag_block_sort_filter
{
public:
	c_tag_block_filter_proc_wrapper(long tag_index, tag_block const *source_block);

	virtual bool sorts_before(long element_index0, long element_index1);
	virtual bool includes(long element_index);

private:
	array_template<block_element_name> m_name_strings;
};

/* ---------- globals */

bool block_dialog::g_show_block_sizes;

/* ---------- message map */

#define new match_debug_new(23)
IMPLEMENT_DYNCREATE(block_dialog, field_dialog)
#undef new

block_dialog::block_dialog() :
	m_last_child(NULL),
	m_wide(false),
	m_expanded(true),
	m_empty(false),
	m_updating(false)
{
}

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
	ON_BN_CLICKED(IDC_BLOCK_TOGGLE_WIDE, OnToggleWide)
	ON_WM_WINDOWPOSCHANGED()
END_MESSAGE_MAP()

/* ---------- code */

void block_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);

	bool first_time = m_block_list.GetSafeHwnd() == NULL;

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
	DDX_Control(data_exchange, IDC_BLOCK_TOGGLE, m_toggle_button);

	if (first_time)
	{
		m_block_list.GetWindowRect(m_block_list_rect);
		ScreenToClient(m_block_list_rect);
	}

	if (!data_exchange->m_bSaveAndValidate)
	{
		bool read_only = can_be_modified() ? false : true;
		bool wide = m_wide || read_only;
		bool hide_buttons = wide || read_only;

		m_block_list.EnableWindow(static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count > 0 ? SW_SHOW : SW_HIDE);
		m_add_button.ShowWindow(hide_buttons ? SW_HIDE : SW_SHOW);
		m_insert_button.ShowWindow(hide_buttons ? SW_HIDE : SW_SHOW);
		m_duplicate_button.ShowWindow(hide_buttons ? SW_HIDE : SW_SHOW);
		m_delete_button.ShowWindow(hide_buttons ? SW_HIDE : SW_SHOW);
		m_delete_all_button.ShowWindow(hide_buttons ? SW_HIDE : SW_SHOW);
		m_add_button.EnableWindow(!hide_buttons && static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count < static_cast<tag_block_definition const*>(field_info->field->definition)->maximum_element_count);
		m_insert_button.EnableWindow(!hide_buttons && static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count > 0 && static_cast<tag_block*>(field_info->address)->count < static_cast<tag_block_definition const*>(field_info->field->definition)->maximum_element_count);
		m_duplicate_button.EnableWindow(!hide_buttons && static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count > 0 && static_cast<tag_block*>(field_info->address)->count < static_cast<tag_block_definition const*>(field_info->field->definition)->maximum_element_count);
		m_delete_button.EnableWindow(!hide_buttons && static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count > 0);
		m_delete_all_button.EnableWindow(!hide_buttons && static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count > 0);

		if (wide)
		{
			CRect client_rect;

			GetClientRect(client_rect);
			m_block_list.SetWindowPos(NULL, 0, 0, client_rect.right - m_block_list_rect.left - 4, m_block_list_rect.Height(), SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
		}
		else
		{
			m_block_list.SetWindowPos(NULL, 0, 0, m_block_list_rect.Width(), m_block_list_rect.Height(), SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
		}

		refresh_block_list();
		GetDlgItem(IDC_BLOCK_TOGGLE_WIDE)->SetWindowText(wide ? _T("<-") : _T("->"));
	}
}

void block_dialog::update_block_list()
{
	long element_count = field_info->address ? static_cast<tag_block*>(field_info->address)->count : 0;
	long item_index;

	if (m_block_list.GetCount() == 0)
	{
		m_block_list.InitStorage(get_list_count(), 0);
	}

	long item_count = m_block_list.GetCount();

	for (item_index = item_count; item_index >= element_count; item_index--)
	{
		m_block_list.DeleteString(item_index);
	}

	for (item_index = m_block_list.GetCount(); item_index < element_count; item_index++)
	{
		m_block_list.AddString(NULL);
	}

	m_block_list.SetCurSel(get_list_index_from_element(static_cast<block_information*>(field_info)->get_element()));
	m_block_list.Invalidate(FALSE);
}

void block_dialog::refresh_block_list()
{
	if (field_info->address && static_cast<tag_block*>(field_info->address)->count)
	{
		m_block_list.Invalidate(FALSE);

		if (m_sorted_elements.get())
		{
			c_tag_block_filter_proc_wrapper filter_proc_wrapper(field_info->tag_info->tag_index, static_cast<tag_block*>(field_info->address));

			m_sorted_elements->build(static_cast<tag_block*>(field_info->address)->count, &filter_proc_wrapper);
		}
	}
}

block_dialog::c_tag_block_filter_proc_wrapper::c_tag_block_filter_proc_wrapper(long tag_index, tag_block const *source_block)
{
	for (long element_index = 0; element_index < source_block->count; element_index++)
	{
		wchar_t block_name_string[k_maximum_element_name_length];

		format_block_element_name(tag_index, source_block, element_index, block_name_string, k_maximum_element_name_length);
		csstrnzcpy(m_name_strings.new_element(), block_name_string, k_maximum_element_name_length);
	}

	match_assert(SOURCE_FILE, 180, m_name_strings.size()==source_block->count);
}

bool block_dialog::c_tag_block_filter_proc_wrapper::sorts_before(long element_index0, long element_index1)
{
	return wcscmp(*m_name_strings.get_element(element_index0), *m_name_strings.get_element(element_index1)) < 0;
}

bool block_dialog::c_tag_block_filter_proc_wrapper::includes(long element_index)
{
	return true;
}

void block_dialog::check_blockname(field_information* field)
{
	if (!m_updating)
	{
		refresh_block_list();

		if (static_cast<tag_block*>(field_info->address) && static_cast<block_information*>(field_info)->get_element() != NONE)
		{
			m_field_parent->on_block_element_modified(static_cast<tag_block*>(field_info->address), static_cast<block_information*>(field_info)->get_element());
		}
	}
}

long block_dialog::get_element_index_from_list(long list_index)
{
	return m_sorted_elements.get() ? m_sorted_elements->get_element_index(list_index) : list_index;
}

long block_dialog::get_list_index_from_element(long element_index)
{
	return m_sorted_elements.get() ? m_sorted_elements->get_order(element_index) : element_index;
}

long block_dialog::get_list_count()
{
	return m_sorted_elements.get() ? m_sorted_elements->size() : (field_info->address ? static_cast<tag_block*>(field_info->address)->count : 0);
}

BOOL block_dialog::create(CWnd* parent, field_information* field)
{
	BOOL success = FALSE;

	if (field_dialog::create(parent, block_dialog::IDD, field, _field_block))
	{
		GetDlgItem(IDC_BLOCK_ADD)->SetWindowText(c_string_resource(31).c_str());
		GetDlgItem(IDC_BLOCK_INSERT)->SetWindowText(c_string_resource(32).c_str());
		GetDlgItem(IDC_BLOCK_DUPLICATE)->SetWindowText(c_string_resource(33).c_str());
		GetDlgItem(IDC_BLOCK_DELETE)->SetWindowText(c_string_resource(34).c_str());
		GetDlgItem(IDC_BLOCK_DELETE_ALL)->SetWindowText(c_string_resource(35).c_str());

		if (field_info->field->name)
		{
			wchar_t parsed_field_name[k_maximum_block_name_length + 1];

			field_info->get_visible_name(parsed_field_name, k_maximum_block_name_length);

			for (unsigned long character_index = 0; character_index < csstrnlen(parsed_field_name, k_maximum_block_name_length + 1); character_index++)
			{
				parsed_field_name[character_index] = toupper(parsed_field_name[character_index]);
			}

			m_block_name.SetWindowText(parsed_field_name);
		}

		m_block_name.set_single_line(TRUE);

		m_wide = field->field->id == k_wide_block_id;
		if (field->field->id != k_wide_block_id)
		{
			GetDlgItem(IDC_BLOCK_TOGGLE_WIDE)->ShowWindow(SW_HIDE);
		}

		if (field_info->field->id == k_sorted_block_id)
		{
			m_sorted_elements.reset(match_debug_new(281) c_sorted_element_map);
			refresh_block_list();
		}

		success = TRUE;
	}

	return success;
}

BOOL block_dialog::post_create_initialize(tag_view_interface* tag_view)
{
	CWnd* fields_frame = GetDlgItem(IDC_BLOCK_FIELDS);
	CRect fields_bounds;
	CSize fields_size(0, 0);
	CPoint fields_position(0, 0);

	match_afx_assert(THIS_FILE, 299, fields_frame != NULL);

	CFont name_font;
	LOGFONT lf;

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
	CRect dialog_bounds;
	CRect top_indent_bounds;
	CRect left_indent_bounds;
	CRect fields_bounds;
	CSize indents_offset;
	CSize fields_offset;
	BOOL result = FALSE;

	fields_frame->GetWindowRect(&fields_bounds);
	ScreenToClient(&fields_bounds);

	CRect child_field_rect = tag_view->get_field_dialog_rect_recursive(m_last_child, this);
	match_assert(SOURCE_FILE, 333, child_field_rect.top>=0);
	CSize fields_size = child_field_rect.Size();

	GetWindowRect(&dialog_bounds);
	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);
	m_left_indent.set_draw_top_line(FALSE);

	indents_offset.cx = dialog_bounds.Size().cx - top_indent_bounds.Size().cx;
	indents_offset.cy = dialog_bounds.Size().cy - left_indent_bounds.Size().cy - top_indent_bounds.Size().cy;

	fields_offset.cx = top_indent_bounds.Size().cx - fields_bounds.Size().cx;
	fields_offset.cy = left_indent_bounds.Size().cy - fields_bounds.Size().cy;

	m_top_indent.ModifyStyle(0, WS_CLIPSIBLINGS);
	m_top_indent.SetWindowPos(&wndBottom, 0, 0, MAX(fields_size.cx + fields_offset.cx, top_indent_bounds.Size().cx), top_indent_bounds.Size().cy, SWP_NOMOVE | SWP_NOOWNERZORDER);
	m_left_indent.SetWindowPos(NULL, 0, 0, left_indent_bounds.Size().cx, fields_size.cy + fields_offset.cy, SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);

	m_top_indent.GetWindowRect(&top_indent_bounds);
	m_left_indent.GetWindowRect(&left_indent_bounds);

	match_assert(SOURCE_FILE, 354, position->y!=32767);

	if (top_indent_bounds.Size().cx + indents_offset.cx > dialog_bounds.Size().cx)
	{
		SetWindowPos(NULL, position->x, position->y, top_indent_bounds.Size().cx + indents_offset.cx, top_indent_bounds.Size().cy + left_indent_bounds.Size().cy + indents_offset.cy, SWP_DEFERERASE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW | SWP_NOZORDER);
	}
	else
	{
		SetWindowPos(NULL, position->x, position->y, dialog_bounds.Size().cx, top_indent_bounds.Size().cy + left_indent_bounds.Size().cy + indents_offset.cy, SWP_DEFERERASE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW | SWP_NOZORDER);
	}

	if (m_color)
	{
		m_left_indent.set_colors(m_color, GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHIGHLIGHT));
		m_top_indent.set_colors(m_color, GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHIGHLIGHT));
	}

	{
		CRect new_dialog_bounds;

		GetWindowRect(new_dialog_bounds);
		m_expanded_size = new_dialog_bounds.Size();
		m_collapsed_size.cx = m_expanded_size.cx;
		m_collapsed_size.cy = fields_bounds.top;
	}

	result = TRUE;

	return result;
}

void block_dialog::OnWindowPosChanged(WINDOWPOS* window_position)
{
	if (m_expanded)
	{
		m_expanded_size.cy = window_position->cy;
	}
}

void block_dialog::set_height(int height)
{
	m_expanded_size.cy = height;

	if (m_expanded)
	{
		SetWindowPos(NULL, 0, 0, m_expanded_size.cx, m_expanded_size.cy, SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
	}
}

void block_dialog::SetModifiedFlag()
{
	match_afx_assert(THIS_FILE, 417, field_info != NULL);

	field_info->tag_info->document->set_modified();

	if (static_cast<tag_block*>(field_info->address) && static_cast<block_information*>(field_info)->get_element() != NONE)
	{
		m_field_parent->on_block_element_modified(static_cast<tag_block*>(field_info->address), static_cast<block_information*>(field_info)->get_element());
	}
}

BOOL block_dialog::update(BOOL save)
{
	BOOL success = FALSE;

	m_updating = true;

	if (!save)
	{
		CString old_name;
		wchar_t parsed_field_name[k_maximum_block_name_length + 1];

		m_block_name.GetWindowText(old_name);
		field_info->get_visible_name(parsed_field_name, k_maximum_block_name_length);

		if (g_show_block_sizes || old_name.GetLength() > wcslen(parsed_field_name))
		{
			for (unsigned long character_index = 0; character_index < wcslen(parsed_field_name); character_index++)
			{
				parsed_field_name[character_index] = towupper(parsed_field_name[character_index]);
			}

			CString header;

			if (g_show_block_sizes)
			{
				header.Format(_T("%.1f%s: "), field_info->address ? tag_block_size(static_cast<tag_block*>(field_info->address)) / 1024.0 : 0.0, c_string_resource(36));
			}

			m_block_name.SetWindowText(header + parsed_field_name);

			CRect name_rect;

			m_block_name.GetWindowRect(name_rect);
			m_top_indent.ScreenToClient(name_rect);
			m_top_indent.InvalidateRect(name_rect, FALSE);
			m_block_name.Invalidate();
		}
	}

	if (UpdateData(save))
	{
		field_information* child_field = static_cast<block_information*>(field_info)->get_first_child_field();

		success = TRUE;

		while (child_field)
		{
			if (child_field->dialog)
			{
				field_dialog* child_dialog = child_field->dialog;

				if (!child_dialog->update(save) || !child_dialog->reset_field_info(child_field))
				{
					success = FALSE;
					break;
				}
			}

			child_field = child_field->get_next_field();
		}
	}

	bool empty = !(static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count);

	// a block closes when its last element goes and opens when it gets its first
	bool closes = empty && !m_empty && m_expanded;
	bool opens = !empty && m_empty && !m_expanded;

	if (opens || closes)
	{
		OnToggleBlock();
	}

	m_empty = empty;
	m_updating = false;

	return success;
}

void block_dialog::postprocess()
{
	field_information* child_field = static_cast<block_information*>(field_info)->get_first_child_field();

	field_dialog::postprocess();

	if (static_cast<tag_block*>(field_info->address))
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

void block_dialog::OnToggleBlock()
{
	CSize old_size;
	CSize new_size;
	bool was_expanded = m_expanded;

	m_expanded = !m_expanded;

	if (was_expanded)
	{
		SetWindowPos(NULL, 0, 0, m_collapsed_size.cx, m_collapsed_size.cy, SWP_DEFERERASE | SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
		old_size = m_expanded_size;
		new_size = m_collapsed_size;
	}
	else
	{
		SetWindowPos(NULL, 0, 0, m_expanded_size.cx, m_expanded_size.cy, SWP_DEFERERASE | SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
		old_size = m_collapsed_size;
		new_size = m_expanded_size;
	}

	GetDlgItem(IDC_BLOCK_TOGGLE)->SetWindowText(m_expanded ? _T("-") : _T("+"));
	m_field_parent->on_child_size_change(this, old_size, new_size);
}

void block_dialog::OnToggleWide()
{
	m_wide = !m_wide;
	UpdateData(FALSE);
}

void block_dialog::OnBlockDropdown()
{
	match_afx_assert(THIS_FILE, 569, field_info->address);

	update_block_list();
}

void block_dialog::OnBlockSelectionOK()
{
	match_afx_assert(THIS_FILE, 578, field_info->address);

	long element_index = get_element_index_from_list(MIN(m_block_list.GetCurSel(), static_cast<tag_block*>(field_info->address)->count - 1));

	if (element_index != static_cast<block_information*>(field_info)->get_element() && update(TRUE))
	{
		postprocess();
		static_cast<block_information*>(field_info)->set_element(element_index);
		update(FALSE);
	}
}

void block_dialog::OnAdd()
{
	match_afx_assert(THIS_FILE, 599, field_info->address);

	if (update(TRUE))
	{
		postprocess();

		bool was_empty = static_cast<tag_block*>(field_info->address)->count == 0; // not used

		if (static_cast<block_information*>(field_info)->new_element())
		{
			if (static_cast<tag_block*>(field_info->address)->count == static_cast<tag_block_definition const*>(field_info->field->definition)->maximum_element_count)
			{
				GotoDlgCtrl(&m_delete_button);
			}

			update(FALSE);
			SetModifiedFlag();
		}
		else
		{
			AfxMessageBox(c_string_resource(37).c_str(), MB_ICONERROR);
		}
	}
}

void block_dialog::OnInsert()
{
	match_afx_assert(THIS_FILE, 629, field_info->address);

	if (update(TRUE))
	{
		postprocess();

		if (static_cast<block_information*>(field_info)->insert_element())
		{
			if (static_cast<tag_block*>(field_info->address)->count == static_cast<tag_block_definition const*>(field_info->field->definition)->maximum_element_count)
			{
				GotoDlgCtrl(&m_delete_button);
			}

			update(FALSE);
			SetModifiedFlag();
		}
		else
		{
			AfxMessageBox(c_string_resource(39).c_str(), MB_ICONERROR);
		}
	}
}

void block_dialog::OnDuplicate()
{
	match_afx_assert(THIS_FILE, 659, field_info->address);

	if (update(TRUE))
	{
		postprocess();

		if (static_cast<block_information*>(field_info)->duplicate_element())
		{
			if (static_cast<tag_block*>(field_info->address)->count == static_cast<tag_block_definition const*>(field_info->field->definition)->maximum_element_count)
			{
				GotoDlgCtrl(&m_delete_button);
			}

			update(FALSE);
			SetModifiedFlag();
		}
		else
		{
			AfxMessageBox(c_string_resource(38).c_str(), MB_ICONERROR);
		}
	}
}

void block_dialog::OnDelete()
{
	match_afx_assert(THIS_FILE, 689, field_info->address);

	static_cast<block_information*>(field_info)->delete_element();

	if (!static_cast<tag_block*>(field_info->address)->count)
	{
		GotoDlgCtrl(&m_add_button);
	}

	update(FALSE);
	SetModifiedFlag();
}

void block_dialog::OnDeleteAll()
{
	match_afx_assert(THIS_FILE, 706, field_info->address);

	bool delete_all = AfxMessageBox(c_string_resource(40).c_str(), MB_YESNO) == IDYES;

	if (delete_all)
	{
		static_cast<block_information*>(field_info)->delete_all_elements();
		GotoDlgCtrl(&m_add_button);
		update(FALSE);
		SetModifiedFlag();
	}
}

void block_dialog::OnPrevBlockElement()
{
	change_element(-1);
}

void block_dialog::OnNextBlockElement()
{
	change_element(1);
}

void block_dialog::change_element(int delta)
{
	const MSG* message = GetCurrentMessage();

	if (message->hwnd == GetSafeHwnd())
	{
		block_information* parent_field = field_info->get_parent_field();

		if (parent_field)
		{
			static_cast<block_dialog*>(parent_field->dialog)->change_element(delta);
		}
	}
	else if (static_cast<tag_block*>(field_info->address) && static_cast<tag_block*>(field_info->address)->count && update(TRUE))
	{
		long element_index = static_cast<block_information*>(field_info)->get_element();

		postprocess();
		static_cast<block_information*>(field_info)->set_element(PIN(element_index + delta, 0, static_cast<tag_block*>(field_info->address)->count - 1));
		update(FALSE);
	}

	CWnd* focus = GetFocus();

	if (focus && focus->IsKindOf(RUNTIME_CLASS(CEdit)))
	{
		static_cast<CEdit*>(focus)->SetSel(0, -1);
	}
}

void block_dialog::OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item)
{
	if (draw_item && control_id == IDC_BLOCK_LIST)
	{
		if (is_visible())
		{
			wchar_t block_name_string[k_maximum_element_name_length] = L"";

			if (static_cast<tag_block*>(field_info->address) && (PIN(draw_item->itemID, 0, static_cast<tag_block*>(field_info->address)->count - 1) == draw_item->itemID || TEST_MASK(draw_item->itemState, ODS_COMBOBOXEDIT)))
			{
				long element_index = TEST_MASK(draw_item->itemState, ODS_COMBOBOXEDIT) ? static_cast<block_information*>(field_info)->get_element() : get_element_index_from_list(draw_item->itemID);

				format_block_element_name(field_info->tag_info->tag_index, static_cast<tag_block*>(field_info->address), element_index, block_name_string, k_maximum_element_name_length);
			}

			draw_combo_box_item(draw_item, block_name_string);
		}
	}
	else
	{
		field_dialog::OnDrawItem(control_id, draw_item);
	}
}

void block_dialog::OnSelchangeBlock()
{
	if (m_block_list.GetCurSel() >= get_list_count())
	{
		m_block_list.SetCurSel(get_list_count() - 1);
	}
}

void block_dialog::OnMeasureItem(int control_id, LPMEASUREITEMSTRUCT measure_item)
{
	field_dialog::OnMeasureItem(control_id, measure_item);
}
