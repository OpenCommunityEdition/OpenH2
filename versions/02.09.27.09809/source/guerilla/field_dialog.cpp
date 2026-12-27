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

static const char static_text_class_name[] = "Static";

/* ---------- globals */

bool field_dialog::expert_mode;

/* ---------- message map */

IMPLEMENT_DYNAMIC(field_dialog, CDialog)

BEGIN_MESSAGE_MAP(field_dialog, CDialog)
	ON_WM_PAINT()
	ON_WM_DELETEITEM()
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
	window->GetWindowRect(&rect);
	dialog->ScreenToClient(&rect);

	DWORD style = window->GetStyle();

	if (text.Find('\n') == -1)
	{
		format |= DT_SINGLELINE;
	}

	switch (style & SS_TYPEMASK)
	{
	case SS_LEFT:
		format |= DT_LEFT;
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
	m_tool_tip = new CToolTipCtrl;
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
	this->field_info = field_info;

	int result = FALSE;

	if (Create(template_id, parent))
	{
		char color_buffer[64];
		real_argb_color color;

		this->field_info->dialog = this;
		result = TRUE;
		this->field_info->get_color(color_buffer, sizeof(color_buffer));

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

		if (parent_field)
		{
			block_dialog* parent_dialog = (block_dialog*)parent_field->dialog;

			if (parent_dialog)
			{
				parent_dialog->check_blockname(field_info);
			}
		}
	}

	return result;
}

void field_dialog::postprocess()
{
}

bool field_dialog::child_modified(field_information* child_field_info)
{
	field_dialog* parent_dialog = dynamic_cast<field_dialog*>(GetParent());

	return parent_dialog ? parent_dialog->child_modified(child_field_info) : true;
}

bool field_dialog::can_be_modified()
{
	return (expert_mode && !field_info->tag_info->is_read_only()) || !field_info->is_read_only();
}

bool field_dialog::can_field_name_be_modified(const char* name)
{
	return (expert_mode && !field_info->tag_info->is_read_only()) || !field_info->is_read_only(name);
}

int field_dialog::post_create_initialize(tag_view_interface* view)
{
	static char class_name[8];
	CWnd* next_window;

	for (CWnd* window = GetWindow(GW_CHILD); window; window = next_window)
	{
		next_window = window->GetNextWindow();
		GetClassName(window->GetSafeHwnd(), class_name, sizeof(class_name));

		if (!csstricmp(class_name, static_text_class_name))
		{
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

void field_dialog::set_height(int height)
{
}

bool field_dialog::is_visible()
{
	return m_field_parent && m_field_parent->is_field_dialog_visible(this);
}

void field_dialog::SetModifiedFlag()
{
	update(TRUE);

	field_dialog* parent_dialog = dynamic_cast<field_dialog*>(GetParent());

	if (!parent_dialog || parent_dialog->child_modified(field_info))
	{
		if (field_info->tag_info->document)
		{
			field_info->tag_info->document->set_modified();
		}
	}
}

void field_dialog::PostNcDestroy()
{
	if (field_info && field_info->dialog == this)
	{
		field_info->dialog = NULL;
	}

	delete this;
}

void field_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
}

void field_dialog::enable_control(CWnd* window)
{
	bool was_enabled;
	bool enabled;

	if (window->IsKindOf(RUNTIME_CLASS(CEdit)))
	{
		was_enabled = !(window->GetStyle() & ES_READONLY);
	}
	else
	{
		was_enabled = window->IsWindowEnabled() != FALSE;
	}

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

	if (was_enabled != enabled)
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
				window->SetWindowText("");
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
		for (CWnd* window = GetWindow(GW_CHILD); window; window = window->GetNextWindow())
		{
			enable_control(window);
		}
	}
}

BOOL field_dialog::OnInitDialog()
{
	if (m_tool_tip->Create(GetWindow(GW_OWNER)))
	{
		char tip[256 + 1];

		field_info->get_help(tip, 256);

		if (strlen(tip))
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

BOOL field_dialog::PreTranslateMessage(MSG* message)
{
	m_tool_tip->RelayEvent(message);

	HACCEL accelerators = LoadAccelerators(AfxGetApp()->m_hInstance, MAKEINTRESOURCE(IDR_FIELD_DIALOG));

	if (accelerators && TranslateAccelerator(m_hWnd, accelerators, message))
	{
		return TRUE;
	}

	return CDialog::PreTranslateMessage(message);
}

void field_dialog::OnPaint()
{
	CPaintDC dc(this);

	if (is_visible())
	{
		COLORREF old_color = dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
		CFont* old_font = dc.SelectObject(GetFont());

		for (int text_index = 0; text_index < m_static_text_count; text_index++)
		{
			if (field_info->address)
			{
				old_color = dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
				dc.DrawText(m_static_texts[text_index].text, &m_static_texts[text_index].rect, m_static_texts[text_index].format);
			}
			else
			{
				CRect incremented_bounds = m_static_texts[text_index].rect;

				incremented_bounds.left++;
				incremented_bounds.bottom++;

				old_color = dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
				dc.DrawText(m_static_texts[text_index].text, &incremented_bounds, m_static_texts[text_index].format);
				dc.SetTextColor(GetSysColor(COLOR_GRAYTEXT));
				dc.DrawText(m_static_texts[text_index].text, &m_static_texts[text_index].rect, m_static_texts[text_index].format);
			}
		}

		dc.SelectObject(old_font);
		dc.SetTextColor(old_color);
	}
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
