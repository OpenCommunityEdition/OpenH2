/* ---------- headers */

#include "stdafx.h"

#include <boost/scoped_ptr.hpp>

#include "sapien/property_field_block_handler.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/guerilla_view.h"
#include "sapien/property_view.h"
#include "sapien/single_element_block_interface.h"
#include "math/real_math.h"
#include "tag_files/tag_field_values.h"

/* ---------- constants */

#define THIS_FILE "property_field_block_handler.cpp"

/* ---------- types */

/* The dialog of a block: chooses one of its elements, and shows the fields of that element in a view of their own. */
class field_block_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_block_dialog_handler>
{
public:
	field_block_dialog_handler()
	{
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		parent_view_ = view;
		field_info = field;
		reset_block(field->address);
		m_hWnd = window;
	}

	void reset_block(void *address)
	{
		actual_block = (tag_block *)address;

		long parent_index = parent_view()->get_single_selected_index();

		if (parent_index != NONE)
		{
			parent_element.reset(new single_element_block_interface(parent_view()->get_block_interface()));
			parent_element->reset_index(parent_index);
			block_interface = parent_element->resolve_block_reference(actual_block->definition);
			match_assert(THIS_FILE, 66, (!actual_block && !block_interface) || (block_interface && actual_block && block_interface->matches_real_block(actual_block)));
		}
		else
		{
			block_interface = NULL;
			parent_element.reset();
		}
	}

	virtual void reset_address(void *address)
	{
		reset_block(address);
		Invalidate();
		set_index(element_index);
		reset_block_box();
	}

	void set_index(long index)
	{
		element_index = actual_block && actual_block->count ? PIN(index, 0, actual_block->count - 1) : NONE;

		bool enabled = enable_state();
		void *element = enabled && element_index != NONE ? block_interface->get_element(element_index) : NULL;

		view.ResetView(parent_view()->get_tag_index(), ((tag_block_definition const *)field_info->field->definition)->current_field_set->field_ptr, block_interface, enabled ? element_index : NONE, element, true);
	}

	bool enable_state()
	{
		return actual_block && parent_view()->get_single_selected_index() != NONE;
	}

	void reset_block_box()
	{
		block_box.ResetContent();

		if (enable_state())
		{
			long count = actual_block ? actual_block->count : 0;

			for (long index = 0; index < count; index++)
			{
				char name_storage[256];

				block_interface->get_element_name(index, name_storage, sizeof(name_storage));
				block_box.AddString(name_storage);
			}
		}

		block_box.EnableWindow(actual_block && actual_block->count);
		block_box.SetCurSel(element_index);

		bool can_add = enable_state() && !block_interface->full();
		bool can_delete = enable_state() && block_interface->count();

		add_button.EnableWindow(can_add);
		insert_button.EnableWindow(can_add && block_interface->count());
		duplicate_button.EnableWindow(can_add && block_interface->count());
		delete_button.EnableWindow(can_delete);
		delete_all_button.EnableWindow(can_delete);
	}

	BEGIN_MSG_MAP(field_block_dialog_handler)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		MESSAGE_HANDLER(WM_ENABLE, OnEnable)
		COMMAND_HANDLER(IDC_BLOCK_ADD, BN_CLICKED, OnAdd)
		COMMAND_HANDLER(IDC_BLOCK_INSERT, BN_CLICKED, OnInsert)
		COMMAND_HANDLER(IDC_BLOCK_DUPLICATE, BN_CLICKED, OnDuplicate)
		COMMAND_HANDLER(IDC_BLOCK_DELETE, BN_CLICKED, OnDelete)
		COMMAND_HANDLER(IDC_BLOCK_DELETE_ALL, BN_CLICKED, OnDeleteAll)
		COMMAND_HANDLER(IDC_BLOCK_ELEMENTS, CBN_DROPDOWN, OnDropDown)
		COMMAND_HANDLER(IDC_BLOCK_ELEMENTS, CBN_SELCHANGE, OnSelectionChange)
		COMMAND_HANDLER(IDC_BLOCK_ELEMENTS, CBN_SELENDOK, OnSelectionChange)
	END_MSG_MAP()

	LRESULT OnEnable(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		reset_block_box();

		return 0;
	}

	LRESULT OnDropDown(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		reset_block_box();

		return 0;
	}

	LRESULT OnSelectionChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (actual_block)
		{
			set_index(block_box.GetCurSel());
		}

		return 0;
	}

	void reset_to_index(long index)
	{
		parent_view()->update_field(field_info->field, actual_block, actual_block);
		set_index(index);
		reset_block_box();
	}

	LRESULT OnAdd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		long index = tag_block_add_element(actual_block);

		if (index != NONE)
		{
			reset_to_index(index);
		}

		return 0;
	}

	LRESULT OnInsert(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		long current_index = element_index;
		long index = tag_block_insert_element(actual_block, current_index);

		if (index != NONE)
		{
			reset_to_index(index);
		}

		return 0;
	}

	LRESULT OnDuplicate(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		long current_index = element_index;
		long index = tag_block_duplicate_element(actual_block, current_index);

		if (index != NONE)
		{
			reset_to_index(index);
		}

		return 0;
	}

	LRESULT OnDelete(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		property_view_interface *parent = parent_view();
		long index = element_index;

		editor_delete_palette_entry(actual_block, index, parent->get_tag_index());
		reset_to_index(element_index);

		return 0;
	}

	LRESULT OnDeleteAll(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (MessageBox("Are you sure you want to delete all block elements?", "", MB_YESNO) == IDYES)
		{
			editor_delete_palette_entry(actual_block, NONE, parent_view()->get_tag_index());
			reset_to_index(NONE);
		}

		return 0;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		CWindow control = (HWND)lParam;
		CDCHandle dc = (HDC)wParam;

		if (control.GetDlgCtrlID() == IDC_BLOCK_NAME)
		{
			dc.SetBkMode(TRANSPARENT);

			return (LRESULT)AtlGetStockBrush(GRAY_BRUSH);
		}

		return result;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		add_button.Attach(GetDlgItem(IDC_BLOCK_ADD));
		insert_button.Attach(GetDlgItem(IDC_BLOCK_INSERT));
		duplicate_button.Attach(GetDlgItem(IDC_BLOCK_DUPLICATE));
		delete_button.Attach(GetDlgItem(IDC_BLOCK_DELETE));
		delete_all_button.Attach(GetDlgItem(IDC_BLOCK_DELETE_ALL));
		block_box.Attach(GetDlgItem(IDC_BLOCK_ELEMENTS));
		reset_block_box();

		CWindow border = GetDlgItem(IDC_BLOCK_TITLE_BAR);

		border.SetWindowLong(GWL_STYLE, border.GetWindowLong(GWL_STYLE) | WS_CLIPSIBLINGS);

		CWindow block_name = GetDlgItem(IDC_BLOCK_NAME);
		char buf[256];

		block_name.SetWindowText(csstrupr(field_info->get_visible_name(buf, sizeof(buf) - 1)));

		HFONT font = block_name.GetFont();
		LOGFONT lf;

		::GetObject(font, sizeof(lf), &lf);
		lf.lfWeight = FW_BOLD;
		block_name.SetFont(::CreateFontIndirect(&lf));

		view.Create(m_hWnd, CWindow::rcDefault, NULL, 0, WS_EX_CONTROLPARENT);
		set_index(0);

		CWindow left_border = GetDlgItem(IDC_BLOCK_SIDE_BAR);
		CWindow block_field_static = GetDlgItem(IDC_BLOCK_FIELDS);
		RECT block_field_rect;
		RECT rect;
		RECT block_view_rect;

		block_field_static.GetWindowRect(&block_field_rect);
		ScreenToClient(&block_field_rect);
		GetWindowRect(&rect);
		ScreenToClient(&rect);
		view.SetWindowPos(NULL, block_field_rect.left, block_field_rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		view.GetWindowRect(&block_view_rect);
		ScreenToClient(&block_view_rect);
		SetWindowPos(NULL, 0, 0, MAX(rect.right, block_view_rect.right), MAX(block_field_rect.top, block_view_rect.bottom), SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		GetWindowRect(&rect);
		ScreenToClient(&rect);

		left_border.GetWindowRect(&block_view_rect);
		ScreenToClient(&block_view_rect);
		left_border.SetWindowPos(NULL, 0, 0, block_view_rect.right - block_view_rect.left, rect.bottom - block_view_rect.top - rect.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);

		return 0;
	}

private:
	field_information *field_info;
	CComboBox block_box;
	CEmbeddedGuerillaView view;
	long element_index;
	boost::scoped_ptr<single_element_block_interface> parent_element;
	tag_block *actual_block;
	tag_block_interface *block_interface;
	CButton add_button;
	CButton insert_button;
	CButton duplicate_button;
	CButton delete_button;
	CButton delete_all_button;
};

/* ---------- code */

field_info_dialog_base *create_block_dialog(field_information *field)
{
	return new field_block_dialog_handler;
}
