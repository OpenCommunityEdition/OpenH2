/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_tag_reference_handler.h"

#include "architect/h2alang/h2alang.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/selection_updater.h"
#include "sapien/tag_helpers.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_tag_reference_handler.cpp"

/* ---------- types */

/* Sets a tag reference, and loads the tag if the field wants it. */
class c_tag_reference_updater : public c_selection_updater
{
public:
	c_tag_reference_updater(unsigned long group_tag, CString name) :
		m_group_tag(group_tag),
		m_name(name)
	{
	}

	virtual void update(tag_field const *field, void *data) const
	{
		if (field->type == _field_tag_reference)
		{
			tag_reference_set(static_cast<tag_reference *>(data), m_group_tag, c_string_converter(m_name).get_utf8());

			unsigned long flags = static_cast<tag_reference_definition const *>(field->definition)->flags;

			if (TEST_FLAG(flags, 0) || !TEST_FLAG(flags, 1) || !TEST_FLAG(flags, 2))
			{
				resolve_tag_reference(static_cast<tag_reference *>(data));
			}
			else
			{
				static_cast<tag_reference *>(data)->index = tag_loaded(m_group_tag, c_string_converter(m_name).get_utf8());
			}
		}
	}

private:
	unsigned long m_group_tag;
	CString m_name;
};

static inline bool tag_reference_exists(tag_reference const *reference)
{
	return reference && tag_file_exists(reference->group_tag, reference->name);
}

/* The dialog of a tag reference: the name of the tag, red when its file does not exist, and a button to browse for another. */
class field_tag_reference_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_tag_reference_dialog_handler>
{
public:
	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field, window, view);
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
		COMMAND_HANDLER(IDC_TAG_REFERENCE_CLEAR, BN_CLICKED, OnClear)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorStatic)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
	match_end_msg_map(THIS_FILE, 77)

	void DoSafeDataExchange(BOOL save, UINT control_id = (UINT)-1)
	{
		if (!m_exchanging)
		{
			bool existed = tag_reference_exists(m_reference);

			m_exchanging = true;

			if (m_reference)
			{
				CString temp(m_reference->name);

				DDX_Text(IDC_TAG_REFERENCE, temp, -1, save, TRUE, 255);
			}

			InvalidateRect(NULL, FALSE);

			if (existed == !tag_reference_exists(m_reference))
			{
				HWND reference_window = GetDlgItem(IDC_TAG_REFERENCE);

				::InvalidateRect(reference_window, NULL, FALSE);
			}

			::EnableWindow(GetDlgItem(IDC_TAG_REFERENCE_EDIT), FALSE);
			m_exchanging = false;
		}
	}

	LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc = (HDC)wParam;
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);

		if (::GetDlgCtrlID((HWND)lParam) == IDC_TAG_REFERENCE && !tag_reference_exists(m_reference) && !browsing)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}

	LRESULT OnColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);

		{
			CDCHandle dc = (HDC)wParam;
			COLORREF color = parent_view()->can_display_field_data(m_field->field, m_reference) ? dc.GetTextColor() : RGB(128, 128, 128);

			dc.SetTextColor(color);
			dc.SetBkMode(TRANSPARENT);
		}

		return result;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CWindow title = GetDlgItem(IDC_FIELD_NAME);

		{
			CFontHandle font = title.GetFont();
			LOGFONT lf;

			font.GetLogFont(&lf);
			m_font.CreateFontIndirect(&lf);
		}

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
			temp_reference.name = tag_name_new("");
			temp_reference.name_length = 0;
			tag_reference_set(&temp_reference, m_reference->group_tag, m_reference->name);

			if (browse_for_tag_reference(*(tag_reference_definition const *)m_field->field->definition, &temp_reference))
			{
				tag_reference_definition const *definition = (tag_reference_definition const *)m_field->field->definition;

				if (TEST_FLAG(definition->flags, 0))
				{
					resolve_tag_reference(&temp_reference);
				}
				else
				{
					temp_reference.index = tag_loaded(temp_reference.group_tag, temp_reference.name);
				}

				c_tag_reference_updater updater(temp_reference.group_tag, CString(temp_reference.name));

				parent_view()->update_field(m_field->field, m_reference, &updater);
				parent_view()->set_modified();
				DoSafeDataExchange(TRUE);
			}

			tag_name_delete(temp_reference.name);
		}

		browsing = false;

		return 0;
	}

	LRESULT OnClear(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		c_tag_reference_updater updater(NONE, CString(""));

		parent_view()->update_field(m_field->field, m_reference, &updater);
		parent_view()->set_modified();
		DoSafeDataExchange(TRUE);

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
