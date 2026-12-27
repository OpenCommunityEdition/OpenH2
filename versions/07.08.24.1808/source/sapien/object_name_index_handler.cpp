/* ---------- headers */

#include "stdafx.h"
#include "sapien/object_name_index_handler.h"
#include "architect/h2alang/h2alang.h"
#include "sapien/editor_names.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/simple_selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_group_editing.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\object_name_index_handler.cpp"

enum
{
	/* the numbers of the resources; their names are not known */
	IDD_OBJECT_NAME_INDEX = 20021,
	IDC_OBJECT_NAME = 1070
};

/* ---------- globals */

extern tag_block_definition scenario_object_names_block;

/* ---------- types */

/* A block index into the names of the objects, which is edited as the name itself. */
class object_name_index_dialog_handler :
	public field_info_dialog_base,
	public CWindow,
	public CWinDataExchange<object_name_index_dialog_handler>
{
public:
	virtual void reset_address(void *address)
	{
		m_address = address;
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
		m_updating = true;

		block_interface_wrapper<scenario_object_name> name_block(parent_view()->resolve_block_reference(&scenario_object_names_block));

		m_name_is_duplicate = get_block_index() != NONE ? editor_names_get_count(name_block[get_block_index()].name) != 1 : false;

		if (get_block_index() != NONE)
		{
			DWORD selection = m_name_edit.GetSel();

			m_name_edit.SetWindowText(c_string_converter(name_block[get_block_index()].name).get_wide());
			m_name_edit.SetSel(selection);
		}
		else
		{
			m_name_edit.SetWindowText(L"");
		}

		m_name_edit.EnableWindow(m_address && parent_view()->get_selected_count() == 1 && is_field_writable(m_field, m_address));
		set_block_index(get_block_index());
		m_updating = false;
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field, window, view);
		m_field = field;
		m_address = m_field->address;
		m_name_is_duplicate = false;
		m_updating = false;
		m_hWnd = window;
	}

	BEGIN_MSG_MAP(object_name_index_dialog_handler)
		if (!m_updating)
		{
			MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
			MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
			MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnColorControl)
			MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
			COMMAND_HANDLER(IDC_OBJECT_NAME, EN_CHANGE, OnNameChange)
		}
	match_end_msg_map(THIS_FILE, 48)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_name_edit.Attach(GetDlgItem(IDC_OBJECT_NAME));
		m_name_edit.ShowWindow(SW_SHOW);
		m_name_edit.EnableWindow(m_address && parent_view()->get_selected_count() == 1 && is_field_writable(m_field, m_address));

		if (get_block_index() != NONE)
		{
			scenario_block_interface<scenario_object_name> name_block(global_scenario_get()->object_names);

			m_name_edit.SetWindowText(c_string_converter(name_block[get_block_index()].name).get_wide());
		}
		else
		{
			m_name_edit.SetWindowText(L"");
		}

		return 0;
	}

	LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		COLORREF color = parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128);

		dc.SetTextColor(color);
		dc.SetBkMode(TRANSPARENT);

		if (::GetDlgCtrlID((HWND)lParam) == IDC_OBJECT_NAME && m_name_is_duplicate)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		COLORREF color = parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128);

		dc.SetTextColor(color);
		dc.SetBkMode(TRANSPARENT);

		return result;
	}

	LRESULT OnNameChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		block_interface_wrapper<scenario_object_name> name_block(parent_view()->resolve_block_reference(&scenario_object_names_block));
		wchar_t new_name[32];

		m_name_edit.GetWindowText(new_name, NUMBEROF(new_name) - 1);

		if (get_block_index() == NONE && m_name_edit.GetWindowTextLength())
		{
			long block_index = name_block.append();

			set_block_index(block_index);

			if (block_index != NONE)
			{
				name_block[block_index].runtime_object_type = NONE;
			}

			editor_names_update_name(block_index, c_string_converter(new_name).get_utf8());

			c_simple_selection_updater updater(m_field->field, &m_block_index);

			parent_view()->update_field(m_field->field, m_address, &updater);
			parent_view()->set_modified();
		}

		if (get_block_index() != NONE)
		{
			editor_names_update_name(get_block_index(), c_string_converter(new_name).get_utf8());

			c_simple_selection_updater updater(m_field->field, &m_block_index);

			parent_view()->update_field(m_field->field, m_address, &updater);
			parent_view()->set_modified();

			bool name_is_duplicate = editor_names_get_count(name_block[get_block_index()].name) != 1;

			if (m_name_is_duplicate != name_is_duplicate)
			{
				m_name_edit.Invalidate();
			}

			m_name_is_duplicate = name_is_duplicate;
		}

		return 0;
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

private:
	long get_block_index()
	{
		return tag_field_get_block_index(m_field->field, m_address);
	}

	void set_block_index(long block_index)
	{
		tag_field_set_block_index(m_field->field, &m_block_index, block_index);
	}

	field_information *m_field;
	CEdit m_name_edit;
	void *m_address;
	long m_block_index;
	bool m_name_is_duplicate;
	bool m_updating;
};

class c_object_name_index_dialog_factory : public field_info_dialog_factory
{
public:
	virtual int get_dialog_id(field_information *field)
	{
		return IDD_OBJECT_NAME_INDEX;
	}

	virtual field_info_dialog_handler *create(field_information *field, HWND window, property_view_interface *view)
	{
		object_name_index_dialog_handler *handler;

		if (field->field->definition != &scenario_object_names_block)
		{
			match_vwarn(THIS_FILE, 222, false, NULL);
		}

		handler = new object_name_index_dialog_handler;
		handler->create(field, window, view);

		return handler;
	}

	virtual void dispose(field_info_dialog_handler *handler)
	{
		delete handler;
	}
};

/* ---------- globals */

static c_object_name_index_dialog_factory object_name_index_dialog_factory;
field_info_dialog_factory *object_name_handler_factory = &object_name_index_dialog_factory;
