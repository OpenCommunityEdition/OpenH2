/* ---------- headers */

#include "stdafx.h"
#include "property_field_tag_reference_handler.h"

#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/tag_helpers.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "property_field_tag_reference_handler.cpp"

/* ---------- types */

/* The dialog of a tag reference: the name of the tag, red when its file does not exist, and a button to browse for another. */
class field_tag_reference_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_tag_reference_dialog_handler>
{
public:
	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		parent_view_ = view;
		m_field = field;
		m_reference = (tag_reference *)field->address;
		m_hWnd = window;
		browsing = false;
	}

	virtual void reset_address(void *address)
	{
		m_reference = (tag_reference *)address;
		DoSafeDataExchange(FALSE);
		::EnableWindow(GetDlgItem(IDC_TAG_REFERENCE_BROWSE), address != NULL);
	}

	BEGIN_MSG_MAP(field_tag_reference_dialog_handler)
		COMMAND_CODE_HANDLER(EN_CHANGE, OnChange)
		COMMAND_HANDLER(IDC_TAG_REFERENCE_BROWSE, BN_CLICKED, OnBrowse)
		COMMAND_HANDLER(IDC_TAG_REFERENCE_EDIT, BN_CLICKED, OnEdit)
		COMMAND_HANDLER(IDC_TAG_REFERENCE_NEW, BN_CLICKED, OnNew)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorStatic)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
	END_MSG_MAP()

	void DoSafeDataExchange(BOOL save, UINT control_id = (UINT)-1)
	{
		if (!m_exchanging)
		{
			bool existed = m_reference && tag_file_exists(m_reference->group_tag, m_reference->name);

			m_exchanging = true;

			if (m_reference)
			{
				CString temp(m_reference->name);

				DDX_Text(IDC_TAG_REFERENCE, temp, -1, save, TRUE, 255);
			}

			::InvalidateRect(m_hWnd, NULL, FALSE);

			if (existed == !(bool)(BOOL)(m_reference && tag_file_exists(m_reference->group_tag, m_reference->name)))
			{
				::InvalidateRect(GetDlgItem(IDC_TAG_REFERENCE), NULL, FALSE);
			}

			::EnableWindow(GetDlgItem(IDC_TAG_REFERENCE_EDIT), FALSE);
			m_exchanging = false;
		}
	}

	LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc = (HDC)wParam;
		CWindow window = *this;
		LRESULT result = ::DefWindowProc(window, uMsg, wParam, lParam);

		if (::GetDlgCtrlID((HWND)lParam) == IDC_TAG_REFERENCE && !(m_reference && tag_file_exists(m_reference->group_tag, m_reference->name)) && !browsing)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}

	LRESULT OnColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CWindow window = *this;
		LRESULT result = ::DefWindowProc(window, uMsg, wParam, lParam);
		CDCHandle dc = (HDC)wParam;

		dc.SetTextColor(parent_view()->can_display_field_data(m_field->field, m_reference) ? dc.GetTextColor() : RGB(128, 128, 128));
		dc.SetBkMode(TRANSPARENT);

		return result;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		LOGFONT lf;

		GetParent().GetWindowLong(GWL_USERDATA);
		HFONT font = CWindow(GetDlgItem(IDC_FIELD_NAME)).GetFont();

		::GetObject(font, sizeof(lf), &lf);
		m_font.CreateFontIndirect(&lf);
		m_exchanging = false;
		DoSafeDataExchange(FALSE);

		return FALSE;
	}

	LRESULT OnBrowse(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (m_reference)
		{
			CString filter;
			tag_reference temp_reference;

			DoSafeDataExchange(TRUE);
			browsing = true;
			temp_reference.name = (char *)match_malloc(THIS_FILE, 125, 1);
			temp_reference.name_length = 0;
			temp_reference.name[0] = 0;
			tag_reference_set(&temp_reference, m_reference->group_tag, m_reference->name);

			if (browse_for_tag_reference(*(tag_reference_definition const *)m_field->field->definition, &temp_reference))
			{
				if (((tag_reference_definition const *)m_field->field->definition)->flags & 1)
				{
					resolve_tag_reference(&temp_reference);
				}
				else
				{
					temp_reference.index = tag_loaded_exact(temp_reference.group_tag, temp_reference.name);
				}

				parent_view()->update_field(m_field->field, m_reference, &temp_reference);
				parent_view()->set_modified();
				DoSafeDataExchange(TRUE);
			}

			match_free(THIS_FILE, 148, temp_reference.name);
		}

		browsing = false;

		return 0;
	}

	LRESULT OnEdit(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		DoSafeDataExchange(TRUE);

		return 0;
	}

	LRESULT OnNew(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		return 0;
	}

	LRESULT OnChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		return 0;
	}

	static bool browsing;

private:
	tag_reference *m_reference;
	field_information *m_field;
	bool m_exchanging;
	CFont m_font;
};

/* ---------- globals */

bool field_tag_reference_dialog_handler::browsing = false;

/* ---------- code */

field_info_dialog_base *create_tag_reference_dialog(field_information *field)
{
	return new field_tag_reference_dialog_handler;
}
