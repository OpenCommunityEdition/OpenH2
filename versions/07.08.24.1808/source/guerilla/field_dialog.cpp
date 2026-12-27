/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/field_dialog.h"

#include "guerilla/block_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"
#include "math/color_math.h"
#include "toolbox/misc_helpers.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\field_dialog.cpp";

/* ---------- globals */

bool field_dialog::expert_mode;

/* ---------- message map */

IMPLEMENT_DYNAMIC(field_dialog, CDialog)

BEGIN_MESSAGE_MAP(field_dialog, CDialog)
	ON_WM_PAINT()
	ON_WM_WINDOWPOSCHANGING()
END_MESSAGE_MAP()

/* ---------- code */

field_dialog_static_text::field_dialog_static_text() :
	format(DT_VCENTER | DT_SINGLELINE)
{
}

field_dialog_static_text::field_dialog_static_text(const field_dialog* dialog, const CWnd* window) :
	format(DT_VCENTER)
{
	window->GetWindowText(text);
	window->GetWindowRect(rect);
	dialog->ScreenToClient(rect);

	DWORD style = window->GetStyle();

	if (text.Find('\n') == NONE)
	{
		format |= DT_SINGLELINE;
	}

	switch (style & SS_TYPEMASK)
	{
	case SS_LEFT:
		format = format | DT_LEFT;
		break;
	case SS_CENTER:
		format |= DT_CENTER;
		break;
	case SS_RIGHT:
		format |= DT_RIGHT;
		break;
	case SS_SIMPLE:
	case SS_LEFTNOWORDWRAP:
		format |= DT_SINGLELINE;
		break;
	}
}

field_dialog::field_dialog() :
	m_next_field_dialog(NULL),
	m_field_parent(NULL),
	m_color(0),
	m_position_locked(false),
	m_position(0, 0)
{
	field_info = NULL;
	m_tool_tip = match_debug_new(84) CToolTipCtrl;
	m_created = FALSE;
	m_static_text_count = 0;
}

field_dialog::~field_dialog()
{
	delete m_tool_tip;
}

bool field_dialog::reset_field_info(field_information* field_info)
{
	this->field_info = field_info;
	update(FALSE);

	return true;
}

void field_dialog::set_field_parent(tag_view_interface* parent)
{
	m_field_parent = parent;
}

int field_dialog::create(CWnd* parent, UINT template_id, field_information* field_info, short field_type)
{
	match_afx_assert(THIS_FILE, 127, parent);
	match_afx_assert(THIS_FILE, 128, field_info);
	match_afx_assert(THIS_FILE, 129, field_info->field->type == field_type);
	match_afx_assert(THIS_FILE, 130, !field_info->dialog);

	int result = FALSE;

	this->field_info = field_info;

	if (Create(template_id, parent))
	{
		wchar_t color_buffer[64];
		real_argb_color color;

		this->field_info->dialog = this;
		result = TRUE;
		this->field_info->get_color(color_buffer, NUMBEROF(color_buffer));

		if (string_to_color(color_buffer, &color))
		{
			m_color = RGB(color.red * 255.0f, color.green * 255.0f, color.blue * 255.0f);
		}

		m_created = TRUE;
	}

	return result;
}

int field_dialog::update(int save_and_validate)
{
	int result = UpdateData(save_and_validate);

	if (save_and_validate)
	{
		block_information* parent_field = field_info->get_parent_field();

		if (parent_field && parent_field->dialog)
		{
			((block_dialog*)parent_field->dialog)->check_blockname(field_info);
		}
	}

	return result;
}

bool field_dialog::can_be_modified()
{
	return (expert_mode && !field_info->tag_info->is_read_only()) || !field_info->is_read_only();
}

bool field_dialog::can_field_name_be_modified(const wchar_t* name)
{
	return (expert_mode && !field_info->tag_info->is_read_only()) || !field_info->is_read_only(name);
}

void field_dialog::postprocess()
{
}

bool field_dialog::is_visible()
{
	return m_field_parent && m_field_parent->is_field_dialog_visible(this);
}

void field_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
}

void field_dialog::enable_control(CWnd* window)
{
	bool was_enabled = window->IsKindOf(RUNTIME_CLASS(CEdit)) ? !(window->GetStyle() & ES_READONLY) : window->IsWindowEnabled() != FALSE;
	bool enabled = false;

	if (window->IsKindOf(RUNTIME_CLASS(CEdit)) ||
		window->IsKindOf(RUNTIME_CLASS(CButton)) ||
		window->IsKindOf(RUNTIME_CLASS(CComboBox)) ||
		window->IsKindOf(RUNTIME_CLASS(CCheckListBox)))
	{
		enabled = field_info->address && can_be_modified();
	}
	else
	{
		enabled = field_info->address != NULL;
	}

	bool changed = was_enabled != enabled;

	if (changed)
	{
		if (window->IsKindOf(RUNTIME_CLASS(CEdit)))
		{
			((CEdit*)window)->SetReadOnly(!enabled);
		}
		else
		{
			window->EnableWindow(enabled);
		}

		if (!field_info->address)
		{
			if (window->IsKindOf(RUNTIME_CLASS(CEdit)))
			{
				window->SetWindowText(_T(""));
			}
			else if (window->IsKindOf(RUNTIME_CLASS(CComboBox)))
			{
				((CComboBox*)window)->ResetContent();
			}
			else if (window->IsKindOf(RUNTIME_CLASS(CButton)))
			{
				((CButton*)window)->SetCheck(0);
			}
		}
	}
}

void field_dialog::CheckEnablement(CDataExchange* data_exchange)
{
	Invalidate();

	if (!data_exchange->m_bSaveAndValidate)
	{
		CWnd* window = GetWindow(GW_CHILD);

		while (window)
		{
			enable_control(window);
			window = window->GetNextWindow();
		}
	}
}

int field_dialog::post_create_initialize(tag_view_interface* view)
{
	static TCHAR class_name[30];
	CWnd* window;
	CWnd* next_window;

	for (window = GetWindow(GW_CHILD); window; window = next_window)
	{
		next_window = window->GetNextWindow();
		GetClassName(*window, class_name, NUMBEROF(class_name));

		if (!_tcsicmp(class_name, _T("Static")))
		{
			match_afx_assert(THIS_FILE, 308, m_static_text_count < MAXIMUM_STATIC_TEXTS_PER_FIELD_DIALOG);
			m_static_texts[m_static_text_count++] = field_dialog_static_text(this, window);
			window->DestroyWindow();
		}

	}

	return TRUE;
}

int field_dialog::size_recursive(tag_view_interface* view, CPoint* position)
{
	SetWindowPos(NULL, position->x, position->y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOOWNERZORDER | SWP_DEFERERASE);

	return TRUE;
}

field_dialog* field_dialog::get_parent_field_dialog()
{
	return dynamic_cast<field_dialog*>(GetParent());
}

bool field_dialog::child_modified(field_information* child_field_info)
{
	field_dialog* parent_dialog = get_parent_field_dialog();

	return parent_dialog ? parent_dialog->child_modified(child_field_info) : true;
}

void field_dialog::SetModifiedFlag()
{
	match_afx_assert(THIS_FILE, 345, field_info);
	update(TRUE);

	field_dialog* parent_dialog = get_parent_field_dialog();

	if (!parent_dialog || parent_dialog->child_modified(field_info))
	{
		if (field_info->tag_info->document)
		{
			field_info->tag_info->document->set_modified();
		}
	}
}

BOOL field_dialog::OnInitDialog()
{
	if (m_tool_tip->Create(GetWindow(GW_OWNER)))
	{
		wchar_t tip[256 + 1];

		field_info->get_help(tip, 256);

		if (wcslen(tip))
		{
			m_tool_tip->AddTool(this, tip);

			for (CWnd* window = GetWindow(GW_CHILD); window; window = window->GetNextWindow())
			{
				m_tool_tip->AddTool(window, tip);
			}
		}
	}

	return CDialog::OnInitDialog();
}

// the message map does not name it and nothing calls it: the name is a guess
void field_dialog::OnEnable(BOOL enable)
{
	Invalidate();
}

void field_dialog::OnPaint()
{
	CPaintDC dc(this);

	if (is_visible())
	{
		CFont* font;
		CFont* old_font;
		COLORREF old_color;

		old_color = dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
		font = GetFont();
		old_font = dc.SelectObject(font);

		for (int text_index = 0; text_index < m_static_text_count; text_index++)
		{
			if (field_info->address)
			{
				old_color = dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
				dc.DrawText(m_static_texts[text_index].text, m_static_texts[text_index].rect, m_static_texts[text_index].format);
			}
			else
			{
				CRect incremented_bounds = m_static_texts[text_index].rect;

				incremented_bounds.left++;
				incremented_bounds.bottom++;

				old_color = dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
				dc.DrawText(m_static_texts[text_index].text, incremented_bounds, m_static_texts[text_index].format);
				dc.SetTextColor(GetSysColor(COLOR_GRAYTEXT));
				dc.DrawText(m_static_texts[text_index].text, m_static_texts[text_index].rect, m_static_texts[text_index].format);
			}
		}

		dc.SelectObject(old_font);
		dc.SetTextColor(old_color);
	}
}

BOOL field_dialog::PreTranslateMessage(MSG* message)
{
	match_afx_assert(THIS_FILE, 443, m_tool_tip);
	m_tool_tip->RelayEvent(message);

	HACCEL accelerators = LoadAccelerators(AfxGetApp()->m_hInstance, MAKEINTRESOURCE(IDR_FIELD_DIALOG));

	if (accelerators && TranslateAccelerator(m_hWnd, accelerators, message))
	{
		return TRUE;
	}

	return CDialog::PreTranslateMessage(message);
}

void field_dialog::PostNcDestroy()
{
	if (field_info && field_info->dialog == this)
	{
		field_info->dialog = NULL;
	}

	delete this;
}

void field_dialog::set_height(int height)
{
}

void field_dialog::OnWindowPosChanging(WINDOWPOS* window_position)
{
	if (m_position_locked && !(window_position->flags & SWP_NOMOVE))
	{
		CPoint scroll_position = m_field_parent->get_scroll_offset();

		window_position->x = m_position.x - scroll_position.x;
		window_position->y = m_position.y - scroll_position.y;
	}
}
