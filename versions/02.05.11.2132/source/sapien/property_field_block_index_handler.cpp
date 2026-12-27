/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_block_index_handler.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/tag_block_interface.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"

/* ---------- constants */

#define THIS_FILE "property_field_block_index_handler.cpp"

enum
{
	/* the numbers of the resources; their names are not known */
	IDC_BLOCK_INDEX = 361,
	IDC_BLOCK_INDEX_EDIT = 1070
};

/* ---------- types */

/* A block index, chosen from a list with the names of the block's elements. */
class field_block_index_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_block_index_dialog_handler>
{
public:
	virtual void reset_address(void *address)
	{
		m_address = address;
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
		reset_block_box();
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		parent_view_ = view;
		m_field = field;
		m_address = field->address;
		m_error = false;
		m_hWnd = window;
		m_updating = false;
	}

	virtual void reset_block_box()
	{
		m_block_box.ResetContent();
		m_block_box.AddString("NONE");

		if (m_address)
		{
			tag_block_interface *block = parent_view()->resolve_block_reference((tag_block_definition const *)m_field->field->definition);

			match_warn(THIS_FILE, 99, block);

			long element_count = block ? block->count() : 0;

			for (long element_index = 0; element_index < element_count; element_index++)
			{
				char name_storage[256];

				block->get_element_name(element_index, name_storage, sizeof(name_storage));
				m_block_box.AddString(name_storage);
			}
		}

		m_block_box.SetCurSel(get_index_for_combo_box());
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
	}

	long get_index_for_combo_box()
	{
		return m_address ? tag_field_get_block_index(m_field->field, m_address, false) + 1 : NONE;
	}

	BEGIN_MSG_MAP(field_block_index_dialog_handler)
		if (m_updating)
		{
			return FALSE;
		}

		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
		MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnColorControl)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		COMMAND_HANDLER(IDC_BLOCK_INDEX, CBN_DROPDOWN, OnDropDown)
		COMMAND_HANDLER(IDC_BLOCK_INDEX, CBN_SELCHANGE, OnSelEndOk)
		COMMAND_HANDLER(IDC_BLOCK_INDEX, CBN_SELENDOK, OnSelEndOk)
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_block_box.Attach(GetDlgItem(IDC_BLOCK_INDEX));
		reset_block_box();

		return 0;
	}

	LRESULT OnDropDown(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		reset_block_box();

		return 0;
	}

	LRESULT OnSelEndOk(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (m_address && m_block_box.GetCurSel() == get_index_for_combo_box())
		{
			parent_view()->can_display_field_data(m_field->field, m_address);
		}

		::EnumChildWindows(m_hWnd, EnumChildProc, is_field_writable(m_field, m_address));

		if (m_address)
		{
			tag_field_set_block_index(m_field->field, &m_block_index, m_block_box.GetCurSel() == CB_ERR ? NONE : m_block_box.GetCurSel() - 1, false);
		}

		parent_view()->update_field(m_field->field, m_address, &m_block_index);
		parent_view()->set_modified();

		return 0;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);

		dc.SetTextColor(parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128));
		dc.SetBkMode(TRANSPARENT);

		return result;
	}

	LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);

		dc.SetTextColor(parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128));
		dc.SetBkMode(TRANSPARENT);

		if (::GetDlgCtrlID((HWND)lParam) == IDC_BLOCK_INDEX_EDIT && m_error)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}

	static BOOL CALLBACK EnumChildProc(HWND window, LPARAM enable)
	{
		if (enable != ::IsWindowEnabled(window))
		{
			::InvalidateRect(window, NULL, TRUE);
			::EnableWindow(window, enable);
		}

		return TRUE;
	}

protected:
	field_information *m_field;
	CComboBox m_block_box;
	void *m_address;
	long m_block_index;
	bool m_error;
	bool m_updating;
};

/* The same for a block that a function of the field finds: the property view does not know it. */
class field_block_index_custom_search_dialog_handler : public field_block_index_dialog_handler
{
public:
	virtual void reset_block_box()
	{
		m_block_box.ResetContent();
		m_block_box.AddString("NONE");

		if (m_address)
		{
			long tag_index = parent_view()->get_tag_index();
			long offset = -m_field->parent_element_offset();
			tag_block *block = tag_block_index_resolve(tag_index, m_field->field, m_address, (byte *)m_address + offset);
			long element_count = block ? block->count : 0;

			for (long element_index = 0; element_index < element_count; element_index++)
			{
				char name_storage[256];

				format_block_element_name(tag_index, block, element_index, name_storage, sizeof(name_storage));
				m_block_box.AddString(name_storage);
			}
		}

		m_block_box.SetCurSel(get_index_for_combo_box());
		::EnumChildWindows(m_hWnd, EnumChildProc, is_field_writable(m_field, m_address));
	}
};

/* ---------- code */

field_info_dialog_base *create_block_index_dialog(field_information *field)
{
	return new field_block_index_dialog_handler;
}

field_info_dialog_base *create_block_index_custom_search_dialog(field_information *field)
{
	return new field_block_index_custom_search_dialog_handler;
}
